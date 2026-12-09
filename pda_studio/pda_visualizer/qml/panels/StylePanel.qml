pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import PdaStudio
import UiKit

// Appearance / view controls for the side panel's "Style" tab: node & edge colours,
// state sizing, edge style/curvature, layout & view toggles (grid, full screen,
// 2D/3D), canvas zoom and the run-token animation. Split out of Controls2D so the
// "Control" tab keeps only the run/transport controls (mirrors fsm_studio's
// Build / Style / Log split). `vm` is the view-model, `gv` the GraphView, `win` the
// app window.
ColumnLayout {
    id: s
    property var vm
    property var gv
    property var gv3: null          // the 3D view (styled when use3D)
    property bool use3D: false      // context: show 2D vs 3D controls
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
    // `target` is the view it recolours (2D gv by default, or the 3D gv3).
    component Swatch: Column {
        id: sw
        property string role: ""
        property string label: ""
        property color value: "#000000"
        property bool ring: false     // draw as an outline (for accepting-ring role)
        property var target: null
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
                    var tgt = sw.target || s.gv
                    if (!tgt) return
                    s.colorForSelectedState = false
                    s.colorTarget = tgt
                    s.colorRole = sw.role
                    colorDlg.selectedColor = tgt.colorForRole(sw.role)
                    colorDlg.open()
                }
            }
        }
        Label { anchors.horizontalCenter: parent.horizontalCenter
                text: sw.label; color: Theme.textMuted; font.pixelSize: 9 }
    }

    property string colorRole: ""
    property bool colorForSelectedState: false
    property var colorTarget: null   // which view the picker recolours (gv or gv3)
    ColorDialog {
        id: colorDlg
        onAccepted: {
            var tgt = s.colorTarget || s.gv
            if (!tgt) return
            s.win.pushUndo()
            if (s.colorForSelectedState) s.gv.setSelectedFill("" + selectedColor)
            else tgt.setColorForRole(s.colorRole, selectedColor)
        }
    }

    // ---- Colours (2D) ----
    Section {
        title: "Colours"
        visible: !s.use3D
        Flow {
            Layout.fillWidth: true; spacing: 10
            Swatch { role: "initial"; label: "initial"; value: s.gv ? s.gv.cInitial : "#000" }
            Swatch { role: "accept";  label: "accept"; ring: true; value: s.gv ? s.gv.cAccept : "#000" }
            Swatch { role: "current"; label: "active";  value: s.gv ? s.gv.cCurrent : "#000" }
            Swatch { role: "state";   label: "state";   value: s.gv ? s.gv.cState : "#000" }
            Swatch { role: "border";  label: "border";  value: s.gv ? s.gv.cStateBorder : "#000" }
            Swatch { role: "edge";    label: "edge";    value: s.gv ? s.gv.cEdge : "#000" }
            Swatch { role: "label";   label: "label";   value: s.gv ? s.gv.cLabel : "#000" }
            Swatch { role: "token";   label: "token";   value: s.gv ? s.gv.cToken : "#000" }
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            TBtn { text: "Reset colours"; onClicked: if (s.gv) s.gv.resetColors() }
        }
    }

    // ---- All states ----
    Section {
        title: "All states"
        visible: !s.use3D
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label { text: "Size"; color: Theme.textMuted; font.pixelSize: 12 }
            Slider {
                Layout.fillWidth: true
                from: 0.5; to: 2.0
                value: s.gv ? s.gv.stateScale : 1
                onPressedChanged: if (s.gv) { if (pressed) s.win.pushUndo(); else s.gv.viewChanged() }
                onMoved: if (s.gv) s.gv.stateScale = value
            }
        }
    }

    // ---- Selected state (only while a state is selected) ----
    Section {
        title: "Selected state"
        visible: !s.use3D && s.gv && s.gv.selected !== ""
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label {
                Layout.fillWidth: true; elide: Text.ElideRight
                text: "state: " + (s.gv ? s.gv.selected : "")
                color: Theme.textPrimary; font.pixelSize: 12; font.bold: true
            }
            Label { text: "fill"; color: Theme.textMuted; font.pixelSize: 12 }
            Rectangle {   // per-state fill — click to change
                Layout.preferredWidth: 22; Layout.preferredHeight: 22; radius: 5
                color: (s.gv ? (s.gv.fillsRev, s.gv.stateFillColor(s.gv.selected)) : "#000")
                border.color: Theme.panelBorder; border.width: 1
                MouseArea {
                    anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        s.colorForSelectedState = true
                        colorDlg.selectedColor = s.gv.stateFillColor(s.gv.selected)
                        colorDlg.open()
                    }
                }
            }
            TBtn { text: "Reset"; onClicked: if (s.gv) { s.win.pushUndo(); s.gv.resetSelectedState() } }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label { text: "Size"; color: Theme.textMuted; font.pixelSize: 12 }
            Slider {
                Layout.fillWidth: true
                from: 0.5; to: 2.0
                value: s.gv ? (s.gv.sizesRev, s.gv.selectedSize()) : 1
                onPressedChanged: if (s.gv) { if (pressed) s.win.pushUndo(); else s.gv.viewChanged() }
                onMoved: if (s.gv) s.gv.setSelectedSize(value)
            }
        }
    }

    // ---- Edges (2D) ----
    Section {
        title: "Edges"
        visible: !s.use3D
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            UiComboBox {
                Layout.preferredWidth: 120
                model: ["Curved", "Straight"]
                currentIndex: (s.gv && s.gv.edgeStyle === "straight") ? 1 : 0
                onActivated: if (s.gv) { s.win.pushUndo(); s.gv.edgeStyle = (currentIndex === 0 ? "curved" : "straight"); s.gv.viewChanged() }
            }
            Label { text: "curve"; color: Theme.textMuted; font.pixelSize: 12
                    opacity: (s.gv && s.gv.edgeStyle === "curved") ? 1 : 0.4 }
            Slider {
                Layout.fillWidth: true
                from: 0; to: 90
                value: s.gv ? s.gv.curvature : 34
                enabled: s.gv && s.gv.edgeStyle === "curved"
                onPressedChanged: if (s.gv) { if (pressed) s.win.pushUndo(); else s.gv.viewChanged() }
                onMoved: if (s.gv) s.gv.curvature = value
            }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label { text: "Width"; color: Theme.textMuted; font.pixelSize: 12; Layout.preferredWidth: 70 }
            Slider {
                Layout.fillWidth: true
                from: 0.3; to: 2.5
                value: s.gv ? s.gv.edgeWidthScale : 1
                onPressedChanged: if (s.gv) { if (pressed) s.win.pushUndo(); else s.gv.viewChanged() }
                onMoved: if (s.gv) s.gv.edgeWidthScale = value
            }
            TBtn { text: "Reset"; onClicked: if (s.gv) { s.win.pushUndo(); s.gv.edgeWidthScale = 1; s.gv.viewChanged() } }
        }
    }

    // ---- Grid (2D) ----
    Section {
        title: "Grid"
        visible: !s.use3D
        RowLayout {
            Layout.fillWidth: true; spacing: 10
            Swatch { role: "grid"; label: "colour"; value: s.gv ? s.gv.gridColor : "#334155" }
            Label { text: "Width"; color: Theme.textMuted; font.pixelSize: 12 }
            Slider {
                Layout.fillWidth: true
                from: 0.5; to: 4.0
                value: s.gv ? s.gv.gridWidth : 1
                onPressedChanged: if (s.gv) { if (pressed) s.win.pushUndo(); else s.gv.viewChanged() }
                onMoved: if (s.gv) s.gv.gridWidth = value
            }
            TBtn { square: true; text: "▦"; checkable: true; checked: s.gv && s.gv.showGrid
                   onToggled: if (s.gv) { s.win.pushUndo(); s.gv.showGrid = checked; s.gv.viewChanged() }
                   ToolTip.visible: hovered; ToolTip.text: "Toggle background grid" }
        }
    }

    // ---- 3D appearance (shown while the 3D canvas is active) ----
    Section {
        title: "3D appearance"
        visible: s.use3D && s.gv3
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label { text: "Arrange"; color: Theme.textMuted; font.pixelSize: 12 }
            UiComboBox {
                Layout.fillWidth: true
                readonly property var keys: ["ring", "sphere", "grid"]
                model: ["Ring", "Sphere", "Grid"]
                currentIndex: s.gv3 ? Math.max(0, keys.indexOf(s.gv3.layout3d)) : 0
                onActivated: if (s.gv3) s.gv3.applyLayout3d(keys[currentIndex])
                ToolTip.visible: hovered; ToolTip.text: "Arrange the states in 3D"
            }
            TBtn { square: true; text: "▦"; checkable: true; checked: s.gv3 && s.gv3.showGround
                   onToggled: if (s.gv3) s.gv3.showGround = checked
                   ToolTip.visible: hovered; ToolTip.text: "Toggle the ground plane" }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label { text: "State size"; color: Theme.textMuted; font.pixelSize: 12; Layout.preferredWidth: 70 }
            Slider { Layout.fillWidth: true; from: 0.5; to: 2.0
                     value: s.gv3 ? s.gv3.nodeScale : 1
                     onMoved: if (s.gv3) s.gv3.nodeScale = value }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label { text: "Edge width"; color: Theme.textMuted; font.pixelSize: 12; Layout.preferredWidth: 70 }
            Slider { Layout.fillWidth: true; from: 0.3; to: 2.5
                     value: s.gv3 ? s.gv3.edgeWidthScale : 1
                     onMoved: if (s.gv3) s.gv3.edgeWidthScale = value }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label { text: "Label size"; color: Theme.textMuted; font.pixelSize: 12; Layout.preferredWidth: 70 }
            Slider { Layout.fillWidth: true; from: 0.5; to: 2.0
                     value: s.gv3 ? s.gv3.labelScaleFactor : 1
                     onMoved: if (s.gv3) s.gv3.labelScaleFactor = value }
        }
        Flow {
            Layout.fillWidth: true; spacing: 10
            Swatch { target: s.gv3; role: "initial"; label: "initial"; value: s.gv3 ? s.gv3.cInitial : "#000" }
            Swatch { target: s.gv3; role: "accept";  label: "accept"; ring: true; value: s.gv3 ? s.gv3.cAccept : "#000" }
            Swatch { target: s.gv3; role: "current"; label: "active";  value: s.gv3 ? s.gv3.cCurrent : "#000" }
            Swatch { target: s.gv3; role: "state";   label: "state";   value: s.gv3 ? s.gv3.cState : "#000" }
            Swatch { target: s.gv3; role: "edge";    label: "edge";    value: s.gv3 ? s.gv3.cEdge : "#000" }
            Swatch { target: s.gv3; role: "label";   label: "label";   value: s.gv3 ? s.gv3.cLabel : "#000" }
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            TBtn { text: "Reset colours"; onClicked: if (s.gv3) s.gv3.resetColors() }
        }
    }

    // ---- Layout & view ----
    Section {
        title: "Layout & view"
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            visible: !s.use3D
            Label { text: "Arrange"; color: Theme.textMuted; font.pixelSize: 12 }
            UiComboBox {
                Layout.fillWidth: true
                readonly property var keys: ["custom", "grid", "circular", "force"]
                model: ["Custom", "Grid", "Circular", "Force-directed"]
                currentIndex: s.gv ? Math.max(0, keys.indexOf(s.gv.layout2d)) : 0
                onActivated: if (s.gv) { s.win.pushUndo(); s.gv.applyLayout2d(keys[currentIndex]); s.gv.viewChanged() }
                ToolTip.visible: hovered; ToolTip.text: "Arrange the states"
            }
            TBtn {
                text: "Save"
                onClicked: if (s.gv) { s.win.pushUndo(); s.gv.saveCustomLayout2d() }
                ToolTip.visible: hovered; ToolTip.text: "Save the current arrangement as Custom"
            }
        }
        Flow {
            Layout.fillWidth: true; spacing: 6
            TBtn { square: true; text: "↶"; enabled: s.win && s.win.canUndo; onClicked: if (s.win) s.win.undo()
                   ToolTip.visible: hovered; ToolTip.text: "Undo" }
            TBtn { square: true; text: "↷"; enabled: s.win && s.win.canRedo; onClicked: if (s.win) s.win.redo()
                   ToolTip.visible: hovered; ToolTip.text: "Redo" }
            TBtn { text: "Re-layout"
                   onClicked: if (s.gv) { s.win.pushUndo(); s.gv.relayout(); s.gv.viewChanged() }
                   ToolTip.visible: hovered; ToolTip.text: "Arrange states on a circle" }
            TBtn { square: true; text: "▦"; checkable: true; checked: s.gv && s.gv.showGrid
                   onToggled: if (s.gv) { s.win.pushUndo(); s.gv.showGrid = checked; s.gv.viewChanged() }
                   ToolTip.visible: hovered; ToolTip.text: "Toggle background grid" }
            TBtn { text: (s.win && s.win.canvasFull) ? "Exit full screen" : "Full screen"
                   onClicked: if (s.win) s.win.canvasFull = !s.win.canvasFull
                   ToolTip.visible: hovered; ToolTip.text: "Maximise the canvas (Esc to exit)" }
            TBtn { text: (s.win && s.win.use3D) ? "2D view" : "3D view"; checkable: true
                   checked: s.win && s.win.use3D
                   onToggled: if (s.win) s.win.use3D = checked
                   ToolTip.visible: hovered
                   ToolTip.text: "Switch between the flat 2D canvas and the Quick3D scene (orbit: drag · zoom: wheel)" }
        }
    }

    // ---- Zoom ----
    Section {
        title: "Zoom"
        RowLayout {
            Layout.fillWidth: true; spacing: 6
            TBtn { square: true; text: "−"; onClicked: if (s.gv) s.gv.zoomBy(1 / 1.2)
                   ToolTip.visible: hovered; ToolTip.text: "Zoom out" }
            Label {
                Layout.preferredWidth: 54; horizontalAlignment: Text.AlignHCenter
                text: Math.round((s.gv ? s.gv.zoom : 1) * 100) + "%"
                color: Theme.textPrimary; font.pixelSize: 12
            }
            TBtn { square: true; text: "+"; onClicked: if (s.gv) s.gv.zoomBy(1.2)
                   ToolTip.visible: hovered; ToolTip.text: "Zoom in" }
            Item { Layout.fillWidth: true }
            TBtn { text: "Fit"; onClicked: if (s.gv) s.gv.fit()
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
                value: s.vm ? 1650 / s.vm.stepInterval : 2.3
                onMoved: if (s.vm) s.vm.stepInterval = Math.round(1650 / value)
            }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label { text: "Token"; color: Theme.textMuted; font.pixelSize: 12; Layout.preferredWidth: 70 }
            UiComboBox {
                Layout.fillWidth: true
                model: ["Dot", "Ring", "Comet", "Chevron"]
                currentIndex: s.gv ? ["dot", "ring", "comet", "chevron"].indexOf(s.gv.tokenStyle) : 0
                onActivated: if (s.gv) { s.win.pushUndo(); s.gv.tokenStyle = ["dot", "ring", "comet", "chevron"][currentIndex]; s.gv.viewChanged() }
            }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Label { text: "Token size"; color: Theme.textMuted; font.pixelSize: 12; Layout.preferredWidth: 70 }
            Slider {
                Layout.fillWidth: true
                from: 0.5; to: 2.0
                value: s.gv ? s.gv.tokenScale : 1
                onPressedChanged: if (s.gv) { if (pressed) s.win.pushUndo(); else s.gv.viewChanged() }
                onMoved: if (s.gv) s.gv.tokenScale = value
            }
        }
    }

}
