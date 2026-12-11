#include "FsmViewModel.h"
#include "FsmViewModelInternal.h"

#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QGuiApplication>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <QUuid>

#include <algorithm>

#include "CoreBridge.h"
#include "Derivation.h"
#include "FsmCodecs.h"
#include "FsmClosure.h"
#include "FsmHandout.h"
#include "FsmConvert.h"
#include "FsmEquiv.h"
#include "FsmExercise.h"
#include "FsmFileStore.h"
#include "FsmGrammar.h"
#include "FsmLearn.h"
#include "FsmAnalyze.h"
#include "FsmMinimize.h"
#include "FsmNerode.h"
#include "FsmPump.h"
#include "FsmRegex.h"
#include "FsmTransduce.h"
#include "FsmToRegex.h"

// Transforms & analysis: convert/minimize, regex/grammar <-> NFA, learn, batch run, language analysis, pumping, equivalence, exercises.

QVariantMap FsmViewModel::convertToDfa()
{
    if (!m_machine.built())
        return {};
    fsmderiv::Derivation trace;
    const fsmdef::FsmDefinition dfa = fsmconvert::toDfa(m_def, &trace);
    m_derivation = fsmderiv::toVariant(trace);
    emit derivationChanged();
    return toFormMap(dfa);
}

QVariantMap FsmViewModel::regexEquivalence(const QString &r1, const QString &r2) const
{
    std::string e1, e2;
    const fsmdef::FsmDefinition a = fsmregex::toNfa(fsmbridge::toStd(r1), &e1);
    const fsmdef::FsmDefinition b = fsmregex::toNfa(fsmbridge::toStd(r2), &e2);
    if (!e1.empty() || !e2.empty()) {
        QVariantMap out;
        out[QStringLiteral("error")] = !e1.empty() ? (QStringLiteral("left — ") + fsmbridge::toQ(e1))
                                                    : (QStringLiteral("right — ") + fsmbridge::toQ(e2));
        return out;
    }
    return equivResultMap(a, b);  // acceptedByThis == matched by r1 (the left regex) only
}

bool FsmViewModel::hasEpsilon() const
{
    for (const fsmdef::Transition &t : m_def.tr)
        if (t.sym == fsmdef::kEpsilon)
            return true;
    return false;
}

QVariantMap FsmViewModel::removeEpsilon()
{
    if (!m_machine.built())
        return {};
    fsmderiv::Derivation trace;
    const fsmdef::FsmDefinition nfa = fsmconvert::removeEpsilon(m_def, &trace);
    m_derivation = fsmderiv::toVariant(trace);
    emit derivationChanged();
    return toFormMap(nfa);
}

QVariantMap FsmViewModel::completeDfa()
{
    if (!m_machine.built())
        return {};
    fsmderiv::Derivation trace;
    const fsmdef::FsmDefinition out = fsmconvert::completeDfa(m_def, &trace);
    m_derivation = fsmderiv::toVariant(trace);
    emit derivationChanged();
    return toFormMap(out);
}

QVariantMap FsmViewModel::minimize()
{
    if (!m_machine.built())
        return {};
    fsmderiv::Derivation trace;
    const fsmdef::FsmDefinition dfa = fsmminimize::minimize(m_def, &trace);
    m_derivation = fsmderiv::toVariant(trace);
    emit derivationChanged();
    return toFormMap(dfa);
}

QVariantMap FsmViewModel::regexToNfa(const QString &regex)
{
    std::string err;
    fsmderiv::Derivation trace;
    const fsmdef::FsmDefinition nfa = fsmregex::toNfa(fsmbridge::toStd(regex), &err, &trace);
    if (!err.empty()) {
        QVariantMap out;
        out[QStringLiteral("error")] = fsmbridge::toQ(err);
        return out;
    }
    m_derivation = fsmderiv::toVariant(trace);
    emit derivationChanged();
    return toFormMap(nfa);
}

void FsmViewModel::showDistinguishability()
{
    if (!m_machine.built())
        return;
    fsmderiv::Derivation trace;
    fsmnerode::distinguish(m_def, &trace);
    m_derivation = fsmderiv::toVariant(trace);
    emit derivationChanged();
}

QString FsmViewModel::toRegex()
{
    if (!m_machine.built())
        return QString();
    fsmderiv::Derivation trace;
    const std::string rx = fsmtoregex::toRegex(m_def, &trace);
    m_derivation = fsmderiv::toVariant(trace);
    emit derivationChanged();
    return fsmbridge::toQ(rx);
}

QVariantMap FsmViewModel::grammarToNfa(const QString &grammar)
{
    std::string err;
    fsmderiv::Derivation trace;
    const fsmdef::FsmDefinition nfa = fsmgrammar::toNfa(fsmbridge::toStd(grammar), &err, &trace);
    if (!err.empty()) {
        QVariantMap out;
        out[QStringLiteral("error")] = fsmbridge::toQ(err);
        return out;
    }
    m_derivation = fsmderiv::toVariant(trace);
    emit derivationChanged();
    return toFormMap(nfa);
}

