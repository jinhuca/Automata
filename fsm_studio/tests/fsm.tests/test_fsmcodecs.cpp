// Module-native unit tests for fsmcodecs: the C++ exporter (std::string and
// enum-class identity forms, with import round-trips), the JFLAP .jff
// export/import, and the TikZ export. Ported from the QtTest suite
// tst_fsmcodecs.cpp to CppUnitTest + `import fsm.*`; no Qt.
//
// The old test leaned on Qt: QString text, QRegularExpression for the enum-body
// probe, and a QVariantMap import shape. In the de-Qt'd core the exporters return
// std::string and the importers return std::map<std::string, std::string> keyed by
// symbols/states/transitions/initial/accept, so the "contains"/"value" checks
// become std::string::find / std::map::at and the regex probe uses std::regex.
#include "ModuleTestSupport.h"

#include <algorithm>
#include <map>
#include <regex>

import fsm.definition;
import fsm.codecs;

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace fsmcodecs;
using fsmdef::FsmDefinition;
using fsmdef::Transition;
using fsmtestsupport::widen;

namespace {

Transition edge(std::string from, std::string sym, std::string to)
{
    return Transition{std::move(from), std::move(sym), std::move(to)};
}

std::string trim(const std::string &s)
{
    const auto b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos)
        return {};
    const auto e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

// The body of `enum class <name> { ... }` (between the braces), trimmed, or empty.
std::string enumBody(const std::string &code, const std::string &name)
{
    const std::regex re("enum class " + name + " \\{([^}]*)\\}");
    std::smatch m;
    return std::regex_search(code, m, re) ? trim(m[1].str()) : std::string();
}

// Split on `sep`, dropping empty tokens (Qt::SkipEmptyParts equivalent).
std::vector<std::string> splitBy(const std::string &s, const std::string &sep)
{
    std::vector<std::string> out;
    std::size_t start = 0;
    while (true) {
        const std::size_t next = s.find(sep, start);
        std::string tok =
            s.substr(start, next == std::string::npos ? std::string::npos : next - start);
        if (!tok.empty())
            out.push_back(tok);
        if (next == std::string::npos)
            break;
        start = next + sep.size();
    }
    return out;
}

bool has(const std::string &hay, const std::string &needle)
{
    return hay.find(needle) != std::string::npos;
}

bool contains(const std::vector<std::string> &v, const std::string &x)
{
    return std::find(v.begin(), v.end(), x) != v.end();
}

int countOccurrences(const std::string &s, const std::string &sub)
{
    if (sub.empty())
        return 0;
    int n = 0;
    for (std::size_t pos = 0; (pos = s.find(sub, pos)) != std::string::npos; pos += sub.size())
        ++n;
    return n;
}

}  // namespace

