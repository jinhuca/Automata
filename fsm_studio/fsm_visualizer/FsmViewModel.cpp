#include "FsmViewModel.h"

#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <QUuid>

#include <algorithm>

#include "Derivation.h"
#include "FsmCodecs.h"
#include "FsmClosure.h"
#include "FsmHandout.h"
#include "FsmConvert.h"
#include "FsmEquiv.h"
#include "FsmFileStore.h"
#include "FsmAnalyze.h"
#include "FsmMinimize.h"
#include "FsmNerode.h"
#include "FsmPump.h"
#include "FsmRegex.h"
#include "FsmTransduce.h"
#include "FsmToRegex.h"

FsmViewModel::FsmViewModel(QObject *parent)
    : QObject(parent)
{
    // Route the machine's transition trace / "ignored" notices into the log.
    m_machine.setLogger([this](const QString &line) { appendLog(line); });

    m_timer = new QTimer(this);
    m_timer->setInterval(m_stepInterval); // tunable; one step is watchable
    connect(m_timer, &QTimer::timeout, this, [this] {
        if (m_cursor >= m_word.size()) { // reached the end of the word
            pause();
            return;
        }
        advance(); // consume the next symbol (aniSDDEmated)
        if (m_cursor >= m_word.size())
            pause();
    });

    restoreSavedDefinition();
}

FsmViewModel::~FsmViewModel() = default;

bool FsmViewModel::running() const
{
    return m_timer && m_timer->isActive();
}

QVariantList FsmViewModel::pathSets() const
{
    QVariantList out;
    const QList<QStringList> sets = m_machine.pathSets();
    out.reserve(sets.size());
    for (const QStringList &s : sets)
        out.push_back(s);
    return out;
}

// Per-step trace for the Log tab, rebuilt from the active-set path. sets[0] is the
// start set; step k consumes m_word[k-1], moving sets[k-1] -> sets[k]. Entry/exit
// action lines are listed for states entered (to \ from) / exited (from \ to).
QVariantList FsmViewModel::runTrace() const
{
    QVariantList out;
    const QList<QStringList> sets = m_machine.pathSets();
    const int total = static_cast<int>(m_word.size());
    for (int k = 1; k < sets.size(); ++k) {
        if (k - 1 >= total)
            break; // guard: never index past the loaded word
        const QStringList from = sets.at(k - 1);
        const QStringList to = sets.at(k);
        const QString sym = m_word.at(k - 1);

        QStringList entryLines, exitLines;
        for (const QString &s : to) // entered = to \ from
            if (!from.contains(s)) {
                const QString a = m_def.entry.value(s);
                if (!a.isEmpty())
                    entryLines << (to.size() > 1 ? QStringLiteral("%1: %2").arg(s, a) : a);
            }
        for (const QString &s : from) // exited = from \ to
            if (!to.contains(s)) {
                const QString a = m_def.exit.value(s);
                if (!a.isEmpty())
                    exitLines << (from.size() > 1 ? QStringLiteral("%1: %2").arg(s, a) : a);
            }

        QVariantMap row;
        row.insert(QStringLiteral("index"), k);
        row.insert(QStringLiteral("total"), total);
        row.insert(QStringLiteral("from"), from);
        row.insert(QStringLiteral("symbol"), sym);
        row.insert(QStringLiteral("to"), to);
        row.insert(QStringLiteral("entry"), entryLines);
        row.insert(QStringLiteral("exit"), exitLines);
        out.push_back(row);
    }
    return out;
}

// A built fsmdef::FsmDefinition as the form field-map the view loads back into the
// editor (the same shape as openDefinition / a Knowledge example's `def`).
static QVariantMap toFormMap(const fsmdef::FsmDefinition &d)
{
    QStringList trLines;
    trLines.reserve(static_cast<int>(d.tr.size()));
    for (const fsmdef::Transition &t : d.tr)
        trLines << QStringLiteral("%1, %2, %3")
                       .arg(QString::fromStdString(t.from),
                            QString::fromStdString(t.sym),
                            QString::fromStdString(t.to));

    QVariantMap out;
    out[QStringLiteral("symbols")] = d.symbols.join(QStringLiteral(", "));
    out[QStringLiteral("states")] = d.states.join(QStringLiteral(", "));
    out[QStringLiteral("transitions")] = trLines.join(QLatin1Char('\n'));
    out[QStringLiteral("initial")] = d.initial;
    out[QStringLiteral("accept")] = d.accept.join(QStringLiteral(", "));
    return out;
}

