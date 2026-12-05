pragma ComponentBehavior: Bound

import QtQuick
import FsmStudio

// The FSM Knowledge reference as a modeless, singleton Help window (opened from
// the Help button in the main window's title bar). A separate top-level window,
// so it stays open while you keep working in the main window. Its
// "Open in Visualizer" deep-link bubbles up to Main, which loads the definition
// into the main window's Build tab and raises it.
StudioWindow {
    id: hwin
    pageId: "help"
    title: "FSM Knowledge"
    width: 1200
    height: 820

    signal openInVisualizerRequested(var def)

    KnowledgePage {
        anchors.fill: parent
        onOpenInVisualizerRequested: (def) => hwin.openInVisualizerRequested(def)
    }
}
