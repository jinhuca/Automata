#include "FsmHandoutPdf.h"

#include <QFileInfo>
#include <QImage>
#include <QMarginsF>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QTextDocument>
#include <QUrl>

namespace fsmhandout {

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
