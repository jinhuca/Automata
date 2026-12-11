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

// Transducers (Moore/Mealy) and the closure/regular-operation machines (complement, union/intersection, reverse, star, concat, product constructions).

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
                o.moore[lhs.toStdString()] = rhs.toStdString();
        } else {
            const QStringList parts = lhs.split(sep, Qt::SkipEmptyParts);
            if (parts.size() >= 2)
                o.mealy[parts[0].toStdString()][parts[1].toStdString()] = rhs.toStdString();
        }
    }
    return o;
}

QString mooreOutputsToText(const fsmtransduce::Outputs &o, const QStringList &states)
{
    QStringList lines;
    for (const QString &s : states)
        lines << QStringLiteral("%1 : %2").arg(s, fsmbridge::mapValue(o.moore, s));
    return lines.join(QLatin1Char('\n'));
}

QString mealyOutputsToText(const fsmtransduce::Outputs &o, const fsmdef::FsmDefinition &def)
{
    QStringList lines;
    for (const fsmdef::Transition &t : def.tr) {
        const QString from = QString::fromStdString(t.from);
        const QString sym = QString::fromStdString(t.sym);
        lines << QStringLiteral("%1, %2 : %3")
                     .arg(from, sym, fsmbridge::toQ(fsmtransduce::mealyOut(o, t.from, t.sym)));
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

    const fsmtransduce::Trace tr = fsmtransduce::run(m_def, outs, k, fsmbridge::toStd(tokens));
    out[QStringLiteral("ok")] = tr.ok;
    out[QStringLiteral("output")] = fsmbridge::toQ(tr.output);
    out[QStringLiteral("states")] = fsmbridge::toQ(tr.states);
    out[QStringLiteral("inputs")] = fsmbridge::toQ(tr.inputs);
    out[QStringLiteral("outputs")] = fsmbridge::toQ(tr.outputs);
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
        out[QStringLiteral("outputsText")] = mooreOutputsToText(r.out, fsmbridge::toQ(r.def.states));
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
                                             : mooreOutputsToText(r.out, fsmbridge::toQ(r.def.states));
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
    const fsmdef::ParseResult pr = fsmbridge::parseDefinition(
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
        r.counterexample.empty() ? QStringLiteral("λ")
                                 : fsmbridge::toQ(r.counterexample).join(QLatin1Char(' '));
    out[QStringLiteral("outThis")] = r.outA.empty() ? QStringLiteral("λ") : fsmbridge::toQ(r.outA);
    out[QStringLiteral("outOther")] = r.outB.empty() ? QStringLiteral("λ") : fsmbridge::toQ(r.outB);
    out[QStringLiteral("reason")] = fsmbridge::toQ(r.reason);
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

    const fsmdef::ParseResult pr = fsmbridge::parseDefinition(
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
    return mooreOutputsToText(blank, fsmbridge::toQ(m_def.states));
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
        if (!it->second.empty())
            out.insert(fsmbridge::toQ(it->first), fsmbridge::toQ(it->second));
    return out;
}

QVariantMap FsmViewModel::transducerEdgeOutputs() const
{
    QVariantMap out;
    const fsmtransduce::Outputs o = parseOutputs(QStringLiteral("mealy"), m_mealyOutputs);
    for (auto from = o.mealy.cbegin(); from != o.mealy.cend(); ++from)
        for (auto sym = from->second.cbegin(); sym != from->second.cend(); ++sym)
            if (!sym->second.empty())
                out.insert(fsmbridge::toQ(from->first) + QChar(0x001F) + fsmbridge::toQ(sym->first),
                           fsmbridge::toQ(sym->second));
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
    const fsmtransduce::Trace tr = fsmtransduce::run(m_def, outs, k, fsmbridge::toStd(prefix));
    return fsmbridge::toQ(tr.output);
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

    fsmdef::ParseResult r = fsmbridge::parseDefinition(
        otherForm.value(QStringLiteral("symbols")).toString(),
        otherForm.value(QStringLiteral("states")).toString(),
        otherForm.value(QStringLiteral("transitions")).toString(),
        otherForm.value(QStringLiteral("initial")).toString(),
        otherForm.value(QStringLiteral("accept")).toString(),
        QString(),
        /*strict=*/false);

    fsmderiv::Derivation trace;
    const fsmdef::FsmDefinition prod = fsmclosure::combine(m_def, r.def, binOp, &trace);
    QVariantMap out;
    out[QStringLiteral("machine")] = toFormMap(prod);
    out[QStringLiteral("derivation")] = fsmderiv::toVariant(trace);
    return out;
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
    const fsmdef::ParseResult r = fsmbridge::parseDefinition(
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
    const fsmdef::ParseResult r = fsmbridge::parseDefinition(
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
        w.word.empty() ? QStringLiteral("ε") : fsmbridge::toQ(w.word).join(QLatin1Char(' '));
    out[QStringLiteral("witness")] = fsmbridge::toQ(w.witness);
    return out;
}

QVariantMap FsmViewModel::containmentProduct(const QVariantMap &otherForm) const
{
    if (!m_machine.built())
        return {};
    const fsmdef::ParseResult r = fsmbridge::parseDefinition(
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
        c.word.empty() ? QStringLiteral("ε") : fsmbridge::toQ(c.word).join(QLatin1Char(' '));
    out[QStringLiteral("witness")] = fsmbridge::toQ(c.witness);
    return out;
}
