#include "FsmClosure.h"

#include <QLatin1Char>
#include <QMap>
#include <QQueue>
#include <QSet>
#include <QVariantMap>

#include "FsmConvert.h"

namespace fsmclosure {
namespace {

// A deterministic, complete DFA indexed for O(1) moves: from -> sym -> to, plus
// its accepting set. Built from a subset-construction result (fsmconvert::toDfa),
// which is always complete over its alphabet (a missing move lands in the "∅"
// trap state, which self-loops).
struct Dfa {
    QString initial;
    QMap<QString, QMap<QString, QString>> next;  // from -> sym -> to
    QSet<QString> accept;
};

Dfa indexDfa(const fsmdef::FsmDefinition &d)
{
    Dfa out;
    out.initial = d.initial;
    for (const QString &s : d.accept)
        out.accept.insert(s);
    for (const fsmdef::Transition &t : d.tr)
        out.next[QString::fromStdString(t.from)][QString::fromStdString(t.sym)] =
            QString::fromStdString(t.to);
    return out;
}

// The union of the two alphabets, a's order first then b's extras.
QStringList unionAlphabet(const fsmdef::FsmDefinition &a, const fsmdef::FsmDefinition &b)
{
    QStringList sigma = a.symbols;
    QSet<QString> seen(a.symbols.cbegin(), a.symbols.cend());
    for (const QString &s : b.symbols)
        if (!seen.contains(s)) { seen.insert(s); sigma << s; }
    return sigma;
}

// Determinise `a` over the *given* alphabet (so symbols it lacks route to the trap
// and the product stays complete over the union). Returns a complete DFA.
fsmdef::FsmDefinition determiniseOver(const fsmdef::FsmDefinition &a, const QStringList &sigma)
{
    fsmdef::FsmDefinition ext = a;
    ext.symbols = sigma;
    return fsmconvert::toDfa(ext);
}

// Add a transition to the result definition (both the std::vector model used by
// toFormMap and the QVariant mirror the views bind to).
void addEdge(fsmdef::FsmDefinition &d, const QString &from, const QString &sym, const QString &to)
{
    d.tr.push_back({from.toStdString(), sym.toStdString(), to.toStdString()});
    QVariantMap m;
    m[QStringLiteral("from")] = from;
    m[QStringLiteral("symbol")] = sym;
    m[QStringLiteral("to")] = to;
    d.transitions.push_back(m);
}

// A state name built from `base` that is not already in `used` (append 1, 2, …).
QString freshName(const QSet<QString> &used, const QString &base)
{
    if (!used.contains(base))
        return base;
    for (int i = 1;; ++i) {
        const QString n = base + QString::number(i);
        if (!used.contains(n))
            return n;
    }
}

}  // namespace

fsmdef::FsmDefinition complement(const fsmdef::FsmDefinition &a)
{
    // Determinise + complete (toDfa adds the "∅" trap when a move is missing), then
    // flip: the complement accepts exactly the words the DFA rejected.
    const fsmdef::FsmDefinition dfa = fsmconvert::toDfa(a);
    const QSet<QString> wasAccept(dfa.accept.cbegin(), dfa.accept.cend());

    fsmdef::FsmDefinition out;
    out.symbols = dfa.symbols;
    out.states = dfa.states;
    out.initial = dfa.initial;
    out.deterministic = true;
    out.tr = dfa.tr;
    out.transitions = dfa.transitions;
    for (const QString &s : dfa.states)
        if (!wasAccept.contains(s))
            out.accept << s;
    return out;
}

fsmdef::FsmDefinition combine(const fsmdef::FsmDefinition &a, const fsmdef::FsmDefinition &b,
                              BinOp op, fsmderiv::Derivation *deriv)
{
    const QStringList sigma = unionAlphabet(a, b);
    const Dfa da = indexDfa(determiniseOver(a, sigma));
    const Dfa db = indexDfa(determiniseOver(b, sigma));

    auto accepts = [op](bool inA, bool inB) {
        switch (op) {
        case BinOp::Union: return inA || inB;
        case BinOp::Intersection: return inA && inB;
        case BinOp::Difference: return inA && !inB;
        }
        return false;
    };
    auto name = [](const QString &sa, const QString &sb) {
        return sa + QLatin1Char(0x00B7) + sb;  // "sA·sB"
    };

    fsmdef::FsmDefinition out;
    out.symbols = sigma;
    out.deterministic = true;

    struct Pair { QString a, b; };
    const QString start = name(da.initial, db.initial);
    out.initial = start;

    QMap<QString, Pair> byName{{start, Pair{da.initial, db.initial}}};
    QQueue<Pair> work;
    work.enqueue(Pair{da.initial, db.initial});

    auto markState = [&](const QString &nm, const Pair &p) {
        if (out.states.contains(nm))
            return;
        out.states << nm;
        if (accepts(da.accept.contains(p.a), db.accept.contains(p.b)))
            out.accept << nm;
    };
    markState(start, Pair{da.initial, db.initial});

    while (!work.isEmpty()) {
        const Pair cur = work.dequeue();
        const QString curName = name(cur.a, cur.b);
        for (const QString &sym : sigma) {
            const QString ta = da.next.value(cur.a).value(sym);
            const QString tb = db.next.value(cur.b).value(sym);
            const QString tn = name(ta, tb);
            if (!byName.contains(tn)) {
                byName.insert(tn, Pair{ta, tb});
                markState(tn, Pair{ta, tb});
                work.enqueue(Pair{ta, tb});
            }
            addEdge(out, curName, sym, tn);
        }
    }

    if (deriv) {
        const QChar dot(0x00B7);
        auto tick = [](bool v) { return v ? QStringLiteral("✓") : QStringLiteral("·"); };
        const QString opSym = op == BinOp::Union         ? QStringLiteral("∪")
                            : op == BinOp::Intersection  ? QStringLiteral("∩")
                                                         : QStringLiteral("∖");
        const QString rule = op == BinOp::Union         ? QStringLiteral("**either** side accepts")
                           : op == BinOp::Intersection  ? QStringLiteral("**both** sides accept")
                                                        : QStringLiteral("**A accepts and B does not**");

        // Step 1 — the construction rule.
        fsmderiv::Step s1;
        s1.title = QStringLiteral("The product automaton  A %1 B").arg(opSym);
        s1.detail = QStringLiteral(
            "Both inputs are first **determinised and completed** over the shared alphabet, then run "
            "**in lockstep**. A product state `a%1b` means \"A is in `a` and B is in `b`\"; on each "
            "symbol both sides move together, so the product is again a DFA. The start pair is `%2`. "
            "A pair is **accepting** when %3 — giving L(A %4 B) = L(A) %4 L(B).")
            .arg(dot).arg(start).arg(rule).arg(opSym);
        deriv->push_back(s1);

        // Step 2 — the reachable pairs and which the result accepts.
        fsmderiv::Step s2;
        s2.title = QStringLiteral("Reachable pairs");
        s2.columns = {QStringLiteral("pair  a%1b").arg(dot), QStringLiteral("A accepts"),
                      QStringLiteral("B accepts"), QStringLiteral("in result?")};
        const int cap = 60;
        int shown = 0;
        QStringList acceptClass;
        for (const QString &nm : out.states) {
            const Pair p = byName.value(nm);
            const bool wa = da.accept.contains(p.a), wb = db.accept.contains(p.b);
            const bool acc = accepts(wa, wb);
            if (acc)
                acceptClass << nm;
            if (shown < cap) {
                s2.rows.push_back(QStringList{nm, tick(wa), tick(wb),
                                              acc ? QStringLiteral("✓ accept") : QString()});
                ++shown;
            }
        }
        s2.detail = (out.states.size() > cap)
            ? QStringLiteral("%1 reachable pairs (showing the first %2); the **accept** pairs are the "
                             "product's accepting states.").arg(out.states.size()).arg(cap)
            : QStringLiteral("%1 reachable pairs. The **accept** pairs (highlighted) are exactly the "
                             "accepting states of the result.").arg(out.states.size());
        if (!acceptClass.isEmpty())
            s2.classes.push_back(acceptClass);  // tint every accepting pair
        deriv->push_back(s2);

        // Step 3 — summary.
        fsmderiv::Step s3;
        s3.title = QStringLiteral("Result");
        s3.detail = acceptClass.isEmpty()
            ? QStringLiteral("No reachable pair is accepting, so L(A %1 B) = ∅ — the result accepts "
                             "**nothing**. Run **Minimize** to collapse it to a single dead state.")
                  .arg(opSym)
            : QStringLiteral("The product has **%1 states** (%2 accepting); it is a DFA for "
                             "L(A) %3 L(B). Run **Minimize** for its canonical form.")
                  .arg(out.states.size()).arg(acceptClass.size()).arg(opSym);
        deriv->push_back(s3);
    }

    return out;
}

ProductWitness symmetricDifference(const fsmdef::FsmDefinition &a, const fsmdef::FsmDefinition &b,
                                   fsmderiv::Derivation *deriv)
{
    const QStringList sigma = unionAlphabet(a, b);
    const Dfa da = indexDfa(determiniseOver(a, sigma));
    const Dfa db = indexDfa(determiniseOver(b, sigma));

    auto name = [](const QString &sa, const QString &sb) {
        return sa + QLatin1Char(0x00B7) + sb;  // "sA·sB"
    };

    struct Pair { QString a, b; };
    auto differs = [&](const Pair &p) {  // exactly one side accepts ⇒ a witness
        return da.accept.contains(p.a) != db.accept.contains(p.b);
    };

    ProductWitness res;
    fsmdef::FsmDefinition &out = res.def;
    out.symbols = sigma;
    out.deterministic = true;

    const Pair start{da.initial, db.initial};
    const QString startName = name(start.a, start.b);
    out.initial = startName;

    QMap<QString, Pair> byName{{startName, start}};
    QMap<QString, QString> parentOf;   // child pair-name -> parent pair-name
    QMap<QString, QString> parentSym;  // child pair-name -> symbol taken from the parent
    QString witness;                   // first accepting pair discovered (BFS ⇒ shortest word)
    QQueue<Pair> work;

    auto markState = [&](const QString &nm, const Pair &p) {
        if (out.states.contains(nm))
            return;
        out.states << nm;
        if (differs(p)) {
            out.accept << nm;
            if (witness.isEmpty())
                witness = nm;
        }
    };
    markState(startName, start);
    work.enqueue(start);

    while (!work.isEmpty()) {
        const Pair cur = work.dequeue();
        const QString curName = name(cur.a, cur.b);
        for (const QString &sym : sigma) {
            const QString ta = da.next.value(cur.a).value(sym);
            const QString tb = db.next.value(cur.b).value(sym);
            const QString tn = name(ta, tb);
            if (!byName.contains(tn)) {
                byName.insert(tn, Pair{ta, tb});
                parentOf.insert(tn, curName);
                parentSym.insert(tn, sym);
                markState(tn, Pair{ta, tb});
                work.enqueue(Pair{ta, tb});
            }
            addEdge(out, curName, sym, tn);
        }
    }

    res.equivalent = witness.isEmpty();
    res.witness = witness;
    if (!witness.isEmpty()) {
        // Walk parent pointers start-ward, then reverse into start→witness order.
        QString s = witness;
        while (true) {
            res.pathStates.prepend(s);
            if (!parentOf.contains(s))
                break;                       // reached the start pair
            res.word.prepend(parentSym.value(s));
            s = parentOf.value(s);
        }
    }

    if (deriv) {
        const QChar dot(0x00B7);
        auto tick = [](bool v) { return v ? QStringLiteral("✓") : QStringLiteral("·"); };

        // Step 1 — the construction rule.
        fsmderiv::Step s1;
        s1.title = QStringLiteral("The product automaton  A △ B");
        s1.detail = QStringLiteral(
            "Run both machines **in lockstep**. A product state `a%1b` means \"A is in `a` and B "
            "is in `b`\"; on each symbol both sides move. The start pair is `%2`. A pair is "
            "**accepting** when *exactly one* side accepts — that is the point where the two "
            "machines **disagree**. So L(A △ B) = L(A) △ L(B), and the two machines are "
            "**equivalent precisely when no accepting pair is reachable**.")
            .arg(dot).arg(startName);
        deriv->push_back(s1);

        // Step 2 — the reachable pairs and where they disagree.
        fsmderiv::Step s2;
        s2.title = QStringLiteral("Reachable pairs");
        s2.columns = {QStringLiteral("pair  a%1b").arg(dot), QStringLiteral("A accepts"),
                      QStringLiteral("B accepts"), QStringLiteral("disagree?")};
        const int cap = 60;
        int shown = 0;
        QStringList witnessClass;
        for (const QString &nm : out.states) {
            const Pair p = byName.value(nm);
            const bool wa = da.accept.contains(p.a), wb = db.accept.contains(p.b);
            if (wa != wb)
                witnessClass << nm;
            if (shown < cap) {
                s2.rows.push_back(QStringList{nm, tick(wa), tick(wb),
                                              (wa != wb) ? QStringLiteral("← witness")
                                                         : QString()});
                ++shown;
            }
        }
        s2.detail = (out.states.size() > cap)
            ? QStringLiteral("%1 reachable pairs (showing the first %2). The pairs marked "
                             "**witness** are where the machines disagree.")
                  .arg(out.states.size()).arg(cap)
            : QStringLiteral("%1 reachable pairs. Any pair marked **witness** is a word where "
                             "the machines disagree.").arg(out.states.size());
        if (!witnessClass.isEmpty())
            s2.classes.push_back(witnessClass);   // tint every disagreeing pair
        deriv->push_back(s2);

        // Step 3 — the verdict.
        fsmderiv::Step s3;
        if (res.equivalent) {
            s3.title = QStringLiteral("Verdict — equivalent");
            s3.detail = QStringLiteral(
                "**No accepting pair is reachable**, so L(A △ B) = ∅: there is no word one "
                "machine accepts and the other rejects. **A and B are equivalent.**");
        } else {
            const QString w = res.word.isEmpty() ? QStringLiteral("ε")
                                                 : res.word.join(QLatin1Char(' '));
            s3.title = QStringLiteral("Verdict — not equivalent");
            s3.detail = QStringLiteral(
                "An accepting pair **`%1`** is reachable, so the product language is non-empty. "
                "The shortest word reaching it is **`%2`** — follow the highlighted path from the "
                "start pair. That word is accepted by exactly one of the two machines: it is a "
                "**distinguishing word**, so **A and B are not equivalent.**")
                .arg(witness, w);
            // Tint the path (class 0) and the witness pair (class 1); pulse the path edges.
            QStringList pathOnly = res.pathStates;
            pathOnly.removeAll(witness);
            if (!pathOnly.isEmpty())
                s3.classes.push_back(pathOnly);
            s3.classes.push_back(QStringList{witness});
            for (int i = 1; i < res.pathStates.size(); ++i) {
                QVariantMap e;
                e[QStringLiteral("from")] = res.pathStates[i - 1];
                e[QStringLiteral("symbol")] = res.word.value(i - 1);
                e[QStringLiteral("to")] = res.pathStates[i];
                s3.edges.push_back(e);
            }
        }
        deriv->push_back(s3);
    }

    return res;
}

Containment containment(const fsmdef::FsmDefinition &a, const fsmdef::FsmDefinition &b,
                        fsmderiv::Derivation *deriv)
{
    const QStringList sigma = unionAlphabet(a, b);
    const Dfa da = indexDfa(determiniseOver(a, sigma));
    const Dfa db = indexDfa(determiniseOver(b, sigma));

    auto name = [](const QString &sa, const QString &sb) {
        return sa + QLatin1Char(0x00B7) + sb;  // "sA·sB"
    };

    struct Pair { QString a, b; };
    auto escapes = [&](const Pair &p) {  // A accepts but B does not ⇒ a counterexample
        return da.accept.contains(p.a) && !db.accept.contains(p.b);
    };

    Containment res;
    fsmdef::FsmDefinition &out = res.def;
    out.symbols = sigma;
    out.deterministic = true;

    const Pair start{da.initial, db.initial};
    const QString startName = name(start.a, start.b);
    out.initial = startName;

    QMap<QString, Pair> byName{{startName, start}};
    QMap<QString, QString> parentOf;   // child pair-name -> parent pair-name
    QMap<QString, QString> parentSym;  // child pair-name -> symbol taken from the parent
    QString witness;                   // first accepting pair discovered (BFS ⇒ shortest word)
    QQueue<Pair> work;

    auto markState = [&](const QString &nm, const Pair &p) {
        if (out.states.contains(nm))
            return;
        out.states << nm;
        if (escapes(p)) {
            out.accept << nm;
            if (witness.isEmpty())
                witness = nm;
        }
    };
    markState(startName, start);
    work.enqueue(start);

    while (!work.isEmpty()) {
        const Pair cur = work.dequeue();
        const QString curName = name(cur.a, cur.b);
        for (const QString &sym : sigma) {
            const QString ta = da.next.value(cur.a).value(sym);
            const QString tb = db.next.value(cur.b).value(sym);
            const QString tn = name(ta, tb);
            if (!byName.contains(tn)) {
                byName.insert(tn, Pair{ta, tb});
                parentOf.insert(tn, curName);
                parentSym.insert(tn, sym);
                markState(tn, Pair{ta, tb});
                work.enqueue(Pair{ta, tb});
            }
            addEdge(out, curName, sym, tn);
        }
    }

    res.contained = witness.isEmpty();
    res.witness = witness;
    if (!witness.isEmpty()) {
        // Walk parent pointers start-ward, then reverse into start→witness order.
        QString s = witness;
        while (true) {
            res.pathStates.prepend(s);
            if (!parentOf.contains(s))
                break;                       // reached the start pair
            res.word.prepend(parentSym.value(s));
            s = parentOf.value(s);
        }
    }

    if (deriv) {
        const QChar dot(0x00B7);
        auto tick = [](bool v) { return v ? QStringLiteral("✓") : QStringLiteral("·"); };

        // Step 1 — the construction rule.
        fsmderiv::Step s1;
        s1.title = QStringLiteral("The product automaton  A \\ B");
        s1.detail = QStringLiteral(
            "Run both machines **in lockstep**. A product state `a%1b` means \"A is in `a` and B "
            "is in `b`\"; on each symbol both sides move. The start pair is `%2`. A pair is "
            "**accepting** when **A accepts but B does not** — a word that A takes but B refuses. "
            "So L(A \\ B) = L(A) \\ L(B), and **A ⊆ B precisely when no such pair is reachable**.")
            .arg(dot).arg(startName);
        deriv->push_back(s1);

        // Step 2 — the reachable pairs and where A escapes B.
        fsmderiv::Step s2;
        s2.title = QStringLiteral("Reachable pairs");
        s2.columns = {QStringLiteral("pair  a%1b").arg(dot), QStringLiteral("A accepts"),
                      QStringLiteral("B accepts"), QStringLiteral("A⊄B?")};
        const int cap = 60;
        int shown = 0;
        QStringList witnessClass;
        for (const QString &nm : out.states) {
            const Pair p = byName.value(nm);
            const bool wa = da.accept.contains(p.a), wb = db.accept.contains(p.b);
            if (wa && !wb)
                witnessClass << nm;
            if (shown < cap) {
                s2.rows.push_back(QStringList{nm, tick(wa), tick(wb),
                                              (wa && !wb) ? QStringLiteral("← witness")
                                                          : QString()});
                ++shown;
            }
        }
        s2.detail = (out.states.size() > cap)
            ? QStringLiteral("%1 reachable pairs (showing the first %2). A pair marked "
                             "**witness** is a word A accepts but B rejects.")
                  .arg(out.states.size()).arg(cap)
            : QStringLiteral("%1 reachable pairs. Any pair marked **witness** is a word A "
                             "accepts but B rejects.").arg(out.states.size());
        if (!witnessClass.isEmpty())
            s2.classes.push_back(witnessClass);   // tint every escaping pair
        deriv->push_back(s2);

        // Step 3 — the verdict.
        fsmderiv::Step s3;
        if (res.contained) {
            s3.title = QStringLiteral("Verdict — A ⊆ B");
            s3.detail = QStringLiteral(
                "**No accepting pair is reachable**, so L(A \\ B) = ∅: there is no word A accepts "
                "that B rejects. **Every word of A is also a word of B — A ⊆ B.**");
        } else {
            const QString w = res.word.isEmpty() ? QStringLiteral("ε")
                                                 : res.word.join(QLatin1Char(' '));
            s3.title = QStringLiteral("Verdict — A ⊄ B");
            s3.detail = QStringLiteral(
                "An accepting pair **`%1`** is reachable, so the product language is non-empty. "
                "The shortest word reaching it is **`%2`** — follow the highlighted path from the "
                "start pair. That word is **accepted by A but rejected by B**: it is a "
                "**counterexample**, so **A ⊄ B.**")
                .arg(witness, w);
            // Tint the path (class 0) and the witness pair (class 1); pulse the path edges.
            QStringList pathOnly = res.pathStates;
            pathOnly.removeAll(witness);
            if (!pathOnly.isEmpty())
                s3.classes.push_back(pathOnly);
            s3.classes.push_back(QStringList{witness});
            for (int i = 1; i < res.pathStates.size(); ++i) {
                QVariantMap e;
                e[QStringLiteral("from")] = res.pathStates[i - 1];
                e[QStringLiteral("symbol")] = res.word.value(i - 1);
                e[QStringLiteral("to")] = res.pathStates[i];
                s3.edges.push_back(e);
            }
        }
        deriv->push_back(s3);
    }

    return res;
}

fsmdef::FsmDefinition reverse(const fsmdef::FsmDefinition &a)
{
    fsmdef::FsmDefinition out;
    out.symbols = a.symbols;
    out.deterministic = false;   // the ε-moves + flipped edges make this an NFA
    out.states = a.states;

    const QSet<QString> used(a.states.cbegin(), a.states.cend());
    const QString s0 = freshName(used, QStringLiteral("↩start"));
    out.states << s0;
    out.initial = s0;

    // a's old initial becomes the only accepting state.
    if (!a.initial.isEmpty() && a.states.contains(a.initial))
        out.accept << a.initial;

    // Flip every edge: from —sym→ to  becomes  to —sym→ from (ε flips to ε).
    for (const fsmdef::Transition &t : a.tr)
        addEdge(out, QString::fromStdString(t.to), QString::fromStdString(t.sym),
                QString::fromStdString(t.from));

    // The new start reaches each old accepting state by ε, so a reversed run can
    // begin at any state that used to accept.
    for (const QString &f : a.accept)
        addEdge(out, s0, fsmdef::kEpsilon, f);

    return out;
}

fsmdef::FsmDefinition star(const fsmdef::FsmDefinition &a)
{
    fsmdef::FsmDefinition out;
    out.symbols = a.symbols;
    out.deterministic = false;
    out.states = a.states;

    const QSet<QString> used(a.states.cbegin(), a.states.cend());
    const QString qs = freshName(used, QStringLiteral("✶start"));
    out.states << qs;
    out.initial = qs;
    out.accept << qs;                 // q* is accepting ⇒ ε ∈ L*

    for (const QString &f : a.accept)  // keep a's accepting states accepting
        out.accept << f;

    // Copy a's edges unchanged.
    for (const fsmdef::Transition &t : a.tr)
        addEdge(out, QString::fromStdString(t.from), QString::fromStdString(t.sym),
                QString::fromStdString(t.to));

    // q* ─ε→ a.initial starts a run; each old accept ─ε→ q* lets the word repeat.
    if (!a.initial.isEmpty() && a.states.contains(a.initial))
        addEdge(out, qs, fsmdef::kEpsilon, a.initial);
    for (const QString &f : a.accept)
        addEdge(out, f, fsmdef::kEpsilon, qs);

    return out;
}

fsmdef::FsmDefinition concat(const fsmdef::FsmDefinition &a, const fsmdef::FsmDefinition &b)
{
    fsmdef::FsmDefinition out;
    out.symbols = unionAlphabet(a, b);
    out.deterministic = false;

    // Keep the two machines' states disjoint by prefixing.
    auto ap = [](const QString &s) { return QStringLiteral("A") + QChar(0x00B7) + s; };
    auto bp = [](const QString &s) { return QStringLiteral("B") + QChar(0x00B7) + s; };

    for (const QString &s : a.states)
        out.states << ap(s);
    for (const QString &s : b.states)
        out.states << bp(s);

    out.initial = a.initial.isEmpty() ? QString() : ap(a.initial);

    for (const fsmdef::Transition &t : a.tr)
        addEdge(out, ap(QString::fromStdString(t.from)), QString::fromStdString(t.sym),
                ap(QString::fromStdString(t.to)));
    for (const fsmdef::Transition &t : b.tr)
        addEdge(out, bp(QString::fromStdString(t.from)), QString::fromStdString(t.sym),
                bp(QString::fromStdString(t.to)));

    // Hand off from A to B: every A-accept ─ε→ B's initial.
    if (!b.initial.isEmpty() && b.states.contains(b.initial))
        for (const QString &f : a.accept)
            addEdge(out, ap(f), fsmdef::kEpsilon, bp(b.initial));

    // The concatenation accepts exactly when B accepts.
    for (const QString &f : b.accept)
        out.accept << bp(f);

    return out;
}

}  // namespace fsmclosure
