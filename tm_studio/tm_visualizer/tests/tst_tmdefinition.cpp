// Unit tests for tmdef::parseDefinition — the pure, Qt-only parser/validator for a
// deterministic single-tape Turing machine. Verifies the transition grammar
// (from, read -> to, write, move), move parsing, blank handling, alphabet
// augmentation, per-line diagnostics and strict mode. The Qt-free side of the
// project (if any) is tested elsewhere.
#include <QtTest>

#include "TmDefinition.h"

using namespace tmdef;

class TstTmDefinition : public QObject {
  Q_OBJECT

 private slots:
  void parsesBasicMachine();
  void parsesMoveLetters();
  void blankNormalisation();
  void augmentsTapeAlphabet();
  void diagnosesMalformedLines();
  void warnsOnNondeterminism();
  void strictPromotesWarnings();
  void fatalsBlockBuild();
};

void TstTmDefinition::parsesBasicMachine() {
  const ParseResult r = parseDefinition(
      "q0, qacc, qrej", "a, b", "a, b, _", "_",
      "q0, a -> q0, a, R\nq0, _ -> qacc, _, S", "q0", "qacc", "qrej", false);
  QVERIFY(r.error.isEmpty());
  QCOMPARE(r.def.states.size(), 3);
  QCOMPARE(r.def.transitions.size(), 2);
  QCOMPARE(r.def.initial, QStringLiteral("q0"));
  QCOMPARE(r.def.accept, QStringList{QStringLiteral("qacc")});
  QCOMPARE(r.def.reject, QStringList{QStringLiteral("qrej")});
  const Transition& t0 = r.def.transitions.first();
  QCOMPARE(t0.from, QStringLiteral("q0"));
  QCOMPARE(t0.read, QStringLiteral("a"));
  QCOMPARE(t0.to, QStringLiteral("q0"));
  QCOMPARE(t0.write, QStringLiteral("a"));
  QCOMPARE(t0.move, Move::Right);
}

void TstTmDefinition::parsesMoveLetters() {
  const ParseResult r = parseDefinition(
      "q0", "a", "a, _", "_",
      "q0, a -> q0, a, L\nq0, b -> q0, b, right\nq0, c -> q0, c, S\nq0, d -> q0, d, >",
      "q0", "", "", false);
  QVERIFY(r.error.isEmpty());
  QCOMPARE(r.def.transitions.size(), 4);
  QCOMPARE(r.def.transitions[0].move, Move::Left);
  QCOMPARE(r.def.transitions[1].move, Move::Right);
  QCOMPARE(r.def.transitions[2].move, Move::Stay);
  QCOMPARE(r.def.transitions[3].move, Move::Right);
}

void TstTmDefinition::blankNormalisation() {
  // '_' on either side is normalised to the chosen blank symbol (here 'B').
  const ParseResult r = parseDefinition(
      "q0", "a", "a, B", "B", "q0, _ -> q0, _, S", "q0", "", "", false);
  QVERIFY(r.error.isEmpty());
  QCOMPARE(r.def.blank, QStringLiteral("B"));
  QCOMPARE(r.def.transitions.first().read, QStringLiteral("B"));
  QCOMPARE(r.def.transitions.first().write, QStringLiteral("B"));
}

void TstTmDefinition::augmentsTapeAlphabet() {
  // Blank + every input symbol must end up in Γ even if the field omitted them.
  const ParseResult r = parseDefinition(
      "q0", "a, b", "", "_", "q0, a -> q0, a, R", "q0", "", "", false);
  QVERIFY(r.def.tapeAlphabet.contains(QStringLiteral("_")));
  QVERIFY(r.def.tapeAlphabet.contains(QStringLiteral("a")));
  QVERIFY(r.def.tapeAlphabet.contains(QStringLiteral("b")));
}

void TstTmDefinition::diagnosesMalformedLines() {
  const ParseResult r = parseDefinition(
      "q0", "a", "a, _", "_",
      "q0, a -> q0, a, R\n"      // ok (line 0)
      "garbage without arrow\n"  // line 1: no '->'
      "q0 -> q0, a, R\n"         // line 2: lhs needs 2 fields
      "q0, a -> q0, a\n"         // line 3: rhs needs 3 fields
      "q0, a -> q0, a, X",       // line 4: bad move
      "q0", "", "", false);
  QVERIFY(r.error.isEmpty());          // permissive: malformed lines skipped, not fatal
  QCOMPARE(r.def.transitions.size(), 1);
  // Four error diagnostics, on lines 1..4.
  int errs = 0;
  for(const Diagnostic& d : r.diagnostics)
    if(d.error) ++errs;
  QCOMPARE(errs, 4);
}

void TstTmDefinition::warnsOnNondeterminism() {
  const ParseResult r = parseDefinition(
      "q0, q1", "a", "a, _", "_",
      "q0, a -> q0, a, R\nq0, a -> q1, a, L", "q0", "q1", "", false);
  QVERIFY(r.error.isEmpty());  // permissive keeps both; first is used at run time
  bool warned = false;
  for(const QString& w : r.warnings)
    if(w.contains(QStringLiteral("nondeterministic"))) warned = true;
  QVERIFY(warned);
}

void TstTmDefinition::strictPromotesWarnings() {
  // An undeclared state is advisory in permissive mode, fatal in strict mode.
  const ParseResult permissive = parseDefinition(
      "q0", "a", "a, _", "_", "q0, a -> qZZ, a, R", "q0", "", "", false);
  QVERIFY(permissive.error.isEmpty());
  const ParseResult strict = parseDefinition(
      "q0", "a", "a, _", "_", "q0, a -> qZZ, a, R", "q0", "", "", true);
  QVERIFY(!strict.error.isEmpty());
}

void TstTmDefinition::fatalsBlockBuild() {
  QVERIFY(!parseDefinition("q0", "a", "a, _", "_", "q0, a -> q0, a, R", "", "", "", false)
               .error.isEmpty());  // no initial
  QVERIFY(!parseDefinition("q0", "a", "a, _", "_", "", "q0", "", "", false)
               .error.isEmpty());  // no transitions
}

QTEST_MAIN(TstTmDefinition)
#include "tst_tmdefinition.moc"
