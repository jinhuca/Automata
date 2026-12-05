#pragma once

// Generator-console lifecycle model, expressed with the generic fsm::dfa library.
//
// This is a STANDALONE SIMULATION of the FaraStar Generator GUI's therapy control
// loop (cap_gui_commercial_dev `MainScreen::ControlState`). It does not touch and
// is not linked against the production GUI. Inputs are the two real classes the
// console reacts to — console messages (UART/CAN) and user interactions (GUI /
// footswitch) — plus the internal timers. See README.md for the full mapping and
// the "dated hypothesis" reconciliation note.
//
// A single authoritative transition table (kEdges) drives BOTH the live dfa (with
// guards + entry actions) and the Studio-JSON export, so the two never drift.

#include "fsm.hpp"

#include <functional>
#include <ostream>
#include <set>
#include <string>
#include <vector>

namespace console_sim {

// ---- States: MainScreen::ControlState (the 8 live states; PACE_CAPTURE is a
// documented no-op threshold in the GUI and is not a visited state here). --------
inline const std::vector<std::string>& states()
{
    static const std::vector<std::string> s{
        "CATHETER_DISCONNECTED", "SYSTEM_READY", "CHARGING",       "CHARGED",
        "ABLATE_READY",          "ABLATE_ACTIVE", "ABLATE_COMPLETE", "COOLDOWN"};
    return s;
}
inline const std::string& initialState()
{
    static const std::string s = "CATHETER_DISCONNECTED";
    return s;
}
// A delivery completed — marked accepting so the Studio shows a meaningful ring.
inline const std::string& acceptState()
{
    static const std::string s = "ABLATE_COMPLETE";
    return s;
}

// ---- Guard side-conditions (the sibling flags on MainScreen that gate therapy). -
struct Flags {
    bool pace = false;  // m_paceEnable
    bool sync = true;   // m_syncMode  (sync is the gated mode; async bypasses pace)
    bool cqm = true;    // cqmPassed
    bool cath = false;  // m_cathConnected
    bool dump = false;  // m_dumpActive
};

// Guard ids on an edge: mirror isAblationAllowed() / therapyButtonAllowed().
enum Guard { G_NONE = 0, G_PREPARE = 1, G_CONFIRM = 2, G_DELIVER = 3 };

// ---- The authoritative transition table: from --symbol--> to (+ guard). --------
struct Edge {
    const char* from;
    const char* sym;
    const char* to;
    int guard;
};

inline const std::vector<Edge>& edges()
{
    static const std::vector<Edge> e = [] {
        std::vector<Edge> v{
            // catheter connect
            {"CATHETER_DISCONNECTED", "dev:cath_connected", "SYSTEM_READY", G_NONE},
            // forward therapy path
            {"SYSTEM_READY", "usr:prepare", "CHARGING", G_PREPARE},
            {"SYSTEM_READY", "dev:charging", "CHARGING", G_PREPARE},  // UART 0x31 CHARGING -> prepare
            {"CHARGING", "tmr:charge_done", "CHARGED", G_NONE},
            {"CHARGED", "usr:confirm", "ABLATE_READY", G_CONFIRM},
            {"ABLATE_READY", "usr:deliver", "ABLATE_ACTIVE", G_DELIVER},
            {"ABLATE_ACTIVE", "dev:ablate_complete", "ABLATE_COMPLETE", G_NONE},  // UART 0x31
            {"ABLATE_ACTIVE", "tmr:ablate_done", "ABLATE_COMPLETE", G_NONE},      // local USE_ABLATE_TIMER
            {"ABLATE_COMPLETE", "tmr:complete_done", "COOLDOWN", G_NONE},
            {"COOLDOWN", "tmr:cooldown_done", "CHARGED", G_NONE},
            // timeouts
            {"CHARGED", "tmr:charged_timeout", "SYSTEM_READY", G_NONE},
            {"ABLATE_READY", "tmr:ablate_ready_timeout", "CHARGED", G_NONE},
            // CONTINUE? (reset the countdown, stay put)
            {"CHARGED", "usr:continue", "CHARGED", G_NONE},
            {"ABLATE_READY", "usr:continue", "ABLATE_READY", G_NONE},
            // popup dismissal -> returnToChargedAfterMessage (recovery)
            {"CHARGING", "usr:dismiss", "SYSTEM_READY", G_NONE},  // half-charge has no stored energy
            {"CHARGED", "usr:dismiss", "CHARGED", G_NONE},
            {"ABLATE_READY", "usr:dismiss", "CHARGED", G_NONE},
            {"ABLATE_ACTIVE", "usr:dismiss", "CHARGED", G_NONE},
            {"ABLATE_COMPLETE", "usr:dismiss", "CHARGED", G_NONE},
        };
        // error / E-STOP strand the loop in place (self-loop; cleared by usr:dismiss).
        for (const char* s : {"CHARGING", "CHARGED", "ABLATE_READY", "ABLATE_ACTIVE"}) {
            v.push_back({s, "dev:error", s, G_NONE});
            v.push_back({s, "dev:estop", s, G_NONE});
        }
        // cancel / fault / device-return-to-idle from any active state -> SYSTEM_READY.
        for (const char* s : {"CHARGING", "CHARGED", "ABLATE_READY", "ABLATE_ACTIVE",
                              "ABLATE_COMPLETE", "COOLDOWN"}) {
            v.push_back({s, "usr:cancel", "SYSTEM_READY", G_NONE});
            v.push_back({s, "dev:fault", "SYSTEM_READY", G_NONE});
            v.push_back({s, "dev:system_ready", "SYSTEM_READY", G_NONE});  // UART 0x31 SYSTEM_READY
        }
        // catheter disconnect from anywhere (except already-disconnected) -> idle.
        for (const std::string& s : states())
            if (s != "CATHETER_DISCONNECTED")
                v.push_back({s.c_str(), "dev:cath_disconnected", "CATHETER_DISCONNECTED", G_NONE});
        return v;
    }();
    return e;
}

// Per-state entry side effects (logged — the sim performs no real IO).
inline std::string entryAction(const std::string& state)
{
    if (state == "CHARGING") return "send 0x31=CHARGING; start chargeTimer; play Preparing";
    if (state == "CHARGED") return "seed chargedTimeout; start chargedTimeoutTimer";
    if (state == "ABLATE_READY") return "send 0x31=ABLATE_READY; seed ablateReadyTimeout";
    if (state == "ABLATE_ACTIVE") return "send 0x31=ABLATE_ACTIVE; setOutputGPIO(true); arm ablateTimer";
    if (state == "ABLATE_COMPLETE") return "deliveries++; lock workflow edits; setOutputGPIO(false)";
    if (state == "COOLDOWN") return "send 0x31=COOLDOWN; start cooldownTimer";
    if (state == "SYSTEM_READY") return "returnToIdle; reset continues";
    if (state == "CATHETER_DISCONNECTED") return "catheter disconnected; stop control-loop timers";
    return {};
}

// The ordered input alphabet (structural symbols only; flag:* are not transitions).
inline std::vector<std::string> symbols()
{
    std::vector<std::string> out;
    std::set<std::string> seen;
    for (const Edge& e : edges())
        if (seen.insert(e.sym).second) out.push_back(e.sym);
    return out;
}

// --------------------------------------------------------------------------------
// The live model: an fsm::dfa plus the guard flags, driven one token at a time.
// --------------------------------------------------------------------------------
class ConsoleModel {
 public:
    using Logger = std::function<void(const std::string&)>;

