#include "FsmTransduce.h"

#include <QHash>
#include <QLatin1Char>
#include <QQueue>
#include <QSet>

#include <algorithm>

namespace fsmtransduce {
namespace {

// First transition out of `from` on `sym` (transducers are deterministic; if the
// structure happens to list several, the first wins). Returns "" when undefined.
QString moveTo(const fsmdef::FsmDefinition &def, const QString &from, const QString &sym)
{
    for (const fsmdef::Transition &t : def.tr)
        if (QString::fromStdString(t.from) == from && QString::fromStdString(t.sym) == sym)
            return QString::fromStdString(t.to);
    return QString();
}

QString pairName(const QString &state, const QString &out)
{
    // "q/x" — the Moore copy of `state` whose output is `x` (λ shown as "λ").
    return state + QStringLiteral("/") + (out.isEmpty() ? QStringLiteral("λ") : out);
}

// Canonical name for a merged class: members sorted, "{a|b}" for several, the bare
// name for one. (Transducer minimization invents no trap, so classes are never
// empty.)
QString classNameOf(const QStringList &members)
{
    QStringList m = members;
    std::sort(m.begin(), m.end());
    if (m.size() == 1)
        return m.first();
    return QStringLiteral("{%1}").arg(m.join(QLatin1Char('|')));
}

// The output "signature" a state carries into the initial partition: its Moore
// state-output, or (Mealy) its output on every symbol. States only start together
// when these agree — the transducer analogue of the accepting/non-accepting split.
QString outputSignature(const Outputs &outs, Kind kind, const QString &s,
                        const QStringList &sigma)
{
    if (kind == Kind::Moore)
        return QStringLiteral("M\x1f") + outs.moore.value(s);
    QStringList parts;
    for (const QString &sym : sigma)
        parts << outs.mealy.value(s).value(sym);
    return QStringLiteral("E\x1f") + parts.join(QChar(0x001F));
}

}  // namespace

Trace run(const fsmdef::FsmDefinition &def, const Outputs &out, Kind kind, const QStringList &word)
{
    Trace tr;
    if (def.initial.isEmpty() || !def.states.contains(def.initial))
        return tr;  // no valid start ⇒ ok stays false

    QString cur = def.initial;
    tr.states << cur;
    if (kind == Kind::Moore)
        tr.outputs << out.moore.value(cur);

    for (const QString &sym : word) {
        const QString to = moveTo(def, cur, sym);
        if (to.isEmpty()) {           // undefined move: stop, report partial path
            tr.output = tr.outputs.join(QLatin1Char(' '));
            return tr;
        }
        tr.inputs << sym;
        if (kind == Kind::Mealy)
            tr.outputs << out.mealy.value(cur).value(sym);
        cur = to;
        tr.states << cur;
        if (kind == Kind::Moore)
            tr.outputs << out.moore.value(cur);
    }
    tr.ok = true;
    tr.output = tr.outputs.join(QLatin1Char(' '));
    return tr;
}

Outputs mooreToMealy(const fsmdef::FsmDefinition &def, const Outputs &moore)
{
    Outputs out;
    // A transition's Mealy output = the Moore output of its destination state.
    for (const fsmdef::Transition &t : def.tr) {
        const QString from = QString::fromStdString(t.from);
        const QString sym = QString::fromStdString(t.sym);
        const QString to = QString::fromStdString(t.to);
        out.mealy[from][sym] = moore.moore.value(to);
    }
    return out;
}

MooreResult mealyToMoore(const fsmdef::FsmDefinition &def, const Outputs &mealy)
{
    MooreResult res;
    fsmdef::FsmDefinition &m = res.def;
    m.symbols = def.symbols;

    // Distinct incoming output symbols per state (what label a copy must carry).
    QMap<QString, QSet<QString>> incoming;
    for (const QString &s : def.states)
        incoming[s];  // ensure present (a state with no in-edges still needs a copy)
    for (const fsmdef::Transition &t : def.tr) {
        const QString from = QString::fromStdString(t.from);
        const QString sym = QString::fromStdString(t.sym);
        const QString to = QString::fromStdString(t.to);
        incoming[to].insert(mealy.mealy.value(from).value(sym));
    }

    // The start copy emits λ (no pre-input output); make sure it exists.
    const QString start = def.initial;
    QSet<QString> &startIns = incoming[start];
    startIns.insert(QString());  // λ copy for the initial state

    QSet<QString> accept(def.accept.cbegin(), def.accept.cend());

    auto addCopy = [&](const QString &state, const QString &outSym) {
        const QString name = pairName(state, outSym);
        if (!m.states.contains(name)) {
            m.states << name;
            res.out.moore[name] = outSym;
            if (accept.contains(state))
                m.accept << name;
        }
        return name;
    };

    // Create every copy.
    for (auto it = incoming.cbegin(); it != incoming.cend(); ++it)
        for (const QString &o : it.value())
            addCopy(it.key(), o);

    m.initial = pairName(start, QString());
    m.deterministic = def.deterministic;

    // Wire transitions: from each copy (state, *), on `a`, go to (δ(state,a), out).
    for (const QString &copy : m.states) {
        const int slash = copy.lastIndexOf(QLatin1Char('/'));
        const QString state = copy.left(slash);
        for (const QString &sym : def.symbols) {
            const QString to = moveTo(def, state, sym);
            if (to.isEmpty())
                continue;
            const QString outSym = mealy.mealy.value(state).value(sym);
            const QString toCopy = pairName(to, outSym);
            m.tr.push_back({copy.toStdString(), sym.toStdString(), toCopy.toStdString()});
            QVariantMap mp;
            mp[QStringLiteral("from")] = copy;
            mp[QStringLiteral("symbol")] = sym;
            mp[QStringLiteral("to")] = toCopy;
            m.transitions.push_back(mp);
        }
    }
    return res;
}

MinResult minimize(const fsmdef::FsmDefinition &def, const Outputs &outs, Kind kind,
                   fsmderiv::Derivation *trace)
{
    MinResult res;
    // Degenerate input (no valid start) ⇒ nothing to merge.
    if (def.states.isEmpty() || def.initial.isEmpty() || !def.states.contains(def.initial)) {
        res.def = def;
        res.out = outs;
        res.def.deterministic = true;
        return res;
    }

    const QStringList &sigma = def.symbols;
    const QString kindName =
        (kind == Kind::Moore) ? QStringLiteral("Moore") : QStringLiteral("Mealy");

    // δ table (first target wins; transducers are deterministic).
    QMap<QString, QMap<QString, QString>> delta;
    for (const fsmdef::Transition &t : def.tr) {
        const QString from = QString::fromStdString(t.from);
        const QString sym = QString::fromStdString(t.sym);
        if (!delta[from].contains(sym))
            delta[from][sym] = QString::fromStdString(t.to);
    }

    // --- reachable states (BFS from the initial state), in declared order ---
    QSet<QString> reachable;
    {
        QQueue<QString> q;
        q.enqueue(def.initial);
        reachable.insert(def.initial);
        while (!q.isEmpty()) {
            const QString s = q.dequeue();
            const auto it = delta.constFind(s);
            if (it == delta.constEnd())
                continue;
            for (const QString &to : it.value())
                if (!reachable.contains(to)) {
                    reachable.insert(to);
                    q.enqueue(to);
                }
        }
    }
    QStringList working;
    for (const QString &s : def.states)
        if (reachable.contains(s))
            working << s;

    if (trace) {
        QStringList unreachable;
        for (const QString &s : def.states)
            if (!reachable.contains(s))
                unreachable << s;
        fsmderiv::Step st;
        st.title = QStringLiteral("Remove unreachable states");
        st.detail = unreachable.isEmpty()
            ? QStringLiteral("Every state is reachable from **%1** — nothing to drop.")
                  .arg(def.initial)
            : QStringLiteral("States unreachable from **%1** can never be visited, so they "
                             "are dropped first: **%2**.")
                  .arg(def.initial, unreachable.join(QStringLiteral(", ")));
        st.columns = QStringList{QStringLiteral("Reachable state")};
        for (const QString &s : working)
            st.rows.push_back(QStringList{s});
        st.classes.push_back(working);
        trace->push_back(st);
    }

    // --- initial partition: group by output (Moore: state output; Mealy: output
    //     on every symbol). This replaces DFA minimization's accepting split. ---
    QHash<QString, int> cls;
    QList<QStringList> classes;
    {
        QMap<QString, int> sigIdx;
        for (const QString &s : working) {
            const QString sig = outputSignature(outs, kind, s, sigma);
            int idx;
            if (sigIdx.contains(sig)) {
                idx = sigIdx.value(sig);
                classes[idx] << s;
            } else {
                idx = static_cast<int>(classes.size());
                sigIdx.insert(sig, idx);
                classes.push_back(QStringList{s});
            }
            cls[s] = idx;
        }
    }

    if (trace) {
        fsmderiv::Step st;
        st.title = QStringLiteral("Initial partition: group by output");
        st.detail =
            (kind == Kind::Moore)
            ? QStringLiteral("Two states can only be equivalent if they emit the same output, "
                             "so start by grouping the states by their **Moore output**.")
            : QStringLiteral("Two states can only be equivalent if they emit the same output on "
                             "every input, so start by grouping the states by their **Mealy "
                             "output vector** (the output on each symbol).");
        QStringList cols{QStringLiteral("State")};
        cols << (kind == Kind::Moore ? QStringLiteral("Output")
                                     : QStringLiteral("Output per symbol"));
        cols << QStringLiteral("Class");
        for (const QString &s : working) {
            QString o;
            if (kind == Kind::Moore) {
                o = outs.moore.value(s);
                if (o.isEmpty())
                    o = QStringLiteral("λ");
            } else {
                QStringList parts;
                for (const QString &sym : sigma) {
                    const QString ov = outs.mealy.value(s).value(sym);
                    parts << QStringLiteral("%1:%2").arg(sym, ov.isEmpty() ? QStringLiteral("λ") : ov);
                }
                o = parts.join(QStringLiteral("  "));
            }
            st.rows.push_back(QStringList{s, o, QString::number(cls.value(s))});
        }
        st.classes = classes;
        trace->push_back(st);
    }

    // --- refine: split any class whose members reach different classes (or differ
    //     in which moves are defined) on some symbol, until stable ---
    int round = 0;
    bool split = true;
    while (split) {
        ++round;
        QHash<QString, int> next;
        QList<QStringList> nextClasses;
        QMap<QString, int> sigIdx;
        QList<QStringList> rows;
        for (const QString &s : working) {
            QStringList sigParts{QString::number(cls.value(s))};
            QStringList targetCols;
            for (const QString &sym : sigma) {
                const bool has = delta.value(s).contains(sym);
                const int tc = has ? cls.value(delta.value(s).value(sym), -1) : -1;
                sigParts << QString::number(tc);
                targetCols << (has ? QString::number(tc) : QStringLiteral("—"));
            }
            const QString sig = sigParts.join(QLatin1Char(','));
            int idx;
            if (sigIdx.contains(sig)) {
                idx = sigIdx.value(sig);
                nextClasses[idx] << s;
            } else {
                idx = static_cast<int>(nextClasses.size());
                sigIdx.insert(sig, idx);
                nextClasses.push_back(QStringList{s});
            }
            next[s] = idx;
            if (trace) {
                QStringList row{s, QString::number(cls.value(s))};
                row += targetCols;
                row << QString::number(idx);
                rows.push_back(row);
            }
        }
        split = nextClasses.size() != classes.size();
        cls = next;
        classes = nextClasses;

        if (trace) {
            fsmderiv::Step st;
            st.title = QStringLiteral("Refinement round %1").arg(round);
            st.detail = split
                ? QStringLiteral("Split any class whose states reach different classes on some "
                                 "symbol: two states stay together only if, for **every** "
                                 "symbol, they move into the same class (and both have the move).")
                : QStringLiteral("No class splits this round — the partition is stable, so "
                                 "refinement stops. Each class becomes one state of the minimal "
                                 "%1 transducer.").arg(kindName);
            QStringList cols{QStringLiteral("State"), QStringLiteral("Class")};
            for (const QString &sym : sigma)
                cols << QStringLiteral("δ(·, %1)").arg(sym);
            cols << QStringLiteral("New class");
            st.columns = cols;
            st.rows = rows;
            st.classes = classes;
            trace->push_back(st);
        }
    }

    // --- rebuild: one state per class, outputs + transitions from a representative ---
    QHash<QString, QString> nameOf;
    QList<QString> classNames;
    classNames.reserve(static_cast<int>(classes.size()));
    for (const QStringList &c : classes) {
        const QString nm = classNameOf(c);
        classNames.push_back(nm);
        for (const QString &s : c)
            nameOf.insert(s, nm);
    }

    fsmdef::FsmDefinition &m = res.def;
    m.symbols = def.symbols;
    m.deterministic = true;
    m.initial = nameOf.value(def.initial);

    const QSet<QString> accept(def.accept.cbegin(), def.accept.cend());
    QSet<QString> emitted;
    QSet<QString> acceptedOut;
    for (int i = 0; i < classes.size(); ++i) {
        const QString nm = classNames.at(i);
        const QString rep = classes.at(i).first();
        if (!emitted.contains(nm)) {
            m.states << nm;
            emitted.insert(nm);
            if (kind == Kind::Moore) {
                res.out.moore[nm] = outs.moore.value(rep);
            } else {
                for (const QString &sym : sigma)
                    if (delta.value(rep).contains(sym))
                        res.out.mealy[nm][sym] = outs.mealy.value(rep).value(sym);
            }
        }
        for (const QString &s : classes.at(i))
            if (accept.contains(s) && !acceptedOut.contains(nm)) {
                m.accept << nm;
                acceptedOut.insert(nm);
            }
    }

    QSet<QString> seenEdge;
    for (int i = 0; i < classes.size(); ++i) {
        const QString from = classNames.at(i);
        const QString rep = classes.at(i).first();
        for (const QString &sym : sigma) {
            if (!delta.value(rep).contains(sym))
                continue;  // partial stays partial
            const QString target = nameOf.value(delta.value(rep).value(sym));
            const QString key = from + QLatin1Char('\x1f') + sym;
            if (seenEdge.contains(key))
                continue;
            seenEdge.insert(key);
            m.tr.push_back(
                fsmdef::Transition{from.toStdString(), sym.toStdString(), target.toStdString()});
            QVariantMap mp;
            mp[QStringLiteral("from")] = from;
            mp[QStringLiteral("symbol")] = sym;
            mp[QStringLiteral("to")] = target;
            m.transitions.push_back(mp);
        }
    }

    return res;
}

EquivResult equivalent(const fsmdef::FsmDefinition &a, const Outputs &oa,
                       const fsmdef::FsmDefinition &b, const Outputs &ob, Kind kind,
                       fsmderiv::Derivation *trace)
{
    // Deterministic product: at most |A|·|B| state pairs, so this never blows up;
    // the cap is pure defence.
    constexpr int kCap = 200000;
    constexpr int kRowCap = 300;  // keep the narration table readable

    EquivResult r;
    const QString o0 = QStringLiteral("λ");  // shown for an empty output symbol

    // The rows of the "walk the product" table, accumulated as the BFS runs.
    QList<QStringList> rows;
    auto pairName = [](const QString &x, const QString &y) {
        return x + QChar(0x00B7) + y;
    };
    auto addRow = [&](const QString &from, const QString &in, const QString &emitA,
                      const QString &emitB, const QString &to, const QString &agree) {
        if (trace && rows.size() < kRowCap)
            rows.push_back(QStringList{from, in, emitA, emitB, to, agree});
    };

    // Append the narration (the walk so far + the verdict) just before returning.
    auto pushTrace = [&]() {
        if (!trace)
            return;
        fsmderiv::Step walk;
        walk.title = QStringLiteral("Walk the product");
        walk.detail = QStringLiteral(
            "Pair the two start states, then from each pair follow **both** machines on the same "
            "input and compare what they emit. A %1 difference, or one machine getting stuck where "
            "the other moves on, means they are **not** equivalent — and the word that reaches it "
            "is a shortest distinguishing input.")
            .arg(kind == Kind::Moore ? QStringLiteral("state-output")
                                     : QStringLiteral("transition-output"));
        walk.columns = QStringList{QStringLiteral("From pair"), QStringLiteral("Input"),
                                   QStringLiteral("A emits"), QStringLiteral("B emits"),
                                   QStringLiteral("To pair"), QStringLiteral("Agree?")};
        walk.rows = rows;
        trace->push_back(walk);

        fsmderiv::Step verdict;
        verdict.title = QStringLiteral("Verdict");
        if (!r.known) {
            verdict.detail = QStringLiteral("The product grew past the search cap, so this is "
                                            "undecided.");
        } else if (r.equal) {
            verdict.detail = QStringLiteral("Every reachable pair agreed, so the two transducers "
                                            "compute the **same output function** — they are "
                                            "equivalent.");
        } else {
            const QString w = r.counterexample.isEmpty() ? o0
                                                         : r.counterexample.join(QLatin1Char(' '));
            verdict.detail = QStringLiteral("They differ: %1. On the input **%2** one emits "
                                            "`%3` and the other `%4`.")
                                 .arg(r.reason, w,
                                      r.outA.isEmpty() ? o0 : r.outA,
                                      r.outB.isEmpty() ? o0 : r.outB);
        }
        trace->push_back(verdict);
    };

    // Fill in the full emitted outputs for a reported counterexample word.
    auto report = [&](const QStringList &word, const QString &reason) {
        r.known = true;
        r.equal = false;
        r.counterexample = word;
        r.reason = reason;
        r.outA = run(a, oa, kind, word).output;
        r.outB = run(b, ob, kind, word).output;
    };

    const bool aOk = !a.initial.isEmpty() && a.states.contains(a.initial);
    const bool bOk = !b.initial.isEmpty() && b.states.contains(b.initial);
    if (!aOk || !bOk) {
        // No valid start on one side ⇒ only equal if neither can run at all.
        r.known = true;
        r.equal = (aOk == bOk);
        if (!r.equal)
            report(QStringList(), QStringLiteral("one machine has no valid start state"));
        pushTrace();
        return r;
    }

    // Union alphabet: a's order first, then b's extras.
    QStringList sigma = a.symbols;
    {
        QSet<QString> seen(a.symbols.cbegin(), a.symbols.cend());
        for (const QString &s : b.symbols)
            if (!seen.contains(s)) {
                seen.insert(s);
                sigma << s;
            }
    }

    const QString start = pairName(a.initial, b.initial);

    // Moore emits the start state's output before any input — λ may already differ.
    if (kind == Kind::Moore) {
        const QString sa = oa.moore.value(a.initial);
        const QString sb = ob.moore.value(b.initial);
        addRow(QStringLiteral("—"), o0, sa.isEmpty() ? o0 : sa, sb.isEmpty() ? o0 : sb, start,
               sa == sb ? QStringLiteral("✓") : QStringLiteral("✗"));
        if (sa != sb) {
            report(QStringList(), QStringLiteral("they emit different output before any input"));
            pushTrace();
            return r;
        }
    }

    struct Node {
        QString a;
        QString b;
        QStringList word;
    };
    QSet<QString> visited{a.initial + QChar(0x001F) + b.initial};
    QQueue<Node> q;
    q.enqueue({a.initial, b.initial, {}});
    while (!q.isEmpty()) {
        if (visited.size() > kCap) {
            r.known = false;  // undecided within the cap (unreachable for finite machines)
            pushTrace();
            return r;
        }
        const Node n = q.dequeue();
        for (const QString &sym : sigma) {
            const QString ta = moveTo(a, n.a, sym);
            const QString tb = moveTo(b, n.b, sym);
            const bool hasA = !ta.isEmpty();
            const bool hasB = !tb.isEmpty();
            QStringList word = n.word;
            word << sym;

            if (hasA != hasB) {
                addRow(pairName(n.a, n.b), sym, hasA ? QStringLiteral("(moves)") : QStringLiteral("(stuck)"),
                       hasB ? QStringLiteral("(moves)") : QStringLiteral("(stuck)"),
                       QStringLiteral("—"), QStringLiteral("✗"));
                report(word, QStringLiteral("one machine gets stuck on this input while the "
                                            "other keeps going"));
                pushTrace();
                return r;
            }
            if (!hasA)
                continue;  // both undefined here: this input is out of both domains

            // What each side emits on this step (Mealy: the transition output;
            // Moore: the output of the state it enters).
            const QString emitA = (kind == Kind::Mealy) ? oa.mealy.value(n.a).value(sym)
                                                        : oa.moore.value(ta);
            const QString emitB = (kind == Kind::Mealy) ? ob.mealy.value(n.b).value(sym)
                                                        : ob.moore.value(tb);
            const bool agree = emitA == emitB;
            addRow(pairName(n.a, n.b), sym, emitA.isEmpty() ? o0 : emitA,
                   emitB.isEmpty() ? o0 : emitB, pairName(ta, tb),
                   agree ? QStringLiteral("✓") : QStringLiteral("✗"));
            if (!agree) {
                report(word, QStringLiteral("they emit different output on this input"));
                pushTrace();
                return r;
            }

            const QString k = ta + QChar(0x001F) + tb;
            if (!visited.contains(k)) {
                visited.insert(k);
                q.enqueue({ta, tb, word});
            }
        }
    }

    r.known = true;
    r.equal = true;
    pushTrace();
    return r;
}

ComposeResult composeMealy(const fsmdef::FsmDefinition &first, const Outputs &firstOut,
                           const fsmdef::FsmDefinition &second, const Outputs &secondOut,
                           fsmderiv::Derivation *trace)
{
    constexpr int kRowCap = 300;  // keep the narration table readable
    const QString o0 = QStringLiteral("λ");

    ComposeResult res;
    const bool fOk = !first.initial.isEmpty() && first.states.contains(first.initial);
    const bool sOk = !second.initial.isEmpty() && second.states.contains(second.initial);
    if (!fOk || !sOk)
        return res;  // ok stays false

    // Rows of the "build the cascade" table (one per composed transition).
    QList<QStringList> rows;

    fsmdef::FsmDefinition &m = res.def;
    m.symbols = first.symbols;   // the cascade reads `first`'s input alphabet
    m.deterministic = true;

    // Pair name "f·s" (middle dot, comma-free so it survives the CSV form fields).
    auto pair = [](const QString &f, const QString &s) {
        return f + QChar(0x00B7) + s;
    };

    const QString start = pair(first.initial, second.initial);
    m.initial = start;

    struct Node {
        QString f;
        QString s;
    };
    QSet<QString> seenState{start};
    QList<Node> work{{first.initial, second.initial}};
    m.states << start;

    while (!work.isEmpty()) {
        const Node n = work.takeLast();
        const QString fromName = pair(n.f, n.s);
        for (const QString &a : first.symbols) {
            const QString f2 = moveTo(first, n.f, a);
            if (f2.isEmpty())
                continue;  // `first` is stuck on a ⇒ cascade undefined here
            const QString emitted = firstOut.mealy.value(n.f).value(a);

            // `second` consumes what `first` emitted: a λ feeds nothing.
            QString s2 = n.s;
            QString out;
            if (!emitted.isEmpty()) {
                s2 = moveTo(second, n.s, emitted);
                if (s2.isEmpty())
                    continue;  // `second` can't read `first`'s output ⇒ undefined
                out = secondOut.mealy.value(n.s).value(emitted);
            }

            const QString toName = pair(f2, s2);
            if (!seenState.contains(toName)) {
                seenState.insert(toName);
                m.states << toName;
                work.push_back({f2, s2});
            }
            res.out.mealy[fromName][a] = out;
            m.tr.push_back({fromName.toStdString(), a.toStdString(), toName.toStdString()});
            QVariantMap mp;
            mp[QStringLiteral("from")] = fromName;
            mp[QStringLiteral("symbol")] = a;
            mp[QStringLiteral("to")] = toName;
            m.transitions.push_back(mp);

            if (trace && rows.size() < kRowCap)
                rows.push_back(QStringList{fromName, a, emitted.isEmpty() ? o0 : emitted,
                                           out.isEmpty() ? o0 : out, toName});
        }
    }

    if (trace) {
        fsmderiv::Step st;
        st.title = QStringLiteral("Build the cascade");
        st.detail = QStringLiteral(
            "Pair the start states, then from each pair **(f, s)** on input *a*: the first machine "
            "emits *b* and moves to *f′*, the second reads *b* (emitting *c*, moving to *s′*), and "
            "the cascade takes **(f, s) —a/c→ (f′, s′)**. A λ from the first feeds the second "
            "nothing. Each row below is one transition of the composed Mealy machine.");
        st.columns = QStringList{QStringLiteral("From (f·s)"), QStringLiteral("Input a"),
                                 QStringLiteral("first emits b"), QStringLiteral("second emits c"),
                                 QStringLiteral("To (f′·s′)")};
        st.rows = rows;
        trace->push_back(st);
    }

    res.ok = true;
    return res;
}

}  // namespace fsmtransduce