namespace fsm_domain_tests {

TEST_CLASS(FsmCodecsTests) {
 public:
    // Clean identifiers pass through unchanged; builder + name() reference them.
    TEST_METHOD(EnumCleanIdentifiers) {
        FsmDefinition def;
        def.states = {"A", "B"};
        def.symbols = {"x"};
        def.initial = "A";
        def.accept = {"B"};
        def.tr = {edge("A", "x", "B")};
        def.deterministic = true;

        const std::string code = exportCpp(def, CppIdentity::Enum);

        Assert::IsTrue(has(code, "fsm::dfa<State, Event>"));
        Assert::AreEqual(std::string("A, B"), enumBody(code, "State"));
        Assert::AreEqual(std::string("x"), enumBody(code, "Event"));
        Assert::IsTrue(has(code, "m.start(State::A);"));
        Assert::IsTrue(has(code, "m.accept(State::B);"));
        Assert::IsTrue(has(code, "m.on(State::A, Event::x, State::B);"));
        // name() recovers the original labels.
        Assert::IsTrue(has(code, "case State::A: return \"A\";"));
        Assert::IsTrue(has(code, "case Event::x: return \"x\";"));
    }

    // Spaces / punctuation become valid identifiers; name() keeps the display label.
    TEST_METHOD(EnumSanitizesLabels) {
        FsmDefinition def;
        def.states = {"ABLATE READY", "{q0, q1}"};
        def.symbols = {"a+b"};
        def.initial = "ABLATE READY";
        def.tr = {edge("ABLATE READY", "a+b", "{q0, q1}")};
        def.deterministic = true;

        const std::string code = exportCpp(def, CppIdentity::Enum);

        // Every enumerator must be a valid C++ identifier.
        const std::regex ident("^[A-Za-z_][A-Za-z0-9_]*$");
        for (const std::string &body : {enumBody(code, "State"), enumBody(code, "Event")}) {
            const std::vector<std::string> parts = splitBy(body, ", ");
            Assert::IsFalse(parts.empty());
            for (const std::string &p : parts)
                Assert::IsTrue(std::regex_match(p, ident), widen(p).c_str());
        }
        // The original labels survive in name() and as literals, not as enumerators.
        Assert::IsTrue(has(code, "return \"ABLATE READY\";"));
        Assert::IsTrue(has(code, "return \"{q0, q1}\";"));
        Assert::IsTrue(has(code, "return \"a+b\";"));
    }

    // Labels that sanitise to the same spelling get _2, _3 suffixes.
    TEST_METHOD(EnumDeCollidesIdentifiers) {
        FsmDefinition def;
        def.states = {"a b", "a-b"};  // both sanitise to a_b
        def.initial = "a b";
        def.deterministic = true;

        const std::string code = exportCpp(def, CppIdentity::Enum);
        Assert::AreEqual(std::string("a_b, a_b_2"), enumBody(code, "State"));
        // Each original label is still recoverable via name().
        Assert::IsTrue(has(code, "case State::a_b: return \"a b\";"));
        Assert::IsTrue(has(code, "case State::a_b_2: return \"a-b\";"));
    }

    // A label that collides with a C++ keyword is dodged with a trailing '_'.
    TEST_METHOD(EnumKeywordGuarded) {
        FsmDefinition def;
        def.states = {"class", "int"};
        def.initial = "class";
        def.deterministic = true;

        const std::string code = exportCpp(def, CppIdentity::Enum);
        Assert::AreEqual(std::string("class_, int_"), enumBody(code, "State"));
        Assert::IsTrue(has(code, "m.start(State::class_);"));
    }

    // A nondeterministic def exports fsm::nfa; ε is on_eps and never an Event.
    TEST_METHOD(EnumNfaEpsilon) {
        FsmDefinition def;
        def.states = {"q0", "q1"};
        def.symbols = {"a"};
        def.initial = "q0";
        def.tr = {edge("q0", fsmdef::kEpsilon, "q1"), edge("q1", "a", "q1")};
        def.deterministic = false;

        const std::string code = exportCpp(def, CppIdentity::Enum);
        Assert::IsTrue(has(code, "fsm::nfa<State, Event>"));
        Assert::IsTrue(has(code, "m.on_eps(State::q0, State::q1);"));
        Assert::IsTrue(has(code, "m.on(State::q1, Event::a, State::q1);"));
        // ε is not an input symbol, so it must not appear in the Event enum.
        Assert::AreEqual(std::string("a"), enumBody(code, "Event"));
    }

    // The std::string form is untouched by the new identity parameter.
    TEST_METHOD(StringModeUnchanged) {
        FsmDefinition def;
        def.states = {"A", "B"};
        def.symbols = {"x"};
        def.initial = "A";
        def.accept = {"B"};
        def.tr = {edge("A", "x", "B")};
        def.deterministic = true;

        // Explicit String and the defaulted overload must agree, and must emit the
        // std::string instantiation with quoted labels (no enum).
        const std::string code = exportCpp(def, CppIdentity::String);
        Assert::AreEqual(exportCpp(def), code);
        Assert::IsTrue(has(code, "fsm::dfa<std::string, std::string>"));
        Assert::IsTrue(has(code, "m.on(\"A\", \"x\", \"B\");"));
        Assert::IsFalse(has(code, "enum class"));
    }

    // Export (std::string) -> importCpp reproduces states/symbols/initial/accept.
    TEST_METHOD(StringExportRoundTrips) {
        // A small NFA (nondeterminism + an ε-move) to exercise on()/on_eps import.
        FsmDefinition def;
        def.states = {"q0", "q1", "q2"};
        def.symbols = {"a", "b"};
        def.initial = "q0";
        def.accept = {"q2"};
        def.tr = {edge("q0", "a", "q1"), edge("q0", "a", "q2"),  // two targets: nondeterministic
                  edge("q1", fsmdef::kEpsilon, "q2"),             // ε-move
                  edge("q1", "b", "q2")};
        def.deterministic = false;

        const std::map<std::string, std::string> in = importCpp(exportCpp(def, CppIdentity::String));
        Assert::IsFalse(in.empty());
        Assert::AreEqual(std::string("q0"), in.at("initial"));
        Assert::AreEqual(std::string("q2"), in.at("accept"));
        // Symbols round-trip (ε is not among them).
        const std::vector<std::string> syms = splitBy(in.at("symbols"), ", ");
        Assert::IsTrue(contains(syms, "a"));
        Assert::IsTrue(contains(syms, "b"));
        Assert::IsFalse(has(in.at("symbols"), fsmdef::kEpsilon));
        // All three states and every transition line (incl. the ε-move) survive.
        const std::string states = in.at("states");
        for (const std::string &s : {std::string("q0"), std::string("q1"), std::string("q2")})
            Assert::IsTrue(has(states, s));
        const std::string trs = in.at("transitions");
        Assert::IsTrue(has(trs, "q0, a, q1"));
        Assert::IsTrue(has(trs, "q0, a, q2"));
        Assert::IsTrue(has(trs, "q1, b, q2"));
        Assert::IsTrue(has(trs, "q1, " + fsmdef::kEpsilon + ", q2"));  // ε-move
    }

    // Enum export -> importCpp recovers the ORIGINAL labels (via name()), incl.
    // sanitised names, a keyword-dodged name, and an isolated state.
    TEST_METHOD(EnumExportRoundTrips) {
        FsmDefinition def;
        // "ABLATE READY" sanitises (space), "class" is keyword-dodged, and it is
        // isolated (no transition) so it only survives via the enum declaration.
        def.states = {"ABLATE READY", "q0", "class"};
        def.symbols = {"a+b"};
        def.initial = "ABLATE READY";
        def.accept = {"q0"};
        def.tr = {edge("ABLATE READY", "a+b", "q0")};
        def.deterministic = true;

        const std::map<std::string, std::string> in = importCpp(exportCpp(def, CppIdentity::Enum));
        Assert::IsFalse(in.empty());
        // The original display labels come back, not the sanitised identifiers.
        Assert::AreEqual(std::string("ABLATE READY"), in.at("initial"));
        Assert::AreEqual(std::string("q0"), in.at("accept"));
        Assert::AreEqual(std::string("a+b"), in.at("symbols"));
        const std::string states = in.at("states");
        for (const std::string &s : {std::string("ABLATE READY"), std::string("q0"),
                                     std::string("class")})  // incl. the isolated one
            Assert::IsTrue(has(states, s), widen(states).c_str());
        Assert::AreEqual(std::string("ABLATE READY, a+b, q0"), in.at("transitions"));
    }

    // Enum NFA export -> importCpp recovers the ε-move and nondeterminism.
    TEST_METHOD(EnumNfaRoundTripsEpsilon) {
        FsmDefinition def;
        def.states = {"q0", "q1", "q2"};
        def.symbols = {"a"};
        def.initial = "q0";
        def.accept = {"q2"};
        def.tr = {edge("q0", "a", "q1"), edge("q0", "a", "q2"),  // nondeterministic
                  edge("q1", fsmdef::kEpsilon, "q2")};            // ε-move
        def.deterministic = false;

        const std::map<std::string, std::string> in = importCpp(exportCpp(def, CppIdentity::Enum));
        Assert::IsFalse(in.empty());
        const std::string trs = in.at("transitions");
        Assert::IsTrue(has(trs, "q0, a, q1"));
        Assert::IsTrue(has(trs, "q0, a, q2"));
        Assert::IsTrue(has(trs, "q1, " + fsmdef::kEpsilon + ", q2"));  // ε-move
        Assert::IsFalse(has(in.at("symbols"), fsmdef::kEpsilon));
    }

    // JFLAP export carries type=fa, initial/final markers, and an empty <read/> for ε.
    TEST_METHOD(JflapExportShape) {
        FsmDefinition def;
        def.states = {"q0", "q1"};
        def.symbols = {"a"};
        def.initial = "q0";
        def.accept = {"q1"};
        def.tr = {edge("q0", "a", "q1"), edge("q1", fsmdef::kEpsilon, "q0")};
        def.deterministic = false;

        const std::string jff = exportJflap(def);
        Assert::IsTrue(has(jff, "<type>fa</type>"), widen(jff).c_str());
        Assert::IsTrue(has(jff, "<initial/>"));
        Assert::IsTrue(has(jff, "<final/>"));
        // The ε-move is an empty <read/> — not the literal ε glyph.
        Assert::IsTrue(has(jff, "<read/>"));
        Assert::IsFalse(has(jff, fsmdef::kEpsilon));
        // States carry ids + their names.
        Assert::IsTrue(has(jff, "name=\"q0\""));
        Assert::IsTrue(has(jff, "name=\"q1\""));
    }

    // JFLAP export -> importJflap reproduces the machine (incl. ε and nondeterminism).
    TEST_METHOD(JflapRoundTrips) {
        FsmDefinition def;
        def.states = {"q0", "q1", "q2"};
        def.symbols = {"a", "b"};
        def.initial = "q0";
        def.accept = {"q2"};
        def.tr = {edge("q0", "a", "q1"), edge("q0", "a", "q2"),  // nondeterministic
                  edge("q1", fsmdef::kEpsilon, "q2"),             // ε-move
                  edge("q1", "b", "q2")};
        def.deterministic = false;

        const std::map<std::string, std::string> in = importJflap(exportJflap(def));
        Assert::IsFalse(in.empty());
        Assert::AreEqual(std::string("q0"), in.at("initial"));
        Assert::AreEqual(std::string("q2"), in.at("accept"));
        const std::string syms = in.at("symbols");
        Assert::IsTrue(has(syms, "a"));
        Assert::IsTrue(has(syms, "b"));
        Assert::IsFalse(has(syms, fsmdef::kEpsilon));  // ε is not a member of Σ
        const std::string states = in.at("states");
        for (const std::string &s : {std::string("q0"), std::string("q1"), std::string("q2")})
            Assert::IsTrue(has(states, s), widen(states).c_str());
        const std::string trs = in.at("transitions");
        Assert::IsTrue(has(trs, "q0, a, q1"));
        Assert::IsTrue(has(trs, "q0, a, q2"));
        Assert::IsTrue(has(trs, "q1, b, q2"));
        Assert::IsTrue(has(trs, "q1, " + fsmdef::kEpsilon + ", q2"));  // ε-move
    }

    // A hand-written JFLAP file (id-based, with x/y layout) imports correctly, with
    // an empty/absent <read> read back as an ε-move.
    TEST_METHOD(JflapImportsExternalFile) {
        // A minimal document as JFLAP itself writes one: id-based states with x/y
        // layout, a name attribute, <initial/>/<final/> markers, and a self-loop with
        // an empty <read/> (ε). The layout must be ignored and ε recovered.
        const std::string jff =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\"?>\n"
            "<structure>\n"
            "  <type>fa</type>\n"
            "  <automaton>\n"
            "    <state id=\"0\" name=\"start\"><x>100.0</x><y>120.0</y><initial/></state>\n"
            "    <state id=\"1\" name=\"done\"><x>300.0</x><y>120.0</y><final/></state>\n"
            "    <transition><from>0</from><to>1</to><read>a</read></transition>\n"
            "    <transition><from>1</from><to>1</to><read/></transition>\n"
            "  </automaton>\n"
            "</structure>\n";

        const std::map<std::string, std::string> in = importJflap(jff);
        Assert::IsFalse(in.empty());
        Assert::AreEqual(std::string("start"), in.at("initial"));
        Assert::AreEqual(std::string("done"), in.at("accept"));
        Assert::AreEqual(std::string("a"), in.at("symbols"));
        const std::string states = in.at("states");
        Assert::IsTrue(has(states, "start"));
        Assert::IsTrue(has(states, "done"));
        const std::string trs = in.at("transitions");
        Assert::IsTrue(has(trs, "start, a, done"));
        Assert::IsTrue(has(trs, "done, " + fsmdef::kEpsilon + ", done"));  // empty <read/> ⇒ ε
    }

    // TikZ export carries the automata-library preamble, picture scaffold, initial/
    // accepting node options, labels as node text, ε as \varepsilon, and loop above.
    TEST_METHOD(TikzExportShape) {
        FsmDefinition def;
        def.states = {"q0", "q1"};
        def.symbols = {"a"};
        def.initial = "q0";
        def.accept = {"q1"};
        def.tr = {edge("q0", "a", "q1"), edge("q1", fsmdef::kEpsilon, "q1")};
        def.deterministic = false;

        const std::string tex = exportTikz(def);
        // Preamble hints + picture scaffold.
        Assert::IsTrue(has(tex, "\\usetikzlibrary{automata"), widen(tex).c_str());
        Assert::IsTrue(has(tex, "\\begin{tikzpicture}"));
        Assert::IsTrue(has(tex, "\\end{tikzpicture}"));
        // Initial / accepting node options, and the real labels as node text.
        Assert::IsTrue(has(tex, "state, initial]"));
        Assert::IsTrue(has(tex, "state, accepting]"));
        Assert::IsTrue(has(tex, "{q0}"));
        Assert::IsTrue(has(tex, "{q1}"));
        // ε renders as \varepsilon, never the raw glyph; the self-loop uses loop above.
        Assert::IsTrue(has(tex, "$\\varepsilon$"));
        Assert::IsFalse(has(tex, fsmdef::kEpsilon));
        Assert::IsTrue(has(tex, "edge [loop above]"));
        Assert::IsTrue(has(tex, "node {a}"));
    }

    // Parallel transitions collapse into one joined label; a reciprocal pair bends.
    TEST_METHOD(TikzMergesParallelAndBendsReciprocal) {
        FsmDefinition def;
        def.states = {"q0", "q1"};
        def.symbols = {"a", "b"};
        def.initial = "q0";
        def.tr = {edge("q0", "a", "q1"), edge("q0", "b", "q1"),  // parallel q0→q1
                  edge("q1", "a", "q0")};                         // reciprocal q1→q0
        def.deterministic = false;

        const std::string tex = exportTikz(def);
        // Parallel transitions collapse to one edge with a joined label.
        Assert::IsTrue(has(tex, "node {a, b}"), widen(tex).c_str());
        // Both directions of the reciprocal pair bend so they don't overlap.
        Assert::AreEqual(2, countOccurrences(tex, "edge [bend left]"));
    }

    // LaTeX specials in state/symbol labels are escaped so the picture compiles.
    TEST_METHOD(TikzEscapesLatexSpecials) {
        FsmDefinition def;
        def.states = {"a_b", "c#d"};
        def.symbols = {"x"};
        def.initial = "a_b";
        def.tr = {edge("a_b", "x", "c#d")};

        const std::string tex = exportTikz(def);
        // Underscore and hash are escaped so the labels compile as LaTeX text.
        Assert::IsTrue(has(tex, "{a\\_b}"), widen(tex).c_str());
        Assert::IsTrue(has(tex, "{c\\#d}"));
    }
};

}  // namespace fsm_domain_tests
