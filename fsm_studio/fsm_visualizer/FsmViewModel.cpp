#include "FsmViewModel.h"

#include <QClipboard>
#include <QDateTime>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>

#include <algorithm>

#include "FsmCodecs.h"
#include "FsmConvert.h"
#include "FsmFileStore.h"

FsmViewModel::FsmViewModel(QObject *parent)
    : QObject(parent)
{
    // Route the machine's transition trace / "ignored" notices into the log.
    m_machine.setLogger([this](const QString &line) { appendLog(line); });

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
    const QList<QStringList> sets = m_machine.pathSets();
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
    const QList<QStringList> sets = m_machine.pathSets();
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
                const QString a = m_def.entry.value(s);
                if (!a.isEmpty())
                    entryLines << (to.size() > 1 ? QStringLiteral("%1: %2").arg(s, a) : a);
            }
        for (const QString &s : from) // exited = from \ to
            if (!to.contains(s)) {
                const QString a = m_def.exit.value(s);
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

QVariantMap FsmViewModel::convertToDfa() const
{
    QVariantMap out;
    if (!m_machine.built())
        return out;
    const fsmdef::FsmDefinition dfa = fsmconvert::toDfa(m_def);

    QStringList trLines;
    trLines.reserve(static_cast<int>(dfa.tr.size()));
    for (const fsmdef::Transition &t : dfa.tr)
        trLines << QStringLiteral("%1, %2, %3")
                       .arg(QString::fromStdString(t.from),
                            QString::fromStdString(t.sym),
                            QString::fromStdString(t.to));

    out[QStringLiteral("symbols")] = dfa.symbols.join(QStringLiteral(", "));
    out[QStringLiteral("states")] = dfa.states.join(QStringLiteral(", "));
    out[QStringLiteral("transitions")] = trLines.join(QLatin1Char('\n'));
    out[QStringLiteral("initial")] = dfa.initial;
    out[QStringLiteral("accept")] = dfa.accept.join(QStringLiteral(", "));
    return out;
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
    fsmdef::ParseResult r = fsmdef::parseDefinition(symbolsCsv,
                                                    statesCsv,
                                                    transitionsText,
                                                    initial,
                                                    acceptCsv,
                                                    actionsText,
                                                    strict);
    m_def = std::move(r.def);
    m_warnings = std::move(r.warnings);
    m_error = std::move(r.error);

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
        if (d.field == QLatin1String("transitions")) {
            (d.error ? m_txErrorLines : m_txWarningLines).append(d.line);
            m_txMessages[d.line].append(d.message);
        } else if (d.field == QLatin1String("actions")) {
            (d.error ? m_actErrorLines : m_actWarningLines).append(d.line);
            m_actMessages[d.line].append(d.message);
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
                  .arg(m_def.initial));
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
    const bool fired = m_machine.step(symbol);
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
        m_machine.step(m_word.at(k));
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

bool FsmViewModel::saveToFile(const QUrl &fileUrl, const QVariantMap &data)
{
    const bool ok = fsmstore::saveJson(fileUrl, data);
    appendLog(ok ? QStringLiteral("[save] wrote %1").arg(fsmstore::localPath(fileUrl))
                 : QStringLiteral("[save] cannot open %1").arg(fsmstore::localPath(fileUrl)));
    return ok;
}

QVariantMap FsmViewModel::loadFromFile(const QUrl &fileUrl)
{
    QString error;
    const QVariantMap map = fsmstore::loadJson(fileUrl, &error);
    if (!error.isEmpty()) {
        appendLog(QStringLiteral("[load] %1").arg(error));
        return {};
    }
    appendLog(QStringLiteral("[load] read %1").arg(fsmstore::localPath(fileUrl)));
    return map;
}

QString FsmViewModel::exportCpp(bool asEnum) const
{
    return fsmcodecs::exportCpp(
        m_def, asEnum ? fsmcodecs::CppIdentity::Enum : fsmcodecs::CppIdentity::String);
}

QString FsmViewModel::exportDot() const
{
    return fsmcodecs::exportDot(m_def);
}

bool FsmViewModel::saveTextToFile(const QUrl &fileUrl, const QString &text)
{
    const bool ok = fsmstore::saveText(fileUrl, text);
    appendLog(ok ? QStringLiteral("[export] wrote %1").arg(fsmstore::localPath(fileUrl))
                 : QStringLiteral("[export] cannot open %1").arg(fsmstore::localPath(fileUrl)));
    return ok;
}

QString FsmViewModel::readTextFromFile(const QUrl &fileUrl)
{
    bool ok = false;
    const QString text = fsmstore::loadText(fileUrl, &ok);
    if (!ok)
        appendLog(QStringLiteral("[import] cannot open %1").arg(fsmstore::localPath(fileUrl)));
    return text;
}

QVariantMap FsmViewModel::importCpp(const QString &code) const
{
    return fsmcodecs::importCpp(code);
}

QVariantMap FsmViewModel::importDot(const QString &code) const
{
    return fsmcodecs::importDot(code);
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