QString FsmViewModel::toGrammar()
{
    if (!m_machine.built())
        return QString();
    fsmderiv::Derivation trace;
    const std::string g = fsmgrammar::fromFsm(m_def, &trace);
    m_derivation = fsmderiv::toVariant(trace);
    emit derivationChanged();
    return fsmbridge::toQ(g);
}

QVariantMap FsmViewModel::learnDfa()
{
    if (!m_machine.built())
        return {};
    std::string err;
    fsmderiv::Derivation trace;
    const fsmdef::FsmDefinition dfa = fsmlearn::learn(m_def, &err, &trace, nullptr);
    if (!err.empty()) {
        QVariantMap out;
        out[QStringLiteral("error")] = fsmbridge::toQ(err);
        return out;
    }
    m_derivation = fsmderiv::toVariant(trace);
    emit derivationChanged();
    return toFormMap(dfa);
}

QVariantList FsmViewModel::runBatch(const QString &text) const
{
    QVariantList out;
    if (!m_machine.built())
        return out;
    static const QRegularExpression tokenSep(QStringLiteral("[\\s,]+"));
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.isEmpty())
            continue;
        // Optional leading marker: "+ word" (expect accept) / "- word" (expect reject).
        int expected = 0;  // 0 = none, 1 = accept, 2 = reject
        QString body = line;
        if (line == QLatin1String("+") || line.startsWith(QLatin1String("+ "))) {
            expected = 1;
            body = line.mid(1).trimmed();
        } else if (line == QLatin1String("-") || line.startsWith(QLatin1String("- "))) {
            expected = 2;
            body = line.mid(1).trimmed();
        }
        const QStringList tokens = body.isEmpty()
            ? QStringList()
            : body.split(tokenSep, Qt::SkipEmptyParts);
        const bool actual = fsmanalyze::accepts(m_def, fsmbridge::toStd(tokens));

        QVariantMap row;
        row[QStringLiteral("word")] = tokens.isEmpty() ? QStringLiteral("ε") : tokens.join(QLatin1Char(' '));
        row[QStringLiteral("actual")] = actual;
        row[QStringLiteral("expected")] =
            expected == 1 ? QStringLiteral("accept") : (expected == 2 ? QStringLiteral("reject") : QString());
        row[QStringLiteral("checked")] = expected != 0;
        row[QStringLiteral("pass")] = expected == 0 ? true : (expected == 1 ? actual : !actual);
        out.push_back(row);
    }
    return out;
}

QVariantMap FsmViewModel::analysis() const
{
    QVariantMap m;
    if (!m_machine.built())
        return m;
    const fsmanalyze::Analysis a = fsmanalyze::analyze(m_def);
    m[QStringLiteral("deterministic")] = a.deterministic;
    m[QStringLiteral("stateCount")] = a.stateCount;
    m[QStringLiteral("symbolCount")] = a.symbolCount;
    m[QStringLiteral("transitionCount")] = a.transitionCount;
    m[QStringLiteral("acceptCount")] = a.acceptCount;
    m[QStringLiteral("reachableCount")] = a.reachableCount;
    m[QStringLiteral("empty")] = a.empty;
    m[QStringLiteral("finite")] = a.finite;
    m[QStringLiteral("total")] = a.total;
    m[QStringLiteral("minimal")] = a.minimal;
    m[QStringLiteral("universalKnown")] = a.universalKnown;
    m[QStringLiteral("universal")] = a.universal;
    m[QStringLiteral("hasShortestAccepted")] = a.hasShortestAccepted;
    m[QStringLiteral("shortestAccepted")] = fsmbridge::toQ(a.shortestAccepted);
    m[QStringLiteral("hasShortestRejected")] = a.hasShortestRejected;
    m[QStringLiteral("shortestRejected")] = fsmbridge::toQ(a.shortestRejected);
    return m;
}

bool FsmViewModel::minimal() const
{
    // Only meaningful for a built DFA; an NFA has no "minimal" notion here.
    return m_machine.built() && m_def.deterministic && fsmminimize::isMinimal(m_def);
}

QVariantMap FsmViewModel::definitionMap() const
{
    if (!m_machine.built())
        return {};
    return toFormMap(m_def);
}

