// Module-native unit tests for fsmdef::parseDefinition — the pure parser/validator
// behind the Build / Update form. Covers both the permissive default and the
// strict mode: strict turns the forgiving repairs (inferring undeclared names,
// skipping malformed/duplicate lines, dropping unknown accept/action states) into
// fatal errors that block the build, while a legitimate NFA (nondeterminism or
// ε-moves) always builds in either mode.
//
// Ported from the QtTest suite tst_fsmdefinition.cpp to CppUnitTest + `import
// fsm.*`; no Qt. Form fields and names are std::string.
#include "ModuleTestSupport.h"

import fsm.definition;

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace fsmdef;

namespace {

// Vector-membership helper (std::vector<std::string> has no .contains; the old
// test used QStringList::contains / QSet::contains).
bool contains(const std::vector<std::string> &v, const std::string &x)
{
    for (const std::string &e : v)
        if (e == x)
            return true;
    return false;
}

// Convenience wrapper so each test reads as the five form fields + strict flag.
ParseResult parse(const std::string &symbols, const std::string &states,
                  const std::string &transitions, const std::string &initial,
                  const std::string &accept, bool strict,
                  const std::string &actions = std::string())
{
    return parseDefinition(symbols, states, transitions, initial, accept, actions, strict);
}

// True if the parse flagged (field, 0-based line) at the given severity.
bool hasDiag(const ParseResult &r, const std::string &field, int line, bool error)
{
    for (const Diagnostic &d : r.diagnostics)
        if (d.field == field && d.line == line && d.error == error)
            return true;
    return false;
}

}  // namespace

