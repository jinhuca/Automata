#include "FsmViewModel.h"
#include "FsmViewModelInternal.h"

#include <QClipboard>
#include <QDateTime>
#include <QDir>
#include <QGuiApplication>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <QUuid>

#include <algorithm>

#include "Derivation.h"
#include "FsmCodecs.h"
#include "FsmClosure.h"
#include "FsmHandout.h"
#include "FsmConvert.h"
#include "FsmEquiv.h"
#include "FsmExercise.h"
#include "FsmFileStore.h"
#include "FsmGrammar.h"
#include "FsmLearn.h"
#include "FsmAnalyze.h"
#include "FsmMinimize.h"
#include "FsmNerode.h"
#include "FsmPump.h"
#include "FsmRegex.h"
#include "FsmTransduce.h"
#include "FsmToRegex.h"

FsmViewModel::FsmViewModel(QObject *parent)
    : QObject(parent)
{
    // Route the machine's transition trace / "ignored" notices into the log.
    m_machine.setLogger([this](const std::string &line) { appendLog(fsmbridge::toQ(line)); });

    m_timer = new QTimer(this);
    m_timer->setInterval(m_stepInterval); // tunable; one step is watchable
    connect(m_timer, &QTimer::timeout, this, [this] {
        if (m_cursor >= m_word.size()) { // reached the end of the word
            pause();
            return;
        }
        advance(); // consume the next symbol (aniSDDEmated)
        if (m_cursor >= m_word.size())
            pause();
    });

    restoreSavedDefinition();
}

FsmViewModel::~FsmViewModel() = default;

bool FsmViewModel::running() const
{
    return m_timer && m_timer->isActive();
}

QVariantList FsmViewModel::pathSets() const
{
    QVariantList out;
    const QList<QStringList> sets = fsmbridge::toQLists(m_machine.pathSets());
    out.reserve(sets.size());
    for (const QStringList &s : sets)
        out.push_back(s);
    return out;
}

// Per-step trace for the Log tab, rebuilt from the active-set path. sets[0] is the
// start set; step k consumes m_word[k-1], moving sets[k-1] -> sets[k]. Entry/exit
// action lines are listed for states entered (to \ from) / exited (from \ to).
QVariantList FsmViewModel::runTrace() const
{
    QVariantList out;
    const QList<QStringList> sets = fsmbridge::toQLists(m_machine.pathSets());
    const int total = static_cast<int>(m_word.size());
    for (int k = 1; k < sets.size(); ++k) {
        if (k - 1 >= total)
            break; // guard: never index past the loaded word
        const QStringList from = sets.at(k - 1);
        const QStringList to = sets.at(k);
        const QString sym = m_word.at(k - 1);

        QStringList entryLines, exitLines;
        for (const QString &s : to) // entered = to \ from
            if (!from.contains(s)) {
                const QString a = fsmbridge::mapValue(m_def.entry, s);
                if (!a.isEmpty())
                    entryLines << (to.size() > 1 ? QStringLiteral("%1: %2").arg(s, a) : a);
            }
        for (const QString &s : from) // exited = from \ to
            if (!to.contains(s)) {
                const QString a = fsmbridge::mapValue(m_def.exit, s);
                if (!a.isEmpty())
                    exitLines << (from.size() > 1 ? QStringLiteral("%1: %2").arg(s, a) : a);
            }

        QVariantMap row;
        row.insert(QStringLiteral("index"), k);
        row.insert(QStringLiteral("total"), total);
        row.insert(QStringLiteral("from"), from);
        row.insert(QStringLiteral("symbol"), sym);
        row.insert(QStringLiteral("to"), to);
        row.insert(QStringLiteral("entry"), entryLines);
        row.insert(QStringLiteral("exit"), exitLines);
        out.push_back(row);
    }
    return out;
}


void FsmViewModel::setDerivation(const QVariantList &steps)
{
    m_derivation = steps;
    emit derivationChanged();
}

void FsmViewModel::clearDerivation()
{
    if (m_derivation.isEmpty())
        return;
    m_derivation.clear();
    emit derivationChanged();
}

void FsmViewModel::setStepInterval(int ms)
{
    ms = std::clamp(ms, 100, 3000);
    if (ms == m_stepInterval)
        return;
    m_stepInterval = ms;
    if (m_timer)
        m_timer->setInterval(ms);
    emit stepIntervalChanged();
}

void FsmViewModel::copyToClipboard(const QString &text) const
{
    if (QClipboard *cb = QGuiApplication::clipboard())
        cb->setText(text);
}

