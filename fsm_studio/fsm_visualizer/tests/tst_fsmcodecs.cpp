// Unit tests for fsmcodecs::exportCpp — specifically the enum-identity export
// (CppIdentity::Enum) added for strongly-typed C++ generation, plus a regression
// guard on the std::string form.
//
// FsmCodecs depends only on QtCore + the pure fsmdef model, so it is tested here
// (the CMake/Qt build) rather than in the Qt-free fsm.tests project. The
// definitions are built directly as plain structs to control the exact labels.
#include <QtTest>

#include "FsmCodecs.h"
#include "FsmDefinition.h"

using namespace fsmcodecs;
using fsmdef::FsmDefinition;
using fsmdef::Transition;

namespace {

Transition edge(const QString &from, const QString &sym, const QString &to)
{
    return Transition{from.toStdString(), sym.toStdString(), to.toStdString()};
}

// The body of `enum class <name> { ... }` (between the braces), or empty.
QString enumBody(const QString &code, const QString &name)
{
    const QRegularExpression re(QStringLiteral("enum class %1 \\{([^}]*)\\}").arg(name));
    const QRegularExpressionMatch m = re.match(code);
    return m.hasMatch() ? m.captured(1).trimmed() : QString();
}

} // namespace

class TstFsmCodecs : public QObject {
    Q_OBJECT

 private slots:
    // Clean identifiers pass through unchanged; builder + name() reference them.
    void enumCleanIdentifiers();
    // Spaces / punctuation become valid identifiers; name() keeps the display label.
    void enumSanitizesLabels();
    // Labels that sanitise to the same spelling get _2, _3 suffixes.
    void enumDeCollidesIdentifiers();
    // A label that collides with a C++ keyword is dodged with a trailing '_'.
    void enumKeywordGuarded();
    // A nondeterministic def exports fsm::nfa; ε is on_eps and never an Event.
    void enumNfaEpsilon();
    // The std::string form is untouched by the new identity parameter.
    void stringModeUnchanged();
    // Export (std::string) -> importCpp reproduces states/symbols/initial/accept.
    void stringExportRoundTrips();
    // Enum export -> importCpp recovers the ORIGINAL labels (via name()), incl.
    // sanitised names, a keyword-dodged name, and an isolated state.
    void enumExportRoundTrips();
    // Enum NFA export -> importCpp recovers the ε-move and nondeterminism.
    void enumNfaRoundTripsEpsilon();
    // JFLAP export carries type=fa, initial/final markers, and an empty <read/> for ε.
    void jflapExportShape();
    // JFLAP export -> importJflap reproduces the machine (incl. ε and nondeterminism).
    void jflapRoundTrips();
    // A hand-written JFLAP file (id-based, with x/y layout) imports correctly, with
    // an empty/absent <read> read back as an ε-move.
    void jflapImportsExternalFile();
    // TikZ export carries the automata-library preamble, picture scaffold, initial/
    // accepting node options, labels as node text, ε as \varepsilon, and loop above.
    void tikzExportShape();
    // Parallel transitions collapse into one joined label; a reciprocal pair bends.
    void tikzMergesParallelAndBendsReciprocal();
    // LaTeX specials in state/symbol labels are escaped so the picture compiles.
    void tikzEscapesLatexSpecials();
};

void TstFsmCodecs::enumCleanIdentifiers()
{
    FsmDefinition def;
    def.states = {"A", "B"};
    def.symbols = {"x"};
    def.initial = "A";
    def.accept = {"B"};
    def.tr = {edge("A", "x", "B")};
    def.deterministic = true;

    const QString code = exportCpp(def, CppIdentity::Enum);

    QVERIFY(code.contains(QStringLiteral("fsm::dfa<State, Event>")));
    QCOMPARE(enumBody(code, QStringLiteral("State")), QStringLiteral("A, B"));
    QCOMPARE(enumBody(code, QStringLiteral("Event")), QStringLiteral("x"));
    QVERIFY(code.contains(QStringLiteral("m.start(State::A);")));
    QVERIFY(code.contains(QStringLiteral("m.accept(State::B);")));
    QVERIFY(code.contains(QStringLiteral("m.on(State::A, Event::x, State::B);")));
    // name() recovers the original labels.
    QVERIFY(code.contains(QStringLiteral("case State::A: return \"A\";")));
    QVERIFY(code.contains(QStringLiteral("case Event::x: return \"x\";")));
}