    explicit ConsoleModel(Logger log) : m_log(std::move(log)) { build(); }

    Flags& flags() { return m_flags; }
    std::string current() const { return m_dfa.current(); }
    bool accepted() const { return m_dfa.accepted(); }

    // Apply one "channel:symbol" token. flag:* / dev:dump_* update guard flags only
    // (no transition); dev:cath_* update the flag AND step; everything else steps.
    // Returns true iff a transition fired.
    bool apply(const std::string& token)
    {
        if (setFlag(token)) return false;  // pure guard-flag update

        bool touchesCath = (token == "dev:cath_connected" || token == "dev:cath_disconnected");
        if (token == "dev:cath_connected") m_flags.cath = true;
        if (token == "dev:cath_disconnected") m_flags.cath = false;

        const std::string from = m_dfa.current();
        const bool fired = m_dfa.step(token);
        if (!fired && !touchesCath)
            m_log("    [no effect] " + token + " in " + from + guardReason(token, from));
        return fired;
    }

    // Emit the structural model as an FSM Studio document (guards/actions omitted —
    // a plain DFA can't encode them; the C++ sim is the guard-faithful artifact).
    void emitStudioJson(std::ostream& os) const;

 private:
    void build()
    {
        m_dfa = fsm::dfa<std::string, std::string>{};
        m_dfa.start(initialState());
        m_dfa.accept(acceptState());
        for (const Edge& e : edges()) {
            if (e.guard == G_NONE)
                m_dfa.on(e.from, e.sym, e.to);
            else {
                const int g = e.guard;
                m_dfa.on(e.from, e.sym, e.to, [this, g] { return guardPasses(g); });
            }
        }
        // Register entry actions (logged) + the transition observer.
        for (const std::string& s : states()) {
            const std::string txt = entryAction(s);
            if (!txt.empty())
                m_dfa.on_entry(s, [this, s, txt] { m_log("      > entry(" + s + "): " + txt); });
        }
        m_dfa.subscribe([this](const fsm::transition<std::string, std::string>& t) {
            m_log("    " + t.from + " --" + t.symbol + "--> " + t.to);
        });
        // GUI semantics: an input with no defined/guard-passing edge is ignored
        // (the loop stays put) rather than halting.
        m_dfa.undefined(fsm::on_undefined::ignore);
        m_dfa.reset();
    }

