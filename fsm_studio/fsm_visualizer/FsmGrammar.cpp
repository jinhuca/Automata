#include "FsmGrammar.h"

#include <QLatin1Char>
#include <QMap>
#include <QRegularExpression>
#include <QSet>

namespace fsmgrammar {
namespace {

const QString kDead = QString::fromUtf8("∅");   // "no production" marker (dead nonterminal)

// One { from, symbol, to } edge as the map the derivation panel pulses.
QVariant edgeVar(const QString &from, const QString &sym, const QString &to)
{
    QVariantMap m;
    m[QStringLiteral("from")] = from;
    m[QStringLiteral("symbol")] = sym;
    m[QStringLiteral("to")] = to;
    return m;
}

// Normalise the accepted arrow spellings to a single "->" so the splitter is simple.
QString normaliseArrows(QString s)
{
    s.replace(QString::fromUtf8("→"), QStringLiteral("->"));
    s.replace(QStringLiteral("::="), QStringLiteral("->"));
    return s;
}

}  // namespace

fsmdef::FsmDefinition toNfa(const QString &grammarText, QString *error, fsmderiv::Derivation *trace)
{
    auto fail = [&](const QString &m) -> fsmdef::FsmDefinition {
        if (error)
            *error = m;
        return {};
    };

    // ---- 1. split into production lines; merge alternatives by left-hand side ----
    QStringList lhsOrder;                 // nonterminals in first-seen order (first = start)
    QMap<QString, QStringList> altsByLhs; // LHS -> its alternatives (across all its lines)
    QMap<QString, int> lineByLhs;         // LHS -> first line (for error messages)

    static const QRegularExpression wsRe(QStringLiteral("\\s"));
    static const QRegularExpression wsSplit(QStringLiteral("\\s+"));

    const QStringList rawLines = grammarText.split(QLatin1Char('\n'));
    for (int i = 0; i < rawLines.size(); ++i) {
        QString line = rawLines.at(i).trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')) || line.startsWith(QStringLiteral("//")))
            continue;
        line = normaliseArrows(line);
        const int arrow = line.indexOf(QStringLiteral("->"));
        if (arrow < 0)
            return fail(QStringLiteral("line %1: missing an arrow — write  A -> a B | ε").arg(i + 1));
        const QString lhs = line.left(arrow).trimmed();
        const QString rhs = line.mid(arrow + 2).trimmed();
        if (lhs.isEmpty())
            return fail(QStringLiteral("line %1: the left-hand side (a nonterminal) is missing").arg(i + 1));
        if (lhs.contains(wsRe))
            return fail(QStringLiteral("line %1: the left-hand side must be a single nonterminal, got \"%2\"")
                            .arg(i + 1).arg(lhs));
        if (!altsByLhs.contains(lhs)) {
            lhsOrder << lhs;
            lineByLhs[lhs] = i + 1;
        }
        // Keep empty alternatives (they denote ε); trim each.
        const QStringList parts = rhs.split(QLatin1Char('|'));
        for (const QString &p : parts)
            altsByLhs[lhs] << p.trimmed();
    }
    if (lhsOrder.isEmpty())
        return fail(QStringLiteral("empty grammar — add a production such as  S -> a S | ε"));

    const QString startSym = lhsOrder.first();
    QSet<QString> nonterminals(lhsOrder.begin(), lhsOrder.end());

    // ---- 2. build the ε-NFA ----
    fsmdef::FsmDefinition def;
    QSet<QString> stateSet, acceptSet, symSet;
    int freshCounter = 0;

    auto addState = [&](const QString &s) {
        if (!stateSet.contains(s)) {
            stateSet.insert(s);
            def.states << s;
        }
    };
    auto addSym = [&](const QString &a, const QString &sym, const QString &b) {
        def.tr.push_back({a.toStdString(), sym.toStdString(), b.toStdString()});
        if (!symSet.contains(sym)) {
            symSet.insert(sym);
            def.symbols << sym;
        }
    };
    auto addEps = [&](const QString &a, const QString &b) {
        def.tr.push_back({a.toStdString(), fsmdef::kEpsilon.toStdString(), b.toStdString()});
    };

    for (const QString &nt : lhsOrder)   // every nonterminal is a state (start first)
        addState(nt);

    QString finalState;                  // materialised lazily for terminal-only endings
    auto finalName = [&]() -> QString {
        if (!finalState.isEmpty())
            return finalState;
        finalState = QStringLiteral("ACCEPT");
        while (nonterminals.contains(finalState) || stateSet.contains(finalState))
            finalState += QLatin1Char('_');
        addState(finalState);
        acceptSet.insert(finalState);
        return finalState;
    };
    auto freshMid = [&]() -> QString {
        QString name;
        do {
            name = QStringLiteral("_g%1").arg(freshCounter++);
        } while (nonterminals.contains(name) || stateSet.contains(name));
        addState(name);
        return name;
    };

    QMap<QString, QVariantList> edgesByLhs;   // for the derivation highlight

    for (const QString &lhs : lhsOrder) {
        for (const QString &alt : altsByLhs.value(lhs)) {
            // ε / empty alternative → this nonterminal is accepting.
            if (alt.isEmpty() || fsmdef::isEpsilon(alt)) {
                acceptSet.insert(lhs);
                continue;
            }
            if (alt == kDead)   // explicit "no production"
                continue;

            // Tokenise; ε tokens inside a sequence consume nothing, so drop them.
            const QStringList toks = alt.split(wsSplit, Qt::SkipEmptyParts);
            QStringList seq;
            for (const QString &t : toks)
                if (!fsmdef::isEpsilon(t))
                    seq << t;
            if (seq.isEmpty()) {
                acceptSet.insert(lhs);
                continue;
            }

            // At most one nonterminal, and only as the final token (right-linear).
            QString tail;
            for (int k = 0; k < seq.size(); ++k) {
                if (nonterminals.contains(seq.at(k))) {
                    if (k != seq.size() - 1)
                        return fail(QStringLiteral("line %1: \"%2\" is not right-linear — the "
                                                   "nonterminal %3 may appear only at the END of an "
                                                   "alternative")
                                        .arg(lineByLhs.value(lhs)).arg(alt, seq.at(k)));
                    tail = seq.at(k);
                }
            }
            QStringList terminals = seq;
            if (!tail.isEmpty())
                terminals.removeLast();

            if (terminals.isEmpty()) {
                // Unit production A → B: an ε-move.
                addEps(lhs, tail);
                edgesByLhs[lhs] << edgeVar(lhs, fsmdef::kEpsilon, tail);
            } else {
                QString cur = lhs;
                for (int k = 0; k < terminals.size(); ++k) {
                    const bool last = (k == terminals.size() - 1);
                    const QString next = !last ? freshMid()
                                               : (tail.isEmpty() ? finalName() : tail);
                    addSym(cur, terminals.at(k), next);
                    edgesByLhs[lhs] << edgeVar(cur, terminals.at(k), next);
                    cur = next;
                }
            }
        }
    }

    def.initial = startSym;
    QStringList accept;                  // accepting states in canonical (states) order
    for (const QString &s : def.states)
        if (acceptSet.contains(s))
            accept << s;
    def.accept = accept;
    def.deterministic = false;           // recomputed from the transitions on rebuild

    // ---- 3. derivation ----
    if (trace) {
        fsmderiv::Step intro;
        intro.title = QStringLiteral("Right-linear grammar → NFA");
        intro.detail =
            QStringLiteral(
                "Every **nonterminal becomes a state**, and the start symbol **%1** is the "
                "initial state.\n\n"
                "- `A → x B` adds the transition **A —x→ B**\n"
                "- `A → x` reads **x** into the accept state%2\n"
                "- `A → B` is a *unit production* — an **ε-move** A —ε→ B\n"
                "- `A → ε` makes **A** an accepting state")
                .arg(startSym,
                     finalState.isEmpty() ? QString()
                                          : QStringLiteral(" **%1**").arg(finalState));
        intro.columns = {QStringLiteral("nonterminal"), QStringLiteral("state"),
                         QStringLiteral("accepting?")};
        for (const QString &nt : lhsOrder)
            intro.rows.push_back({nt, nt,
                                  acceptSet.contains(nt) ? QStringLiteral("yes")
                                                         : QString::fromUtf8("—")});
        intro.classes.push_back(def.states);
        trace->push_back(intro);

        for (const QString &lhs : lhsOrder) {
            fsmderiv::Step st;
            st.title = QStringLiteral("Productions for %1").arg(lhs);
            st.detail = QStringLiteral("`%1 → %2`")
                            .arg(lhs, altsByLhs.value(lhs).join(QStringLiteral(" | ")));
            st.classes.push_back(QStringList{lhs});
            st.edges = edgesByLhs.value(lhs);
            trace->push_back(st);
        }
    }

    if (error)
        error->clear();
    return def;
}

QString fromFsm(const fsmdef::FsmDefinition &def, fsmderiv::Derivation *trace)
{
    if (def.states.isEmpty())
        return QString();

    const QString start = def.initial.isEmpty() ? def.states.first() : def.initial;
    const QSet<QString> acceptSet(def.accept.begin(), def.accept.end());

    // States ordered with the start symbol first (so the grammar reads from S).
    QStringList order;
    order << start;
    for (const QString &s : def.states)
        if (s != start)
            order << s;

    // Collect each state's alternatives (A → a B for a move, A → B for an ε-move),
    // plus the per-state edges for the derivation highlight.
    QMap<QString, QStringList> rhsByState;
    QMap<QString, QVariantList> edgesByState;
    for (const fsmdef::Transition &t : def.tr) {
        const QString from = QString::fromStdString(t.from);
        const QString sym = QString::fromStdString(t.sym);
        const QString to = QString::fromStdString(t.to);
        if (fsmdef::isEpsilon(sym)) {
            rhsByState[from] << to;
            edgesByState[from] << edgeVar(from, fsmdef::kEpsilon, to);
        } else {
            rhsByState[from] << (sym + QLatin1Char(' ') + to);
            edgesByState[from] << edgeVar(from, sym, to);
        }
    }
    for (const QString &s : order)       // accepting states gain an ε alternative
        if (acceptSet.contains(s))
            rhsByState[s] << QString::fromUtf8("ε");

    const QString arrow = QString::fromUtf8(" → ");
    QStringList lines;
    for (const QString &s : order) {
        QStringList alts = rhsByState.value(s);
        if (alts.isEmpty())
            alts << kDead;               // dead state: no production
        lines << (s + arrow + alts.join(QStringLiteral(" | ")));
    }
    const QString text = lines.join(QLatin1Char('\n'));

    if (trace) {
        fsmderiv::Step intro;
        intro.title = QStringLiteral("NFA → right-linear grammar");
        intro.detail =
            QStringLiteral(
                "Every **state becomes a nonterminal**, and the initial state **%1** is the "
                "start symbol.\n\n"
                "- a move **p —a→ q** becomes the production `P → a Q`\n"
                "- an **ε-move** p —ε→ q becomes the unit production `P → Q`\n"
                "- every **accepting** state p gains `P → ε`\n\n"
                "The language of the grammar (from **%1**) equals the language of the machine.")
                .arg(start);
        intro.columns = {QStringLiteral("state"), QStringLiteral("nonterminal"),
                         QStringLiteral("accepting?")};
        for (const QString &s : order)
            intro.rows.push_back({s, s,
                                  acceptSet.contains(s) ? QStringLiteral("yes")
                                                        : QString::fromUtf8("—")});
        intro.classes.push_back(def.states);
        trace->push_back(intro);

        for (const QString &s : order) {
            fsmderiv::Step st;
            st.title = QStringLiteral("Productions for %1").arg(s);
            QStringList alts = rhsByState.value(s);
            if (alts.isEmpty())
                alts << kDead;
            st.detail = QStringLiteral("`%1 → %2`").arg(s, alts.join(QStringLiteral(" | ")));
            st.classes.push_back(QStringList{s});
            st.edges = edgesByState.value(s);
            trace->push_back(st);
        }

        fsmderiv::Step whole;
        whole.title = QStringLiteral("The grammar");
        whole.detail = QStringLiteral("```\n%1\n```").arg(text);
        whole.classes.push_back(def.states);
        trace->push_back(whole);
    }

    return text;
}

}  // namespace fsmgrammar
