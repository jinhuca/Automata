// Unit tests for pdadef::parseDefinition — the pure (Qt-only) parser/validator
// behind the Build / Update form. The PDA parser is permissive: structural slips
// (missing '->', wrong arity, empty fields) are per-line error diagnostics that
// drop the offending rule, while undeclared names are advisory warnings that keep
// the rule. Fatal checks (no initial state / stack / transitions) block the build.
//
// Lives in the CMake/Qt build because pdadef depends on QtCore; the sibling MSVC
// project tests the Qt-free pda engine instead.
#include <QtTest>

#include "PdaDefinition.h"

using namespace pdadef;

namespace {
// Convenience wrapper so each test reads as the eight form fields.
ParseResult parse(const QString &states, const QString &input, const QString &stack,
                  const QString &transitions, const QString &initial, const QString &initialStack,
                  const QString &accept, AcceptMode mode = AcceptMode::FinalState)
{
    return parseDefinition(states, input, stack, transitions, initial, initialStack, accept, mode);
}

// True if the parse flagged a transitions diagnostic on (0-based) `line` at `error` severity.
bool hasDiag(const ParseResult &r, int line, bool error)
{
    for (const Diagnostic &d : r.diagnostics)
        if (d.field == QLatin1String("transitions") && d.line == line && d.error == error)
            return true;
    return false;
}
} // namespace

class TstPdaDefinition : public QObject {
    Q_OBJECT

 private slots:
    // ---- happy paths ----
    void cleanAnbnParses();
    void epsilonTokenRecognized();
    void popOnlyPush();
    void semicolonSeparatesRulesOnOneLine();

    // ---- per-line structural errors (rule dropped) ----
    void missingArrowIsError();
    void wrongLhsArityIsError();
    void emptyFieldIsError();
    void diagnosticLineIndexMatchesNewline();

    // ---- advisory warnings (rule kept) ----
    void undeclaredStateWarnsButKeeps();
    void nondeterminismIsANote();
    void finalStateWithoutAcceptWarns();
    void strictPromotesWarningToError();

    // ---- fatal checks (build blocked) ----
    void noInitialStateIsFatal();
    void noInitialStackIsFatal();
    void noTransitionsIsFatal();

    // ---- label formatting ----
    void labelEpsilonAndPopOnly();
    void labelInputAndPush();
};

void TstPdaDefinition::cleanAnbnParses()
{
    const ParseResult r = parse("q, p", "a, b", "Z, A",
                                "q, a, Z -> q, A Z\nq, b, A -> p\np, e, Z -> p",
                                "q", "Z", "", AcceptMode::EmptyStack);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(int(r.def.transitions.size()), 3);
    QVERIFY(r.warnings.isEmpty());
    QVERIFY(r.diagnostics.empty());
}

void TstPdaDefinition::epsilonTokenRecognized()
{
    // "e" in the input column is an epsilon-move: the parsed input is empty.
    const ParseResult r = parse("q", "a", "Z", "q, e, Z -> q", "q", "Z", "", AcceptMode::EmptyStack);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(int(r.def.transitions.size()), 1);
    QVERIFY(r.def.transitions.first().input.isEmpty());
}

void TstPdaDefinition::popOnlyPush()
{
    // No push field => pop-only (empty push list).
    const ParseResult r = parse("q", "a", "Z", "q, a, Z -> q", "q", "Z", "", AcceptMode::EmptyStack);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QVERIFY(r.def.transitions.first().push.isEmpty());
}

void TstPdaDefinition::semicolonSeparatesRulesOnOneLine()
{
    // ';' packs two rules onto one visual line; both parse, sharing that line index.
    const ParseResult r = parse("q, p", "a, b", "Z, A", "q, a, Z -> q, A Z; q, b, Z -> p",
                                "q", "Z", "", AcceptMode::EmptyStack);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(int(r.def.transitions.size()), 2);
}

void TstPdaDefinition::missingArrowIsError()
{
    const ParseResult r = parse("q", "a", "Z", "q a Z q", "q", "Z", "", AcceptMode::EmptyStack);
    QVERIFY(hasDiag(r, 0, /*error=*/true));
    QVERIFY(r.def.transitions.isEmpty());
    QCOMPARE(r.error, QStringLiteral("No valid transitions."));
}

void TstPdaDefinition::wrongLhsArityIsError()
{
    // Left of '->' must be exactly "from, input, pop" (3 fields).
    const ParseResult r = parse("q", "a", "Z", "q, a -> q", "q", "Z", "", AcceptMode::EmptyStack);
    QVERIFY(hasDiag(r, 0, /*error=*/true));
    QVERIFY(r.def.transitions.isEmpty());
}

void TstPdaDefinition::emptyFieldIsError()
{
    // Empty destination (nothing after '->') is a structural error.
    const ParseResult r = parse("q", "a", "Z", "q, a, Z ->", "q", "Z", "", AcceptMode::EmptyStack);
    QVERIFY(hasDiag(r, 0, /*error=*/true));
    QVERIFY(r.def.transitions.isEmpty());
}

