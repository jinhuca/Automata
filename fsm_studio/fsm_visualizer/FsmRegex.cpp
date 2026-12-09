#include "FsmRegex.h"

#include <QSet>

namespace fsmregex {
namespace {

// A Thompson fragment: one entry (start) and one exit (accept) state, plus every
// state it contains (so a derivation step can highlight the whole sub-NFA).
struct Frag {
    QString start;
    QString accept;
    QStringList states;
};

// Recursive-descent parser + Thompson builder in one. It consumes the regex left
// to right, allocating fresh states and transitions into `def` and recording a
// derivation step per primitive. A parse error sets `error` and stops.
struct Builder {
    QString src;
    int pos = 0;
    int counter = 0;
    QString error;
    fsmdef::FsmDefinition def;
    QSet<QString> seenSymbols;        // Σ membership (dedup)
    fsmderiv::Derivation *trace = nullptr;

    // ---- lexing (whitespace is skipped) ----
    QChar peek()
    {
        while (pos < src.size() && src.at(pos).isSpace())
            ++pos;
        return pos < src.size() ? src.at(pos) : QChar();
    }
    QChar get()
    {
        QChar c = peek();
        if (!c.isNull())
            ++pos;
        return c;
    }
    static bool isEpsilonChar(QChar c) { return c == u'ε' || c == u'λ'; }
    static bool isOperator(QChar c)
    {
        return c == u'|' || c == u'*' || c == u'+' || c == u'?' || c == u'(' || c == u')';
    }

    // ---- state / transition factory ----
    QString fresh()
    {
        QString s = QStringLiteral("q%1").arg(counter++);
        def.states << s;
        return s;
    }
    void addEps(const QString &a, const QString &b)
    {
        def.tr.push_back({a.toStdString(), fsmdef::kEpsilon.toStdString(), b.toStdString()});
    }
    void addSym(const QString &a, const QString &sym, const QString &b)
    {
        def.tr.push_back({a.toStdString(), sym.toStdString(), b.toStdString()});
        if (!seenSymbols.contains(sym)) {
            seenSymbols.insert(sym);
            def.symbols << sym;
        }
    }
    static QVariant edge(const QString &from, const QString &sym, const QString &to)
    {
        QVariantMap m;
        m[QStringLiteral("from")] = from;
        m[QStringLiteral("symbol")] = sym;
        m[QStringLiteral("to")] = to;
        return m;
    }
    void record(const QString &title, const QString &detail, const Frag &f,
                const QVariantList &edges)
    {
        if (!trace)
            return;
        fsmderiv::Step st;
        st.title = title;
        st.detail = detail;
        st.classes.push_back(f.states);
        st.edges = edges;
        trace->push_back(st);
    }

    // ---- Thompson primitives ----
    Frag makeLiteral(QChar c)
    {
        const QString s = fresh(), f = fresh(), sym = QString(c);
        addSym(s, sym, f);
        Frag frag{s, f, {s, f}};
        record(QStringLiteral("Literal `%1`").arg(sym),
               QStringLiteral("A symbol match: a start state reads **%1** into an accept state.")
                   .arg(sym),
               frag, {edge(s, sym, f)});
        return frag;
    }
    Frag makeEps()
    {
        const QString s = fresh(), f = fresh();
        addEps(s, f);
        Frag frag{s, f, {s, f}};
        record(QStringLiteral("Empty string ε"),
               QStringLiteral("An **ε-move** consumes no input — it accepts the empty string."),
               frag, {edge(s, fsmdef::kEpsilon, f)});
        return frag;
    }
    Frag makeConcat(const Frag &a, const Frag &b)
    {
        addEps(a.accept, b.start);
        Frag frag{a.start, b.accept, a.states + b.states};
        record(QStringLiteral("Concatenation"),
               QStringLiteral("Join two pieces in sequence: an **ε-move** links the first's "
                              "accept to the second's start."),
               frag, {edge(a.accept, fsmdef::kEpsilon, b.start)});
        return frag;
    }
    Frag makeUnion(const Frag &a, const Frag &b)
    {
        const QString s = fresh(), f = fresh();
        addEps(s, a.start);
        addEps(s, b.start);
        addEps(a.accept, f);
        addEps(b.accept, f);
        Frag frag{s, f, QStringList{s} + a.states + b.states + QStringList{f}};
        record(QStringLiteral("Union (alternation)"),
               QStringLiteral("Offer a choice: a new start **ε-branches** into both pieces, and "
                              "both pieces **ε-join** at a new accept."),
               frag,
               {edge(s, fsmdef::kEpsilon, a.start), edge(s, fsmdef::kEpsilon, b.start),
                edge(a.accept, fsmdef::kEpsilon, f), edge(b.accept, fsmdef::kEpsilon, f)});
        return frag;
    }
    Frag makeStar(const Frag &a)
    {
        const QString s = fresh(), f = fresh();
        addEps(s, a.start);
        addEps(s, f);
        addEps(a.accept, a.start);
        addEps(a.accept, f);
        Frag frag{s, f, QStringList{s} + a.states + QStringList{f}};
        record(QStringLiteral("Kleene star (zero or more)"),
               QStringLiteral("Repeat any number of times: ε-moves allow **skipping** the piece "
                              "entirely and **looping** back for another match."),
               frag,
               {edge(s, fsmdef::kEpsilon, a.start), edge(s, fsmdef::kEpsilon, f),
                edge(a.accept, fsmdef::kEpsilon, a.start), edge(a.accept, fsmdef::kEpsilon, f)});
        return frag;
    }
    Frag makePlus(const Frag &a)
    {
        const QString s = fresh(), f = fresh();
        addEps(s, a.start);
        addEps(a.accept, a.start);
        addEps(a.accept, f);
        Frag frag{s, f, QStringList{s} + a.states + QStringList{f}};
        record(QStringLiteral("One or more (+)"),
               QStringLiteral("Match the piece at least once, then **loop** back for more."),
               frag,
               {edge(s, fsmdef::kEpsilon, a.start), edge(a.accept, fsmdef::kEpsilon, a.start),
                edge(a.accept, fsmdef::kEpsilon, f)});
        return frag;
    }
    Frag makeOpt(const Frag &a)
    {
        const QString s = fresh(), f = fresh();
        addEps(s, a.start);
        addEps(s, f);
        addEps(a.accept, f);
        Frag frag{s, f, QStringList{s} + a.states + QStringList{f}};
        record(QStringLiteral("Optional (?)"),
               QStringLiteral("Match the piece or **skip** it: an ε-move bypasses it entirely."),
               frag,
               {edge(s, fsmdef::kEpsilon, a.start), edge(s, fsmdef::kEpsilon, f),
                edge(a.accept, fsmdef::kEpsilon, f)});
        return frag;
    }

