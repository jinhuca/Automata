#include "FsmDefinition.h"

#include <QChar>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QVariantMap>

#include <utility>

namespace fsmdef {

const QString kEpsilon = QStringLiteral("ε");

bool isEpsilon(const QString &sym)
{
    const QString t = sym.trimmed();
    if (t == kEpsilon || t == QStringLiteral("λ"))
        return true;
    const QString low = t.toLower();
    return low == QStringLiteral("eps") || low == QStringLiteral("epsilon")
           || low == QStringLiteral("lambda");
}

QStringList splitCsv(const QString &s)
{
    QStringList out;
    static const QRegularExpression sep(QStringLiteral("[,\\n]")); // comma or newline
    for (const QString &part : s.split(sep, Qt::SkipEmptyParts)) {
        const QString t = part.trimmed();
        if (!t.isEmpty())
            out << t;
    }
    return out;
}

ParseResult parseDefinition(const QString &symbolsCsv,
                            const QString &statesCsv,
                            const QString &transitionsText,
                            const QString &initial,
                            const QString &acceptCsv,
                            const QString &actionsText,
                            bool strict)
{
    ParseResult r;
    FsmDefinition &def = r.def;
    QStringList &warnings = r.warnings;

    // In strict mode the forgiving repairs below are rejected instead of applied:
    // reject() records the issue AND counts it so the build is blocked; note()
    // only records it. Both always append to `warnings` so the detail list shows
    // every item. nondeterminism/ε-moves never call reject() (a valid NFA builds
    // in either mode). The optional (field, line) locator attaches a per-line
    // diagnostic for the line-oriented fields so the editor can underline the line
    // (reject → error/red, note → warning/amber).
    int strictErrors = 0;
    auto reject = [&](const QString &msg, const QString &field = QString(), int line = -1) {
        warnings << msg;
        ++strictErrors;
        if (!field.isEmpty() && line >= 0)
            r.diagnostics.push_back({field, line, /*error=*/true, msg});
    };
    auto note = [&](const QString &msg, const QString &field = QString(), int line = -1) {
        warnings << msg;
        if (!field.isEmpty() && line >= 0)
            r.diagnostics.push_back({field, line, /*error=*/false, msg});
    };
    const QString kTransitions = QStringLiteral("transitions");
    const QString kActions = QStringLiteral("actions");

    def.initial = initial.trimmed();

    // Declared states / symbols, de-duplicated (duplicates: strict error, else a
    // non-fatal warning). The duplicate is dropped from the set in both modes so
    // the definition stays clean.
    auto dedup = [&](const QStringList &in, const QString &kind) {
        QStringList out;
        for (const QString &v : in) {
            if (out.contains(v)) {
                const QString msg = QStringLiteral("duplicate %1 \"%2\" ignored").arg(kind, v);
                if (strict)
                    reject(msg);
                else
                    note(msg);
            } else {
                out << v;
            }
        }
        return out;
    };
    def.states = dedup(splitCsv(statesCsv), QStringLiteral("state"));
    def.symbols = dedup(splitCsv(symbolsCsv), QStringLiteral("symbol"));
    def.accept = dedup(splitCsv(acceptCsv), QStringLiteral("accept state"));

    // Parse transition triples: "from, sym, to" separated by ';' or newlines.
    // Malformed lines are skipped with a warning; undeclared states/symbols are
    // inferred (with a warning). A symbol spelled ε/eps/λ/... is an ε-move: it is
    // normalised to kEpsilon and kept out of Σ. All distinct (from, symbol, to)
    // triples are kept — several targets for one (from, symbol) is the NFA's
    // nondeterminism, reported as an informational note rather than collapsed.
    QSet<QString> seenTriple;        // exact "from\x1Fsym\x1Fto" triples, for dedup
    QHash<QString, int> targetCount; // "from\x1Fsym" -> number of distinct targets
    // Iterate line-by-line (keeping empty lines) so each issue retains its 0-based
    // line number for the editor underline; a line may still hold several
    // ';'-separated triples, all attributed to that line.
    const QStringList txLines = transitionsText.split(QLatin1Char('\n'));
    for (int lineNo = 0; lineNo < txLines.size(); ++lineNo) {
        for (const QString &rawTriple : txLines.at(lineNo).split(QLatin1Char(';'))) {
            if (rawTriple.trimmed().isEmpty())
                continue;
            const QStringList p = rawTriple.split(',');
            if (p.size() != 3) {
                const QString msg =
                    QStringLiteral("malformed transition \"%1\" (need: from, symbol, to) — skipped")
                        .arg(rawTriple.trimmed());
                if (strict)
                    reject(msg, kTransitions, lineNo);
                else
                    note(msg, kTransitions, lineNo);
                continue;
            }
            const QString from = p[0].trimmed(), to = p[2].trimmed();
            QString sym = p[1].trimmed();
            if (from.isEmpty() || sym.isEmpty() || to.isEmpty()) {
                const QString msg = QStringLiteral("transition \"%1\" has an empty field — skipped")
                                        .arg(rawTriple.trimmed());
                if (strict)
                    reject(msg, kTransitions, lineNo);
                else
                    note(msg, kTransitions, lineNo);
                continue;
            }
            const bool eps = isEpsilon(sym);
            if (eps)
                sym = kEpsilon;
            // Undeclared names: strict rejects the whole transition (and adds
            // nothing), permissive infers the missing state/symbol. `undeclared`
            // accumulates so a single bad line reports every missing name before
            // it is dropped.
            bool undeclared = false;
            if (!def.states.contains(from)) {
                if (strict) {
                    reject(QStringLiteral("state \"%1\" (from a transition) is not declared")
                               .arg(from),
                           kTransitions, lineNo);
                    undeclared = true;
                } else {
                    note(QStringLiteral("state \"%1\" (from a transition) was not declared — added")
                             .arg(from),
                         kTransitions, lineNo);
                    def.states << from;
                }
            }
            if (!def.states.contains(to)) {
                if (strict) {
                    reject(QStringLiteral("state \"%1\" (from a transition) is not declared").arg(to),
                           kTransitions, lineNo);
                    undeclared = true;
                } else {
                    note(QStringLiteral("state \"%1\" (from a transition) was not declared — added")
                             .arg(to),
                         kTransitions, lineNo);
                    def.states << to;
                }
            }
            // ε is not an input symbol, so it never joins Σ.
            if (!eps && !def.symbols.contains(sym)) {
                if (strict) {
                    reject(QStringLiteral("symbol \"%1\" (from a transition) is not declared")
                               .arg(sym),
                           kTransitions, lineNo);
                    undeclared = true;
                } else {
                    note(QStringLiteral("symbol \"%1\" (from a transition) was not declared — added")
                             .arg(sym),
                         kTransitions, lineNo);
                    def.symbols << sym;
                }
            }
            if (undeclared)
                continue;  // strict: reject this transition; record nothing for it

            const QString triple = from + QChar(0x1F) + sym + QChar(0x1F) + to;
            if (seenTriple.contains(triple)) {
                const QString msg = QStringLiteral("duplicate transition (%1, %2, %3) ignored")
                                        .arg(from, sym, to);
                if (strict)
                    reject(msg, kTransitions, lineNo);
                else
                    note(msg, kTransitions, lineNo);
                continue;
            }
            seenTriple.insert(triple);

            const QString key = from + QChar(0x1F) + sym;
            const int n = targetCount.value(key, 0) + 1;
            targetCount.insert(key, n);
            if (eps || n > 1)
                def.deterministic = false;
            if (n == 2)
                note(QStringLiteral("nondeterministic: (%1, %2) has multiple targets")
                         .arg(from, sym),
                     kTransitions, lineNo);

            QVariantMap m;
            m["from"] = from;
            m["symbol"] = sym;
            m["to"] = to;
            def.tr.push_back({from.toStdString(), sym.toStdString(), to.toStdString()});
            def.transitions.push_back(m);
        }
    }

    // Accept states must be known; drop unknown ones (strict error, else warning).
    {
        QStringList kept;
        for (const QString &a : std::as_const(def.accept)) {
            if (def.states.contains(a)) {
                kept << a;
            } else {
                const QString msg =
                    QStringLiteral("accept state \"%1\" is not a state — ignored").arg(a);
                if (strict)
                    reject(msg);
                else
                    note(msg);
            }
        }
        def.accept = kept;
    }

    // Per-state entry/exit actions: one "state : entry : exit" line each (split on
    // the first two colons; either action may be blank). Parsed after the state
    // set is final so unknown-state actions can be rejected.
    const QStringList actLines = actionsText.split(QLatin1Char('\n'));
    for (int lineNo = 0; lineNo < actLines.size(); ++lineNo) {
        const QString &rawLine = actLines.at(lineNo);
        if (rawLine.trimmed().isEmpty())
            continue;
        const int c1 = rawLine.indexOf(QLatin1Char(':'));
        if (c1 < 0) {
            const QString msg =
                QStringLiteral("malformed action \"%1\" (need: state : entry : exit) — skipped")
                    .arg(rawLine.trimmed());
            if (strict)
                reject(msg, kActions, lineNo);
            else
                note(msg, kActions, lineNo);
            continue;
        }
        const QString state = rawLine.left(c1).trimmed();
        const QString rest = rawLine.mid(c1 + 1);
        const int c2 = rest.indexOf(QLatin1Char(':'));
        const QString entryTxt = (c2 < 0 ? rest : rest.left(c2)).trimmed();
        const QString exitTxt = (c2 < 0 ? QString() : rest.mid(c2 + 1)).trimmed();
        if (state.isEmpty())
            continue;
        if (!def.states.contains(state)) {
            const QString msg =
                QStringLiteral("action for state \"%1\" which is not a state — ignored").arg(state);
            if (strict)
                reject(msg, kActions, lineNo);
            else
                note(msg, kActions, lineNo);
            continue;
        }
        if (!entryTxt.isEmpty()) {
            if (def.entry.contains(state)) {
                const QString msg =
                    QStringLiteral("entry action for state \"%1\" redefined — last action wins")
                        .arg(state);
                if (strict)
                    reject(msg, kActions, lineNo);
                else
                    note(msg, kActions, lineNo);
            }
            def.entry[state] = entryTxt;
            def.entryActions[state] = entryTxt;
        }
        if (!exitTxt.isEmpty()) {
            if (def.exit.contains(state)) {
                const QString msg =
                    QStringLiteral("exit action for state \"%1\" redefined — last action wins")
                        .arg(state);
                if (strict)
                    reject(msg, kActions, lineNo);
                else
                    note(msg, kActions, lineNo);
            }
            def.exit[state] = exitTxt;
            def.exitActions[state] = exitTxt;
        }
    }

    // Fatal errors (these block the build). A genuine structural problem (no
    // states / no or bad initial) takes precedence over the strict summary; both
    // block the build, and the strict items are all listed in `warnings` anyway.
    if (def.states.isEmpty())
        r.error = QStringLiteral("No states defined.");
    else if (def.initial.isEmpty())
        r.error = QStringLiteral("No initial state.");
    else if (!def.states.contains(def.initial))
        r.error = QStringLiteral("Initial state \"%1\" is not a state.").arg(def.initial);
    else if (strict && strictErrors > 0)
        r.error = QStringLiteral("Strict validation: %1 issue(s) must be fixed before building "
                                 "(see warnings).")
                      .arg(strictErrors);

    return r;
}

} // namespace fsmdef
