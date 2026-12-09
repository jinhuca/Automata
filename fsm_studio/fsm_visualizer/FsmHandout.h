#pragma once

#include <QString>

#include "FsmDefinition.h"

// Build a printable "handout" of a machine — the formal definition (and, on
// request, its language properties) laid out as HTML, then rendered to a PDF with
// the diagram image embedded. For classroom/coursework handouts (Phase 3 of the
// workbench roadmap).
//
// Split in two so the HTML assembly stays pure (QString + the fsmdef model, no
// QtGui) and is unit-testable, while only writePdf() pulls in QtGui (QTextDocument
// / QPdfWriter / QImage). The view-model's exportHandoutPdf() is a thin forward.
namespace fsmhandout {

// Assemble the handout body as HTML: an <h1> title, a placeholder <img> that
// writePdf() fills with the diagram, the definition (Σ, states, initial, accepting,
// and a transition table), and — when includeAnalysis is true — a language-property
// summary (type, emptiness, finiteness, minimality, shortest witnesses). Pure.
QString buildHtml(const fsmdef::FsmDefinition& def, const QString& title,
                  bool includeAnalysis);

// Render `html` to a PDF at `outPath`, embedding the PNG at `diagramPngPath` (scaled
// to the page width) wherever the body references the diagram resource. An empty
// diagram path simply omits the image. Returns true if a non-empty PDF was written.
bool writePdf(const QString& html, const QString& diagramPngPath, const QString& outPath);

}  // namespace fsmhandout
