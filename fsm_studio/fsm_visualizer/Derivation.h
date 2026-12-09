#pragma once

#include <QLatin1Char>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

#include <vector>

// A *derivation*: the step-by-step trace an algorithm records while it runs, so
// the UI can narrate it and highlight the canvas round by round. It is the shared
// scaffold behind every teaching transform (minimization now; NFA→DFA and
// regex↔FSM next) — a pure, QObject-free value type that each transform fills via
// an optional out-param and the view-model exposes to QML through toVariant().
//
// One Step is a titled block of Markdown narration plus two optional visuals: a
// small table (columns + rows) and a set of equivalence-class groups to tint on
// the graph. Content only; no logic.
namespace fsmderiv {

struct Step {
    QString title;              // short heading, e.g. "Refinement round 2"
    QString detail;             // Markdown narration (rendered like a Knowledge article)
    QStringList columns;        // optional table header; empty => no table
    QList<QStringList> rows;    // table rows, each aligned to `columns`
    // Equivalence-class groups (lists of ORIGINAL state names) to colour on the
    // canvas for this step; the panel assigns a colour per group index.
    QList<QStringList> classes;
    // Edges to pulse this step; each entry is a { from, symbol, to } map.
    QVariantList edges;
};

using Derivation = std::vector<Step>;

inline QVariantMap stepToVariant(const Step &s)
{
    QVariantMap m;
    m[QStringLiteral("title")] = s.title;
    m[QStringLiteral("detail")] = s.detail;
    m[QStringLiteral("columns")] = s.columns;
    QVariantList rows;
    rows.reserve(static_cast<int>(s.rows.size()));
    for (const QStringList &r : s.rows)
        rows.push_back(r);          // QStringList -> QVariant (a JS array in QML)
    m[QStringLiteral("rows")] = rows;
    QVariantList classes;
    classes.reserve(static_cast<int>(s.classes.size()));
    for (const QStringList &c : s.classes)
        classes.push_back(c);
    m[QStringLiteral("classes")] = classes;
    m[QStringLiteral("edges")] = s.edges;
    return m;
}

// The whole derivation as a QML model: a list of step maps.
inline QVariantList toVariant(const Derivation &d)
{
    QVariantList out;
    out.reserve(static_cast<int>(d.size()));
    for (const Step &s : d)
        out.push_back(stepToVariant(s));
    return out;
}

}  // namespace fsmderiv
