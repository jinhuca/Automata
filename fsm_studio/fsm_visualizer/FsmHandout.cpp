#include "FsmHandout.h"

#include <QFileInfo>
#include <QImage>
#include <QMarginsF>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QTextStream>
#include <QTextDocument>
#include <QUrl>

#include "FsmAnalyze.h"

namespace fsmhandout {
namespace {

// Minimal HTML-entity escape for state/symbol labels placed in the tables.
QString esc(const QString &s)
{
    QString out;
    out.reserve(s.size());
    for (const QChar c : s) {
        if (c == QLatin1Char('&')) out += QStringLiteral("&amp;");
        else if (c == QLatin1Char('<')) out += QStringLiteral("&lt;");
        else if (c == QLatin1Char('>')) out += QStringLiteral("&gt;");
        else out += c;
    }
    return out;
}

QString joinEsc(const QStringList &xs)
{
    QStringList e;
    e.reserve(xs.size());
    for (const QString &x : xs)
        e << esc(x);
    return e.join(QStringLiteral(", "));
}

QString wordHtml(const QStringList &w)  // ε (empty list) or space-joined symbols
{
    return w.isEmpty() ? QStringLiteral("&epsilon;") : esc(w.join(QLatin1Char(' ')));
}

}  // namespace

QString buildHtml(const fsmdef::FsmDefinition &def, const QString &title, bool includeAnalysis)
{
    QString html;
    QTextStream ts(&html);

    ts << "<html><body>";
    ts << "<h1>" << esc(title.isEmpty() ? QStringLiteral("Finite automaton") : title) << "</h1>";

    // The diagram: writePdf() binds this resource url to the (scaled) PNG. Left as a
    // plain <img> so the pure HTML stays image-agnostic.
    ts << "<p><img src=\"fsm:diagram\"></p>";

    ts << "<h2>Definition</h2>";
    ts << "<table border=\"1\" cellspacing=\"0\" cellpadding=\"5\" width=\"100%\">";
    ts << "<tr><td width=\"28%\"><b>Type</b></td><td>"
       << (def.deterministic ? "DFA (deterministic)" : "NFA (nondeterministic)") << "</td></tr>";
    ts << "<tr><td><b>Alphabet &Sigma;</b></td><td>{ " << joinEsc(def.symbols) << " }</td></tr>";
    ts << "<tr><td><b>States</b></td><td>{ " << joinEsc(def.states) << " }</td></tr>";
    ts << "<tr><td><b>Initial state</b></td><td>" << esc(def.initial) << "</td></tr>";
    ts << "<tr><td><b>Accepting states</b></td><td>{ " << joinEsc(def.accept) << " }</td></tr>";
    ts << "</table>";

    ts << "<h3>Transitions &delta;</h3>";
    ts << "<table border=\"1\" cellspacing=\"0\" cellpadding=\"5\" width=\"100%\">";
    ts << "<tr><th align=\"left\" width=\"34%\">From</th><th align=\"left\" width=\"32%\">On</th>"
          "<th align=\"left\">To</th></tr>";
    for (const fsmdef::Transition &t : def.tr) {
        const QString sym = QString::fromStdString(t.sym);
        ts << "<tr><td>" << esc(QString::fromStdString(t.from)) << "</td><td>"
           << (fsmdef::isEpsilon(sym) ? QStringLiteral("&epsilon;") : esc(sym)) << "</td><td>"
           << esc(QString::fromStdString(t.to)) << "</td></tr>";
    }
    if (def.tr.empty())
        ts << "<tr><td colspan=\"3\"><i>no transitions</i></td></tr>";
    ts << "</table>";

    if (includeAnalysis) {
        const fsmanalyze::Analysis a = fsmanalyze::analyze(def);
        ts << "<h2>Language properties</h2>";
        ts << "<table border=\"1\" cellspacing=\"0\" cellpadding=\"5\" width=\"100%\">";
        ts << "<tr><td width=\"28%\"><b>Empty</b></td><td>" << (a.empty ? "yes" : "no") << "</td></tr>";
        ts << "<tr><td><b>Size</b></td><td>"
           << (a.empty ? "&mdash;" : (a.finite ? "finite" : "infinite")) << "</td></tr>";
        ts << "<tr><td><b>Accepts everything (&Sigma;*)</b></td><td>"
           << (a.universalKnown ? (a.universal ? "yes" : "no") : "unknown (too large)") << "</td></tr>";
        if (a.deterministic) {
            ts << "<tr><td><b>Total (complete)</b></td><td>" << (a.total ? "yes" : "no") << "</td></tr>";
            ts << "<tr><td><b>Minimal</b></td><td>" << (a.minimal ? "yes" : "no") << "</td></tr>";
        }
        ts << "<tr><td><b>Shortest accepted</b></td><td>"
           << (a.hasShortestAccepted ? wordHtml(a.shortestAccepted) : QStringLiteral("&mdash;")) << "</td></tr>";
        ts << "<tr><td><b>Shortest rejected</b></td><td>"
           << (a.hasShortestRejected ? wordHtml(a.shortestRejected) : QStringLiteral("&mdash;")) << "</td></tr>";
        ts << "</table>";
    }

    ts << "</body></html>";
    return html;
}

bool writePdf(const QString &html, const QString &diagramPngPath, const QString &outPath)
{
    QImage img;
    const bool haveImg = !diagramPngPath.isEmpty() && img.load(diagramPngPath);

    QPdfWriter writer(outPath);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);
    writer.setResolution(96);
    writer.setTitle(QStringLiteral("FSM Studio handout"));

    QTextDocument doc;
    const QSizeF pagePx = writer.pageLayout().paintRectPixels(writer.resolution()).size();
    doc.setPageSize(pagePx);
    if (haveImg) {
        // Fit the diagram to ~90% of the printable width; never upscale a small one.
        const int targetW = int(pagePx.width() * 0.9);
        if (img.width() > targetW)
            img = img.scaledToWidth(targetW, Qt::SmoothTransformation);
        doc.addResource(QTextDocument::ImageResource, QUrl(QStringLiteral("fsm:diagram")),
                        QVariant(img));
    }
    doc.setHtml(html);
    doc.print(&writer);   // paginates the document across the PDF's pages

    const QFileInfo fi(outPath);
    return fi.exists() && fi.size() > 0;
}

}  // namespace fsmhandout
