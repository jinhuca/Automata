// Unit tests for pdacodecs — the pure C++ / DOT text codecs for a PDA definition.
// Covers the std::string C++ export + its importCpp round-trip, the enum-identity
// export headers, the DOT digraph, and that importCpp rejects non-PDA text.
//
// PdaCodecs depends only on QtCore + the pure pdadef model, so it is tested here
// (the CMake/Qt build). Definitions are built directly as plain structs to control
// the exact labels.
#include <QtTest>

#include "PdaCodecs.h"
#include "PdaDefinition.h"

using namespace pdacodecs;
using pdadef::AcceptMode;
using pdadef::PdaDefinition;
using pdadef::Transition;

namespace {
Transition rule(const QString &from, const QString &input, const QString &pop, const QString &to,
                const QStringList &push)
{
    Transition t;
    t.from = from; t.input = input; t.pop = pop; t.to = to; t.push = push;
    return t;
}

// aⁿbⁿ-flavoured machine: a non-epsilon push rule and an epsilon pop-only rule.
PdaDefinition sample()
{
    PdaDefinition d;
    d.states = {QStringLiteral("q"), QStringLiteral("p")};
    d.inputAlphabet = {QStringLiteral("a"), QStringLiteral("b")};
    d.stackAlphabet = {QStringLiteral("Z"), QStringLiteral("A")};
    d.initial = QStringLiteral("q");
    d.initialStack = QStringLiteral("Z");
    d.acceptMode = AcceptMode::EmptyStack;
    d.transitions = {
        rule(QStringLiteral("q"), QStringLiteral("a"), QStringLiteral("Z"), QStringLiteral("q"),
             {QStringLiteral("A"), QStringLiteral("Z")}),
        rule(QStringLiteral("q"), QString(), QStringLiteral("Z"), QStringLiteral("p"), {}),
    };
    return d;
}

QStringList splitCsv(const QString &s)
{
    return s.split(QStringLiteral(", "), Qt::SkipEmptyParts);
}
} // namespace

class TstPdaCodecs : public QObject {
    Q_OBJECT

 private slots:
    void stringExportShape();
    void stringExportRoundTrips();
    void enumExportHeaders();
    void dotExportShape();
    void importRejectsGarbage();
    void emptyDefinitionExportsNothing();
};

void TstPdaCodecs::stringExportShape()
{
    const QString code = exportCpp(sample(), CppIdentity::String);
    QVERIFY(code.contains(QStringLiteral("pda::npda<std::string, std::string, std::string>")));
    QVERIFY(code.contains(QStringLiteral("m.start(\"q\").startStack(\"Z\")")));
    QVERIFY(code.contains(QStringLiteral("pda::accept_mode::empty_stack")));
    QVERIFY(code.contains(QStringLiteral("m.on(\"q\", \"a\", \"Z\", \"q\", {\"A\", \"Z\"})")));
    QVERIFY(code.contains(QStringLiteral("m.onEps(\"q\", \"Z\", \"p\", {})")));
}

void TstPdaCodecs::stringExportRoundTrips()
{
    const QString code = exportCpp(sample(), CppIdentity::String);
    const QVariantMap d = importCpp(code);
    QVERIFY(!d.isEmpty());
    QCOMPARE(d.value(QStringLiteral("initial")).toString(), QStringLiteral("q"));
    QCOMPARE(d.value(QStringLiteral("initialStack")).toString(), QStringLiteral("Z"));
    QCOMPARE(d.value(QStringLiteral("acceptMode")).toString(), QStringLiteral("1")); // empty_stack

    const QStringList states = splitCsv(d.value(QStringLiteral("states")).toString());
    QVERIFY(states.contains(QStringLiteral("q")));
    QVERIFY(states.contains(QStringLiteral("p")));
    QVERIFY(splitCsv(d.value(QStringLiteral("input")).toString()).contains(QStringLiteral("a")));
    const QStringList stack = splitCsv(d.value(QStringLiteral("stack")).toString());
    QVERIFY(stack.contains(QStringLiteral("Z")));
    QVERIFY(stack.contains(QStringLiteral("A")));

    const QString tr = d.value(QStringLiteral("transitions")).toString();
    QVERIFY(tr.contains(QStringLiteral("q, a, Z -> q, A Z")));
    QVERIFY(tr.contains(QStringLiteral("q, -, Z -> p")));   // epsilon re-emitted as '-'
}

void TstPdaCodecs::enumExportHeaders()
{
    const QString code = exportCpp(sample(), CppIdentity::Enum);
    QVERIFY(code.contains(QStringLiteral("enum class State {")));
    QVERIFY(code.contains(QStringLiteral("enum class Input {")));
    QVERIFY(code.contains(QStringLiteral("enum class Stack {")));
    QVERIFY(code.contains(QStringLiteral("pda::npda<State, Input, Stack>")));
    // name() tables preserve the display labels.
    QVERIFY(code.contains(QStringLiteral("stateName")));
}

void TstPdaCodecs::dotExportShape()
{
    const QString dot = exportDot(sample());
    QVERIFY(dot.contains(QStringLiteral("digraph PDA {")));
    QVERIFY(dot.contains(QStringLiteral("rankdir=LR;")));
    QVERIFY(dot.contains(QStringLiteral("__start -> \"q\";")));   // initial marker
    QVERIFY(dot.contains(QStringLiteral("\"q\" -> \"p\"")));       // the epsilon edge
    QVERIFY(dot.contains(QStringLiteral("\"q\" -> \"q\"")));       // the push self-edge
}

void TstPdaCodecs::importRejectsGarbage()
{
    QVERIFY(importCpp(QStringLiteral("int main() { return 0; }")).isEmpty());
    QVERIFY(importCpp(QString()).isEmpty());
}

void TstPdaCodecs::emptyDefinitionExportsNothing()
{
    PdaDefinition empty;   // no transitions
    QVERIFY(exportCpp(empty, CppIdentity::String).isEmpty());
    QVERIFY(exportCpp(empty, CppIdentity::Enum).isEmpty());
}

QTEST_APPLESS_MAIN(TstPdaCodecs)
#include "tst_pdacodecs.moc"