    // ---- grammar ----
    //   expr   := concat ('|' concat)*
    //   concat := repeat*            (empty => ε)
    //   repeat := atom ('*'|'+'|'?')*
    //   atom   := '(' expr ')' | ε | literal
    bool atConcatEnd()
    {
        const QChar c = peek();
        return c.isNull() || c == u'|' || c == u')';
    }

    Frag parseExpr()
    {
        Frag left = parseConcat();
        while (!error.isEmpty() ? false : peek() == u'|') {
            get();  // consume '|'
            Frag right = parseConcat();
            left = makeUnion(left, right);
        }
        return left;
    }
    Frag parseConcat()
    {
        if (atConcatEnd())
            return makeEps();  // empty concatenation = the empty string
        Frag f = parseRepeat();
        while (!error.isEmpty() ? false : !atConcatEnd())
            f = makeConcat(f, parseRepeat());
        return f;
    }
    Frag parseRepeat()
    {
        Frag f = parseAtom();
        while (error.isEmpty()) {
            const QChar c = peek();
            if (c == u'*')
                { get(); f = makeStar(f); }
            else if (c == u'+')
                { get(); f = makePlus(f); }
            else if (c == u'?')
                { get(); f = makeOpt(f); }
            else
                break;
        }
        return f;
    }
    Frag parseAtom()
    {
        const QChar c = peek();
        if (c == u'(') {
            get();
            Frag f = parseExpr();
            if (peek() != u')') {
                if (error.isEmpty())
                    error = QStringLiteral("expected ')'");
                return f;
            }
            get();  // consume ')'
            return f;
        }
        if (c.isNull() || isOperator(c)) {
            if (error.isEmpty())
                error = c.isNull() ? QStringLiteral("unexpected end of expression")
                                   : QStringLiteral("unexpected '%1'").arg(c);
            return makeEps();  // recover with a harmless fragment
        }
        get();
        return isEpsilonChar(c) ? makeEps() : makeLiteral(c);
    }
};

}  // namespace

fsmdef::FsmDefinition toNfa(const QString &regex, QString *error, fsmderiv::Derivation *trace)
{
    Builder b;
    b.src = regex;
    b.trace = trace;

    const Frag whole = b.parseExpr();
    if (b.error.isEmpty() && !b.peek().isNull())
        b.error = QStringLiteral("unexpected '%1'").arg(b.peek());

    if (!b.error.isEmpty()) {
        if (error)
            *error = b.error;
        return {};
    }

    b.def.initial = whole.start;
    b.def.accept = QStringList{whole.accept};
    b.def.deterministic = false;  // recomputed from the transitions on rebuild anyway
    if (error)
        error->clear();
    return b.def;
}

}  // namespace fsmregex
