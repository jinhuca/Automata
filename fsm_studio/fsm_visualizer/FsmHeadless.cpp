#include "FsmHeadless.h"

#include <QCommandLineParser>
#include <QFile>
#include <QRegularExpression>
#include <QTextStream>
#include <QUrl>
#include <QVariantMap>

#include "CoreBridge.h"
#include "FsmAnalyze.h"
#include "FsmCodecs.h"
#include "FsmDefinition.h"
#include "FsmFileStore.h"

#ifdef Q_OS_WIN
#  include <cstdio>
#  include <windows.h>
#endif

namespace fsmheadless {
namespace {

QTextStream &out()
{
    static QTextStream s(stdout);
    return s;
}
QTextStream &err()
{
    static QTextStream s(stderr);
    return s;
}

// On Windows a WIN32 (windowless) executable has no console. When its output is
// already redirected to a file/pipe (e.g. `... > out.txt` or a shell pipe), leave the
// CRT streams alone so that redirection keeps working. Only when nothing is attached
// (launched straight from a console) do we attach to the parent console and point the
// CRT streams at it, so `appFsmStudio --headless ... --analyze` prints there. No-op
// off Windows. A stream whose handle reports a real type (disk/pipe/char) is in use.
void attachParentConsole()
{
#ifdef Q_OS_WIN
    auto redirected = [](DWORD which) {
        const HANDLE h = GetStdHandle(which);
        if (h == nullptr || h == INVALID_HANDLE_VALUE)
            return false;
        return GetFileType(h) != FILE_TYPE_UNKNOWN;  // disk / pipe / char = already connected
    };
    const bool outOk = redirected(STD_OUTPUT_HANDLE);
    const bool errOk = redirected(STD_ERROR_HANDLE);
    if (outOk && errOk)
        return;  // shell redirection already carries both streams
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        FILE *f = nullptr;
        if (!outOk)
            freopen_s(&f, "CONOUT$", "w", stdout);
        if (!errOk)
            freopen_s(&f, "CONOUT$", "w", stderr);
    }
#endif
}

// Split a word line into symbols on whitespace/commas. Empty line = the empty word.
QStringList tokenize(const QString &line)
{
    static const QRegularExpression sep(QStringLiteral("[\\s,]+"));
    const QString t = line.trimmed();
    return t.isEmpty() ? QStringList() : t.split(sep, Qt::SkipEmptyParts);
}

QString wordLabel(const QStringList &w)
{
    return w.isEmpty() ? QStringLiteral("ε") : w.join(QLatin1Char(' '));
}

QString csvEsc(const QString &v)
{
    if (v.contains(QLatin1Char('"')) || v.contains(QLatin1Char(','))
        || v.contains(QLatin1Char('\n')))
        return QLatin1Char('"') + QString(v).replace(QStringLiteral("\""), QStringLiteral("\"\""))
               + QLatin1Char('"');
    return v;
}

bool writeText(const QString &path, const QString &text, QString *e)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (e)
            *e = f.errorString();
        return false;
    }
    QTextStream s(&f);
    s << text;
    return true;
}

}  // namespace