void TstPdaDefinition::diagnosticLineIndexMatchesNewline()
{
    // Line 0 is valid; line 1 has no '->' — the error locates to line 1, not 0.
    const ParseResult r = parse("q", "a", "Z", "q, a, Z -> q\nBADLINE", "q", "Z", "",
                                AcceptMode::EmptyStack);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));   // line 0 gave one valid rule
    QCOMPARE(int(r.def.transitions.size()), 1);
    QVERIFY(hasDiag(r, 1, /*error=*/true));
    QVERIFY(!hasDiag(r, 0, /*error=*/true));
}

void TstPdaDefinition::undeclaredStateWarnsButKeeps()
{
    // "p" is used but not declared: an advisory warning, and the rule is still kept
    // (the parser does not invent the state in the states list).
    const ParseResult r = parse("q", "a", "Z", "q, a, Z -> p", "q", "Z", "", AcceptMode::EmptyStack);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QVERIFY(hasDiag(r, 0, /*error=*/false));
    QCOMPARE(int(r.def.transitions.size()), 1);
    QVERIFY(!r.def.states.contains(QStringLiteral("p")));
}

void TstPdaDefinition::strictPromotesWarningToError()
{
    // The undeclared target "p" is a soft warning in permissive mode (build kept),
    // but strict mode promotes it to a blocking error (build fails, line marked red).
    const ParseResult lenient = parseDefinition("q", "a", "Z", "q, a, Z -> p", "q", "Z", "",
                                                AcceptMode::EmptyStack, /*strict=*/false);
    QVERIFY2(lenient.error.isEmpty(), qPrintable(lenient.error));
    QVERIFY(hasDiag(lenient, 0, /*error=*/false));

    const ParseResult strict = parseDefinition("q", "a", "Z", "q, a, Z -> p", "q", "Z", "",
                                               AcceptMode::EmptyStack, /*strict=*/true);
    QVERIFY(!strict.error.isEmpty());
    QVERIFY(hasDiag(strict, 0, /*error=*/true));
}

void TstPdaDefinition::nondeterminismIsANote()
{
    // Two rules for (q, a, Z): a valid NPDA — no error, reported as a note.
    const ParseResult r = parse("q", "a", "Z", "q, a, Z -> q, A Z\nq, a, Z -> q", "q", "Z", "",
                                AcceptMode::EmptyStack);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QCOMPARE(int(r.def.transitions.size()), 2);
    bool noted = false;
    for (const QString &w : r.warnings)
        if (w.contains(QStringLiteral("nondeterministic"))) noted = true;
    QVERIFY(noted);
}

void TstPdaDefinition::finalStateWithoutAcceptWarns()
{
    // Final-state acceptance but no accept states: a note, not an error.
    const ParseResult r = parse("q", "a", "Z", "q, a, Z -> q", "q", "Z", "",
                                AcceptMode::FinalState);
    QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
    QVERIFY(!r.warnings.isEmpty());
}

void TstPdaDefinition::noInitialStateIsFatal()
{
    const ParseResult r = parse("q", "a", "Z", "q, a, Z -> q", "", "Z", "", AcceptMode::EmptyStack);
    QCOMPARE(r.error, QStringLiteral("No initial state set."));
}

void TstPdaDefinition::noInitialStackIsFatal()
{
    const ParseResult r = parse("q", "a", "Z", "q, a, Z -> q", "q", "", "", AcceptMode::EmptyStack);
    QCOMPARE(r.error, QStringLiteral("No initial stack symbol (Z₀) set."));
}

void TstPdaDefinition::noTransitionsIsFatal()
{
    const ParseResult r = parse("q", "a", "Z", "", "q", "Z", "", AcceptMode::EmptyStack);
    QCOMPARE(r.error, QStringLiteral("No valid transitions."));
}

void TstPdaDefinition::labelEpsilonAndPopOnly()
{
    Transition t;
    t.from = QStringLiteral("q");
    t.input = QString();          // epsilon
    t.pop = QStringLiteral("Z");
    t.to = QStringLiteral("q");   // push empty => pop-only
    QCOMPARE(PdaDefinition::label(t), QString::fromUtf8("ε , Z → ε"));
}

void TstPdaDefinition::labelInputAndPush()
{
    Transition t;
    t.from = QStringLiteral("q");
    t.input = QStringLiteral("a");
    t.pop = QStringLiteral("Z");
    t.to = QStringLiteral("q");
    t.push = QStringList{QStringLiteral("A"), QStringLiteral("Z")};
    QCOMPARE(PdaDefinition::label(t), QString::fromUtf8("a , Z → AZ"));
}

QTEST_APPLESS_MAIN(TstPdaDefinition)
#include "tst_pdadefinition.moc"