QVariantMap FsmViewModel::enumerateLanguage(int maxCount, int maxLen) const
{
    QVariantMap out;
    out[QStringLiteral("built")] = m_machine.built();
    if (!m_machine.built())
        return out;

    const fsmanalyze::Enumeration e = fsmanalyze::enumerate(m_def, maxCount, maxLen);
    // A word as a display string: the symbols space-joined, "ε" for the empty word.
    auto display = [](const std::vector<std::string> &w) {
        return w.empty() ? fsmbridge::toQ(fsmdef::kEpsilon)
                         : fsmbridge::toQ(w).join(QLatin1Char(' '));
    };
    QStringList accepted;
    for (const std::vector<std::string> &w : e.accepted)
        accepted << display(w);
    QStringList rejected;
    for (const std::vector<std::string> &w : e.rejected)
        rejected << display(w);

    out[QStringLiteral("accepted")] = accepted;
    out[QStringLiteral("rejected")] = rejected;
    out[QStringLiteral("moreAccepted")] = e.moreAccepted;
    out[QStringLiteral("moreRejected")] = e.moreRejected;
    out[QStringLiteral("boundHit")] = e.boundHit;
    return out;
}

QVariantMap FsmViewModel::pumpingAnalysis(int sampleUpTo) const
{
    QVariantMap out;
    out[QStringLiteral("built")] = m_machine.built();
    if (!m_machine.built())
        return out;

    const fsmpump::Result r = fsmpump::analyse(m_def, sampleUpTo);
    auto display = [](const std::vector<std::string> &w) {
        return w.empty() ? fsmbridge::toQ(fsmdef::kEpsilon)
                         : fsmbridge::toQ(w).join(QLatin1Char(' '));
    };
    out[QStringLiteral("found")] = r.found;
    out[QStringLiteral("pumpingLength")] = r.pumpingLength;
    out[QStringLiteral("note")] = fsmbridge::toQ(r.note);
    out[QStringLiteral("x")] = fsmbridge::toQ(r.x);
    out[QStringLiteral("y")] = fsmbridge::toQ(r.y);
    out[QStringLiteral("z")] = fsmbridge::toQ(r.z);
    QVariantList samples;
    for (const fsmpump::Sample &s : r.samples) {
        QVariantMap m;
        m[QStringLiteral("i")] = s.i;
        m[QStringLiteral("text")] = display(s.word);
        m[QStringLiteral("accepted")] = s.accepted;
        samples << m;
    }
    out[QStringLiteral("samples")] = samples;
    return out;
}

QVariantMap FsmViewModel::checkEquivalence(const QVariantMap &otherForm) const
{
    QVariantMap out;
    out[QStringLiteral("built")] = m_machine.built();
    if (!m_machine.built())
        return out;

    // Parse the other window's form-map back into a definition. The form-map
    // carries no state actions, and we don't re-validate strictly — it was a
    // built machine on the far side.
    fsmdef::ParseResult r = fsmbridge::parseDefinition(
        otherForm.value(QStringLiteral("symbols")).toString(),
        otherForm.value(QStringLiteral("states")).toString(),
        otherForm.value(QStringLiteral("transitions")).toString(),
        otherForm.value(QStringLiteral("initial")).toString(),
        otherForm.value(QStringLiteral("accept")).toString(),
        QString(),
        /*strict=*/false);

    out.insert(equivResultMap(m_def, r.def));
    return out;
}

QVariantMap FsmViewModel::gradeAgainstRegex(const QString &referenceRegex) const
{
    QVariantMap out;
    out[QStringLiteral("built")] = m_machine.built();
    if (!m_machine.built())
        return out;

    // Compile the exercise's reference language (a regex) to an NFA, then grade by
    // language equivalence: the user passes exactly when their machine accepts the
    // same language. A disagreement yields the shortest distinguishing word.
    std::string err;
    const fsmdef::FsmDefinition ref = fsmregex::toNfa(fsmbridge::toStd(referenceRegex), &err, nullptr);
    if (!err.empty()) {
        out[QStringLiteral("referenceError")] = fsmbridge::toQ(err);
        return out;
    }
    out.insert(equivResultMap(m_def, ref));
    return out;
}

QVariantMap FsmViewModel::randomExercise(const QString &level) const
{
    const quint32 seed = QRandomGenerator::global()->generate();
    const fsmexercise::Exercise e = fsmexercise::generate(fsmbridge::toStd(level), seed);
    QVariantMap out;
    out[QStringLiteral("level")] = fsmbridge::toQ(e.level);
    out[QStringLiteral("kind")] = fsmbridge::toQ(e.kind);
    out[QStringLiteral("title")] = fsmbridge::toQ(e.title);
    out[QStringLiteral("prompt")] = fsmbridge::toQ(e.prompt);
    out[QStringLiteral("reference")] = fsmbridge::toQ(e.reference);
    out[QStringLiteral("symbols")] = fsmbridge::toQ(e.symbols);
    out[QStringLiteral("hints")] = fsmbridge::toQ(e.hints);
    out[QStringLiteral("seed")] = seed;
    return out;
}
