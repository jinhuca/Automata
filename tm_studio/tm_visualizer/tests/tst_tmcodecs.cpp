// Unit tests for tmcodecs — C++ (rule-table) and Graphviz DOT serialisation of a
// TM definition, plus the importCpp round-trip. Pure QtCore + tmdef.
#include <QtTest>

#include "TmCodecs.h"
#include "TmDefinition.h"

using namespace tmdef;

namespace {
TmDefinition sample() {
  return parseDefinition("q0, qa", "a", "a, b, _", "_",
                         "q0, a -> q0, b, R\nq0, _ -> qa, _, S", "q0", "qa", "")
      .def;
}
}  // namespace

class TstTmCodecs : public QObject {
  Q_OBJECT

 private slots:
  void exportsCppRuleTable();
  void exportsEnumHeader();
  void exportsDot();
  void importRoundTrips();
  void importRejectsGarbage();
};

void TstTmCodecs::exportsCppRuleTable() {
  const QString code = tmcodecs::exportCpp(sample(), false);
  QVERIFY(code.contains(QStringLiteral("struct TmRule")));
  QVERIFY(code.contains(QStringLiteral("{ \"q0\", \"a\", \"q0\", \"b\", 'R' }")));
  QVERIFY(code.contains(QStringLiteral("// initial: q0")));
  QVERIFY(code.contains(QStringLiteral("// accept: qa")));
}

void TstTmCodecs::exportsEnumHeader() {
  const QString code = tmcodecs::exportCpp(sample(), true);
  QVERIFY(code.contains(QStringLiteral("enum class State")));
  // The rule table still uses string literals, so import is unaffected.
  QVERIFY(code.contains(QStringLiteral("{ \"q0\", \"a\", \"q0\", \"b\", 'R' }")));
}

void TstTmCodecs::exportsDot() {
  const QString dot = tmcodecs::exportDot(sample());
  QVERIFY(dot.startsWith(QStringLiteral("digraph TM")));
  QVERIFY(dot.contains(QStringLiteral("\"qa\" [shape=doublecircle]")));
  QVERIFY(dot.contains(QStringLiteral("__start -> \"q0\"")));
  QVERIFY(dot.contains(QStringLiteral("\"q0\" -> \"q0\"")));
}

void TstTmCodecs::importRoundTrips() {
  const TmDefinition in = sample();
  const QString code = tmcodecs::exportCpp(in, false);
  const QVariantMap m = tmcodecs::importCpp(code);
  QVERIFY(!m.isEmpty());
  QCOMPARE(m.value(QStringLiteral("initial")).toString(), QStringLiteral("q0"));
  QCOMPARE(m.value(QStringLiteral("accept")).toString(), QStringLiteral("qa"));
  QCOMPARE(m.value(QStringLiteral("blank")).toString(), QStringLiteral("_"));

  // Re-parse the reconstructed transitions and confirm the rules match.
  const ParseResult r = parseDefinition(
      m.value(QStringLiteral("states")).toString(), m.value(QStringLiteral("input")).toString(),
      m.value(QStringLiteral("tape")).toString(), m.value(QStringLiteral("blank")).toString(),
      m.value(QStringLiteral("transitions")).toString(),
      m.value(QStringLiteral("initial")).toString(), m.value(QStringLiteral("accept")).toString(),
      m.value(QStringLiteral("reject")).toString(), false);
  QVERIFY(r.error.isEmpty());
  QCOMPARE(r.def.transitions.size(), in.transitions.size());
  QCOMPARE(r.def.transitions.first().write, QStringLiteral("b"));
  QCOMPARE(r.def.transitions.first().move, Move::Right);
}

void TstTmCodecs::importRejectsGarbage() {
  QVERIFY(tmcodecs::importCpp(QStringLiteral("int main() { return 0; }")).isEmpty());
}

QTEST_MAIN(TstTmCodecs)
#include "tst_tmcodecs.moc"
