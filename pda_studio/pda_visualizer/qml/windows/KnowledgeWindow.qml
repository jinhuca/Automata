pragma ComponentBehavior: Bound

import QtQuick
import PdaStudio

// The PDA Knowledge workspace as an independent top-level window: a searchable,
// category-grouped reference browser (see KnowledgePage). Navigation back to Home
// is via the title bar's Home button (PdaStudioWindow.homeRequested).
PdaStudioWindow {
    id: kwin
    pageId: "knowledge"
    title: "PDA Knowledge"
    width: 1000
    height: 720

    // Forwarded up to Main: open an example's definition in a fresh Studio window.
    signal openInVisualizerRequested(var def)

    KnowledgePage {
        anchors.fill: parent
        onOpenInVisualizerRequested: (def) => kwin.openInVisualizerRequested(def)
    }
}