void TstFsmCodecs::enumSanitizesLabels()
{
    FsmDefinition def;
    def.states = {"ABLATE READY", "{q0, q1}"};
    def.symbols = {"a+b"};
    def.initial = "ABLATE READY";
    def.tr = {edge("ABLATE READY", "a+b", "{q0, q1}")};
    def.deterministic = true;

    const QString code = exportCpp(def, CppIdentity::Enum);

    // Every enumerator must be a valid C++ identifier.
    const QRegularExpression ident(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
    for (const QString &body : {enumBody(code, QStringLiteral("State")),
                                enumBody(code, QStringLiteral("Event"))}) {
        const QStringList parts = body.split(QStringLiteral(", "), Qt::SkipEmptyParts);
        QVERIFY(!parts.isEmpty());
        for (const QString &p : parts)
            QVERIFY2(ident.match(p).hasMatch(), qPrintable(p));
    }
    // The original labels survive in name() and as literals, not as enumerators.
    QVERIFY(code.contains(QStringLiteral("return \"ABLATE READY\";")));
    QVERIFY(code.contains(QStringLiteral("return \"{q0, q1}\";")));
    QVERIFY(code.contains(QStringLiteral("return \"a+b\";")));
}

void TstFsmCodecs::enumDeCollidesIdentifiers()
{
    FsmDefinition def;
    def.states = {"a b", "a-b"}; // both sanitise to a_b
    def.initial = "a b";
    def.deterministic = true;

    const QString code = exportCpp(def, CppIdentity::Enum);
    QCOMPARE(enumBody(code, QStringLiteral("State")), QStringLiteral("a_b, a_b_2"));
    // Each original label is still recoverable via name().
    QVERIFY(code.contains(QStringLiteral("case State::a_b: return \"a b\";")));
    QVERIFY(code.contains(QStringLiteral("case State::a_b_2: return \"a-b\";")));
}

void TstFsmCodecs::enumKeywordGuarded()
{
    FsmDefinition def;
    def.states = {"class", "int"};
    def.initial = "class";
    def.deterministic = true;

    const QString code = exportCpp(def, CppIdentity::Enum);
    QCOMPARE(enumBody(code, QStringLiteral("State")), QStringLiteral("class_, int_"));
    QVERIFY(code.contains(QStringLiteral("m.start(State::class_);")));
}

void TstFsmCodecs::enumNfaEpsilon()
{
    FsmDefinition def;
    def.states = {"q0", "q1"};
    def.symbols = {"a"};
    def.initial = "q0";
    def.tr = {edge("q0", QString(fsmdef::kEpsilon), "q1"), edge("q1", "a", "q1")};
    def.deterministic = false;

    const QString code = exportCpp(def, CppIdentity::Enum);
    QVERIFY(code.contains(QStringLiteral("fsm::nfa<State, Event>")));
    QVERIFY(code.contains(QStringLiteral("m.on_eps(State::q0, State::q1);")));
    QVERIFY(code.contains(QStringLiteral("m.on(State::q1, Event::a, State::q1);")));
    // ε is not an input symbol, so it must not appear in the Event enum.
    QCOMPARE(enumBody(code, QStringLiteral("Event")), QStringLiteral("a"));
}

void TstFsmCodecs::stringModeUnchanged()
{
    FsmDefinition def;
    def.states = {"A", "B"};
    def.symbols = {"x"};
    def.initial = "A";
    def.accept = {"B"};
    def.tr = {edge("A", "x", "B")};
    def.deterministic = true;

    // Explicit String and the defaulted overload must agree, and must emit the
    // std::string instantiation with quoted labels (no enum).
    const QString code = exportCpp(def, CppIdentity::String);
    QCOMPARE(code, exportCpp(def));
    QVERIFY(code.contains(QStringLiteral("fsm::dfa<std::string, std::string>")));
    QVERIFY(code.contains(QStringLiteral("m.on(\"A\", \"x\", \"B\");")));
    QVERIFY(!code.contains(QStringLiteral("enum class")));
}

void TstFsmCodecs::stringExportRoundTrips()
{
    // A small NFA (nondeterminism + an ε-move) to exercise on()/on_eps import.
    FsmDefinition def;
    def.states = {"q0", "q1", "q2"};
    def.symbols = {"a", "b"};
    def.initial = "q0";
    def.accept = {"q2"};
    def.tr = {edge("q0", "a", "q1"), edge("q0", "a", "q2"), // two targets: nondeterministic
              edge("q1", QString(fsmdef::kEpsilon), "q2"),   // ε-move
              edge("q1", "b", "q2")};
    def.deterministic = false;

    const QVariantMap in = importCpp(exportCpp(def, CppIdentity::String));
    QVERIFY(!in.isEmpty());
    QCOMPARE(in.value("initial").toString(), QStringLiteral("q0"));
    QCOMPARE(in.value("accept").toString(), QStringLiteral("q2"));
    // Symbols round-trip (ε is not among them).
    const QStringList syms = in.value("symbols").toString().split(QStringLiteral(", "));
    QVERIFY(syms.contains("a"));
    QVERIFY(syms.contains("b"));
    QVERIFY(!in.value("symbols").toString().contains(fsmdef::kEpsilon));
    // All three states and every transition line (incl. the ε-move) survive.
    const QString states = in.value("states").toString();
    for (const QString &s : {"q0", "q1", "q2"})
        QVERIFY(states.contains(s));
    const QString trs = in.value("transitions").toString();
    QVERIFY(trs.contains(QStringLiteral("q0, a, q1")));
    QVERIFY(trs.contains(QStringLiteral("q0, a, q2")));
    QVERIFY(trs.contains(QStringLiteral("q1, b, q2")));
    QVERIFY(trs.contains(QStringLiteral("q1, %1, q2").arg(fsmdef::kEpsilon))); // ε-move
}

void TstFsmCodecs::enumExportRoundTrips()
{
    FsmDefinition def;
    // "ABLATE READY" sanitises (space), "class" is keyword-dodged, and it is
    // isolated (no transition) so it only survives via the enum declaration.
    def.states = {"ABLATE READY", "q0", "class"};
    def.symbols = {"a+b"};
    def.initial = "ABLATE READY";
    def.accept = {"q0"};
    def.tr = {edge("ABLATE READY", "a+b", "q0")};
    def.deterministic = true;

    const QVariantMap in = importCpp(exportCpp(def, CppIdentity::Enum));
    QVERIFY(!in.isEmpty());
    // The original display labels come back, not the sanitised identifiers.
    QCOMPARE(in.value("initial").toString(), QStringLiteral("ABLATE READY"));
    QCOMPARE(in.value("accept").toString(), QStringLiteral("q0"));
    QCOMPARE(in.value("symbols").toString(), QStringLiteral("a+b"));
    const QString states = in.value("states").toString();
    for (const QString &s : {"ABLATE READY", "q0", "class"}) // incl. the isolated one
        QVERIFY2(states.contains(s), qPrintable(states));
    QCOMPARE(in.value("transitions").toString(), QStringLiteral("ABLATE READY, a+b, q0"));
}

void TstFsmCodecs::enumNfaRoundTripsEpsilon()
{
    FsmDefinition def;
    def.states = {"q0", "q1", "q2"};
    def.symbols = {"a"};
    def.initial = "q0";
    def.accept = {"q2"};
    def.tr = {edge("q0", "a", "q1"), edge("q0", "a", "q2"), // nondeterministic
              edge("q1", QString(fsmdef::kEpsilon), "q2")};  // ε-move
    def.deterministic = false;

    const QVariantMap in = importCpp(exportCpp(def, CppIdentity::Enum));
    QVERIFY(!in.isEmpty());
    const QString trs = in.value("transitions").toString();
    QVERIFY(trs.contains(QStringLiteral("q0, a, q1")));
    QVERIFY(trs.contains(QStringLiteral("q0, a, q2")));
    QVERIFY(trs.contains(QStringLiteral("q1, %1, q2").arg(fsmdef::kEpsilon))); // ε-move
    QVERIFY(!in.value("symbols").toString().contains(fsmdef::kEpsilon));
}

void TstFsmCodecs::jflapExportShape()
{
    FsmDefinition def;
    def.states = {"q0", "q1"};
    def.symbols = {"a"};
    def.initial = "q0";
    def.accept = {"q1"};
    def.tr = {edge("q0", "a", "q1"), edge("q1", QString(fsmdef::kEpsilon), "q0")};
    def.deterministic = false;

    const QString jff = exportJflap(def);
    QVERIFY2(jff.contains(QStringLiteral("<type>fa</type>")), qPrintable(jff));
    QVERIFY(jff.contains(QStringLiteral("<initial/>")));
    QVERIFY(jff.contains(QStringLiteral("<final/>")));
    // The ε-move is an empty <read/> — not the literal ε glyph.
    QVERIFY(jff.contains(QStringLiteral("<read/>")));
    QVERIFY(!jff.contains(fsmdef::kEpsilon));
    // States carry ids + their names.
    QVERIFY(jff.contains(QStringLiteral("name=\"q0\"")));
    QVERIFY(jff.contains(QStringLiteral("name=\"q1\"")));
}

void TstFsmCodecs::jflapRoundTrips()
{
    FsmDefinition def;
    def.states = {"q0", "q1", "q2"};
    def.symbols = {"a", "b"};
    def.initial = "q0";
    def.accept = {"q2"};
    def.tr = {edge("q0", "a", "q1"), edge("q0", "a", "q2"),       // nondeterministic
              edge("q1", QString(fsmdef::kEpsilon), "q2"),         // ε-move
              edge("q1", "b", "q2")};
    def.deterministic = false;

    const QVariantMap in = importJflap(exportJflap(def));
    QVERIFY(!in.isEmpty());
    QCOMPARE(in.value("initial").toString(), QStringLiteral("q0"));
    QCOMPARE(in.value("accept").toString(), QStringLiteral("q2"));
    const QString syms = in.value("symbols").toString();
    QVERIFY(syms.contains("a"));
    QVERIFY(syms.contains("b"));
    QVERIFY(!syms.contains(fsmdef::kEpsilon));           // ε is not a member of Σ
    const QString states = in.value("states").toString();
    for (const QString &s : {"q0", "q1", "q2"})
        QVERIFY2(states.contains(s), qPrintable(states));
    const QString trs = in.value("transitions").toString();
    QVERIFY(trs.contains(QStringLiteral("q0, a, q1")));
    QVERIFY(trs.contains(QStringLiteral("q0, a, q2")));
    QVERIFY(trs.contains(QStringLiteral("q1, b, q2")));
    QVERIFY(trs.contains(QStringLiteral("q1, %1, q2").arg(fsmdef::kEpsilon)));  // ε-move
}

void TstFsmCodecs::jflapImportsExternalFile()
{
    // A minimal document as JFLAP itself writes one: id-based states with x/y
    // layout, a name attribute, <initial/>/<final/> markers, and a self-loop with an
    // empty <read/> (ε). The layout must be ignored and ε recovered.
    const QString jff = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\"?>\n"
        "<structure>\n"
        "  <type>fa</type>\n"
        "  <automaton>\n"
        "    <state id=\"0\" name=\"start\"><x>100.0</x><y>120.0</y><initial/></state>\n"
        "    <state id=\"1\" name=\"done\"><x>300.0</x><y>120.0</y><final/></state>\n"
        "    <transition><from>0</from><to>1</to><read>a</read></transition>\n"
        "    <transition><from>1</from><to>1</to><read/></transition>\n"
        "  </automaton>\n"
        "</structure>\n");

    const QVariantMap in = importJflap(jff);
    QVERIFY(!in.isEmpty());
    QCOMPARE(in.value("initial").toString(), QStringLiteral("start"));
    QCOMPARE(in.value("accept").toString(), QStringLiteral("done"));
    QCOMPARE(in.value("symbols").toString(), QStringLiteral("a"));
    const QString states = in.value("states").toString();
    QVERIFY(states.contains("start"));
    QVERIFY(states.contains("done"));
    const QString trs = in.value("transitions").toString();
    QVERIFY(trs.contains(QStringLiteral("start, a, done")));
    QVERIFY(trs.contains(QStringLiteral("done, %1, done").arg(fsmdef::kEpsilon)));  // empty <read/> ⇒ ε
}

