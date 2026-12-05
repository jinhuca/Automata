#pragma once

#include <QMap>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

#include <string>
#include <vector>

// The canonical FSM definition model plus the text parser/validator that
// produces it. Pure (QString-only, no QObject / no fsm::dfa / no QSettings), so
// it is unit-testable in isolation. FsmViewModel orchestrates it; FsmMachine and
// FsmCodecs consume the resulting model.
namespace fsmdef {

// One transition as plain data (shared by the machine and the codecs).
struct Transition {
    std::string from, sym, to;
};

// A parsed, validated definition: symbols Σ, states S, transitions δ, initial
// state s₀, accepting states F. Supports nondeterminism (several transitions may
// share a (from, symbol)) and ε-moves (a transition whose symbol is kEpsilon,
// which is never a member of Σ).
struct FsmDefinition {
    QStringList states, symbols, accept;
    QString initial;
    std::vector<Transition> tr;  // typed transitions, in input order
    QVariantList transitions;    // QML-facing mirror: [{from, symbol, to}, ...]
    // Per-state entry/exit action text (UML-style). Only states with a non-empty
    // action appear. entryActions/exitActions are QML-facing mirrors of the same.
    QMap<QString, QString> entry, exit;
    QVariantMap entryActions, exitActions;
    // True when the definition is in fact deterministic: no ε-moves and no
    // (from, symbol) with more than one target. Drives the DFA/NFA badge and lets
    // the codecs emit the simpler fsm::dfa form.
    bool deterministic = true;
};

// Canonical stored/display form of the empty-string (ε) symbol. A transition with
// this symbol is an ε-move; it is never added to Σ.
extern const QString kEpsilon;

// True if `sym` is any accepted spelling of ε (ε, λ, "eps", "epsilon", "lambda";
// case-insensitive). Used to normalise a transition's symbol to kEpsilon.
bool isEpsilon(const QString& sym);

// A located diagnostic: which line of which form field an issue sits on, and
// whether it is blocking (an error, red) or advisory (a warning, amber). Only the
// line-oriented fields carry these — field is "transitions" or "actions" and line
// is the 0-based line index within that field's text (= the QTextDocument block
// number), so the editor can underline the offending line.
struct Diagnostic {
    QString field;
    int line = -1;
    bool error = false;
    QString message;  // the same human-readable text as the matching warnings entry
};

// Outcome of a parse: the (possibly augmented) definition, non-fatal warnings
// (duplicates, inferred/undeclared names, malformed lines, nondeterminism), a
// fatal error that blocks building the machine (empty when the parse is OK), and
// per-line diagnostics for the line-oriented fields (transitions/actions).
struct ParseResult {
    FsmDefinition def;
    QStringList warnings;
    QString error;
    std::vector<Diagnostic> diagnostics;
};

// Split a comma/newline-separated list into trimmed, non-empty tokens.
QStringList splitCsv(const QString& s);

// Parse the five form fields. transitionsText is a list of "from, symbol, to"
// triples separated by ';' or newlines. Undeclared states/symbols are inferred
// (with a warning); a redefined (from, symbol) keeps the last target (with a
// warning); malformed/empty lines are skipped (with a warning).
// actionsText is a list of "state : entry : exit" lines (either action may be
// blank); an action naming an unknown state is dropped with a warning.
//
// When `strict` is true, the forgiving repairs above become fatal instead: an
// undeclared state/symbol, a malformed/empty/duplicate line, a duplicate name, a
// redefined action, and an accept/action naming an unknown state each count as a
// validation error that blocks the build (r.error is a summary; every offending
// item is still listed individually in r.warnings). Legitimate NFA constructs —
// nondeterminism and ε-moves — stay informational warnings in both modes, so a
// valid NFA always builds. The (possibly augmented) definition is NOT mutated for
// rejected items in strict mode, so a blocked build leaves no phantom
// states/symbols/transitions behind.
ParseResult parseDefinition(const QString& symbolsCsv, const QString& statesCsv,
                            const QString& transitionsText, const QString& initial,
                            const QString& acceptCsv, const QString& actionsText,
                            bool strict = false);

}  // namespace fsmdef