namespace fsm_domain_tests {

TEST_CLASS(FsmDefinitionTests) {
 public:
    // ---- permissive (default) ----
    TEST_METHOD(PermissiveInfersUndeclaredState) {
        // "b" is only mentioned in a transition — permissive adds it and still builds.
        const ParseResult r = parse("0, 1", "a", "a, 0, b", "a", "", /*strict=*/false);
        Assert::IsTrue(r.error.empty(), fsmtestsupport::widen(r.error).c_str());
        Assert::IsTrue(contains(r.def.states, "b"));
        Assert::AreEqual(1, static_cast<int>(r.def.tr.size()));
        Assert::IsFalse(r.warnings.empty());  // the inference is reported
    }

    TEST_METHOD(PermissiveSkipsMalformedLine) {
        // A two-field line is dropped with a warning; the build is not blocked.
        const ParseResult r = parse("0", "a", "a, 0", "a", "", /*strict=*/false);
        Assert::IsTrue(r.error.empty(), fsmtestsupport::widen(r.error).c_str());
        Assert::AreEqual(0, static_cast<int>(r.def.tr.size()));
        Assert::IsFalse(r.warnings.empty());
    }

    // ---- strict: structural slips become errors ----
    TEST_METHOD(StrictRejectsUndeclaredState) {
        const ParseResult r = parse("0, 1", "a", "a, 0, b", "a", "", /*strict=*/true);
        Assert::IsFalse(r.error.empty());             // blocked
        Assert::IsFalse(contains(r.def.states, "b")); // not invented
        Assert::AreEqual(0, static_cast<int>(r.def.tr.size()));  // transition not recorded
    }

    TEST_METHOD(StrictRejectsUndeclaredSymbol) {
        const ParseResult r = parse("0", "a, b", "a, 1, b", "a", "", /*strict=*/true);
        Assert::IsFalse(r.error.empty());
        Assert::IsFalse(contains(r.def.symbols, "1"));
        Assert::AreEqual(0, static_cast<int>(r.def.tr.size()));
    }

    TEST_METHOD(StrictRejectsMalformedLine) {
        const ParseResult r = parse("0", "a", "a, 0", "a", "", /*strict=*/true);
        Assert::IsFalse(r.error.empty());
        Assert::AreEqual(0, static_cast<int>(r.def.tr.size()));
    }

    TEST_METHOD(StrictRejectsDuplicateTransition) {
        const ParseResult r = parse("0", "a, b", "a, 0, b\na, 0, b", "a", "", /*strict=*/true);
        Assert::IsFalse(r.error.empty());
        Assert::AreEqual(1, static_cast<int>(r.def.tr.size()));  // duplicate dropped, first kept
    }

    TEST_METHOD(StrictRejectsDuplicateState) {
        const ParseResult r = parse("0", "a, a", "", "a", "", /*strict=*/true);
        Assert::IsFalse(r.error.empty());
        Assert::AreEqual(std::size_t{1}, r.def.states.size());  // deduplicated
    }

    TEST_METHOD(StrictRejectsUnknownAcceptState) {
        const ParseResult r = parse("0", "a", "", "a", "b", /*strict=*/true);
        Assert::IsFalse(r.error.empty());
        Assert::IsTrue(r.def.accept.empty());
    }

    TEST_METHOD(StrictRejectsUnknownActionState) {
        const ParseResult r = parse("0", "a", "", "a", "", /*strict=*/true, "b : enter");
        Assert::IsFalse(r.error.empty());
        Assert::IsFalse(r.def.entry.contains("b"));
    }

    // ---- strict: valid machines still build ----
    TEST_METHOD(StrictAllowsNfaNondeterminism) {
        // Two targets for (a, 0): a valid NFA — must build even in strict mode.
        const ParseResult r = parse("0", "a, b, c", "a, 0, b\na, 0, c", "a", "", /*strict=*/true);
        Assert::IsTrue(r.error.empty(), fsmtestsupport::widen(r.error).c_str());
        Assert::IsFalse(r.def.deterministic);
        Assert::AreEqual(2, static_cast<int>(r.def.tr.size()));
    }

    TEST_METHOD(StrictAllowsEpsilonMoves) {
        const ParseResult r = parse("0", "a, b", "a, eps, b", "a", "", /*strict=*/true);
        Assert::IsTrue(r.error.empty(), fsmtestsupport::widen(r.error).c_str());
        Assert::IsFalse(r.def.deterministic);  // an ε-move makes it an NFA
    }

    TEST_METHOD(StrictCleanDfaHasNoWarnings) {
        const ParseResult r = parse("0, 1", "a, b", "a, 0, a\na, 1, b\nb, 0, b\nb, 1, a", "a", "a",
                                    /*strict=*/true);
        Assert::IsTrue(r.error.empty(), fsmtestsupport::widen(r.error).c_str());
        Assert::IsTrue(r.warnings.empty());
        Assert::IsTrue(r.def.deterministic);
    }

    // ---- strict: precedence + no mutation ----
    TEST_METHOD(GenuineFatalTakesPrecedenceOverStrictSummary) {
        // Strict issue (undeclared "b") AND a bad initial: the fundamental fatal error
        // wins the `error` slot; the strict items are still enumerated in warnings.
        const ParseResult r = parse("0", "a", "a, 0, b", "x", "", /*strict=*/true);
        Assert::AreEqual(std::string("Initial state \"x\" is not a state."), r.error);
        Assert::IsFalse(r.warnings.empty());
    }

    TEST_METHOD(StrictDoesNotMutateDefinitionForRejectedTransition) {
        // A rejected transition leaves no phantom state/symbol/edge behind.
        const ParseResult r = parse("0", "a", "a, 1, b", "a", "", /*strict=*/true);
        Assert::IsFalse(r.error.empty());
        Assert::AreEqual(std::size_t{1}, r.def.states.size());   // only "a"
        Assert::AreEqual(std::size_t{1}, r.def.symbols.size());  // only "0"
        Assert::IsTrue(r.def.tr.empty());                        // no edge recorded
    }

    // ---- located diagnostics (editor line underlines) ----
    TEST_METHOD(DiagnosticLocatesTransitionLinePermissive) {
        // Line 0 is fine; line 1 names an undeclared "b" — a permissive warning on line 1.
        const ParseResult r = parse("0, 1", "a", "a, 0, a\na, 1, b", "a", "", /*strict=*/false);
        Assert::IsTrue(r.error.empty(), fsmtestsupport::widen(r.error).c_str());
        Assert::IsTrue(hasDiag(r, "transitions", 1, /*error=*/false));
        Assert::IsFalse(hasDiag(r, "transitions", 0, false));
    }

    TEST_METHOD(DiagnosticLocatesTransitionLineStrict) {
        // Same input in strict mode: the line-1 issue is now an error (red underline).
        const ParseResult r = parse("0, 1", "a", "a, 0, a\na, 1, b", "a", "", /*strict=*/true);
        Assert::IsFalse(r.error.empty());
        Assert::IsTrue(hasDiag(r, "transitions", 1, /*error=*/true));
    }

    TEST_METHOD(DiagnosticLocatesActionLine) {
        // Action line 1 names an unknown state — located on the actions field, line 1.
        const ParseResult r = parse("0", "a", "", "a", "", /*strict=*/false, "a : enter\nb : oops");
        Assert::IsTrue(hasDiag(r, "actions", 1, /*error=*/false));
    }

    TEST_METHOD(DiagnosticNondeterminismIsWarningOnItsLine) {
        // The second target makes (a,0) nondeterministic: a warning on line 1, never an
        // error — a valid NFA still builds even in strict mode.
        const ParseResult r = parse("0", "a, b, c", "a, 0, b\na, 0, c", "a", "", /*strict=*/true);
        Assert::IsTrue(r.error.empty(), fsmtestsupport::widen(r.error).c_str());
        Assert::IsTrue(hasDiag(r, "transitions", 1, /*error=*/false));
        Assert::IsFalse(hasDiag(r, "transitions", 1, true));
    }
};

}  // namespace fsm_domain_tests