void TstFsmCodecs::tikzExportShape()
{
    FsmDefinition def;
    def.states = {"q0", "q1"};
    def.symbols = {"a"};
    def.initial = "q0";
    def.accept = {"q1"};
    def.tr = {edge("q0", "a", "q1"), edge("q1", QString(fsmdef::kEpsilon), "q1")};
    def.deterministic = false;

    const QString tex = exportTikz(def);
    // Preamble hints + picture scaffold.
    QVERIFY2(tex.contains(QStringLiteral("\\usetikzlibrary{automata")), qPrintable(tex));
    QVERIFY(tex.contains(QStringLiteral("\\begin{tikzpicture}")));
    QVERIFY(tex.contains(QStringLiteral("\\end{tikzpicture}")));
    // Initial / accepting node options, and the real labels as node text.
    QVERIFY(tex.contains(QStringLiteral("state, initial]")));
    QVERIFY(tex.contains(QStringLiteral("state, accepting]")));
    QVERIFY(tex.contains(QStringLiteral("{q0}")));
    QVERIFY(tex.contains(QStringLiteral("{q1}")));
    // ε renders as \varepsilon, never the raw glyph; the self-loop uses loop above.
    QVERIFY(tex.contains(QStringLiteral("$\\varepsilon$")));
    QVERIFY(!tex.contains(fsmdef::kEpsilon));
    QVERIFY(tex.contains(QStringLiteral("edge [loop above]")));
    QVERIFY(tex.contains(QStringLiteral("node {a}")));
}

