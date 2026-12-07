pragma ComponentBehavior: Bound

import QtQuick
import FsmStudio

// The FSM Knowledge reference as a modeless, singleton Help window (opened from
// the Help button in a document window's title bar). A separate top-level window,
// so it stays open while you keep working. Its "Open in Studio" deep-link bubbles
// up to Main, which opens the example (by name) in a single document window.
StudioWindow {
    id: hwin
    pageId: "help"
    title: "FSM Knowledge"
    width: 1200
    height: 820

    signal openInVisualizerRequested(var def, string name)

    KnowledgePage {
        anchors.fill: parent
        onOpenInVisualizerRequested: (def, name) => hwin.openInVisualizerRequested(def, name)
    }
}