    bool guardPasses(int g) const
    {
        switch (g) {
        case G_PREPARE: return (m_flags.pace || !m_flags.sync) && m_flags.cqm && !m_flags.dump;
        case G_CONFIRM:
            return (m_flags.pace || !m_flags.sync) && m_flags.cqm && m_flags.cath && !m_flags.dump;
        case G_DELIVER: return m_flags.cath && m_flags.cqm && !m_flags.dump;
        default: return true;
        }
    }

    // A human-readable reason when a guarded user action was rejected.
    std::string guardReason(const std::string& token, const std::string& from) const
    {
        int g = G_NONE;
        if (token == "usr:prepare" && from == "SYSTEM_READY") g = G_PREPARE;
        else if (token == "usr:confirm" && from == "CHARGED") g = G_CONFIRM;
        else if (token == "usr:deliver" && from == "ABLATE_READY") g = G_DELIVER;
        if (g == G_NONE || guardPasses(g)) return {};
        if ((g == G_PREPARE || g == G_CONFIRM) && !(m_flags.pace || !m_flags.sync))
            return " — must enable pacing before proceeding";
        if (!m_flags.cqm) return " — CQM not passed";
        if ((g == G_CONFIRM || g == G_DELIVER) && !m_flags.cath) return " — catheter not connected";
        if (m_flags.dump) return " — capacitor dump active";
        return " — guard blocked";
    }

    // flag:* and dev:dump_* set a guard flag without stepping. Returns true if handled.
    bool setFlag(const std::string& t)
    {
        if (t == "flag:pace_on") { m_flags.pace = true; return logFlag("pace", true); }
        if (t == "flag:pace_off") { m_flags.pace = false; return logFlag("pace", false); }
        if (t == "flag:sync") { m_flags.sync = true; return logFlag("sync", true); }
        if (t == "flag:async") { m_flags.sync = false; return logFlag("sync", false); }
        if (t == "flag:cqm_pass") { m_flags.cqm = true; return logFlag("cqm", true); }
        if (t == "flag:cqm_fail") { m_flags.cqm = false; return logFlag("cqm", false); }
        if (t == "dev:dump_start") { m_flags.dump = true; return logFlag("dump", true); }
        if (t == "dev:dump_stop") { m_flags.dump = false; return logFlag("dump", false); }
        return false;
    }
    bool logFlag(const std::string& name, bool v)
    {
        m_log("    [flag] " + name + " = " + (v ? "true" : "false"));
        return true;
    }

    Flags m_flags;
    fsm::dfa<std::string, std::string> m_dfa;
    Logger m_log;
};

// Minimal JSON string escaper (states/symbols are identifier-like; transitions
// carry embedded newlines that must become \n).
inline std::string jsonEscape(const std::string& s)
{
    std::string out;
    for (char c : s) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        default: out += c;
        }
    }
    return out;
}

inline std::string joinCsv(const std::vector<std::string>& v)
{
    std::string out;
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (i) out += ", ";
        out += v[i];
    }
    return out;
}

inline void ConsoleModel::emitStudioJson(std::ostream& os) const
{
    std::string tr;
    for (std::size_t i = 0; i < edges().size(); ++i) {
        const Edge& e = edges()[i];
        if (i) tr += "\n";
        tr += std::string(e.from) + ", " + e.sym + ", " + e.to;
    }
    // A normal-cycle replay word (structural symbols only — no flag:* tokens).
    const std::string word =
        "dev:cath_connected usr:prepare tmr:charge_done usr:confirm usr:deliver "
        "dev:ablate_complete tmr:complete_done tmr:cooldown_done";

    os << "{\n";
    os << "    \"version\": 1,\n";
    os << "    \"definition\": {\n";
    os << "        \"symbols\": \"" << jsonEscape(joinCsv(symbols())) << "\",\n";
    os << "        \"states\": \"" << jsonEscape(joinCsv(states())) << "\",\n";
    os << "        \"transitions\": \"" << jsonEscape(tr) << "\",\n";
    os << "        \"initial\": \"" << jsonEscape(initialState()) << "\",\n";
    os << "        \"accept\": \"" << jsonEscape(acceptState()) << "\",\n";
    os << "        \"actions\": \"\"\n";
    os << "    },\n";
    os << "    \"run\": { \"stepInterval\": 700, \"word\": \"" << jsonEscape(word) << "\" }\n";
    os << "}\n";
}

}  // namespace console_sim