// A fsmequiv result as the QVariant map the Compare / Practice panels read:
// { known, equal, hasCounterexample, counterexample ("ε" for the empty word),
// acceptedByThis }. `acceptedByThis` is true when the distinguishing word is in
// L(a) but not L(b) — i.e. the current machine (always passed as `a`) accepts it.
static QVariantMap equivResultMap(const fsmdef::FsmDefinition &a, const fsmdef::FsmDefinition &b)
{
    const fsmequiv::Result res = fsmequiv::equivalent(a, b);
    QVariantMap out;
    out[QStringLiteral("known")] = res.known;
    out[QStringLiteral("equal")] = res.equal;
    out[QStringLiteral("hasCounterexample")] = res.known && !res.equal;
    out[QStringLiteral("counterexample")] =
        res.counterexample.isEmpty() ? QStringLiteral("ε")
                                     : res.counterexample.join(QLatin1Char(' '));
    out[QStringLiteral("acceptedByThis")] = res.acceptedByA;
    return out;
}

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
    QString err;
    fsmderiv::Derivation trace;
    const fsmdef::FsmDefinition nfa = fsmregex::toNfa(regex, &err, &trace);
    if (!err.isEmpty()) {
        QVariantMap out;
        out[QStringLiteral("error")] = err;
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
    const QString rx = fsmtoregex::toRegex(m_def, &trace);
    m_derivation = fsmderiv::toVariant(trace);
    emit derivationChanged();
    return rx;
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
        const bool actual = fsmanalyze::accepts(m_def, tokens);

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
    m[QStringLiteral("shortestAccepted")] = a.shortestAccepted;
    m[QStringLiteral("hasShortestRejected")] = a.hasShortestRejected;
    m[QStringLiteral("shortestRejected")] = a.shortestRejected;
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
    auto display = [](const QStringList &w) {
        return w.isEmpty() ? fsmdef::kEpsilon : w.join(QLatin1Char(' '));
    };
    QStringList accepted;
    for (const QStringList &w : e.accepted)
        accepted << display(w);
    QStringList rejected;
    for (const QStringList &w : e.rejected)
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
    auto display = [](const QStringList &w) {
        return w.isEmpty() ? fsmdef::kEpsilon : w.join(QLatin1Char(' '));
    };
    out[QStringLiteral("found")] = r.found;
    out[QStringLiteral("pumpingLength")] = r.pumpingLength;
    out[QStringLiteral("note")] = r.note;
    out[QStringLiteral("x")] = r.x;
    out[QStringLiteral("y")] = r.y;
    out[QStringLiteral("z")] = r.z;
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
    fsmdef::ParseResult r = fsmdef::parseDefinition(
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
    QString err;
    const fsmdef::FsmDefinition ref = fsmregex::toNfa(referenceRegex, &err, nullptr);
    if (!err.isEmpty()) {
        out[QStringLiteral("referenceError")] = err;
        return out;
    }
    out.insert(equivResultMap(m_def, ref));
    return out;
}

namespace {

// Parse the Transduce-tab annotation text into fsmtransduce::Outputs.
//   Moore:  "state : out"        (one per line)
//   Mealy:  "from, sym : out"    (one per line)
// The output after ':' may be empty (λ).
fsmtransduce::Outputs parseOutputs(const QString &kind, const QString &text)
{
    fsmtransduce::Outputs o;
    const bool moore = (kind != QLatin1String("mealy"));
    static const QRegularExpression sep(QStringLiteral("[,\\s]+"));
    for (const QString &raw : text.split(QLatin1Char('\n'))) {
        const QString line = raw.trimmed();
        if (line.isEmpty())
            continue;
        const int colon = line.indexOf(QLatin1Char(':'));
        const QString lhs = (colon >= 0 ? line.left(colon) : line).trimmed();
        const QString rhs = colon >= 0 ? line.mid(colon + 1).trimmed() : QString();
        if (moore) {
            if (!lhs.isEmpty())
                o.moore[lhs] = rhs;
        } else {
            const QStringList parts = lhs.split(sep, Qt::SkipEmptyParts);
            if (parts.size() >= 2)
                o.mealy[parts[0]][parts[1]] = rhs;
        }
    }
    return o;
}

QString mooreOutputsToText(const fsmtransduce::Outputs &o, const QStringList &states)
{
    QStringList lines;
    for (const QString &s : states)
        lines << QStringLiteral("%1 : %2").arg(s, o.moore.value(s));
    return lines.join(QLatin1Char('\n'));
}

QString mealyOutputsToText(const fsmtransduce::Outputs &o, const fsmdef::FsmDefinition &def)
{
    QStringList lines;
    for (const fsmdef::Transition &t : def.tr) {
        const QString from = QString::fromStdString(t.from);
        const QString sym = QString::fromStdString(t.sym);
        lines << QStringLiteral("%1, %2 : %3").arg(from, sym, o.mealy.value(from).value(sym));
    }
    return lines.join(QLatin1Char('\n'));
}

}  // namespace

QVariantMap FsmViewModel::runTransducer(const QString &kind, const QString &outputsText,
                                        const QString &word) const
{
    QVariantMap out;
    out[QStringLiteral("built")] = m_machine.built();
    if (!m_machine.built())
        return out;

    const fsmtransduce::Kind k =
        (kind == QLatin1String("mealy")) ? fsmtransduce::Kind::Mealy : fsmtransduce::Kind::Moore;
    const fsmtransduce::Outputs outs = parseOutputs(kind, outputsText);

    static const QRegularExpression tokenSep(QStringLiteral("[\\s,]+"));
    const QStringList tokens = word.trimmed().isEmpty()
        ? QStringList()
        : word.trimmed().split(tokenSep, Qt::SkipEmptyParts);

    const fsmtransduce::Trace tr = fsmtransduce::run(m_def, outs, k, tokens);
    out[QStringLiteral("ok")] = tr.ok;
    out[QStringLiteral("output")] = tr.output;
    out[QStringLiteral("states")] = tr.states;
    out[QStringLiteral("inputs")] = tr.inputs;
    out[QStringLiteral("outputs")] = tr.outputs;
    return out;
}

QVariantMap FsmViewModel::convertTransducer(const QString &kind, const QString &outputsText) const
{
    QVariantMap out;
    if (!m_machine.built())
        return out;

    if (kind == QLatin1String("mealy")) {
        const fsmtransduce::Outputs me = parseOutputs(kind, outputsText);
        const fsmtransduce::MooreResult r = fsmtransduce::mealyToMoore(m_def, me);
        out[QStringLiteral("kind")] = QStringLiteral("moore");
        out[QStringLiteral("outputsText")] = mooreOutputsToText(r.out, r.def.states);
        out[QStringLiteral("machine")] = toFormMap(r.def);
        out[QStringLiteral("split")] = r.def.states.size() > m_def.states.size();
    } else {
        const fsmtransduce::Outputs mo = parseOutputs(kind, outputsText);
        const fsmtransduce::Outputs me = fsmtransduce::mooreToMealy(m_def, mo);
        out[QStringLiteral("kind")] = QStringLiteral("mealy");
        out[QStringLiteral("outputsText")] = mealyOutputsToText(me, m_def);
        out[QStringLiteral("split")] = false;
    }
    return out;
}

QVariantMap FsmViewModel::minimizeTransducer(const QString &kind, const QString &outputsText)
{
    QVariantMap out;
    if (!m_machine.built())
        return out;

    const fsmtransduce::Kind k =
        (kind == QLatin1String("mealy")) ? fsmtransduce::Kind::Mealy : fsmtransduce::Kind::Moore;
    const fsmtransduce::Outputs outs = parseOutputs(kind, outputsText);

    fsmderiv::Derivation trace;
    const fsmtransduce::MinResult r = fsmtransduce::minimize(m_def, outs, k, &trace);
    m_derivation = fsmderiv::toVariant(trace);
    emit derivationChanged();

    out[QStringLiteral("kind")] = (k == fsmtransduce::Kind::Mealy) ? QStringLiteral("mealy")
                                                                   : QStringLiteral("moore");
    out[QStringLiteral("machine")] = toFormMap(r.def);
    out[QStringLiteral("outputsText")] = (k == fsmtransduce::Kind::Mealy)
                                             ? mealyOutputsToText(r.out, r.def)
                                             : mooreOutputsToText(r.out, r.def.states);
    out[QStringLiteral("merged")] = r.def.states.size() < m_def.states.size();
    return out;
}

QVariantMap FsmViewModel::checkTransducerEquivalence(const QString &kind,
                                                     const QString &outputsText,
                                                     const QVariantMap &otherForm,
                                                     const QString &otherOutputsText)
{
    QVariantMap out;
    out[QStringLiteral("built")] = m_machine.built();
    if (!m_machine.built())
        return out;

    const fsmtransduce::Kind k =
        (kind == QLatin1String("mealy")) ? fsmtransduce::Kind::Mealy : fsmtransduce::Kind::Moore;
    const fsmtransduce::Outputs oa = parseOutputs(kind, outputsText);

    // Parse the other window's form-map into a definition (not re-validated
    // strictly — it was a built machine on the far side), with its own outputs.
    const fsmdef::ParseResult pr = fsmdef::parseDefinition(
        otherForm.value(QStringLiteral("symbols")).toString(),
        otherForm.value(QStringLiteral("states")).toString(),
        otherForm.value(QStringLiteral("transitions")).toString(),
        otherForm.value(QStringLiteral("initial")).toString(),
        otherForm.value(QStringLiteral("accept")).toString(),
        QString(),
        /*strict=*/false);
    const fsmtransduce::Outputs ob = parseOutputs(kind, otherOutputsText);

    fsmderiv::Derivation trace;
    const fsmtransduce::EquivResult r = fsmtransduce::equivalent(m_def, oa, pr.def, ob, k, &trace);
    m_derivation = fsmderiv::toVariant(trace);
    emit derivationChanged();
    out[QStringLiteral("known")] = r.known;
    out[QStringLiteral("equal")] = r.equal;
    out[QStringLiteral("hasCounterexample")] = r.known && !r.equal;
    out[QStringLiteral("counterexample")] =
        r.counterexample.isEmpty() ? QStringLiteral("λ") : r.counterexample.join(QLatin1Char(' '));
    out[QStringLiteral("outThis")] = r.outA.isEmpty() ? QStringLiteral("λ") : r.outA;
    out[QStringLiteral("outOther")] = r.outB.isEmpty() ? QStringLiteral("λ") : r.outB;
    out[QStringLiteral("reason")] = r.reason;
    return out;
}

QVariantMap FsmViewModel::composeTransducer(const QString &order, const QString &thisKind,
                                            const QString &thisOutputsText,
                                            const QVariantMap &otherForm, const QString &otherKind,
                                            const QString &otherOutputsText)
{
    QVariantMap out;
    out[QStringLiteral("built")] = m_machine.built();
    if (!m_machine.built())
        return out;

    // Read a (definition, kind, outputs-text) triple as a Mealy (def, outputs) pair
    // — a Moore machine is converted (its lone start output is dropped, which does
    // not affect the cascade function on non-empty input).
    auto asMealy = [](const fsmdef::FsmDefinition &def, const QString &kind,
                      const QString &text) -> fsmtransduce::Outputs {
        if (kind == QLatin1String("mealy"))
            return parseOutputs(QStringLiteral("mealy"), text);
        return fsmtransduce::mooreToMealy(def, parseOutputs(QStringLiteral("moore"), text));
    };

    const fsmdef::ParseResult pr = fsmdef::parseDefinition(
        otherForm.value(QStringLiteral("symbols")).toString(),
        otherForm.value(QStringLiteral("states")).toString(),
        otherForm.value(QStringLiteral("transitions")).toString(),
        otherForm.value(QStringLiteral("initial")).toString(),
        otherForm.value(QStringLiteral("accept")).toString(),
        QString(),
        /*strict=*/false);

    const fsmtransduce::Outputs thisOut = asMealy(m_def, thisKind, thisOutputsText);
    const fsmtransduce::Outputs otherOut = asMealy(pr.def, otherKind, otherOutputsText);

    const bool thisFirst = (order != QLatin1String("otherFirst"));
    const fsmdef::FsmDefinition &firstDef = thisFirst ? m_def : pr.def;
    const fsmtransduce::Outputs &firstOut = thisFirst ? thisOut : otherOut;
    const fsmdef::FsmDefinition &secondDef = thisFirst ? pr.def : m_def;
    const fsmtransduce::Outputs &secondOut = thisFirst ? otherOut : thisOut;

    fsmderiv::Derivation trace;
    const fsmtransduce::ComposeResult r =
        fsmtransduce::composeMealy(firstDef, firstOut, secondDef, secondOut, &trace);
    m_derivation = fsmderiv::toVariant(trace);
    emit derivationChanged();
    out[QStringLiteral("ok")] = r.ok;
    if (!r.ok)
        return out;
    out[QStringLiteral("kind")] = QStringLiteral("mealy");
    out[QStringLiteral("machine")] = toFormMap(r.def);
    out[QStringLiteral("outputsText")] = mealyOutputsToText(r.out, r.def);
    return out;
}

QString FsmViewModel::defaultTransducerOutputs(const QString &kind) const
{
    if (!m_machine.built())
        return QString();
    const fsmtransduce::Outputs blank;
    if (kind == QLatin1String("mealy"))
        return mealyOutputsToText(blank, m_def);
    return mooreOutputsToText(blank, m_def.states);
}

void FsmViewModel::setTransducerKind(const QString &kind)
{
    const QString k = (kind == QLatin1String("mealy")) ? QStringLiteral("mealy")
                                                       : QStringLiteral("moore");
    if (k == m_transducerKind)
        return;
    m_transducerKind = k;
    emit transducerKindChanged();   // the `kind` binding depends on this alone
    emit transducerChanged();        // the overlay maps / aggregate consumers also refresh
}

void FsmViewModel::setMooreOutputs(const QString &text)
{
    if (text == m_mooreOutputs)
        return;
    m_mooreOutputs = text;
    emit transducerChanged();
}

void FsmViewModel::setMealyOutputs(const QString &text)
{
    if (text == m_mealyOutputs)
        return;
    m_mealyOutputs = text;
    emit transducerChanged();
}

void FsmViewModel::setTransducerOverlay(bool on)
{
    if (on == m_transducerOverlay)
        return;
    m_transducerOverlay = on;
    emit transducerChanged();
}

QVariantMap FsmViewModel::transducerStateOutputs() const
{
    QVariantMap out;
    const fsmtransduce::Outputs o = parseOutputs(QStringLiteral("moore"), m_mooreOutputs);
    for (auto it = o.moore.cbegin(); it != o.moore.cend(); ++it)
        if (!it.value().isEmpty())
            out.insert(it.key(), it.value());
    return out;
}

QVariantMap FsmViewModel::transducerEdgeOutputs() const
{
    QVariantMap out;
    const fsmtransduce::Outputs o = parseOutputs(QStringLiteral("mealy"), m_mealyOutputs);
    for (auto from = o.mealy.cbegin(); from != o.mealy.cend(); ++from)
        for (auto sym = from.value().cbegin(); sym != from.value().cend(); ++sym)
            if (!sym.value().isEmpty())
                out.insert(from.key() + QChar(0x001F) + sym.key(), sym.value());
    return out;
}

QString FsmViewModel::runOutput() const
{
    // Only meaningful while a transducer overlay is in play: emit the output for
    // the prefix the transport has consumed so far (first m_cursor symbols).
    if (!m_machine.built() || !m_transducerOverlay)
        return QString();
    const fsmtransduce::Kind k =
        (m_transducerKind == QLatin1String("mealy")) ? fsmtransduce::Kind::Mealy
                                                      : fsmtransduce::Kind::Moore;
    const QString text = (k == fsmtransduce::Kind::Mealy) ? m_mealyOutputs : m_mooreOutputs;
    if (text.trimmed().isEmpty())
        return QString();
    const fsmtransduce::Outputs outs = parseOutputs(
        (k == fsmtransduce::Kind::Mealy) ? QStringLiteral("mealy") : QStringLiteral("moore"), text);
    const QStringList prefix = m_word.mid(0, m_cursor);
    const fsmtransduce::Trace tr = fsmtransduce::run(m_def, outs, k, prefix);
    return tr.output;
}

QVariantMap FsmViewModel::complementMachine() const
{
    if (!m_machine.built())
        return {};
    return toFormMap(fsmclosure::complement(m_def));
}

QVariantMap FsmViewModel::combineMachine(const QString &op, const QVariantMap &otherForm) const
{
    if (!m_machine.built())
        return {};
    fsmclosure::BinOp binOp = fsmclosure::BinOp::Union;
    if (op == QLatin1String("intersection"))
        binOp = fsmclosure::BinOp::Intersection;
    else if (op == QLatin1String("difference"))
        binOp = fsmclosure::BinOp::Difference;

    fsmdef::ParseResult r = fsmdef::parseDefinition(
        otherForm.value(QStringLiteral("symbols")).toString(),
        otherForm.value(QStringLiteral("states")).toString(),
        otherForm.value(QStringLiteral("transitions")).toString(),
        otherForm.value(QStringLiteral("initial")).toString(),
        otherForm.value(QStringLiteral("accept")).toString(),
        QString(),
        /*strict=*/false);

    return toFormMap(fsmclosure::combine(m_def, r.def, binOp));
}

QVariantMap FsmViewModel::reverseMachine() const
{
    if (!m_machine.built())
        return {};
    return toFormMap(fsmclosure::reverse(m_def));
}

QVariantMap FsmViewModel::starMachine() const
{
    if (!m_machine.built())
        return {};
    return toFormMap(fsmclosure::star(m_def));
}

QVariantMap FsmViewModel::concatMachine(const QVariantMap &otherForm) const
{
    if (!m_machine.built())
        return {};
    const fsmdef::ParseResult r = fsmdef::parseDefinition(
        otherForm.value(QStringLiteral("symbols")).toString(),
        otherForm.value(QStringLiteral("states")).toString(),
        otherForm.value(QStringLiteral("transitions")).toString(),
        otherForm.value(QStringLiteral("initial")).toString(),
        otherForm.value(QStringLiteral("accept")).toString(),
        QString(),
        /*strict=*/false);
    return toFormMap(fsmclosure::concat(m_def, r.def));
}

QVariantMap FsmViewModel::symmetricDifferenceProduct(const QVariantMap &otherForm) const
{
    if (!m_machine.built())
        return {};
    const fsmdef::ParseResult r = fsmdef::parseDefinition(
        otherForm.value(QStringLiteral("symbols")).toString(),
        otherForm.value(QStringLiteral("states")).toString(),
        otherForm.value(QStringLiteral("transitions")).toString(),
        otherForm.value(QStringLiteral("initial")).toString(),
        otherForm.value(QStringLiteral("accept")).toString(),
        QString(),
        /*strict=*/false);

    fsmderiv::Derivation trace;
    const fsmclosure::ProductWitness w = fsmclosure::symmetricDifference(m_def, r.def, &trace);

    QVariantMap out;
    out[QStringLiteral("machine")] = toFormMap(w.def);
    out[QStringLiteral("derivation")] = fsmderiv::toVariant(trace);
    out[QStringLiteral("equivalent")] = w.equivalent;
    out[QStringLiteral("word")] =
        w.word.isEmpty() ? QStringLiteral("ε") : w.word.join(QLatin1Char(' '));
    out[QStringLiteral("witness")] = w.witness;
    return out;
}

QVariantMap FsmViewModel::containmentProduct(const QVariantMap &otherForm) const
{
    if (!m_machine.built())
        return {};
    const fsmdef::ParseResult r = fsmdef::parseDefinition(
        otherForm.value(QStringLiteral("symbols")).toString(),
        otherForm.value(QStringLiteral("states")).toString(),
        otherForm.value(QStringLiteral("transitions")).toString(),
        otherForm.value(QStringLiteral("initial")).toString(),
        otherForm.value(QStringLiteral("accept")).toString(),
        QString(),
        /*strict=*/false);

    fsmderiv::Derivation trace;
    const fsmclosure::Containment c = fsmclosure::containment(m_def, r.def, &trace);

    QVariantMap out;
    out[QStringLiteral("machine")] = toFormMap(c.def);
    out[QStringLiteral("derivation")] = fsmderiv::toVariant(trace);
    out[QStringLiteral("contained")] = c.contained;
    out[QStringLiteral("word")] =
        c.word.isEmpty() ? QStringLiteral("ε") : c.word.join(QLatin1Char(' '));
    out[QStringLiteral("witness")] = c.witness;
    return out;
}

void FsmViewModel::setDerivation(const QVariantList &steps)
{
    m_derivation = steps;
    emit derivationChanged();
}

void FsmViewModel::clearDerivation()
{
    if (m_derivation.isEmpty())
        return;
    m_derivation.clear();
    emit derivationChanged();
}

void FsmViewModel::setStepInterval(int ms)
{
    ms = std::clamp(ms, 100, 3000);
    if (ms == m_stepInterval)
        return;
    m_stepInterval = ms;
    if (m_timer)
        m_timer->setInterval(ms);
    emit stepIntervalChanged();
}

void FsmViewModel::copyToClipboard(const QString &text) const
{
    if (QClipboard *cb = QGuiApplication::clipboard())
        cb->setText(text);
}

void FsmViewModel::appendLog(const QString &line)
{
    if (m_suppressLog) // silent during a seek replay, so scrubbing doesn't spam the log
        return;
    m_log += line + QLatin1Char('\n');
    // Tagged activity events ([build]/[save]/[load]/...) get the wall-clock date +
    // time on the next, indented line (e.g. "[2026-03-12] 10:24:15"), so the Activity
    // list is easy to navigate. Raw transition traces (no leading tag) are untouched.
    if (line.startsWith(QLatin1Char('[')))
        m_log += QStringLiteral("    %1\n")
                     .arg(QDateTime::currentDateTime().toString(
                         QStringLiteral("[yyyy-MM-dd] HH:mm:ss")));
    emit logChanged();
}

void FsmViewModel::restoreSavedDefinition()
{
    // Fall back to the "even number of 1s" example on first launch.
    QSettings s;
    m_savedSymbols = s.value(QStringLiteral("def/symbols"), QStringLiteral("0, 1")).toString();
    m_savedStates = s.value(QStringLiteral("def/states"), QStringLiteral("even, odd")).toString();
    m_savedTransitions = s.value(QStringLiteral("def/transitions"),
                                 QStringLiteral(
                                     "even, 0, even\neven, 1, odd\nodd, 0, odd\nodd, 1, even"))
                             .toString();
    m_savedInitial = s.value(QStringLiteral("def/initial"), QStringLiteral("even")).toString();
    m_savedAccept = s.value(QStringLiteral("def/accept"), QStringLiteral("even")).toString();
    m_savedActions = s.value(QStringLiteral("def/actions"), QString()).toString();
    m_savedStrict = s.value(QStringLiteral("def/strict"), false).toBool();
}

void FsmViewModel::persistDefinition(const QString &symbolsCsv,
                                     const QString &statesCsv,
                                     const QString &transitionsText,
                                     const QString &initial,
                                     const QString &acceptCsv,
                                     const QString &actionsText,
                                     bool strict)
{
    QSettings s;
    s.setValue(QStringLiteral("def/symbols"), symbolsCsv);
    s.setValue(QStringLiteral("def/states"), statesCsv);
    s.setValue(QStringLiteral("def/transitions"), transitionsText);
    s.setValue(QStringLiteral("def/initial"), initial);
    s.setValue(QStringLiteral("def/accept"), acceptCsv);
    s.setValue(QStringLiteral("def/actions"), actionsText);
    s.setValue(QStringLiteral("def/strict"), strict);
}

void FsmViewModel::build(const QString &symbolsCsv,
                         const QString &statesCsv,
                         const QString &transitionsText,
                         const QString &initial,
                         const QString &acceptCsv,
                         const QString &actionsText,
                         bool strict)
{
    stopRun();
    m_word.clear(); // a fresh definition has no loaded run
    m_typedWord.clear();
    m_cursor = 0;
    // Persist the raw definition so the form reloads on next launch.
    persistDefinition(symbolsCsv, statesCsv, transitionsText, initial, acceptCsv, actionsText,
                      strict);

    // Parse + validate (pure); publish the possibly-augmented definition either way.
    fsmdef::ParseResult r = fsmdef::parseDefinition(symbolsCsv,
                                                    statesCsv,
                                                    transitionsText,
                                                    initial,
                                                    acceptCsv,
                                                    actionsText,
                                                    strict);
    m_def = std::move(r.def);
    m_warnings = std::move(r.warnings);
    m_error = std::move(r.error);

    // Fan the located diagnostics out into the four per-field/severity line lists
    // the editors' LineHighlighters bind to, plus the per-line message maps the
    // hover tooltips read.
    m_txErrorLines.clear();
    m_txWarningLines.clear();
    m_actErrorLines.clear();
    m_actWarningLines.clear();
    m_txMessages.clear();
    m_actMessages.clear();
    for (const fsmdef::Diagnostic &d : r.diagnostics) {
        if (d.field == QLatin1String("transitions")) {
            (d.error ? m_txErrorLines : m_txWarningLines).append(d.line);
            m_txMessages[d.line].append(d.message);
        } else if (d.field == QLatin1String("actions")) {
            (d.error ? m_actErrorLines : m_actWarningLines).append(d.line);
            m_actMessages[d.line].append(d.message);
        }
    }

    emit definitionChanged();

    if (!m_error.isEmpty()) {
        appendLog(QStringLiteral("[build] error: %1").arg(m_error));
        m_machine.clear();
        emit runChanged();
        return;
    }
    for (const QString &w : std::as_const(m_warnings))
        appendLog(QStringLiteral("[build] warning: %1").arg(w));

    m_machine.build(m_def);
    appendLog(QStringLiteral("[build] %1 (%2 states, %3 symbols, %4 transitions; start = %5)")
                  .arg(m_def.deterministic ? QStringLiteral("DFA") : QStringLiteral("NFA"))
                  .arg(m_def.states.size())
                  .arg(m_def.symbols.size())
                  .arg(m_def.tr.size())
                  .arg(m_def.initial));
    emit runChanged();
}

QString FsmViewModel::transitionMessageAt(int line) const
{
    return m_txMessages.value(line).join(QLatin1Char('\n'));
}

QString FsmViewModel::actionMessageAt(int line) const
{
    return m_actMessages.value(line).join(QLatin1Char('\n'));
}

void FsmViewModel::step(const QString &symbol)
{
    pause(); // a manual single-step halts any running animation
    // Stepping the next symbol of the loaded run just advances through it, so a
    // manual walk along a loaded/typed word keeps the whole sequence (and its
    // "step k / N" count) intact rather than collapsing it to a single step.
    if (m_cursor < m_word.size() && m_word.at(m_cursor) == symbol) {
        advance();
        return;
    }
    // Otherwise this diverges from (or extends past) the loaded word: keep the
    // steps up to the cursor, then append this symbol as the new continuation, so
    // the hand-built path is still a proper playback sequence.
    if (m_cursor < m_word.size())
        m_word = m_word.mid(0, m_cursor);
    m_word.append(symbol);
    m_cursor = m_word.size();
    doStep(symbol); // apply + animate (emits runChanged with the new cursor)
}

void FsmViewModel::doStep(const QString &symbol)
{
    if (!m_machine.built())
        return;
    const bool fired = m_machine.step(symbol);
    emit runChanged();
    if (fired)
        emit stepped();
}

// Consume the next symbol of the loaded word (animated: fires `stepped` so the
// view slides the token along the edge). Used by stepForward() and the play timer.
void FsmViewModel::advance()
{
    if (!m_machine.built() || m_cursor >= m_word.size())
        return;
    const QString sym = m_word.at(m_cursor);
    ++m_cursor;
    doStep(sym); // emits runChanged (reads the new cursor) + stepped
}

// Silent, deterministic replay to `pos` symbols consumed: reset the machine and
// re-apply the first `pos` tokens with logging suppressed, so seeking/scrubbing
// jumps without animation or log spam. The trace (path) rebuilds to match.
void FsmViewModel::applyCursor(int pos)
{
    if (!m_machine.built())
        return;
    pos = std::clamp(pos, 0, static_cast<int>(m_word.size()));
    m_suppressLog = true;
    m_machine.reset();
    for (int k = 0; k < pos; ++k)
        m_machine.step(m_word.at(k));
    m_suppressLog = false;
    m_cursor = pos;
    emit runChanged();
}

void FsmViewModel::loadWord(const QString &word)
{
    pause();
    // Tokenise by whitespace and commas, so multi-character symbols are supported
    // ("coin push" or "1,0,1").
    static const QRegularExpression sep(QStringLiteral("[\\s,]+"));
    m_word = word.split(sep, Qt::SkipEmptyParts);
    m_typedWord = m_word; // the textbox word is the anchor Restart returns to
    m_cursor = 0;
    if (m_machine.built())
        applyCursor(0); // rewind to the start (silent)
    else
        emit runChanged();
}

void FsmViewModel::runWord(const QString &word)
{
    if (!m_machine.built())
        return;
    loadWord(word);
    if (m_word.isEmpty())
        return;
    appendLog(QStringLiteral("[run] %1").arg(m_word.join(' ')));
    play();
}

void FsmViewModel::seek(int pos)
{
    pause();
    applyCursor(pos);
}

void FsmViewModel::stepForward()
{
    pause();
    advance();
}

void FsmViewModel::stepBack()
{
    pause();
    if (m_cursor > 0)
        applyCursor(m_cursor - 1);
}

void FsmViewModel::restart()
{
    pause();
    m_word = m_typedWord; // discard any manual-step divergence; back to the typed word
    applyCursor(0);       // reset machine + rewind; runLen now = typed-word length
}

void FsmViewModel::play()
{
    if (!m_machine.built() || m_word.isEmpty())
        return;
    if (m_cursor >= m_word.size()) { // at the end -> replay the typed word from the start
        m_word = m_typedWord;
        applyCursor(0);
    }
    m_timer->start();
    emit runChanged();
}

void FsmViewModel::pause()
{
    if (m_timer && m_timer->isActive()) {
        m_timer->stop();
        emit runChanged();
    }
}

void FsmViewModel::reset()
{
    pause();
    m_word = m_typedWord; // like restart(): drop manual divergence, back to the typed word
    m_machine.reset();    // logs "[reset] -> X" when built
    m_cursor = 0;         // rewind the transport (keeps the typed word)
    emit runChanged();
}

// Legacy name kept for callers (build/clearAll): halt any auto-play.
void FsmViewModel::stopRun()
{
    pause();
}

bool FsmViewModel::saveToFile(const QUrl &fileUrl, const QVariantMap &data)
{
    const bool ok = fsmstore::saveJson(fileUrl, data);
    appendLog(ok ? QStringLiteral("[save] wrote %1").arg(fsmstore::localPath(fileUrl))
                 : QStringLiteral("[save] cannot open %1").arg(fsmstore::localPath(fileUrl)));
    return ok;
}

QVariantMap FsmViewModel::loadFromFile(const QUrl &fileUrl)
{
    QString error;
    const QVariantMap map = fsmstore::loadJson(fileUrl, &error);
    if (!error.isEmpty()) {
        appendLog(QStringLiteral("[load] %1").arg(error));
        return {};
    }
    appendLog(QStringLiteral("[load] read %1").arg(fsmstore::localPath(fileUrl)));
    return map;
}

QString FsmViewModel::exportCpp(bool asEnum) const
{
    return fsmcodecs::exportCpp(
        m_def, asEnum ? fsmcodecs::CppIdentity::Enum : fsmcodecs::CppIdentity::String);
}

QString FsmViewModel::exportDot() const
{
    return fsmcodecs::exportDot(m_def);
}

QString FsmViewModel::exportJflap() const
{
    return fsmcodecs::exportJflap(m_def);
}

QString FsmViewModel::exportTikz() const
{
    return fsmcodecs::exportTikz(m_def);
}

bool FsmViewModel::exportHandoutPdf(const QUrl &fileUrl, const QString &title,
                                    const QString &diagramPngPath, bool includeAnalysis)
{
    const QString out = fsmstore::localPath(fileUrl);
    const QString html = fsmhandout::buildHtml(m_def, title, includeAnalysis);
    const bool ok = fsmhandout::writePdf(html, diagramPngPath, out);
    appendLog(ok ? QStringLiteral("[export] wrote handout %1").arg(out)
                 : QStringLiteral("[export] handout PDF failed: %1").arg(out));
    return ok;
}

QString FsmViewModel::tempFilePath(const QString &suffix) const
{
    const QString name = QStringLiteral("fsmstudio_%1.%2")
                             .arg(QUuid::createUuid().toString(QUuid::Id128), suffix);
    return QDir(QDir::tempPath()).filePath(name);
}

bool FsmViewModel::saveTextToFile(const QUrl &fileUrl, const QString &text)
{
    const bool ok = fsmstore::saveText(fileUrl, text);
    appendLog(ok ? QStringLiteral("[export] wrote %1").arg(fsmstore::localPath(fileUrl))
                 : QStringLiteral("[export] cannot open %1").arg(fsmstore::localPath(fileUrl)));
    return ok;
}

QString FsmViewModel::readTextFromFile(const QUrl &fileUrl)
{
    bool ok = false;
    const QString text = fsmstore::loadText(fileUrl, &ok);
    if (!ok)
        appendLog(QStringLiteral("[import] cannot open %1").arg(fsmstore::localPath(fileUrl)));
    return text;
}

QVariantMap FsmViewModel::importCpp(const QString &code) const
{
    return fsmcodecs::importCpp(code);
}

QVariantMap FsmViewModel::importDot(const QString &code) const
{
    return fsmcodecs::importDot(code);
}

QVariantMap FsmViewModel::importJflap(const QString &xml) const
{
    return fsmcodecs::importJflap(xml);
}

void FsmViewModel::clearAll()
{
    stopRun();
    m_word.clear();
    m_typedWord.clear();
    m_cursor = 0;
    m_def = fsmdef::FsmDefinition{};
    m_error.clear();
    m_warnings.clear();
    m_machine.clear();
    m_log.clear();
    emit definitionChanged();
    emit logChanged();
    emit runChanged();
}
