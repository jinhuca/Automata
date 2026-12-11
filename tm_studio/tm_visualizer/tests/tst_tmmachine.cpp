// Unit tests for TmMachine — the pure deterministic single-tape TM simulator.
// Drives real machines built from tmdef definitions and checks tape rewriting,
// head movement, halting (accept / reject / stuck), the accepts() query and the
// seekable recorded-path transport (step / back / seek / restart).
#include <QtTest>

#include "TmDefinition.h"
#include "TmMachine.h"

using namespace tmdef;

namespace {

// Build a machine from form text; QVERIFY the parse succeeded.
TmMachine build(const QString& states, const QString& input, const QString& tape,
                const QString& blank, const QString& transitions, const QString& initial,
                const QString& accept, const QString& reject) {
  const ParseResult r = parseDefinition(states, input, tape, blank, transitions, initial,
                                        accept, reject, false);
  Q_ASSERT(r.error.isEmpty());
  TmMachine m;
  m.build(r.def);
  return m;
}

// Run to halt by stepping the cursor forward until it stops advancing.
void runToHalt(TmMachine& m) {
  int guard = 0;
  int before;
  do {
    before = m.pos();
    m.stepForward();
  } while(m.pos() != before && ++guard < 20000);
}

}  // namespace

class TstTmMachine : public QObject {
  Q_OBJECT

 private slots:
  void acceptsByScan();
  void rejectsAndStuck();
  void rewritesTapeAndMovesHead();
  void acceptsQueryIsIndependent();
  void transportSeekAndBack();
  void stepCapHaltsNonTerminating();
  void recordedStepsSplitIntoIdHalves();
  void runClassifiesOutcomes();
};

// Accept iff the input contains an 'a' (scan right; blank => reject).
void TstTmMachine::acceptsByScan() {
  TmMachine m = build("q0, qa, qr", "a, b", "a, b, _", "_",
                      "q0, a -> qa, a, S\nq0, b -> q0, b, R\nq0, _ -> qr, _, S",
                      "q0", "qa", "qr");
  m.setInput(QStringLiteral("bba"));
  runToHalt(m);
  QVERIFY(m.accepted());
  QVERIFY(!m.rejected());
  QCOMPARE(m.current(), QStringLiteral("qa"));
}

void TstTmMachine::rejectsAndStuck() {
  TmMachine m = build("q0, qa, qr", "a, b", "a, b, _", "_",
                      "q0, a -> qa, a, S\nq0, b -> q0, b, R\nq0, _ -> qr, _, S",
                      "q0", "qa", "qr");
  // All b's then blank => reject.
  m.setInput(QStringLiteral("bb"));
  runToHalt(m);
  QVERIFY(m.rejected());

  // Remove the blank rule so an all-b input halts by "stuck" (no applicable rule).
  TmMachine s = build("q0, qa", "a, b", "a, b, _", "_",
                      "q0, a -> qa, a, S\nq0, b -> q0, b, R", "q0", "qa", "");
  s.setInput(QStringLiteral("bb"));
  runToHalt(s);
  QVERIFY(s.stuck());
  QVERIFY(s.halted());
}

// Rewrite every 'a' to 'b' moving right, then accept at the blank. Check the final
// tape and that the head moved n+1 cells.
void TstTmMachine::rewritesTapeAndMovesHead() {
  TmMachine m = build("q0, qa", "a", "a, b, _", "_",
                      "q0, a -> q0, b, R\nq0, _ -> qa, _, S", "q0", "qa", "");
  m.setInput(QStringLiteral("aaa"));
  runToHalt(m);
  QVERIFY(m.accepted());
  QCOMPARE(m.headPos(), 3L);  // moved R over three a's, then stayed on the blank
  // recordedSteps' last tape snapshot should read "bbb" with the head on the blank.
  const QVariantList steps = m.recordedSteps();
  const QString tape = steps.last().toMap().value(QStringLiteral("tape")).toString();
  QVERIFY2(tape.startsWith(QStringLiteral("bbb")), qPrintable(tape));
}

void TstTmMachine::acceptsQueryIsIndependent() {
  TmMachine m = build("q0, qa, qr", "a, b", "a, b, _", "_",
                      "q0, a -> qa, a, S\nq0, b -> q0, b, R\nq0, _ -> qr, _, S",
                      "q0", "qa", "qr");
  QVERIFY(m.accepts(QStringLiteral("bba")));
  QVERIFY(!m.accepts(QStringLiteral("bbb")));
  QVERIFY(!m.accepts(QStringLiteral("")));
}

