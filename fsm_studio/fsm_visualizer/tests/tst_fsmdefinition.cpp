// Unit tests for fsmdef::parseDefinition — the pure (Qt-only) parser/validator
// behind the Build / Update form. Covers both the permissive default and the
// strict mode: strict turns the forgiving repairs (inferring undeclared names,
// skipping malformed/duplicate lines, dropping unknown accept/action states) into
// fatal errors that block the build, while a legitimate NFA (nondeterminism or
// ε-moves) always builds in either mode.
//
// Lives in the CMake/Qt build (not the MSVC fsm.tests project) because fsmdef
// depends on QtCore; the sibling project tests the Qt-free fsm engine instead.
#include <QtTest>

#include "FsmDefinition.h"

using namespace fsmdef;

namespace {
// Convenience wrapper so each test reads as the five form fields + strict flag.
ParseResult parse(const QString &symbols, const QString &states, const QString &transitions,
                  const QString &initial, const QString &accept, bool strict,
                  const QString &actions = QString())
{
    return parseDefinition(symbols, states, transitions, initial, accept, actions, strict);
}

// True if the parse flagged (field, 0-based line) at the given severity.
bool hasDiag(const ParseResult &r, const QString &field, int line, bool error)
{
    for (const Diagnostic &d : r.diagnostics)
        if (d.field == field && d.line == line && d.error == error)
            return true;
    return false;
}
}  // namespace

class TstFsmDefinition : public QObject {
    Q_OBJECT

 private slots:
    // ---- permissive (default) ----
    void permissiveInfersUndeclaredState();
    void permissiveSkipsMalformedLine();

    // ---- strict: structural slips become errors ----
    void strictRejectsUndeclaredState();
    void strictRejectsUndeclaredSymbol();
    void strictRejectsMalformedLine();
    void strictRejectsDuplicateTransition();
    void strictRejectsDuplicateState();
    void strictRejectsUnknownAcceptState();
    void strictRejectsUnknownActionState();

    // ---- strict: valid machines still build ----
    void strictAllowsNfaNondeterminism();
    void strictAllowsEpsilonMoves();
    void strictCleanDfaHasNoWarnings();

    // ---- strict: precedence + no mutation ----
    void genuineFatalTakesPrecedenceOverStrictSummary();
    void strictDoesNotMutateDefinitionForRejectedTransition();

    // ---- located diagnostics (editor line underlines) ----
    void diagnosticLocatesTransitionLinePermissive();
    void diagnosticLocatesTransitionLineStrict();
    void diagnosticLocatesActionLine();
    void diagnosticNondeterminismIsWarningOnItsLine();
};

void TstFsmDefinition::permissiveInfersUndeclaredState()
{
    // "b" is only mentioned in a transition — permissive adds it and still builds.
    const ParseResult r = parse("0, 1", "a", "a, 0, b", "a", "", /*strict=*/false);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QVERIFY(r.def.states.contains("b"));
    QCOMPARE(int(r.def.tr.size()), 1);
    QVERIFY(!r.warnings.isEmpty());  // the inference is reported
}

void TstFsmDefinition::permissiveSkipsMalformedLine()
{
    // A two-field line is dropped with a warning; the build is not blocked.
    const ParseResult r = parse("0", "a", "a, 0", "a", "", /*strict=*/false);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(int(r.def.tr.size()), 0);
    QVERIFY(!r.warnings.isEmpty());
}

void TstFsmDefinition::strictRejectsUndeclaredState()
{
    const ParseResult r = parse("0, 1", "a", "a, 0, b", "a", "", /*strict=*/true);
    QVERIFY(!r.error.isEmpty());                 // blocked
    QVERIFY(!r.def.states.contains("b"));        // not invented
    QCOMPARE(int(r.def.tr.size()), 0);           // transition not recorded
}

void TstFsmDefinition::strictRejectsUndeclaredSymbol()
{
    const ParseResult r = parse("0", "a, b", "a, 1, b", "a", "", /*strict=*/true);
    QVERIFY(!r.error.isEmpty());
    QVERIFY(!r.def.symbols.contains("1"));
    QCOMPARE(int(r.def.tr.size()), 0);
}

void TstFsmDefinition::strictRejectsMalformedLine()
{
    const ParseResult r = parse("0", "a", "a, 0", "a", "", /*strict=*/true);
    QVERIFY(!r.error.isEmpty());
    QCOMPARE(int(r.def.tr.size()), 0);
}

void TstFsmDefinition::strictRejectsDuplicateTransition()
{
    const ParseResult r = parse("0", "a, b", "a, 0, b\na, 0, b", "a", "", /*strict=*/true);
    QVERIFY(!r.error.isEmpty());
    QCOMPARE(int(r.def.tr.size()), 1);  // the duplicate is dropped, the first kept
}