void FsmViewModel::appendLog(const QString &line)
{
    if (m_suppressLog) // silent during a seek replay, so scrubbing doesn't spam the log
        return;
    m_log += line + QLatin1Char('\n');
    // Tagged activity events ([build]/[save]/[load]/...) get the wall-clock date +
    // time on the next, indented line (e.g. "[2026-03-12] 10:24:15"), so the Activity
    // list is easy to navigate. Raw transition traces (no leading tag) are untouched.
    if (line.startsWith(QLatin1Char('[')))
        m_log += QStringLiteral("    %1\n")
                     .arg(QDateTime::currentDateTime().toString(
                         QStringLiteral("[yyyy-MM-dd] HH:mm:ss")));
    emit logChanged();
}

void FsmViewModel::restoreSavedDefinition()
{
    // Fall back to the "even number of 1s" example on first launch.
    QSettings s;
    m_savedSymbols = s.value(QStringLiteral("def/symbols"), QStringLiteral("0, 1")).toString();
    m_savedStates = s.value(QStringLiteral("def/states"), QStringLiteral("even, odd")).toString();
    m_savedTransitions = s.value(QStringLiteral("def/transitions"),
                                 QStringLiteral(
                                     "even, 0, even\neven, 1, odd\nodd, 0, odd\nodd, 1, even"))
                             .toString();
    m_savedInitial = s.value(QStringLiteral("def/initial"), QStringLiteral("even")).toString();
    m_savedAccept = s.value(QStringLiteral("def/accept"), QStringLiteral("even")).toString();
    m_savedActions = s.value(QStringLiteral("def/actions"), QString()).toString();
    m_savedStrict = s.value(QStringLiteral("def/strict"), false).toBool();
}

void FsmViewModel::persistDefinition(const QString &symbolsCsv,
                                     const QString &statesCsv,
                                     const QString &transitionsText,
                                     const QString &initial,
                                     const QString &acceptCsv,
                                     const QString &actionsText,
                                     bool strict)
{
    QSettings s;
    s.setValue(QStringLiteral("def/symbols"), symbolsCsv);
    s.setValue(QStringLiteral("def/states"), statesCsv);
    s.setValue(QStringLiteral("def/transitions"), transitionsText);
    s.setValue(QStringLiteral("def/initial"), initial);
    s.setValue(QStringLiteral("def/accept"), acceptCsv);
    s.setValue(QStringLiteral("def/actions"), actionsText);
    s.setValue(QStringLiteral("def/strict"), strict);
}

void FsmViewModel::build(const QString &symbolsCsv,
                         const QString &statesCsv,
                         const QString &transitionsText,
                         const QString &initial,
                         const QString &acceptCsv,
                         const QString &actionsText,
                         bool strict)
{
    stopRun();
    m_word.clear(); // a fresh definition has no loaded run
    m_typedWord.clear();
    m_cursor = 0;
    // Persist the raw definition so the form reloads on next launch.
    persistDefinition(symbolsCsv, statesCsv, transitionsText, initial, acceptCsv, actionsText,
                      strict);

    // Parse + validate (pure); publish the possibly-augmented definition either way.
    fsmdef::ParseResult r = fsmbridge::parseDefinition(symbolsCsv,
                                                       statesCsv,
                                                       transitionsText,
                                                       initial,
                                                       acceptCsv,
                                                       actionsText,
                                                       strict);
    m_def = std::move(r.def);
    m_warnings = fsmbridge::toQ(r.warnings);
    m_error = fsmbridge::toQ(r.error);

    // Fan the located diagnostics out into the four per-field/severity line lists
    // the editors' LineHighlighters bind to, plus the per-line message maps the
    // hover tooltips read.
    m_txErrorLines.clear();
    m_txWarningLines.clear();
    m_actErrorLines.clear();
    m_actWarningLines.clear();
    m_txMessages.clear();
    m_actMessages.clear();
    for (const fsmdef::Diagnostic &d : r.diagnostics) {
        if (d.field == "transitions") {
            (d.error ? m_txErrorLines : m_txWarningLines).append(d.line);
            m_txMessages[d.line].append(fsmbridge::toQ(d.message));
        } else if (d.field == "actions") {
            (d.error ? m_actErrorLines : m_actWarningLines).append(d.line);
            m_actMessages[d.line].append(fsmbridge::toQ(d.message));
        }
    }

    emit definitionChanged();

    if (!m_error.isEmpty()) {
        appendLog(QStringLiteral("[build] error: %1").arg(m_error));
        m_machine.clear();
        emit runChanged();
        return;
    }
    for (const QString &w : std::as_const(m_warnings))
        appendLog(QStringLiteral("[build] warning: %1").arg(w));

    m_machine.build(m_def);
    appendLog(QStringLiteral("[build] %1 (%2 states, %3 symbols, %4 transitions; start = %5)")
                  .arg(m_def.deterministic ? QStringLiteral("DFA") : QStringLiteral("NFA"))
                  .arg(m_def.states.size())
                  .arg(m_def.symbols.size())
                  .arg(m_def.tr.size())
                  .arg(fsmbridge::toQ(m_def.initial)));
    emit runChanged();
}

QString FsmViewModel::transitionMessageAt(int line) const
{
    return m_txMessages.value(line).join(QLatin1Char('\n'));
}

