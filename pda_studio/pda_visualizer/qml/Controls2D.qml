pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import PdaStudio
import UiKit

// Docked run controls for the side panel: load an input word, step through the
// machine by choosing among the currently-available moves (PDA nondeterminism is
// resolved by the user's choice), or animate a greedy run. `vm` is the view-model,
// `gv` the GraphView, `win` the app window.
ColumnLayout {
    id: c
    property var vm
    property var gv
    property var win
    spacing: 12

    component Section: ColumnLayout {
        id: sec
        property string title: ""
        Layout.fillWidth: true
        spacing: 6
        Label { text: sec.title; color: Theme.textPrimary; font.bold: true; font.pixelSize: 12 }
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.panelBorder }
    }

    component TBtn: UiButton {
        implicitHeight: 30
        property bool square: false
        implicitWidth: square ? 34 : implicitContentWidth + leftPadding + rightPadding
        font.pixelSize: square ? 15 : 12
    }

    // Colour swatch: a labelled box; click to recolour that role via the picker.
    component Swatch: Column {
        id: sw
        property string role: ""
        property string label: ""
        property color value: "#000000"
        property bool ring: false     // draw as an outline (for accepting-ring role)
        spacing: 3
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 22; height: 22; radius: sw.ring ? 11 : 5
            color: sw.ring ? "transparent" : sw.value
            border.color: sw.ring ? sw.value : Theme.panelBorder
            border.width: sw.ring ? 3 : 1
            MouseArea {
                anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                onClicked: {
                    c.colorForSelectedState = false
                    c.colorRole = sw.role
                    colorDlg.selectedColor = c.gv.colorForRole(sw.role)
                    colorDlg.open()
                }
            }
        }
        Label { anchors.horizontalCenter: parent.horizontalCenter
                text: sw.label; color: Theme.textMuted; font.pixelSize: 9 }
    }

    property string colorRole: ""
    property bool colorForSelectedState: false
    ColorDialog {
        id: colorDlg
        onAccepted: {
            if (!c.gv) return
            c.win.pushUndo()
            if (c.colorForSelectedState) c.gv.setSelectedFill("" + selectedColor)
            else c.gv.setColorForRole(c.colorRole, selectedColor)
        }
    }

    // ---- Document ----
    Section {
        title: "Document"
        Label {
            Layout.fillWidth: true; elide: Text.ElideMiddle
            text: (c.win && c.win.currentFile.toString().length)
                  ? decodeURIComponent(c.win.currentFile.toString().split('/').pop())
                  : "(unsaved)"
            color: Theme.textPrimary; font.pixelSize: 13; font.bold: true
        }
        Label {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: (c.vm ? c.vm.states.length : 0) + " states · "
                  + (c.vm ? c.vm.inputAlphabet.length : 0) + " input · "
                  + (c.vm ? c.vm.stackAlphabet.length : 0) + " stack · "
                  + (c.vm ? c.vm.transitions.length : 0) + " transitions"
            color: Theme.textMuted; font.pixelSize: 12
        }
    }

    // ---- Run ----
    Section {
        title: "Run"
        RowLayout {
            Layout.fillWidth: true; spacing: 6
            Label { text: "Input"; color: Theme.textMuted; font.pixelSize: 12 }
            TextField {
                id: wordField
                Layout.fillWidth: true
                placeholderText: "e.g. aabb"
                enabled: c.vm && c.vm.built
                onAccepted: c.vm.loadWord(text)
            }
        }
        Flow {
            Layout.fillWidth: true; spacing: 6
            TBtn { text: "Load"; enabled: c.vm && c.vm.built; onClicked: c.vm.loadWord(wordField.text) }
            TBtn { text: "Run"; highlighted: true; enabled: c.vm && c.vm.built && !c.vm.running
                   onClicked: c.vm.runWord(wordField.text) }
            TBtn { text: "Stop"; enabled: c.vm && c.vm.running; onClicked: c.vm.stopRun() }
            TBtn { text: "Reset"; enabled: c.vm && c.vm.built; onClicked: c.vm.reset() }
        }
        Label {
            Layout.fillWidth: true; wrapMode: Text.WordWrap
            visible: c.vm && c.vm.built
            text: {
                if (!c.vm || !c.vm.built) return ""
                var s = "state: " + c.vm.current
                s += "   input left: " + (c.vm.remainingInput.length ? c.vm.remainingInput : "—")
                return s
            }
            color: Theme.textPrimary; font.pixelSize: 12
        }
        Label {
            Layout.fillWidth: true
            visible: c.vm && c.vm.built
            text: c.vm && c.vm.accepted ? "✓ ACCEPTED"
                  : (c.vm && c.vm.stuck ? "✗ stuck (no moves)" : (c.vm && c.vm.running ? "running…" : ""))
            color: c.vm && c.vm.accepted ? Theme.acceptRing
                   : (c.vm && c.vm.stuck ? "#ef4444" : Theme.textMuted)
            font.pixelSize: 12; font.bold: true
        }
    }

    // ---- Available moves (step-by-choice) ----
    Section {
        title: "Available moves"
        Label {
            Layout.fillWidth: true
            visible: !c.vm || !c.vm.built || c.vm.availableMoves.length === 0
            text: (c.vm && c.vm.built) ? "— none —" : "build a machine first"
            color: Theme.textMuted; font.pixelSize: 12
        }
        Repeater {
            model: (c.vm && c.vm.built) ? c.vm.availableMoves : []
            delegate: UiButton {
                required property var modelData
                required property int index
                Layout.fillWidth: true
                text: modelData.label + "   ⇒ " + modelData.to
                onClicked: c.vm.stepMove(index)
            }
        }
    }

    // ---- Colours ----
    Section {
        title: "Colours"
        Flow {
            Layout.fillWidth: true; spacing: 10
            Swatch { role: "initial"; label: "initial"; value: c.gv ? c.gv.cInitial : "#000" }
            Swatch { role: "accept";  label: "accept"; ring: true; value: c.gv ? c.gv.cAccept : "#000" }
            Swatch { role: "current"; label: "active";  value: c.gv ? c.gv.cCurrent : "#000" }
            Swatch { role: "state";   label: "state";   value: c.gv ? c.gv.cState : "#000" }
            Swatch { role: "border";  label: "border";  value: c.gv ? c.gv.cStateBorder : "#000" }
            Swatch { role: "edge";    label: "edge";    value: c.gv ? c.gv.cEdge : "#000" }
            Swatch { role: "label";   label: "label";   value: c.gv ? c.gv.cLabel : "#000" }
            Swatch { role: "token";   label: "token";   value: c.gv ? c.gv.cToken : "#000" }
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            TBtn { text: "Reset colours"; onClicked: if (c.gv) c.gv.resetColors() }
        }
    }

    // ---- All states ----
    Section {
        title: "All states"
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label { text: "Size"; color: Theme.textMuted; font.pixelSize: 12 }
            Slider {
                Layout.fillWidth: true
                from: 0.5; to: 2.0
                value: c.gv ? c.gv.stateScale : 1
                onPressedChanged: if (c.gv) { if (pressed) c.win.pushUndo(); else c.gv.viewChanged() }
                onMoved: if (c.gv) c.gv.stateScale = value
            }
        }
    }

    // ---- Selected state (only while a state is selected) ----
    Section {
        title: "Selected state"
        visible: c.gv && c.gv.selected !== ""
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label {
                Layout.fillWidth: true; elide: Text.ElideRight
                text: "state: " + (c.gv ? c.gv.selected : "")
                color: Theme.textPrimary; font.pixelSize: 12; font.bold: true
            }
            Label { text: "fill"; color: Theme.textMuted; font.pixelSize: 12 }
            Rectangle {   // per-state fill — click to change
                Layout.preferredWidth: 22; Layout.preferredHeight: 22; radius: 5
                color: (c.gv ? (c.gv.fillsRev, c.gv.stateFillColor(c.gv.selected)) : "#000")
                border.color: Theme.panelBorder; border.width: 1
                MouseArea {
                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        c.colorForSelectedState = true
                        colorDlg.selectedColor = c.gv.stateFillColor(c.gv.selected)
                        colorDlg.open()
                    }
                }
            }
            TBtn { text: "Reset"; onClicked: if (c.gv) { c.win.pushUndo(); c.gv.resetSelectedState() } }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label { text: "Size"; color: Theme.textMuted; font.pixelSize: 12 }
            Slider {
                Layout.fillWidth: true
                from: 0.5; to: 2.0
                value: c.gv ? (c.gv.sizesRev, c.gv.selectedSize()) : 1
                onPressedChanged: if (c.gv) { if (pressed) c.win.pushUndo(); else c.gv.viewChanged() }
                onMoved: if (c.gv) c.gv.setSelectedSize(value)
            }
        }
    }

    // ---- Edges ----
    Section {
        title: "Edges"
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            UiComboBox {
                Layout.preferredWidth: 120
                model: ["Curved", "Straight"]
                currentIndex: (c.gv && c.gv.edgeStyle === "straight") ? 1 : 0
                onActivated: if (c.gv) { c.win.pushUndo(); c.gv.edgeStyle = (currentIndex === 0 ? "curved" : "straight"); c.gv.viewChanged() }
            }
            Label { text: "curve"; color: Theme.textMuted; font.pixelSize: 12
                    opacity: (c.gv && c.gv.edgeStyle === "curved") ? 1 : 0.4 }
            Slider {
                Layout.fillWidth: true
                from: 0; to: 90
                value: c.gv ? c.gv.curvature : 34
                enabled: c.gv && c.gv.edgeStyle === "curved"
                onPressedChanged: if (c.gv) { if (pressed) c.win.pushUndo(); else c.gv.viewChanged() }
                onMoved: if (c.gv) c.gv.curvature = value
            }
        }
    }

    // ---- Layout & view ----
    Section {
        title: "Layout & view"
        Flow {
            Layout.fillWidth: true; spacing: 6
            TBtn { square: true; text: "↶"; enabled: c.win && c.win.canUndo; onClicked: if (c.win) c.win.undo()
                   ToolTip.visible: hovered; ToolTip.text: "Undo" }
            TBtn { square: true; text: "↷"; enabled: c.win && c.win.canRedo; onClicked: if (c.win) c.win.redo()
                   ToolTip.visible: hovered; ToolTip.text: "Redo" }
            TBtn { text: "Re-layout"
                   onClicked: if (c.gv) { c.win.pushUndo(); c.gv.relayout(); c.gv.viewChanged() }
                   ToolTip.visible: hovered; ToolTip.text: "Arrange states on a circle" }
            TBtn { square: true; text: "▦"; checkable: true; checked: c.gv && c.gv.showGrid
                   onToggled: if (c.gv) { c.win.pushUndo(); c.gv.showGrid = checked; c.gv.viewChanged() }
                   ToolTip.visible: hovered; ToolTip.text: "Toggle background grid" }
            TBtn { text: (c.win && c.win.canvasFull) ? "Exit full screen" : "Full screen"
                   onClicked: if (c.win) c.win.canvasFull = !c.win.canvasFull
                   ToolTip.visible: hovered; ToolTip.text: "Maximise the canvas (Esc to exit)" }
        }
    }

    // ---- Zoom ----
    Section {
        title: "Zoom"
        RowLayout {
            Layout.fillWidth: true; spacing: 6
            TBtn { square: true; text: "−"; onClicked: if (c.gv) c.gv.zoomBy(1 / 1.2)
                   ToolTip.visible: hovered; ToolTip.text: "Zoom out" }
            Label {
                Layout.preferredWidth: 54; horizontalAlignment: Text.AlignHCenter
                text: Math.round((c.gv ? c.gv.zoom : 1) * 100) + "%"
                color: Theme.textPrimary; font.pixelSize: 12
            }
            TBtn { square: true; text: "+"; onClicked: if (c.gv) c.gv.zoomBy(1.2)
                   ToolTip.visible: hovered; ToolTip.text: "Zoom in" }
            Item { Layout.fillWidth: true }
            TBtn { text: "Fit"; onClicked: if (c.gv) c.gv.fit()
                   ToolTip.visible: hovered; ToolTip.text: "Fit diagram to view" }
        }
    }

    // ---- Animation ----
    Section {
        title: "Animation"
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label { text: "Speed"; color: Theme.textMuted; font.pixelSize: 12; Layout.preferredWidth: 70 }
            Slider {
                Layout.fillWidth: true
                from: 1; to: 10
                value: c.vm ? 1650 / c.vm.stepInterval : 2.3
                onMoved: if (c.vm) c.vm.stepInterval = Math.round(1650 / value)
            }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label { text: "Token"; color: Theme.textMuted; font.pixelSize: 12; Layout.preferredWidth: 70 }
            UiComboBox {
                Layout.fillWidth: true
                model: ["Dot", "Ring", "Comet", "Chevron"]
                currentIndex: c.gv ? ["dot", "ring", "comet", "chevron"].indexOf(c.gv.tokenStyle) : 0
                onActivated: if (c.gv) { c.win.pushUndo(); c.gv.tokenStyle = ["dot", "ring", "comet", "chevron"][currentIndex]; c.gv.viewChanged() }
            }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label { text: "Token size"; color: Theme.textMuted; font.pixelSize: 12; Layout.preferredWidth: 70 }
            Slider {
                Layout.fillWidth: true
                from: 0.5; to: 2.0
                value: c.gv ? c.gv.tokenScale : 1
                onPressedChanged: if (c.gv) { if (pressed) c.win.pushUndo(); else c.gv.viewChanged() }
                onMoved: if (c.gv) c.gv.tokenScale = value
            }
        }
    }

    // ---- Trace (one line per applied move) ----
    Section {
        title: "Trace"
        Frame {
            Layout.fillWidth: true
            Layout.preferredHeight: 170
            background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
            ListView {
                id: traceList
                anchors.fill: parent
                clip: true
                model: c.vm ? c.vm.trace : []
                // Keep the latest step in view as the run progresses.
                onCountChanged: positionViewAtEnd()
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                delegate: Label {
                    required property int index
                    required property string modelData
                    width: ListView.view.width
                    text: modelData
                    color: modelData.indexOf("ACCEPTED") >= 0 ? Theme.acceptRing
                           : modelData.indexOf("halted") >= 0 ? "#ef4444"
                           : Theme.textPrimary
                    wrapMode: Text.WrapAnywhere
                    font.family: "Consolas"
                    font.pixelSize: 11
                    bottomPadding: 2
                }
            }
        }
        Label {
            Layout.fillWidth: true
            visible: !c.vm || c.vm.trace.length === 0
            text: "Build a machine, load a word, then step or run."
            color: Theme.textMuted; font.pixelSize: 11; wrapMode: Text.WordWrap
        }
    }
}