void TstFsmDefinition::strictRejectsDuplicateState()
{
    const ParseResult r = parse("0", "a, a", "", "a", "", /*strict=*/true);
    QVERIFY(!r.error.isEmpty());
    QCOMPARE(r.def.states.size(), 1);  // deduplicated
}

void TstFsmDefinition::strictRejectsUnknownAcceptState()
{
    const ParseResult r = parse("0", "a", "", "a", "b", /*strict=*/true);
    QVERIFY(!r.error.isEmpty());
    QVERIFY(r.def.accept.isEmpty());
}

void TstFsmDefinition::strictRejectsUnknownActionState()
{
    const ParseResult r = parse("0", "a", "", "a", "", /*strict=*/true, "b : enter");
    QVERIFY(!r.error.isEmpty());
    QVERIFY(!r.def.entry.contains("b"));
}

void TstFsmDefinition::strictAllowsNfaNondeterminism()
{
    // Two targets for (a, 0): a valid NFA — must build even in strict mode.
    const ParseResult r = parse("0", "a, b, c", "a, 0, b\na, 0, c", "a", "", /*strict=*/true);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QVERIFY(!r.def.deterministic);
    QCOMPARE(int(r.def.tr.size()), 2);
}

void TstFsmDefinition::strictAllowsEpsilonMoves()
{
    const ParseResult r = parse("0", "a, b", "a, eps, b", "a", "", /*strict=*/true);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QVERIFY(!r.def.deterministic);  // an ε-move makes it an NFA
}

void TstFsmDefinition::strictCleanDfaHasNoWarnings()
{
    const ParseResult r = parse("0, 1", "a, b", "a, 0, a\na, 1, b\nb, 0, b\nb, 1, a", "a", "a",
                                /*strict=*/true);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QVERIFY(r.warnings.isEmpty());
    QVERIFY(r.def.deterministic);
}

void TstFsmDefinition::genuineFatalTakesPrecedenceOverStrictSummary()
{
    // Strict issue (undeclared "b") AND a bad initial: the fundamental fatal error
    // wins the `error` slot; the strict items are still enumerated in warnings.
    const ParseResult r = parse("0", "a", "a, 0, b", "x", "", /*strict=*/true);
    QCOMPARE(r.error, QStringLiteral("Initial state \"x\" is not a state."));
    QVERIFY(!r.warnings.isEmpty());
}

void TstFsmDefinition::strictDoesNotMutateDefinitionForRejectedTransition()
{
    // A rejected transition leaves no phantom state/symbol/edge behind.
    const ParseResult r = parse("0", "a", "a, 1, b", "a", "", /*strict=*/true);
    QVERIFY(!r.error.isEmpty());
    QCOMPARE(r.def.states.size(), 1);     // only "a"
    QCOMPARE(r.def.symbols.size(), 1);    // only "0"
    QVERIFY(r.def.transitions.isEmpty());
}

void TstFsmDefinition::diagnosticLocatesTransitionLinePermissive()
{
    // Line 0 is fine; line 1 names an undeclared "b" — a permissive warning on line 1.
    const ParseResult r = parse("0, 1", "a", "a, 0, a\na, 1, b", "a", "", /*strict=*/false);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QVERIFY(hasDiag(r, "transitions", 1, /*error=*/false));
    QVERIFY(!hasDiag(r, "transitions", 0, false));
}

void TstFsmDefinition::diagnosticLocatesTransitionLineStrict()
{
    // Same input in strict mode: the line-1 issue is now an error (red underline).
    const ParseResult r = parse("0, 1", "a", "a, 0, a\na, 1, b", "a", "", /*strict=*/true);
    QVERIFY(!r.error.isEmpty());
    QVERIFY(hasDiag(r, "transitions", 1, /*error=*/true));
}

void TstFsmDefinition::diagnosticLocatesActionLine()
{
    // Action line 1 names an unknown state — located on the actions field, line 1.
    const ParseResult r = parse("0", "a", "", "a", "", /*strict=*/false, "a : enter\nb : oops");
    QVERIFY(hasDiag(r, "actions", 1, /*error=*/false));
}

void TstFsmDefinition::diagnosticNondeterminismIsWarningOnItsLine()
{
    // The second target makes (a,0) nondeterministic: a warning on line 1, never an
    // error — a valid NFA still builds even in strict mode.
    const ParseResult r = parse("0", "a, b, c", "a, 0, b\na, 0, c", "a", "", /*strict=*/true);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QVERIFY(hasDiag(r, "transitions", 1, /*error=*/false));
    QVERIFY(!hasDiag(r, "transitions", 1, true));
}

QTEST_APPLESS_MAIN(TstFsmDefinition)
#include "tst_fsmdefinition.moc"
