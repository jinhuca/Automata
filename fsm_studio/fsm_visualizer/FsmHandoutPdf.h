#pragma once

#include <QString>

// The QtGui half of the handout feature. buildHtml() is pure std and lives in the
// core module (fsm.handout, consumed via the generated FsmHandout.h twin); PDF
// rendering has no std equivalent (QPdfWriter / QTextDocument / QImage), so it
// stays here on the Qt side. The view-model calls fsmhandout::buildHtml() then
// fsmhandout::writePdf().
namespace fsmhandout {

// Render `html` to a PDF at `outPath`, embedding the PNG at `diagramPngPath`
// (scaled to the page width) wherever the body references the diagram resource.
// An empty diagram path simply omits the image. Returns true if a non-empty PDF
// was written.
bool writePdf(const QString& html, const QString& diagramPngPath, const QString& outPath);

}  // namespace fsmhandout
