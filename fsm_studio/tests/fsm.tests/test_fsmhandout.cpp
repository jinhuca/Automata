// Module-native unit tests for fsmhandout::buildHtml — the pure HTML assembly
// behind the PDF handout. Ported from the QtTest suite tst_fsmhandout.cpp to
// CppUnitTest + `import fsm.*`; no Qt. buildHtml returns std::string, so the
// `h.contains(...)` checks become std::string::find != npos.
//
// Only the string builder is exercised here; writePdf (which needs a running
// QGuiApplication and QtGui's QPdfWriter/QImage/QTextDocument) is intentionally
// NOT part of the fsm.handout module — it lives in fsm_visualizer/FsmHandoutPdf —
// so there is nothing writePdf-related to port. (The QtTest source likewise had
// no writePdf test methods.)
#include "ModuleTestSupport.h"

import fsm.definition;
import fsm.handout;

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace fsmhandout;
using fsmdef::FsmDefinition;
using fsmdef::Transition;

namespace {

Transition edge(std::string from, std::string sym, std::string to)
{
    return Transition{std::move(from), std::move(sym), std::move(to)};
}

// True iff `haystack` contains `needle` (the std analogue of QString::contains).
bool has(const std::string &haystack, const std::string &needle)
{
    return haystack.find(needle) != std::string::npos;
}

}  // namespace

namespace fsm_domain_tests {

TEST_CLASS(FsmHandoutTests) {
 public:
    TEST_METHOD(CarriesTitleDiagramAndDefinition) {
        FsmDefinition def;
        def.states = {"q0", "q1"};
        def.symbols = {"a", "b"};
        def.initial = "q0";
        def.accept = {"q1"};
        def.tr = {edge("q0", "a", "q1"), edge("q1", "b", "q0")};
        def.deterministic = true;

        const std::string h = buildHtml(def, std::string("Ends with a"), false);
        Assert::IsTrue(has(h, "<h1>Ends with a</h1>"));
        Assert::IsTrue(has(h, "fsm:diagram"));             // the diagram placeholder
        Assert::IsTrue(has(h, "DFA (deterministic)"));
        Assert::IsTrue(has(h, "q0"));
        Assert::IsTrue(has(h, "q1"));
        // Every transition appears as a table row cell.
        Assert::IsTrue(has(h, "<td>q0</td><td>a</td><td>q1</td>"),
                       fsmtestsupport::widen(h).c_str());
        Assert::IsTrue(has(h, "<td>q1</td><td>b</td><td>q0</td>"));
        // Analysis omitted when not requested.
        Assert::IsFalse(has(h, "Language properties"));
    }

    TEST_METHOD(EpsilonRenderedAsEntity) {
        FsmDefinition def;
        def.states = {"q0", "q1"};
        def.symbols = {"a"};
        def.initial = "q0";
        def.accept = {"q1"};
        def.tr = {edge("q0", fsmdef::kEpsilon, "q1")};
        def.deterministic = false;

        const std::string h = buildHtml(def, std::string("eps"), false);
        // The ε-move is written as the HTML entity, never the raw glyph.
        Assert::IsTrue(has(h, "&epsilon;"));
        Assert::IsFalse(has(h, fsmdef::kEpsilon));
        Assert::IsTrue(has(h, "NFA (nondeterministic)"));
    }

    TEST_METHOD(AnalysisSectionOptional) {
        FsmDefinition def;
        def.states = {"q0", "q1"};
        def.symbols = {"a"};
        def.initial = "q0";
        def.accept = {"q1"};
        def.tr = {edge("q0", "a", "q1"), edge("q1", "a", "q1")};
        def.deterministic = true;

        const std::string h = buildHtml(def, std::string("t"), true);
        Assert::IsTrue(has(h, "Language properties"));
        Assert::IsTrue(has(h, "Shortest accepted"));
        Assert::IsTrue(has(h, "Minimal"));                 // DFA-only rows present
    }

    TEST_METHOD(EscapesHtmlSpecials) {
        FsmDefinition def;
        def.states = {"a<b", "x&y"};
        def.symbols = {"<"};
        def.initial = "a<b";
        def.accept = {"x&y"};
        def.tr = {edge("a<b", "<", "x&y")};
        def.deterministic = true;

        const std::string h = buildHtml(def, std::string("S & <T>"), false);
        Assert::IsTrue(has(h, "&lt;"));                    // < escaped
        Assert::IsTrue(has(h, "&amp;"));                   // & escaped
        Assert::IsTrue(has(h, "<h1>S &amp; &lt;T&gt;</h1>"));  // title escaped
    }
};

}  // namespace fsm_domain_tests