QString FsmViewModel::actionMessageAt(int line) const
{
    return m_actMessages.value(line).join(QLatin1Char('\n'));
}

void FsmViewModel::step(const QString &symbol)
{
    pause(); // a manual single-step halts any running animation
    // Stepping the next symbol of the loaded run just advances through it, so a
    // manual walk along a loaded/typed word keeps the whole sequence (and its
    // "step k / N" count) intact rather than collapsing it to a single step.
    if (m_cursor < m_word.size() && m_word.at(m_cursor) == symbol) {
        advance();
        return;
    }
    // Otherwise this diverges from (or extends past) the loaded word: keep the
    // steps up to the cursor, then append this symbol as the new continuation, so
    // the hand-built path is still a proper playback sequence.
    if (m_cursor < m_word.size())
        m_word = m_word.mid(0, m_cursor);
    m_word.append(symbol);
    m_cursor = m_word.size();
    doStep(symbol); // apply + animate (emits runChanged with the new cursor)
}

void FsmViewModel::doStep(const QString &symbol)
{
    if (!m_machine.built())
        return;
    const bool fired = m_machine.step(symbol.toStdString());
    emit runChanged();
    if (fired)
        emit stepped();
}

// Consume the next symbol of the loaded word (animated: fires `stepped` so the
// view slides the token along the edge). Used by stepForward() and the play timer.
void FsmViewModel::advance()
{
    if (!m_machine.built() || m_cursor >= m_word.size())
        return;
    const QString sym = m_word.at(m_cursor);
    ++m_cursor;
    doStep(sym); // emits runChanged (reads the new cursor) + stepped
}

// Silent, deterministic replay to `pos` symbols consumed: reset the machine and
// re-apply the first `pos` tokens with logging suppressed, so seeking/scrubbing
// jumps without animation or log spam. The trace (path) rebuilds to match.
void FsmViewModel::applyCursor(int pos)
{
    if (!m_machine.built())
        return;
    pos = std::clamp(pos, 0, static_cast<int>(m_word.size()));
    m_suppressLog = true;
    m_machine.reset();
    for (int k = 0; k < pos; ++k)
        m_machine.step(m_word.at(k).toStdString());
    m_suppressLog = false;
    m_cursor = pos;
    emit runChanged();
}

void FsmViewModel::loadWord(const QString &word)
{
    pause();
    // Tokenise by whitespace and commas, so multi-character symbols are supported
    // ("coin push" or "1,0,1").
    static const QRegularExpression sep(QStringLiteral("[\\s,]+"));
    m_word = word.split(sep, Qt::SkipEmptyParts);
    m_typedWord = m_word; // the textbox word is the anchor Restart returns to
    m_cursor = 0;
    if (m_machine.built())
        applyCursor(0); // rewind to the start (silent)
    else
        emit runChanged();
}

void FsmViewModel::runWord(const QString &word)
{
    if (!m_machine.built())
        return;
    loadWord(word);
    if (m_word.isEmpty())
        return;
    appendLog(QStringLiteral("[run] %1").arg(m_word.join(' ')));
    play();
}

void FsmViewModel::seek(int pos)
{
    pause();
    applyCursor(pos);
}

void FsmViewModel::stepForward()
{
    pause();
    advance();
}

void FsmViewModel::stepBack()
{
    pause();
    if (m_cursor > 0)
        applyCursor(m_cursor - 1);
}

void FsmViewModel::restart()
{
    pause();
    m_word = m_typedWord; // discard any manual-step divergence; back to the typed word
    applyCursor(0);       // reset machine + rewind; runLen now = typed-word length
}

void FsmViewModel::play()
{
    if (!m_machine.built() || m_word.isEmpty())
        return;
    if (m_cursor >= m_word.size()) { // at the end -> replay the typed word from the start
        m_word = m_typedWord;
        applyCursor(0);
    }
    m_timer->start();
    emit runChanged();
}

void FsmViewModel::pause()
{
    if (m_timer && m_timer->isActive()) {
        m_timer->stop();
        emit runChanged();
    }
}

void FsmViewModel::reset()
{
    pause();
    m_word = m_typedWord; // like restart(): drop manual divergence, back to the typed word
    m_machine.reset();    // logs "[reset] -> X" when built
    m_cursor = 0;         // rewind the transport (keeps the typed word)
    emit runChanged();
}

// Legacy name kept for callers (build/clearAll): halt any auto-play.
void FsmViewModel::stopRun()
{
    pause();
}


void FsmViewModel::clearAll()
{
    stopRun();
    m_word.clear();
    m_typedWord.clear();
    m_cursor = 0;
    m_def = fsmdef::FsmDefinition{};
    m_error.clear();
    m_warnings.clear();
    m_machine.clear();
    m_log.clear();
    emit definitionChanged();
    emit logChanged();
    emit runChanged();
}