void TstFsmCodecs::tikzMergesParallelAndBendsReciprocal()
{
    FsmDefinition def;
    def.states = {"q0", "q1"};
    def.symbols = {"a", "b"};
    def.initial = "q0";
    def.tr = {edge("q0", "a", "q1"), edge("q0", "b", "q1"),  // parallel q0→q1
              edge("q1", "a", "q0")};                         // reciprocal q1→q0
    def.deterministic = false;

    const QString tex = exportTikz(def);
    // Parallel transitions collapse to one edge with a joined label.
    QVERIFY2(tex.contains(QStringLiteral("node {a, b}")), qPrintable(tex));
    // Both directions of the reciprocal pair bend so they don't overlap.
    QCOMPARE(tex.count(QStringLiteral("edge [bend left]")), 2);
}

void TstFsmCodecs::tikzEscapesLatexSpecials()
{
    FsmDefinition def;
    def.states = {"a_b", "c#d"};
    def.symbols = {"x"};
    def.initial = "a_b";
    def.tr = {edge("a_b", "x", "c#d")};

    const QString tex = exportTikz(def);
    // Underscore and hash are escaped so the labels compile as LaTeX text.
    QVERIFY2(tex.contains(QStringLiteral("{a\\_b}")), qPrintable(tex));
    QVERIFY(tex.contains(QStringLiteral("{c\\#d}")));
}

QTEST_MAIN(TstFsmCodecs)
#include "tst_fsmcodecs.moc"
