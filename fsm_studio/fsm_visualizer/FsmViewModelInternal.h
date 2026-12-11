#pragma once

// File-local helpers shared by the FsmViewModel translation units
// (FsmViewModel.cpp + FsmViewModel_transforms/_transduce/_io.cpp). These were
// static helpers in a single FsmViewModel.cpp; they are `inline` here so every
// unit can use them without an ODR clash. Not part of the public class API.

#include <QLatin1Char>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include "CoreBridge.h"
#include "FsmDefinition.h"
#include "FsmEquiv.h"

// A built fsmdef::FsmDefinition as the form field-map the view loads back into the
// editor (the same shape as openDefinition / a Knowledge example's `def`).
inline QVariantMap toFormMap(const fsmdef::FsmDefinition &d)
{
    QStringList trLines;
    trLines.reserve(static_cast<int>(d.tr.size()));
    for (const fsmdef::Transition &t : d.tr)
        trLines << QStringLiteral("%1, %2, %3")
                       .arg(QString::fromStdString(t.from),
                            QString::fromStdString(t.sym),
                            QString::fromStdString(t.to));

    QVariantMap out;
    out[QStringLiteral("symbols")] = fsmbridge::toQ(d.symbols).join(QStringLiteral(", "));
    out[QStringLiteral("states")] = fsmbridge::toQ(d.states).join(QStringLiteral(", "));
    out[QStringLiteral("transitions")] = trLines.join(QLatin1Char('\n'));
    out[QStringLiteral("initial")] = fsmbridge::toQ(d.initial);
    out[QStringLiteral("accept")] = fsmbridge::toQ(d.accept).join(QStringLiteral(", "));
    return out;
}

// A fsmequiv result as the QVariant map the Compare / Practice panels read:
// { known, equal, hasCounterexample, counterexample ("ε" for the empty word),
// acceptedByThis }. `acceptedByThis` is true when the distinguishing word is in
// L(a) but not L(b) — i.e. the current machine (always passed as `a`) accepts it.
inline QVariantMap equivResultMap(const fsmdef::FsmDefinition &a, const fsmdef::FsmDefinition &b)
{
    const fsmequiv::Result res = fsmequiv::equivalent(a, b);
    QVariantMap out;
    out[QStringLiteral("known")] = res.known;
    out[QStringLiteral("equal")] = res.equal;
    out[QStringLiteral("hasCounterexample")] = res.known && !res.equal;
    out[QStringLiteral("counterexample")] =
        res.counterexample.empty() ? QStringLiteral("ε")
                                   : fsmbridge::toQ(res.counterexample).join(QLatin1Char(' '));
    out[QStringLiteral("acceptedByThis")] = res.acceptedByA;
    return out;
}
