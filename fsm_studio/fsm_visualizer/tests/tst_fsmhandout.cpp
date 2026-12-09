// Unit tests for fsmhandout::buildHtml — the pure HTML assembly behind the PDF
// handout. Only the string builder is exercised here (writePdf needs a running
// QGuiApplication and is covered by the app's offscreen self-test instead).
#include <QtTest>

#include "FsmHandout.h"
#include "FsmDefinition.h"

using namespace fsmhandout;
using fsmdef::FsmDefinition;
using fsmdef::Transition;

namespace {
Transition edge(const QString &from, const QString &sym, const QString &to)
{
    return Transition{from.toStdString(), sym.toStdString(), to.toStdString()};
}
}  // namespace

class TstFsmHandout : public QObject {
    Q_OBJECT

 private slots:
    void carriesTitleDiagramAndDefinition();
    void epsilonRenderedAsEntity();
    void analysisSectionOptional();
    void escapesHtmlSpecials();
};

void TstFsmHandout::carriesTitleDiagramAndDefinition()
{
    FsmDefinition def;
    def.states = {"q0", "q1"};
    def.symbols = {"a", "b"};
    def.initial = "q0";
    def.accept = {"q1"};
    def.tr = {edge("q0", "a", "q1"), edge("q1", "b", "q0")};
    def.deterministic = true;

    const QString h = buildHtml(def, QStringLiteral("Ends with a"), false);
    QVERIFY(h.contains(QStringLiteral("<h1>Ends with a</h1>")));
    QVERIFY(h.contains(QStringLiteral("fsm:diagram")));            // the diagram placeholder
    QVERIFY(h.contains(QStringLiteral("DFA (deterministic)")));
    QVERIFY(h.contains(QStringLiteral("q0")));
    QVERIFY(h.contains(QStringLiteral("q1")));
    // Every transition appears as a table row cell.
    QVERIFY2(h.contains(QStringLiteral("<td>q0</td><td>a</td><td>q1</td>")), qPrintable(h));
    QVERIFY(h.contains(QStringLiteral("<td>q1</td><td>b</td><td>q0</td>")));
    // Analysis omitted when not requested.
    QVERIFY(!h.contains(QStringLiteral("Language properties")));
}

void TstFsmHandout::epsilonRenderedAsEntity()
{
    FsmDefinition def;
    def.states = {"q0", "q1"};
    def.symbols = {"a"};
    def.initial = "q0";
    def.accept = {"q1"};
    def.tr = {edge("q0", QString(fsmdef::kEpsilon), "q1")};
    def.deterministic = false;

    const QString h = buildHtml(def, QStringLiteral("eps"), false);
    // The ε-move is written as the HTML entity, never the raw glyph.
    QVERIFY(h.contains(QStringLiteral("&epsilon;")));
    QVERIFY(!h.contains(fsmdef::kEpsilon));
    QVERIFY(h.contains(QStringLiteral("NFA (nondeterministic)")));
}

void TstFsmHandout::analysisSectionOptional()
{
    FsmDefinition def;
    def.states = {"q0", "q1"};
    def.symbols = {"a"};
    def.initial = "q0";
    def.accept = {"q1"};
    def.tr = {edge("q0", "a", "q1"), edge("q1", "a", "q1")};
    def.deterministic = true;

    const QString h = buildHtml(def, QStringLiteral("t"), true);
    QVERIFY(h.contains(QStringLiteral("Language properties")));
    QVERIFY(h.contains(QStringLiteral("Shortest accepted")));
    QVERIFY(h.contains(QStringLiteral("Minimal")));          // DFA-only rows present
}

void TstFsmHandout::escapesHtmlSpecials()
{
    FsmDefinition def;
    def.states = {"a<b", "x&y"};
    def.symbols = {"<"};
    def.initial = "a<b";
    def.accept = {"x&y"};
    def.tr = {edge("a<b", "<", "x&y")};
    def.deterministic = true;

    const QString h = buildHtml(def, QStringLiteral("S & <T>"), false);
    QVERIFY(h.contains(QStringLiteral("&lt;")));              // < escaped
    QVERIFY(h.contains(QStringLiteral("&amp;")));             // & escaped
    QVERIFY(h.contains(QStringLiteral("<h1>S &amp; &lt;T&gt;</h1>")));  // title escaped
}

QTEST_MAIN(TstFsmHandout)
#include "tst_fsmhandout.moc"
