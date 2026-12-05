#include "FsmMachine.h"

#include <QVariantMap>

#include <algorithm>

namespace {
// The active set as a sorted QStringList, for stable display and highlighting.
QStringList toSortedList(const std::set<std::string>& states)
{
    QStringList out;
    out.reserve(static_cast<int>(states.size()));
    for (const std::string& s : states)
        out << QString::fromStdString(s);
    out.sort();
    return out;
}

// "{q0, q1}" (or "∅") — a human-readable label for an active set / log line.
QString setLabel(const QStringList& states)
{
    if (states.isEmpty())
        return QStringLiteral("∅");
    return QStringLiteral("{%1}").arg(states.join(QStringLiteral(", ")));
}
}  // namespace

void FsmMachine::build(const fsmdef::FsmDefinition& def)
{
    m_nfa = fsm::nfa<std::string, std::string>{};
    m_nfa.start(def.initial.toStdString());
    for (const QString& a : def.accept)
        m_nfa.accept(a.toStdString());
    for (const fsmdef::Transition& t : def.tr) {
        if (QString::fromStdString(t.sym) == fsmdef::kEpsilon)
            m_nfa.on_eps(t.from, t.to);
        else
            m_nfa.on(t.from, t.sym, t.to);
    }
    m_deterministic = def.deterministic;

    // Surface the per-state entry/exit actions: fire the library's on_entry/on_exit
    // hooks (fired as states join/leave the active set) and route the action text
    // into the activity log.
    for (auto it = def.entry.cbegin(); it != def.entry.cend(); ++it) {
        const std::string s = it.key().toStdString();
        const QString txt = it.value();
        m_nfa.on_entry(s, [this, key = it.key(), txt] {
            if (m_log)
                m_log(QStringLiteral("    » entry(%1): %2").arg(key, txt));
        });
    }
    for (auto it = def.exit.cbegin(); it != def.exit.cend(); ++it) {
        const std::string s = it.key().toStdString();
        const QString txt = it.value();
        m_nfa.on_exit(s, [this, key = it.key(), txt] {
            if (m_log)
                m_log(QStringLiteral("    » exit(%1): %2").arg(key, txt));
        });
    }

    // GUI semantics: a symbol no active state can take is ignored (the active set
    // stays put and keeps running) rather than emptying the set, so stepping stray
    // symbols is harmless.
    m_nfa.undefined(fsm::on_undefined::ignore);
    m_nfa.subscribe([this](const fsm::transition<std::string, std::string>& t) {
        const QString from = QString::fromStdString(t.from);
        const QString sym = QString::fromStdString(t.symbol);
        const QString to = QString::fromStdString(t.to);
        QVariantMap m;
        m["from"] = from;
        m["symbol"] = sym;
        m["to"] = to;
        m_firedEdges.push_back(m);
        if (m_log)
            m_log(QStringLiteral("    %1 --%2--> %3").arg(from, sym, to));
    });
    m_nfa.reset();
    m_built = true;
    m_firedEdges.clear();
    refresh();
    m_pathSets = QList<QStringList>{m_active};
}

bool FsmMachine::step(const QString& symbol)
{
    if (!m_built)
        return false;
    m_firedEdges.clear();
    const QStringList from = m_active;
    const bool fired = m_nfa.step(symbol.toStdString());
    refresh();
    if (fired) {
        m_pathSets << m_active;  // extend the active-set trace
    } else if (m_log) {
        m_log(QStringLiteral("    [ignored] %1 has no transition from %2")
                  .arg(symbol, setLabel(from)));
    }
    return fired;
}

void FsmMachine::reset()
{
    if (m_built) {
        m_firedEdges.clear();
        m_nfa.reset();
        refresh();
        m_pathSets = QList<QStringList>{m_active};
        if (m_log)
            m_log(QStringLiteral("[reset] -> %1").arg(setLabel(m_active)));
    } else {
        refresh();
    }
}

void FsmMachine::clear()
{
    m_built = false;
    m_deterministic = true;
    m_active.clear();
    m_live = false;
    m_accepted = false;
    m_available.clear();
    m_pathSets.clear();
    m_firedEdges.clear();
}

bool FsmMachine::accepts(const QStringList& word) const
{
    std::vector<std::string> w;
    w.reserve(word.size());
    for (const QString& s : word)
        w.push_back(s.toStdString());
    return m_nfa.accepts(w);
}

void FsmMachine::refresh()
{
    if (m_built) {
        m_active = toSortedList(m_nfa.current());
        m_live = m_nfa.live();
        m_accepted = m_nfa.accepted();
        m_available.clear();
        for (const std::string& s : m_nfa.available())
            m_available << QString::fromStdString(s);
    } else {
        m_active.clear();
        m_live = false;
        m_accepted = false;
        m_available.clear();
    }
}
