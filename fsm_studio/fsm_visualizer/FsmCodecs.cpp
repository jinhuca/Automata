#include "FsmCodecs.h"

#include <QHash>
#include <QList>
#include <QPair>
#include <QRegularExpression>
#include <QSet>
#include <QTextStream>

namespace fsmcodecs {
namespace {

// Quote a state/symbol as a C++ string literal (escaping backslash and quote).
QString cppLit(const QString &s)
{
    QString out = QStringLiteral("\"");
    for (const QChar c : s) {
        if (c == QLatin1Char('\\') || c == QLatin1Char('"'))
            out += QLatin1Char('\\');
        out += c;
    }
    out += QLatin1Char('"');
    return out;
}

// Neutralize "*/" so free-form action text is safe inside a C++ /* ... */ comment.
QString commentSafe(const QString &s)
{
    QString v = s;
    v.replace(QStringLiteral("*/"), QStringLiteral("* /"));
    return v;
}

// Quote an identifier/label as a DOT double-quoted string.
QString dotQuote(const QString &s)
{
    QString v = s;
    v.replace(QLatin1Char('\\'), QStringLiteral("\\\\"))
        .replace(QLatin1Char('"'), QStringLiteral("\\\""));
    return QLatin1Char('"') + v + QLatin1Char('"');
}

// Decode a C++ string-literal body (the chars between the quotes).
QString unescapeCppLit(const QString &s)
{
    QString out;
    out.reserve(s.size());
    for (int i = 0; i < s.size(); ++i) {
        const QChar c = s[i];
        if (c == QLatin1Char('\\') && i + 1 < s.size()) {
            const QChar n = s[++i];
            switch (n.unicode()) {
            case 'n':
                out += QLatin1Char('\n');
                break;
            case 't':
                out += QLatin1Char('\t');
                break;
            default:
                out += n;
                break; // covers \" and \\ and anything else
            }
        } else {
            out += c;
        }
    }
    return out;
}

// Strip DOT quotes/escapes from an id or attribute value.
QString dotUnquote(QString s)
{
    s = s.trimmed();
    if (s.size() >= 2 && s.startsWith(QLatin1Char('"')) && s.endsWith(QLatin1Char('"')))
        return unescapeCppLit(s.mid(1, s.size() - 2));
    return s;
}

// --- enum-identity export helpers ------------------------------------------

// True for the C++ keywords we must not emit as a bare enumerator.
bool isCppKeyword(const QString &s)
{
    static const QSet<QString> kw = {
        QStringLiteral("alignas"),      QStringLiteral("alignof"),
        QStringLiteral("and"),          QStringLiteral("and_eq"),
        QStringLiteral("asm"),          QStringLiteral("auto"),
        QStringLiteral("bitand"),       QStringLiteral("bitor"),
        QStringLiteral("bool"),         QStringLiteral("break"),
        QStringLiteral("case"),         QStringLiteral("catch"),
        QStringLiteral("char"),         QStringLiteral("char8_t"),
        QStringLiteral("char16_t"),     QStringLiteral("char32_t"),
        QStringLiteral("class"),        QStringLiteral("compl"),
        QStringLiteral("concept"),      QStringLiteral("const"),
        QStringLiteral("consteval"),    QStringLiteral("constexpr"),
        QStringLiteral("constinit"),    QStringLiteral("const_cast"),
        QStringLiteral("continue"),     QStringLiteral("co_await"),
        QStringLiteral("co_return"),    QStringLiteral("co_yield"),
        QStringLiteral("decltype"),     QStringLiteral("default"),
        QStringLiteral("delete"),       QStringLiteral("do"),
        QStringLiteral("double"),       QStringLiteral("dynamic_cast"),
        QStringLiteral("else"),         QStringLiteral("enum"),
        QStringLiteral("explicit"),     QStringLiteral("export"),
        QStringLiteral("extern"),       QStringLiteral("false"),
        QStringLiteral("float"),        QStringLiteral("for"),
        QStringLiteral("friend"),       QStringLiteral("goto"),
        QStringLiteral("if"),           QStringLiteral("inline"),
        QStringLiteral("int"),          QStringLiteral("long"),
        QStringLiteral("mutable"),      QStringLiteral("namespace"),
        QStringLiteral("new"),          QStringLiteral("noexcept"),
        QStringLiteral("not"),          QStringLiteral("not_eq"),
        QStringLiteral("nullptr"),      QStringLiteral("operator"),
        QStringLiteral("or"),           QStringLiteral("or_eq"),
        QStringLiteral("private"),      QStringLiteral("protected"),
        QStringLiteral("public"),       QStringLiteral("register"),
        QStringLiteral("reinterpret_cast"), QStringLiteral("requires"),
        QStringLiteral("return"),       QStringLiteral("short"),
        QStringLiteral("signed"),       QStringLiteral("sizeof"),
        QStringLiteral("static"),       QStringLiteral("static_assert"),
        QStringLiteral("static_cast"),  QStringLiteral("struct"),
        QStringLiteral("switch"),       QStringLiteral("template"),
        QStringLiteral("this"),         QStringLiteral("thread_local"),
        QStringLiteral("throw"),        QStringLiteral("true"),
        QStringLiteral("try"),          QStringLiteral("typedef"),
        QStringLiteral("typeid"),       QStringLiteral("typename"),
        QStringLiteral("union"),        QStringLiteral("unsigned"),
        QStringLiteral("using"),        QStringLiteral("virtual"),
        QStringLiteral("void"),         QStringLiteral("volatile"),
        QStringLiteral("wchar_t"),      QStringLiteral("while"),
        QStringLiteral("xor"),          QStringLiteral("xor_eq")};
    return kw.contains(s);
}

// Reduce an arbitrary label to a valid (but not yet unique) C++ identifier:
// keep ASCII [A-Za-z0-9_], map every other character to '_', prefix a leading
// digit / empty result with '_', and dodge keywords with a trailing '_'.
QString toIdent(const QString &label)
{
    QString id;
    id.reserve(label.size());
    for (const QChar c : label) {
        const ushort u = c.unicode();
        const bool ascii = (u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z')
                           || (u >= '0' && u <= '9') || u == '_';
        id += ascii ? c : QLatin1Char('_');
    }
    if (id.isEmpty())
        id = QStringLiteral("_");
    if (id.at(0).isDigit())
        id.prepend(QLatin1Char('_'));
    if (isCppKeyword(id))
        id += QLatin1Char('_');
    return id;
}

// An ordered, collision-free label -> C++-identifier mapping. `ordered` keeps the
// input order (so the generated enum reads in model order); `byLabel` is the
// lookup used while emitting the builder.
struct IdentMap {
    QList<QPair<QString, QString>> ordered; // (label, identifier)
    QHash<QString, QString> byLabel;

    QString id(const QString &label) const { return byLabel.value(label); }
};

// Build the mapping for `labels`, de-colliding identifiers that sanitise to the
// same spelling (e.g. "a b" and "a-b" -> a_b, a_b_2) by appending _2, _3, ...
IdentMap buildIdentMap(const QStringList &labels)
{
    IdentMap m;
    QSet<QString> used;
    for (const QString &label : labels) {
        if (m.byLabel.contains(label))
            continue; // duplicate label; one enumerator suffices
        const QString base = toIdent(label);
        QString id = base;
        for (int n = 2; used.contains(id); ++n)
            id = base + QStringLiteral("_") + QString::number(n);
        used.insert(id);
        m.ordered.append({label, id});
        m.byLabel.insert(label, id);
    }
    return m;
}

// Collect the distinct state labels referenced anywhere in the definition, in a
// stable order (declared states first, then any extra referenced by initial /
// accept / transitions). Guards against a transition/initial/accept that names a
// state missing from def.states.
QStringList collectStates(const fsmdef::FsmDefinition &def)
{
    QStringList out = def.states;
    QSet<QString> seen(out.cbegin(), out.cend());
    auto add = [&](const QString &s) {
        if (!s.isEmpty() && !seen.contains(s)) {
            seen.insert(s);
            out << s;
        }
    };
    add(def.initial);
    for (const QString &a : def.accept)
        add(a);
    for (const fsmdef::Transition &t : def.tr) {
        add(QString::fromStdString(t.from));
        add(QString::fromStdString(t.to));
    }
    return out;
}

// Collect the distinct input symbols (ε excluded — it is not a member of Σ), in a
// stable order (declared symbols first, then any extra referenced by transitions).
QStringList collectSymbols(const fsmdef::FsmDefinition &def)
{
    QStringList out = def.symbols;
    QSet<QString> seen(out.cbegin(), out.cend());
    for (const fsmdef::Transition &t : def.tr) {
        const QString s = QString::fromStdString(t.sym);
        if (s.isEmpty() || fsmdef::isEpsilon(s))
            continue;
        if (!seen.contains(s)) {
            seen.insert(s);
            out << s;
        }
    }
    return out;
}

// Emit `enum class <name> { Id0, Id1, ... };` plus an inline name() table mapping
// each enumerator back to its original display label.
void writeEnum(QTextStream &ts, const QString &enumName, const IdentMap &map)
{
    ts << "enum class " << enumName << " {";
    bool first = true;
    for (const auto &[label, id] : map.ordered) {
        ts << (first ? " " : ", ") << id;
        first = false;
    }
    ts << (map.ordered.isEmpty() ? "};\n" : " };\n");
    ts << "inline std::string_view name(" << enumName << " v) {\n";
    ts << "  switch (v) {\n";
    for (const auto &[label, id] : map.ordered)
        ts << "  case " << enumName << "::" << id << ": return " << cppLit(label) << ";\n";
    ts << "  }\n  return \"?\";\n}\n\n";
}

// Export using generated enum identity types (see CppIdentity::Enum).
QString exportCppEnum(const fsmdef::FsmDefinition &def)
{
    const bool det = def.deterministic;
    const IdentMap states = buildIdentMap(collectStates(def));
    const IdentMap symbols = buildIdentMap(collectSymbols(def));
    const QString klass = det ? QStringLiteral("fsm::dfa<State, Event>")
                              : QStringLiteral("fsm::nfa<State, Event>");

    QString code;
    QTextStream ts(&code);
    ts << "#include \"fsm.hpp\"\n";
    ts << "#include <string_view>\n\n";
    ts << "// Generated by FSM Studio.\n";
    ts << (det ? "// A deterministic machine over strongly-typed enum states and symbols.\n"
               : "// A nondeterministic machine (ε-moves via on_eps) over strongly-typed "
                 "enum states and symbols.\n");
    ts << "// State/Event labels were sanitised to C++ identifiers; name() recovers the\n";
    ts << "// original display label (FSM Studio reads it back on import too).\n\n";
    writeEnum(ts, QStringLiteral("State"), states);
    writeEnum(ts, QStringLiteral("Event"), symbols);

    ts << "inline " << klass << " make_machine() {\n";
    ts << "  " << klass << " m;\n";
    if (!def.initial.isEmpty())
        ts << "  m.start(State::" << states.id(def.initial) << ");\n";
    for (const QString &a : def.accept)
        ts << "  m.accept(State::" << states.id(a) << ");\n";
    if (!def.tr.empty())
        ts << "\n";
    for (const fsmdef::Transition &t : def.tr) {
        const QString from = QString::fromStdString(t.from);
        const QString sym = QString::fromStdString(t.sym);
        const QString to = QString::fromStdString(t.to);
        if (!det && fsmdef::isEpsilon(sym))
            ts << "  m.on_eps(State::" << states.id(from) << ", State::" << states.id(to)
               << ");\n";
        else
            ts << "  m.on(State::" << states.id(from) << ", Event::" << symbols.id(sym)
               << ", State::" << states.id(to) << ");\n";
    }
    if (!def.entry.isEmpty() || !def.exit.isEmpty())
        ts << "\n";
    for (auto it = def.entry.cbegin(); it != def.entry.cend(); ++it)
        ts << "  m.on_entry(State::" << states.id(it.key()) << ", []{ /* "
           << commentSafe(it.value()) << " */ });\n";
    for (auto it = def.exit.cbegin(); it != def.exit.cend(); ++it)
        ts << "  m.on_exit(State::" << states.id(it.key()) << ", []{ /* "
           << commentSafe(it.value()) << " */ });\n";
    ts << "\n  m.undefined(fsm::on_undefined::ignore);\n";
    ts << "  return m;\n";
    ts << "}\n";
    return code;
}

} // namespace

QString exportCpp(const fsmdef::FsmDefinition &def, CppIdentity identity)
{
    if (identity == CppIdentity::Enum)
        return exportCppEnum(def);

    // A deterministic definition exports as the simpler fsm::dfa; a machine with
    // ε-moves or multiple targets per (from, symbol) exports as fsm::nfa.
    const bool det = def.deterministic;
    const QString klass = det ? QStringLiteral("fsm::dfa<std::string, std::string>")
                              : QStringLiteral("fsm::nfa<std::string, std::string>");

    QString code;
    QTextStream ts(&code);
    ts << "#include \"fsm.hpp\"\n";
    ts << "#include <string>\n\n";
    ts << "// Generated by FSM Studio.\n";
    ts << (det ? "// A deterministic machine over std::string states and symbols.\n"
               : "// A nondeterministic machine (ε-moves via on_eps) over std::string "
                 "states and symbols.\n");
    ts << "inline " << klass << " make_machine() {\n";
    ts << "  " << klass << " m;\n";
    if (!def.initial.isEmpty())
        ts << "  m.start(" << cppLit(def.initial) << ");\n";
    for (const QString &a : def.accept)
        ts << "  m.accept(" << cppLit(a) << ");\n";
    if (!def.tr.empty())
        ts << "\n";
    for (const fsmdef::Transition &t : def.tr) {
        const QString from = QString::fromStdString(t.from);
        const QString sym = QString::fromStdString(t.sym);
        const QString to = QString::fromStdString(t.to);
        if (!det && sym == fsmdef::kEpsilon)
            ts << "  m.on_eps(" << cppLit(from) << ", " << cppLit(to) << ");\n";
        else
            ts << "  m.on(" << cppLit(from) << ", " << cppLit(sym) << ", " << cppLit(to) << ");\n";
    }
    // Per-state entry/exit actions. The visualizer holds free-form text (not code),
    // so each action body is emitted as a comment stub for you to fill in.
    if (!def.entry.isEmpty() || !def.exit.isEmpty())
        ts << "\n";
    for (auto it = def.entry.cbegin(); it != def.entry.cend(); ++it)
        ts << "  m.on_entry(" << cppLit(it.key()) << ", []{ /* " << commentSafe(it.value())
           << " */ });\n";
    for (auto it = def.exit.cbegin(); it != def.exit.cend(); ++it)
        ts << "  m.on_exit(" << cppLit(it.key()) << ", []{ /* " << commentSafe(it.value())
           << " */ });\n";
    // The visualizer runs with ::ignore so stray input is harmless; switch to
    // ::halt for strict DFA / language-recognition semantics.
    ts << "\n  m.undefined(fsm::on_undefined::ignore);\n";
    ts << "  return m;\n";
    ts << "}\n";
    return code;
}

QString exportDot(const fsmdef::FsmDefinition &def)
{
    QString out;
    QTextStream ts(&out);
    ts << "digraph fsm {\n";
    ts << "  rankdir=LR;\n";
    ts << "  node [fontname=\"sans-serif\"];\n";
    ts << "  edge [fontname=\"sans-serif\"];\n";
    // Declare every state so isolated ones still appear; accepting = doublecircle.
    for (const QString &s : def.states)
        ts << "  " << dotQuote(s)
           << " [shape=" << (def.accept.contains(s) ? "doublecircle" : "circle") << "];\n";
    // Initial state: an arrow from a hidden point node.
    if (!def.initial.isEmpty()) {
        ts << "  __start [shape=point width=0.12];\n";
        ts << "  __start -> " << dotQuote(def.initial) << ";\n";
    }
    for (const fsmdef::Transition &t : def.tr)
        ts << "  " << dotQuote(QString::fromStdString(t.from)) << " -> "
           << dotQuote(QString::fromStdString(t.to))
           << " [label=" << dotQuote(QString::fromStdString(t.sym)) << "];\n";
    ts << "}\n";
    return out;
}

// Parse the std::string export form: on("from","sym","to") / on_eps / start /
// accept with string-literal arguments. Empty map if nothing recognisable.
static QVariantMap importCppString(const QString &code)
{
    auto addUnique = [](QStringList &list, const QString &v) {
        if (!v.isEmpty() && !list.contains(v))
            list << v;
    };
    QStringList states, symbols, accept, trLines;
    QString initial;

    // on("from", "symbol", "to")  — any receiver/variable, flexible whitespace.
    static const QRegularExpression onRe(QStringLiteral(
        R"RX(\.\s*on\s*\(\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*\))RX"));
    for (auto it = onRe.globalMatch(code); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        const QString f = unescapeCppLit(m.captured(1));
        QString s = unescapeCppLit(m.captured(2));
        const QString t = unescapeCppLit(m.captured(3));
        addUnique(states, f);
        addUnique(states, t);
        if (fsmdef::isEpsilon(s))
            s = fsmdef::kEpsilon; // ε is not an input symbol
        else
            addUnique(symbols, s);
        trLines << QStringLiteral("%1, %2, %3").arg(f, s, t);
    }
    // on_eps("from", "to")  — an ε-move (reads no input).
    static const QRegularExpression epsRe(QStringLiteral(
        R"RX(\.\s*on_eps\s*\(\s*"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*\))RX"));
    for (auto it = epsRe.globalMatch(code); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        const QString f = unescapeCppLit(m.captured(1));
        const QString t = unescapeCppLit(m.captured(2));
        addUnique(states, f);
        addUnique(states, t);
        trLines << QStringLiteral("%1, %2, %3").arg(f, fsmdef::kEpsilon, t);
    }
    // start("state")
    static const QRegularExpression startRe(
        QStringLiteral(R"RX(\.\s*start\s*\(\s*"((?:[^"\\]|\\.)*)"\s*\))RX"));
    const QRegularExpressionMatch sm = startRe.match(code);
    if (sm.hasMatch()) {
        initial = unescapeCppLit(sm.captured(1));
        addUnique(states, initial);
    }
    // accept("state")
    static const QRegularExpression accRe(
        QStringLiteral(R"RX(\.\s*accept\s*\(\s*"((?:[^"\\]|\\.)*)"\s*\))RX"));
    for (auto it = accRe.globalMatch(code); it.hasNext();) {
        const QString a = unescapeCppLit(it.next().captured(1));
        addUnique(accept, a);
        addUnique(states, a);
    }

    QVariantMap out;
    if (trLines.isEmpty() && initial.isEmpty() && accept.isEmpty())
        return out; // nothing recognisable
    out[QStringLiteral("symbols")] = symbols.join(QStringLiteral(", "));
    out[QStringLiteral("states")] = states.join(QStringLiteral(", "));
    out[QStringLiteral("transitions")] = trLines.join(QLatin1Char('\n'));
    out[QStringLiteral("initial")] = initial;
    out[QStringLiteral("accept")] = accept.join(QStringLiteral(", "));
    return out;
}

// Parse the enum-identity export form: start(State::X) / accept(State::X) /
// on(State::A, Event::b, State::C) / on_eps(State::A, State::C), recovering the
// original display labels from the generated name() tables (falling back to the
// enumerator identifier when a label is absent, e.g. a hand-written file). The
// `enum class State/Event { ... }` declarations seed the full alphabets so
// isolated states and unused symbols survive the round-trip. Empty map if
// nothing recognisable.
static QVariantMap importCppEnum(const QString &code)
{
    auto addUnique = [](QStringList &list, const QString &v) {
        if (!v.isEmpty() && !list.contains(v))
            list << v;
    };

    // name() tables:  case State::Ident: return "label";  (and Event::).
    QHash<QString, QString> stateLabel, eventLabel;
    static const QRegularExpression nameRe(QStringLiteral(
        R"RX(case\s+(State|Event)\s*::\s*(\w+)\s*:\s*return\s+"((?:[^"\\]|\\.)*)")RX"));
    for (auto it = nameRe.globalMatch(code); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        const QString ident = m.captured(2);
        const QString label = unescapeCppLit(m.captured(3));
        (m.captured(1) == QLatin1String("State") ? stateLabel : eventLabel).insert(ident, label);
    }
    const auto sLabel = [&](const QString &id) { return stateLabel.value(id, id); };
    const auto eLabel = [&](const QString &id) { return eventLabel.value(id, id); };

    QStringList states, symbols, accept, trLines;
    QString initial;

    // enum class State/Event { A, B, ... };  — seed the full alphabets in order.
    static const QRegularExpression enumRe(
        QStringLiteral(R"RX(enum\s+class\s+(State|Event)\s*\{([^}]*)\})RX"));
    for (auto it = enumRe.globalMatch(code); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        const bool isState = m.captured(1) == QLatin1String("State");
        const QStringList ids = m.captured(2).split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (const QString &raw : ids) {
            const QString id = raw.trimmed();
            if (id.isEmpty())
                continue;
            if (isState)
                addUnique(states, sLabel(id));
            else
                addUnique(symbols, eLabel(id));
        }
    }

    // on(State::A, Event::b, State::C)
    static const QRegularExpression onRe(QStringLiteral(
        R"RX(\.\s*on\s*\(\s*State::(\w+)\s*,\s*Event::(\w+)\s*,\s*State::(\w+)\s*\))RX"));
    for (auto it = onRe.globalMatch(code); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        const QString f = sLabel(m.captured(1)), s = eLabel(m.captured(2)), t = sLabel(m.captured(3));
        addUnique(states, f);
        addUnique(states, t);
        addUnique(symbols, s);
        trLines << QStringLiteral("%1, %2, %3").arg(f, s, t);
    }
    // on_eps(State::A, State::C)  — an ε-move (reads no input).
    static const QRegularExpression epsRe(QStringLiteral(
        R"RX(\.\s*on_eps\s*\(\s*State::(\w+)\s*,\s*State::(\w+)\s*\))RX"));
    for (auto it = epsRe.globalMatch(code); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        const QString f = sLabel(m.captured(1)), t = sLabel(m.captured(2));
        addUnique(states, f);
        addUnique(states, t);
        trLines << QStringLiteral("%1, %2, %3").arg(f, fsmdef::kEpsilon, t);
    }
    // start(State::X)
    static const QRegularExpression startRe(
        QStringLiteral(R"RX(\.\s*start\s*\(\s*State::(\w+)\s*\))RX"));
    const QRegularExpressionMatch sm = startRe.match(code);
    if (sm.hasMatch()) {
        initial = sLabel(sm.captured(1));
        addUnique(states, initial);
    }
    // accept(State::X)
    static const QRegularExpression accRe(
        QStringLiteral(R"RX(\.\s*accept\s*\(\s*State::(\w+)\s*\))RX"));
    for (auto it = accRe.globalMatch(code); it.hasNext();) {
        const QString a = sLabel(it.next().captured(1));
        addUnique(accept, a);
        addUnique(states, a);
    }

    QVariantMap out;
    if (trLines.isEmpty() && initial.isEmpty() && accept.isEmpty() && states.isEmpty())
        return out; // nothing recognisable
    out[QStringLiteral("symbols")] = symbols.join(QStringLiteral(", "));
    out[QStringLiteral("states")] = states.join(QStringLiteral(", "));
    out[QStringLiteral("transitions")] = trLines.join(QLatin1Char('\n'));
    out[QStringLiteral("initial")] = initial;
    out[QStringLiteral("accept")] = accept.join(QStringLiteral(", "));
    return out;
}

QVariantMap importCpp(const QString &code)
{
    // The two export forms are disjoint (string literals vs. State::/Event::
    // enumerators), so try the std::string form first and fall back to the enum
    // form only when it matched nothing.
    const QVariantMap asString = importCppString(code);
    if (!asString.isEmpty())
        return asString;
    return importCppEnum(code);
}

QVariantMap importDot(const QString &code)
{
    auto addUnique = [](QStringList &list, const QString &v) {
        if (!v.isEmpty() && !list.contains(v))
            list << v;
    };
    QStringList states, symbols, accept, trLines, startMarkers;
    QString initial;

    // Node statement: ID [attrs]  (also matches an edge target that carries attrs,
    // which is harmless — those have a label, not a shape).
    static const QRegularExpression nodeRe(
        QStringLiteral(R"RX(("(?:[^"\\]|\\.)*"|[A-Za-z_][A-Za-z0-9_]*)\s*\[([^\]]*)\])RX"));
    static const QRegularExpression dcRe(QStringLiteral(R"(shape\s*=\s*doublecircle)"));
    static const QRegularExpression ptRe(QStringLiteral(R"(shape\s*=\s*(?:point|none))"));
    // Pass 1: node shapes + declared states (in file order), minus start markers.
    for (auto it = nodeRe.globalMatch(code); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        const QString id = dotUnquote(m.captured(1));
        const QString attrs = m.captured(2);
        if (ptRe.match(attrs).hasMatch()) {
            addUnique(startMarkers, id);
            continue;
        }
        if (dcRe.match(attrs).hasMatch())
            addUnique(accept, id);
        addUnique(states, id);
    }
    // Pass 2: edges. ID -> ID [attrs]?
    static const QRegularExpression edgeRe(QStringLiteral(
        R"RX(("(?:[^"\\]|\\.)*"|[A-Za-z_][A-Za-z0-9_]*)\s*->\s*("(?:[^"\\]|\\.)*"|[A-Za-z_][A-Za-z0-9_]*)\s*(?:\[([^\]]*)\])?)RX"));
    static const QRegularExpression labelRe(
        QStringLiteral(R"RX(label\s*=\s*("(?:[^"\\]|\\.)*"|[^,\]\s]+))RX"));
    for (auto it = edgeRe.globalMatch(code); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        const QString from = dotUnquote(m.captured(1)), to = dotUnquote(m.captured(2));
        if (startMarkers.contains(from)) { // marker -> initial state
            if (initial.isEmpty())
                initial = to;
            addUnique(states, to);
            continue;
        }
        addUnique(states, from);
        addUnique(states, to);
        const QRegularExpressionMatch lm = labelRe.match(m.captured(3));
        if (lm.hasMatch()) {
            QString label = dotUnquote(lm.captured(1));
            if (!label.isEmpty()) {
                if (fsmdef::isEpsilon(label))
                    label = fsmdef::kEpsilon; // ε is not an input symbol
                else
                    addUnique(symbols, label);
                trLines << QStringLiteral("%1, %2, %3").arg(from, label, to);
            }
        }
    }

    QVariantMap out;
    if (trLines.isEmpty() && initial.isEmpty() && accept.isEmpty() && states.isEmpty())
        return out;
    out[QStringLiteral("symbols")] = symbols.join(QStringLiteral(", "));
    out[QStringLiteral("states")] = states.join(QStringLiteral(", "));
    out[QStringLiteral("transitions")] = trLines.join(QLatin1Char('\n'));
    out[QStringLiteral("initial")] = initial;
    out[QStringLiteral("accept")] = accept.join(QStringLiteral(", "));
    return out;
}

} // namespace fsmcodecs