int run(const QStringList &args)
{
    attachParentConsole();

    QCommandLineParser parser;
    parser.setApplicationDescription(
        "FSM Studio — headless mode. Load a .json definition and analyze it, run a word "
        "list, or export it as text (dot|tikz|jflap|cpp), with no GUI. Example:\n"
        "  appFsmStudio --headless --open m.json --analyze --run-words words.txt --csv r.csv");
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption headlessOpt(QStringLiteral("headless"),
                                         QStringLiteral("Run without a GUI (enters this mode)."));
    const QCommandLineOption openOpt(QStringLiteral("open"),
                                     QStringLiteral("Load an FSM Studio .json definition."),
                                     QStringLiteral("file"));
    const QCommandLineOption strictOpt(QStringLiteral("strict"),
                                       QStringLiteral("Parse strictly (repairs become errors)."));
    const QCommandLineOption analyzeOpt(QStringLiteral("analyze"),
                                        QStringLiteral("Print language properties."));
    const QCommandLineOption runWordsOpt(
        QStringLiteral("run-words"),
        QStringLiteral("Run each word (one per line) from <file>; reports accept/reject."),
        QStringLiteral("file"));
    const QCommandLineOption csvOpt(
        QStringLiteral("csv"),
        QStringLiteral("Write --run-words results as CSV to <file> (default: stdout)."),
        QStringLiteral("file"));
    const QCommandLineOption exportOpt(QStringLiteral("export"),
                                       QStringLiteral("Export the machine as <fmt>: dot|tikz|jflap|cpp."),
                                       QStringLiteral("fmt"));
    const QCommandLineOption outOpt(QStringLiteral("out"),
                                    QStringLiteral("Output path for --export (default: stdout)."),
                                    QStringLiteral("file"));
    parser.addOptions(
        {headlessOpt, openOpt, strictOpt, analyzeOpt, runWordsOpt, csvOpt, exportOpt, outOpt});
    parser.process(args);

    if (!parser.isSet(openOpt)) {
        err() << "error: --open <file.json> is required in headless mode.\n";
        err().flush();
        return 2;
    }

    const QString path = parser.value(openOpt);
    QString loadErr;
    const QVariantMap doc = fsmstore::loadJson(QUrl::fromLocalFile(path), &loadErr);
    if (!loadErr.isEmpty()) {
        err() << "error: " << loadErr << "\n";
        err().flush();
        return 2;
    }
    const QVariantMap d = doc.value(QStringLiteral("definition")).toMap();
    if (d.isEmpty()) {
        err() << "error: no \"definition\" object in " << path << "\n";
        err().flush();
        return 2;
    }

    const fsmdef::ParseResult pr = fsmbridge::parseDefinition(d.value(QStringLiteral("symbols")).toString(),
                                                              d.value(QStringLiteral("states")).toString(),
                                                              d.value(QStringLiteral("transitions")).toString(),
                                                              d.value(QStringLiteral("initial")).toString(),
                                                              d.value(QStringLiteral("accept")).toString(),
                                                              d.value(QStringLiteral("actions")).toString(),
                                                              parser.isSet(strictOpt));
    if (!pr.error.empty()) {
        err() << "error: " << fsmbridge::toQ(pr.error) << "\n";
        err().flush();
        return 2;
    }
    for (const std::string &w : pr.warnings)
        err() << "warning: " << fsmbridge::toQ(w) << "\n";
    const fsmdef::FsmDefinition &def = pr.def;

    bool didSomething = false;

    if (parser.isSet(analyzeOpt)) {
        didSomething = true;
        const fsmanalyze::Analysis a = fsmanalyze::analyze(def);
        out() << "type:         " << (a.deterministic ? "DFA" : "NFA") << "\n";
        out() << "states:       " << a.stateCount << " (reachable " << a.reachableCount << ")\n";
        out() << "symbols:      " << a.symbolCount << "\n";
        out() << "transitions:  " << a.transitionCount << "\n";
        out() << "accepting:    " << a.acceptCount << "\n";
        out() << "empty:        " << (a.empty ? "yes" : "no") << "\n";
        out() << "finite:       " << (a.finite ? "yes" : "no") << "\n";
        if (a.deterministic) {
            out() << "total:        " << (a.total ? "yes" : "no") << "\n";
            out() << "minimal:      " << (a.minimal ? "yes" : "no") << "\n";
        }
        if (a.universalKnown)
            out() << "universal:    " << (a.universal ? "yes" : "no") << "\n";
        if (a.hasShortestAccepted)
            out() << "shortest accepted: " << wordLabel(fsmbridge::toQ(a.shortestAccepted)) << "\n";
        if (a.hasShortestRejected)
            out() << "shortest rejected: " << wordLabel(fsmbridge::toQ(a.shortestRejected)) << "\n";
    }

    if (parser.isSet(runWordsOpt)) {
        didSomething = true;
        const QString wf = parser.value(runWordsOpt);
        QFile f(wf);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            err() << "error: cannot read word list " << wf << ": " << f.errorString() << "\n";
            err().flush();
            return 2;
        }
        QTextStream in(&f);
        QStringList csvLines{QStringLiteral("word,result")};
        int total = 0, accepted = 0;
        while (!in.atEnd()) {
            const QString raw = in.readLine();
            if (raw.trimmed().isEmpty())
                continue;
            // Accept the GUI's optional +/- expectation markers; strip and ignore them.
            QString body = raw.trimmed();
            if (body == QLatin1String("+") || body == QLatin1String("-")
                || body.startsWith(QLatin1String("+ ")) || body.startsWith(QLatin1String("- ")))
                body = body.mid(1).trimmed();
            const QStringList toks = tokenize(body);
            const bool acc = fsmanalyze::accepts(def, fsmbridge::toStd(toks));
            ++total;
            if (acc)
                ++accepted;
            const QString label = wordLabel(toks);
            if (!parser.isSet(csvOpt))
                out() << (acc ? "accept" : "reject") << "\t" << label << "\n";
            csvLines << csvEsc(label) + QLatin1Char(',') + (acc ? "accept" : "reject");
        }
        if (parser.isSet(csvOpt)) {
            QString e;
            if (!writeText(parser.value(csvOpt), csvLines.join(QLatin1Char('\n')) + QLatin1Char('\n'),
                           &e)) {
                err() << "error: cannot write csv " << parser.value(csvOpt) << ": " << e << "\n";
                err().flush();
                return 2;
            }
            err() << total << " words run (" << accepted << " accepted) -> " << parser.value(csvOpt)
                  << "\n";
        }
    }

    if (parser.isSet(exportOpt)) {
        didSomething = true;
        const QString fmt = parser.value(exportOpt).toLower();
        QString text;
        if (fmt == QLatin1String("dot"))
            text = fsmbridge::toQ(fsmcodecs::exportDot(def));
        else if (fmt == QLatin1String("tikz"))
            text = fsmbridge::toQ(fsmcodecs::exportTikz(def));
        else if (fmt == QLatin1String("jflap"))
            text = fsmbridge::toQ(fsmcodecs::exportJflap(def));
        else if (fmt == QLatin1String("cpp"))
            text = fsmbridge::toQ(fsmcodecs::exportCpp(def));
        else {
            err() << "error: unknown --export fmt '" << fmt << "' (dot|tikz|jflap|cpp)\n";
            err().flush();
            return 2;
        }
        if (parser.isSet(outOpt)) {
            QString e;
            if (!writeText(parser.value(outOpt), text, &e)) {
                err() << "error: cannot write " << parser.value(outOpt) << ": " << e << "\n";
                err().flush();
                return 2;
            }
            err() << "exported " << fmt << " -> " << parser.value(outOpt) << "\n";
        } else {
            out() << text << "\n";
        }
    }

    if (!didSomething)
        err() << "note: loaded " << path
              << " OK; pass --analyze, --run-words <file> or --export <fmt> to do something.\n";

    out().flush();
    err().flush();
    return 0;
}

}  // namespace fsmheadless