// The recorded path can be scrubbed: seek forward lands on a config, step back
// rewinds, restart returns to the start, and the state matches at each cursor.
void TstTmMachine::transportSeekAndBack() {
  TmMachine m = build("q0, qa", "a", "a, b, _", "_",
                      "q0, a -> q0, b, R\nq0, _ -> qa, _, S", "q0", "qa", "");
  m.setInput(QStringLiteral("aa"));
  QCOMPARE(m.pos(), 0);
  m.seek(2);                  // extend two steps
  QCOMPARE(m.pos(), 2);
  QVERIFY(m.frontier() >= 2);
  m.stepBack();
  QCOMPARE(m.pos(), 1);
  m.restart();
  QCOMPARE(m.pos(), 0);
  QCOMPARE(m.current(), QStringLiteral("q0"));
  // Seeking far past the halt clamps to the frontier (machine accepts "aa").
  m.seek(9999);
  QCOMPARE(m.pos(), m.frontier());
  QVERIFY(m.accepted());
}

// A machine that never halts must stop at the step cap rather than loop forever.
void TstTmMachine::stepCapHaltsNonTerminating() {
  TmMachine m = build("q0", "a", "a, _", "_", "q0, _ -> q0, _, R", "q0", "", "");
  m.setInput(QStringLiteral(""));  // head on a blank forever, moving right
  m.seek(m.stepCap() + 100);
  QVERIFY(m.frontier() <= m.stepCap());
  QCOMPARE(m.pos(), m.frontier());
}

// recordedSteps() exposes each configuration as the two halves of its ID (α q β):
// `left` = tape before the head, `right` = tape from the head rightwards.
void TstTmMachine::recordedStepsSplitIntoIdHalves() {
  TmMachine m = build("q0, qa", "a", "a, b, _", "_",
                      "q0, a -> q0, b, R\nq0, _ -> qa, _, S", "q0", "qa", "");
  m.setInput(QStringLiteral("aa"));
  m.seek(1);  // after rewriting the first a: tape "ba", head on index 1
  const QVariantMap s1 = m.recordedSteps().at(1).toMap();
  QCOMPARE(s1.value(QStringLiteral("left")).toString(), QStringLiteral("b"));
  QCOMPARE(s1.value(QStringLiteral("right")).toString(), QStringLiteral("a"));
  QCOMPARE(s1.value(QStringLiteral("state")).toString(), QStringLiteral("q0"));
  // The start config (index 0) has nothing left of the head.
  const QVariantMap s0 = m.recordedSteps().at(0).toMap();
  QCOMPARE(s0.value(QStringLiteral("left")).toString(), QString());
  QCOMPARE(s0.value(QStringLiteral("right")).toString(), QStringLiteral("aa"));
}

// run() reports the terminal outcome: accept / reject (explicit or stuck) / limit.
void TstTmMachine::runClassifiesOutcomes() {
  TmMachine cr = build("q0, qacc, qrej", "0, 1", "0, 1, _", "_",
                       "q0, 0 -> q0, 0, R\nq0, 1 -> qacc, 1, S\nq0, _ -> qrej, _, S",
                       "q0", "qacc", "qrej");
  QCOMPARE(cr.run(QStringLiteral("001")).status, QStringLiteral("accept"));
  QCOMPARE(cr.run(QStringLiteral("00")).status, QStringLiteral("reject"));

  // A machine that moves right over blanks forever — never halts, so it hits the cap.
  TmMachine loop = build("q0", "a", "a, _", "_", "q0, _ -> q0, _, R", "q0", "", "");
  const TmMachine::Outcome o = loop.run(QStringLiteral(""));
  QCOMPARE(o.status, QStringLiteral("limit"));
  QVERIFY(o.steps >= loop.stepCap());

  // A machine that gets stuck (no rule) halts as "stuck".
  TmMachine st = build("q0, qacc", "a, b", "a, b, _", "_",
                       "q0, a -> qacc, a, S", "q0", "qacc", "");
  QCOMPARE(st.run(QStringLiteral("b")).status, QStringLiteral("stuck"));

  // Transducer output: the bit-flipper rewrites 0110 -> 1001 on the final tape.
  TmMachine flip = build("q0, qacc", "0, 1", "0, 1, _", "_",
                         "q0, 0 -> q0, 1, R\nq0, 1 -> q0, 0, R\nq0, _ -> qacc, _, S",
                         "q0", "qacc", "");
  const TmMachine::Outcome f = flip.run(QStringLiteral("0110"));
  QCOMPARE(f.status, QStringLiteral("accept"));
  QCOMPARE(f.output, QStringLiteral("1001"));
}

QTEST_MAIN(TstTmMachine)
#include "tst_tmmachine.moc"
