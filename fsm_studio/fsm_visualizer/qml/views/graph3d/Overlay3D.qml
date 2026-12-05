pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FsmStudio
import UiKit

// On-canvas overlay controls for the 3D DFA view — mirrors Overlay2D. All visual
// controls (tools, style, selection) and the run/playback controls live here as
// draggable panes. `view` is the GraphView3D root; panes persist their positions
// through view.panePos (paneX/paneY) and disable the orbit while a grip is held.
Item {
    id: root
    property var view
    anchors.fill: parent


    // ---- shared helpers ----
    component Grip: MouseArea {
        property Item pane
        property string name
        width: 16; height: root.view.btnH
        cursorShape: Qt.SizeAllCursor
        preventStealing: true
        property real ox: 0; property real oy: 0
        onPressed: function (m) {
            root.view.paneDragging = true
            var g = mapToItem(root.view, m.x, m.y); ox = g.x - pane.x; oy = g.y - pane.y
        }
        onPositionChanged: function (m) {
            if (!pressed) return
            var g = mapToItem(root.view, m.x, m.y)
            var nx = Math.max(0, Math.min(root.view.width - pane.width, g.x - ox))
            var ny = Math.max(0, Math.min(root.view.height - pane.height, g.y - oy))
            var pp = {}; for (var k in root.view.panePos) pp[k] = root.view.panePos[k]
            pp[name] = { x: nx, y: ny }; root.view.panePos = pp
        }
        onReleased: root.view.paneDragging = false
        Text { anchors.centerIn: parent; text: "⠿"; color: root.view.colMuted; font.pixelSize: 14 }
    }
    // Pane button — the shared UiButton, matching graph_algo's control style.
    component PaneBtn: UiButton {
        implicitHeight: root.view.btnH
        property bool square: false
        implicitWidth: square ? root.view.btnH : implicitContentWidth + leftPadding + rightPadding
        font.pixelSize: square ? 15 : 13
    }
    component Sep: ToolDivider { }
    // Playback-transport button (mirrors graph_algo's RunBar): a PaneBtn with a
    // Segoe Fluent Icons glyph; greys the glyph when disabled.
    component TransportBtn: Item {
        id: tb
        property string glyph
        property string tip
        property bool on: true
        property bool highlighted: false      // accent fill (the primary Play control)
        signal activated()
        width: 34; height: root.view.btnH
        PaneBtn {
            id: tbInner
            anchors.fill: parent
            enabled: tb.on
            highlighted: tb.highlighted
            onClicked: tb.activated()
            Text {
                text: tb.glyph
                font.family: "Segoe Fluent Icons"; font.pixelSize: 16
                color: !tbInner.enabled ? root.view.colMuted : (tb.highlighted ? "white" : root.view.colLabel)
                anchors.centerIn: parent
            }
            ToolTip.visible: tbInner.hovered; ToolTip.text: tb.tip
        }
        MouseArea { anchors.fill: parent; enabled: !tb.on; hoverEnabled: true; cursorShape: Qt.ArrowCursor }
    }
    QtObject {
        id: _defs
        readonly property real iconW: 38
        readonly property real textW: 52
        readonly property real zoomLabelW: 44
        readonly property real undoRedoFont: 26
        readonly property real plusMinusFont: 22
        readonly property real gridFont: 26
        readonly property real axesFont: 34
        readonly property real labelsFont: 15
        readonly property real legendFont: 34
        readonly property real resetFont: 22
        readonly property real styleFont: 18
        readonly property real fitFont: 36        // ▣  Fit (tuned so its display size matches the other glyphs)
        readonly property real relayoutFont: 22   // ❖  Re-layout
    }
    component PaneLabel: Label { color: root.view.colMuted; font.pixelSize: 11; anchors.verticalCenter: parent.verticalCenter }

    // --- run-word builder (the word is view.runWord, a mirror of graph.runWord;
    // edits bubble up via runWordEdited). The Run chips and the Steps palette both
    // edit it. Appending then seeking to the end advances the machine so the Steps
    // palette keeps offering valid continuations.
    function wordTokens() {
        return view.runWord.split(/[\s,]+/).filter(function (t) { return t.length > 0 })
    }
    function appendRunToken(sym) {
        if (!view.ctl) return
        var w = view.runWord.trim()
        var nw = (w.length ? w + " " : "") + sym
        view.runWordEdited(nw)
        view.ctl.loadWord(nw)
        view.ctl.seek(view.ctl.runLen)
    }
    function removeRunToken(i) {
        var t = root.wordTokens()
        if (i < 0 || i >= t.length) return
        t.splice(i, 1)
        var nw = t.join(" ")
        view.runWordEdited(nw)
        if (view.ctl) { view.ctl.loadWord(nw); view.ctl.seek(view.ctl.runLen) }
    }

    // ============================= Info pane (top-left) =============================
    Rectangle {
        id: infoPane
        visible: view.overlaysVisible
        z: 60; radius: 8; height: view.paneH
        color: view.colPaneBg; border.color: view.colPaneBorder; border.width: 1
        width: infoRow.width + 16
        x: view.paneX("info3d", 12); y: view.paneY("info3d", 12)
        Row {
            id: infoRow; anchors.centerIn: parent; spacing: 8
            Grip { pane: infoPane; name: "info3d" }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: (view.docName.length ? view.docName : "(unsaved)")
                color: view.colLabel; font.pixelSize: 13; font.bold: true
            }
            Sep {}
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: (view.ctl ? view.ctl.states.length : 0) + " states · "
                      + (view.ctl ? view.ctl.symbols.length : 0) + " symbols · "
                      + (view.ctl ? view.ctl.transitions.length : 0) + " transitions"
                color: view.colMuted; font.pixelSize: 12
            }
        }
    }

    // ============================= Legend pane (under the info pane; ◉ toggles) =============================
    Rectangle {
        id: legendPane
        visible: view.showLegend3d && view.overlaysVisible
        z: 60; radius: 8
        color: view.colPaneBg; border.color: view.colPaneBorder; border.width: 1
        x: infoPane.x
        y: infoPane.y + infoPane.height + 8
        width: legendCol.width + 20
        height: legendCol.height + 12
        Column {
            id: legendCol; anchors.centerIn: parent; spacing: 5
            Row { spacing: 8
                Rectangle { width: 13; height: 13; radius: 3; color: view.colInitial; anchors.verticalCenter: parent.verticalCenter }
                Text { text: "initial state"; color: view.colMuted; font.pixelSize: 12; anchors.verticalCenter: parent.verticalCenter }
            }
            Row { spacing: 8
                Rectangle { width: 13; height: 13; radius: 7; color: "transparent"; border.color: view.colAccept; border.width: 2; anchors.verticalCenter: parent.verticalCenter }
                Text { text: "accepting state"; color: view.colMuted; font.pixelSize: 12; anchors.verticalCenter: parent.verticalCenter }
            }
            Row { spacing: 8
                Rectangle { width: 13; height: 13; radius: 7; color: view.colCurrent; anchors.verticalCenter: parent.verticalCenter }
                Text { text: "active (current)"; color: view.colMuted; font.pixelSize: 12; anchors.verticalCenter: parent.verticalCenter }
            }
            Row { spacing: 8
                Rectangle { width: 13; height: 13; radius: 7; color: view.colToken; anchors.verticalCenter: parent.verticalCenter }
                Text { text: "run token"; color: view.colMuted; font.pixelSize: 12; anchors.verticalCenter: parent.verticalCenter }
            }
            // Abbreviation key — "ABBR — Full Name" rows for every defined alias.
            Rectangle {
                visible: view.abbrevList(view.stateAbbrev).length > 0 || view.abbrevList(view.symbolAbbrev).length > 0 || view.edgeAbbrevList().length > 0
                width: Math.max(1, legendCol.width); height: 1; color: view.colPaneBorder; opacity: 0.6
            }
            // Grouped alias key — Symbols, States, Transitions.
            Text { visible: view.abbrevList(view.symbolAbbrev).length > 0; text: "Symbols:"; color: view.colLabel; font.pixelSize: 12; font.bold: true }
            Repeater {
                model: view.abbrevList(view.symbolAbbrev)
                delegate: Row {
                    required property var modelData
                    spacing: 6
                    Text { leftPadding: 12; text: modelData.abbrev + "  —  " + modelData.full; color: view.colMuted; font.pixelSize: 12 }
                }
            }
            Text { visible: view.abbrevList(view.stateAbbrev).length > 0; text: "States:"; color: view.colLabel; font.pixelSize: 12; font.bold: true }
            Repeater {
                model: view.abbrevList(view.stateAbbrev)
                delegate: Row {
                    required property var modelData
                    spacing: 6
                    Text { leftPadding: 12; text: modelData.abbrev + "  —  " + modelData.full; color: view.colMuted; font.pixelSize: 12 }
                }
            }
            Text { visible: view.edgeAbbrevList().length > 0; text: "Transitions:"; color: view.colLabel; font.pixelSize: 12; font.bold: true }
            Repeater {
                model: view.edgeAbbrevList()
                delegate: Row {
                    required property var modelData
                    spacing: 6
                    Text { leftPadding: 12; text: modelData.abbrev + "  —  " + modelData.full; color: view.colMuted; font.pixelSize: 12 }
                }
            }
        }
    }

    // ============================= Tools pane (top-right) =============================
    Rectangle {
        id: toolsPane
        visible: view.overlaysVisible
        z: 60; radius: 8; height: view.paneH
        color: view.colPaneBg; border.color: view.colPaneBorder; border.width: 1
        width: toolsRow.width + 16
        x: view.paneX("tools3d", view.width - width - 12); y: view.paneY("tools3d", 12)
        Row {
            id: toolsRow; anchors.centerIn: parent; spacing: 4
            Grip { pane: toolsPane; name: "tools3d" }
            PaneBtn {
                width: 64; text: view.locked ? "Locked" : "Lock"
                checkable: true; checked: view.locked; onToggled: view.lockToggleRequested()
                ToolTip.visible: hovered
                ToolTip.text: view.locked ? "Canvas locked — click to allow dragging"
                                          : "Lock the canvas to prevent accidental state dragging"
            }
            Sep {}
            PaneBtn { width: 44; text: view.use3D ? "3D" : "2D"; onClicked: view.view3DToggleRequested()
                ToolTip.visible: hovered; ToolTip.text: "Switch between the 2D and 3D canvas" }
            Sep {}
            PaneBtn { width: _defs.iconW; text: "↶"; font.pixelSize: _defs.undoRedoFont; enabled: view.canUndo; onClicked: view.undoRequested()
                ToolTip.visible: hovered; ToolTip.text: "Undo (Ctrl+Z)" }
            PaneBtn { width: _defs.iconW; text: "↷"; font.pixelSize: _defs.undoRedoFont; enabled: view.canRedo; onClicked: view.redoRequested()
                ToolTip.visible: hovered; ToolTip.text: "Redo (Ctrl+Y)" }
            Sep {}
            PaneBtn { width: _defs.iconW; text: "−"; font.pixelSize: _defs.plusMinusFont; onClicked: view.zoomBy3D(1.2)
                ToolTip.visible: hovered; ToolTip.text: "Zoom out" }
            PaneBtn { width: _defs.iconW; text: "+"; font.pixelSize: _defs.plusMinusFont; onClicked: view.zoomBy3D(1 / 1.2)
                ToolTip.visible: hovered; ToolTip.text: "Zoom in" }
            PaneBtn { width: _defs.iconW; text: "▣"; font.pixelSize: _defs.fitFont; onClicked: view.fit()
                ToolTip.visible: hovered; ToolTip.text: "Fit diagram to view" }
            PaneBtn { width: _defs.iconW; text: "❖"; font.pixelSize: _defs.relayoutFont; onClicked: view.relayoutAll()
                ToolTip.visible: hovered; ToolTip.text: "Auto-arrange the states" }
            Sep {}
            PaneBtn { width: _defs.iconW; text: "▦"; font.pixelSize: _defs.gridFont; checkable: true; checked: view.showGrid3d; onToggled: view.showGrid3d = checked
                ToolTip.visible: hovered; ToolTip.text: "Toggle the floor grid" }
            PaneBtn { width: _defs.iconW; text: "⊕"; font.pixelSize: _defs.axesFont; checkable: true; checked: view.showAxes3d; onToggled: view.showAxes3d = checked
                ToolTip.visible: hovered; ToolTip.text: "Toggle the X/Y/Z axes" }
            PaneBtn { width: _defs.iconW; text: "Ⓢ"; font.pixelSize: _defs.labelsFont; checkable: true; checked: view.showNodeLabels3d; onToggled: view.showNodeLabels3d = checked
                ToolTip.visible: hovered; ToolTip.text: "Toggle state labels" }
            PaneBtn { width: _defs.iconW; text: "Ⓛ"; font.pixelSize: _defs.labelsFont; checkable: true; checked: view.showEdgeLabels3d; onToggled: view.showEdgeLabels3d = checked
                ToolTip.visible: hovered; ToolTip.text: "Toggle transition labels" }
            PaneBtn { width: _defs.iconW; text: "◉"; font.pixelSize: _defs.legendFont; checkable: true; checked: view.showLegend3d; onToggled: view.showLegend3d = checked
                ToolTip.visible: hovered; ToolTip.text: "Toggle the state legend" }
            PaneBtn { width: _defs.iconW; text: "↺"; font.pixelSize: _defs.resetFont; onClicked: view.resetPanes()
                ToolTip.visible: hovered; ToolTip.text: "Re-align panes to their default positions" }
            PaneBtn { width: _defs.iconW; text: "⊘"; font.pixelSize: _defs.legendFont; onClicked: view.overlaysVisible = false
                ToolTip.visible: hovered; ToolTip.text: "Hide all canvas overlays" }
            Sep {}
            PaneBtn { width: _defs.textW; text: "⛶"; onClicked: view.fullScreenToggleRequested()
                ToolTip.visible: hovered; ToolTip.text: view.canvasFull ? "Leave full screen (Esc)" : "Full screen (Esc to exit)" }
        }
    }

    // ============================= Selection pane (state / edge) =============================
    Rectangle {
        id: selPane
        z: 61; radius: 8; visible: (view.selected !== "" || view.selectedEdge !== "") && !view.locked && view.overlaysVisible   // hidden while locked
        color: view.colPaneBg; border.color: view.colPaneBorder; border.width: 1
        width: 300; height: selCol.implicitHeight + 16
        x: view.paneX("sel3d", view.width - width - 12); y: view.paneY("sel3d", 12 + 2 * (view.paneH + 8))
        ColumnLayout {
            id: selCol
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 8 }
            spacing: 6
            RowLayout {
                Layout.fillWidth: true
                Grip { pane: selPane; name: "sel3d" }
                Label { text: "Selection"; color: view.colLabel; font.bold: true; font.pixelSize: 12 }
            }
            // --- selected state ---
            RowLayout {
                Layout.fillWidth: true; spacing: 8; visible: view.selected !== ""
                Label { Layout.fillWidth: true; elide: Text.ElideRight; text: "state: " + view.selected; color: view.colLabel; font.pixelSize: 12; font.bold: true }
                Rectangle {
                    width: 20; height: 20; radius: 4
                    color: view.stateColors[view.selected] ?? view.colNodeEff
                    border.color: view.colPaneBorder; border.width: 1
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: view.colorEditRequested("state") }
                }
                UiButton { text: "Reset"; onClicked: view.resetSelectedState3D() }
            }
            // State alias (display-only) — edited through the 2D view (canonical owner),
            // mirroring the abbr field in the 2D Selection pane.
            RowLayout {
                Layout.fillWidth: true; spacing: 8; visible: view.selected !== ""
                Label { text: "alias"; color: view.colMuted; font.pixelSize: 12; Layout.preferredWidth: 32 }
                TextField {
                    id: abbr3d
                    property string abbrErr: ""
                    Layout.fillWidth: true; implicitHeight: view.btnH
                    placeholderText: "alias"
                    color: abbr3d.abbrErr.length ? "#fca5a5" : view.colLabel
                    text: view.stateAbbrev[view.selected] || ""
                    Connections {
                        target: view
                        function onSelectedChanged() { abbr3d.abbrErr = ""; abbr3d.text = view.stateAbbrev[view.selected] || "" }
                        function onStateAbbrevChanged() { if (!abbr3d.activeFocus) abbr3d.text = view.stateAbbrev[view.selected] || "" }
                    }
                    onEditingFinished: {
                        if (view.selected !== "" && view.graph2d) {
                            abbr3d.abbrErr = view.graph2d.setStateAbbrev(view.selected, text)
                            if (abbr3d.abbrErr.length && view.ctl) view.ctl.logMessage("[abbrev] " + abbr3d.abbrErr)
                        }
                    }
                    background: Rectangle { color: "transparent"; border.color: abbr3d.abbrErr.length ? "#b91c1c" : view.colPaneBorder; border.width: 1; radius: 4 }
                    ToolTip.visible: abbr3d.abbrErr.length > 0; ToolTip.text: abbr3d.abbrErr
                }
            }
            // Per-state size (mirrors the 2D Selection pane; independent of the global Size slider).
            RowLayout {
                Layout.fillWidth: true; spacing: 8; visible: view.selected !== ""
                Label { text: "size"; color: view.colMuted; font.pixelSize: 12; Layout.preferredWidth: 32 }
                Slider {
                    Layout.fillWidth: true; from: 0.5; to: 2.0
                    value: (view.posRev, view.selectedStateSize())
                    onMoved: view.setSelectedStateSize(value)
                }
            }
            component AxisRow: RowLayout {
                property string axis: "x"; property color tint: "#888"
                Layout.fillWidth: true; spacing: 8; visible: view.selected !== ""
                Label { text: parent.axis.toUpperCase(); color: parent.tint; font.pixelSize: 12; font.bold: true; Layout.preferredWidth: 16 }
                Slider {
                    Layout.fillWidth: true; from: -view.posRange; to: view.posRange
                    value: (view.posRev, view.selectedPos()[parent.axis])
                    onMoved: view.setSelectedAxis(parent.axis, value)
                }
            }
            AxisRow { axis: "x"; tint: "#ef4444" }
            AxisRow { axis: "y"; tint: "#22c55e" }
            AxisRow { axis: "z"; tint: "#3b82f6" }
            // --- selected state's LABEL: colour + offset (Lx/Ly/Lz) from above the node ---
            RowLayout {
                Layout.fillWidth: true; spacing: 8; visible: view.selected !== ""
                Label { Layout.fillWidth: true; text: "label"; color: view.colMuted; font.pixelSize: 12 }
                Rectangle {
                    width: 20; height: 20; radius: 4
                    color: (view.posRev, view.selectedStateLabelColor())
                    border.color: view.colPaneBorder; border.width: 1
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: view.colorEditRequested("statelabel") }
                }
                UiButton { text: "Reset"; onClicked: view.resetSelectedStateLabel() }
            }
            component LabelAxisRow: RowLayout {
                property string axis: "x"; property color tint: "#888"
                Layout.fillWidth: true; spacing: 8; visible: view.selected !== ""
                Label { text: "L" + parent.axis.toUpperCase(); color: parent.tint; font.pixelSize: 12; font.bold: true; Layout.preferredWidth: 20 }
                Slider {
                    Layout.fillWidth: true; from: -view.labelRange; to: view.labelRange
                    value: (view.posRev, view.selectedStateLabelOffset()[parent.axis])
                    onMoved: view.setSelectedStateLabelAxis(parent.axis, value)
                }
            }
            LabelAxisRow { axis: "x"; tint: "#ef4444" }
            LabelAxisRow { axis: "y"; tint: "#22c55e" }
            LabelAxisRow { axis: "z"; tint: "#3b82f6" }
            // --- selected edge ---
            RowLayout {
                Layout.fillWidth: true; spacing: 8; visible: view.selectedEdge !== ""
                Label { Layout.fillWidth: true; elide: Text.ElideRight
                    text: "edge: " + (view.selectedEdge ? view.selectedEdge.split("\u001f").join(" → ") : "")
                    color: view.colLabel; font.pixelSize: 12; font.bold: true }
                Rectangle {
                    width: 20; height: 20; radius: 4
                    color: view.edgeColors[view.selectedEdge] ?? view.colEdgeEff
                    border.color: view.colPaneBorder; border.width: 1
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: view.colorEditRequested("edgesel") }
                }
                UiButton { text: "Reset"; onClicked: view.clearSelectedEdgeColor() }
            }
            // Curve control point (cX/cY/cZ) — the same control for every edge: for a
            // regular edge it bends the arc, for a self-loop it is the loop's apex.
            component EdgeAxisRow: RowLayout {
                property string axis: "x"; property color tint: "#888"
                Layout.fillWidth: true; spacing: 8; visible: view.selectedEdge !== ""
                Label { text: "c" + parent.axis.toUpperCase(); color: parent.tint; font.pixelSize: 12; font.bold: true; Layout.preferredWidth: 20 }
                Slider {
                    Layout.fillWidth: true; from: -view.posRange; to: view.posRange
                    value: (view.posRev, view.selectedEdgeCtrl()[parent.axis])
                    onMoved: view.setSelectedEdgeAxis(parent.axis, value)
                }
            }
            EdgeAxisRow { axis: "x"; tint: "#ef4444" }
            EdgeAxisRow { axis: "y"; tint: "#22c55e" }
            EdgeAxisRow { axis: "z"; tint: "#3b82f6" }
            // --- selected edge's LABEL: colour + offset (Lx/Ly/Lz) from its default spot ---
            RowLayout {
                Layout.fillWidth: true; spacing: 8; visible: view.selectedEdge !== ""
                Label { Layout.fillWidth: true; text: "label"; color: view.colMuted; font.pixelSize: 12 }
                Rectangle {
                    width: 20; height: 20; radius: 4
                    color: (view.posRev, view.selectedEdgeLabelColor())
                    border.color: view.colPaneBorder; border.width: 1
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: view.colorEditRequested("edgelabel") }
                }
                UiButton { text: "Reset"; onClicked: view.resetSelectedEdgeLabel() }
            }
            component EdgeLabelAxisRow: RowLayout {
                property string axis: "x"; property color tint: "#888"
                Layout.fillWidth: true; spacing: 8; visible: view.selectedEdge !== ""
                Label { text: "L" + parent.axis.toUpperCase(); color: parent.tint; font.pixelSize: 12; font.bold: true; Layout.preferredWidth: 20 }
                Slider {
                    Layout.fillWidth: true; from: -view.labelRange; to: view.labelRange
                    value: (view.posRev, view.selectedEdgeLabelOffset()[parent.axis])
                    onMoved: view.setSelectedEdgeLabelAxis(parent.axis, value)
                }
            }
            EdgeLabelAxisRow { axis: "x"; tint: "#ef4444" }
            EdgeLabelAxisRow { axis: "y"; tint: "#22c55e" }
            EdgeLabelAxisRow { axis: "z"; tint: "#3b82f6" }
        }
    }

    // ============================= Steps pane (available symbols) =============================
    // Buttons WRAP within the canvas width (and the pane scrolls past ~45% height)
    // so long/many symbols don't overflow a single row; stays compact for small
    // alphabets via the hidden measuring row. Mirrors Overlay2D.
    Rectangle {
        id: stepsPane
        z: 60; radius: 8; visible: view.ctl && view.ctl.built && view.overlaysVisible
        color: view.colPaneBg; border.color: view.colPaneBorder; border.width: 1
        readonly property int pad: 8
        readonly property int innerMax: Math.max(140, view.width - 24 - 2 * pad)
        readonly property int flowMaxH: Math.round(view.height * 0.45)
        width: Math.min(innerMax, stepsMeasure.width) + 2 * pad
        height: stepsFlick.height + 2 * pad
        x: view.paneX("steps3d", (view.width - width) / 2); y: view.paneY("steps3d", view.height - height - 12 - view.paneH - 8)

        Flickable {
            id: stepsFlick
            x: stepsPane.pad; y: stepsPane.pad
            width: stepsPane.width - 2 * stepsPane.pad
            height: Math.min(stepsFlow.height, stepsPane.flowMaxH)
            contentHeight: stepsFlow.height
            clip: true
            interactive: contentHeight > height
            Flow {
                id: stepsFlow
                width: stepsFlick.width
                spacing: 6
                // Drag handle + heading flow inline with the buttons (no dedicated row).
                Grip { pane: stepsPane; name: "steps3d" }
                Label {
                    text: "Steps:"; color: view.colLabel
                    font.pixelSize: 14; font.bold: true
                    height: view.btnH; verticalAlignment: Text.AlignVCenter
                }
                Repeater {
                    model: view.ctl ? view.ctl.symbols : []
                    delegate: PaneBtn {
                        required property string modelData
                        text: modelData
                        enabled: view.ctl && view.ctl.built && !view.ctl.running
                                 && view.ctl.available.indexOf(modelData) >= 0
                        // Append this symbol to the run word and advance onto it.
                        onClicked: root.appendRunToken(modelData)
                        ToolTip.visible: hovered; ToolTip.text: "Append to the run word"
                    }
                }
            }
        }

        Row {
            id: stepsMeasure
            visible: false; spacing: 6
            Item { width: 16; height: 1 }                               // grip proxy
            Label { text: "Steps:"; font.pixelSize: 14; font.bold: true }
            Repeater {
                model: view.ctl ? view.ctl.symbols : []
                delegate: PaneBtn { required property string modelData; text: modelData }
            }
        }
    }

    // ============================= Run pane (bottom-centre) =============================
    Rectangle {
        id: runPane
        visible: view.overlaysVisible
        z: 61; radius: 8; height: view.paneH
        color: view.colPaneBg; border.color: view.colPaneBorder; border.width: 1
        width: runRow.width + 16
        x: view.paneX("run3d", (view.width - width) / 2); y: view.paneY("run3d", view.height - height - 12)
        Row {
            id: runRow; anchors.centerIn: parent; spacing: 8
            Grip { pane: runPane; name: "run3d" }
            Text {
                id: runStatus
                // invalid = a build was attempted but blocked by a validation error
                // (strict or fatal), distinct from the neutral "not built yet" state.
                readonly property bool invalid: view.ctl && !view.ctl.built && view.ctl.error.length > 0
                width: 150; elide: Text.ElideRight
                anchors.verticalCenter: parent.verticalCenter
                text: (view.ctl && view.ctl.built)
                      ? ("Active: " + (view.visualActive.length ? "{" + view.visualActive.join(", ") + "}" : "∅"))
                      : (invalid ? "Invalid build" : "Not built")
                // Red matches the Build pane's validation-error accent.
                color: (view.ctl && view.ctl.built) ? view.colCurrent : (invalid ? "#b91c1c" : view.colMuted)
                font.bold: true; font.pixelSize: 13
                // Hover the badge to read the blocking error without opening the Build pane.
                MouseArea {
                    anchors.fill: parent; hoverEnabled: runStatus.invalid
                    ToolTip.visible: containsMouse && runStatus.invalid
                    ToolTip.text: view.ctl ? view.ctl.error : ""
                }
            }
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                radius: 4; width: 94; height: 22; opacity: (view.ctl && view.ctl.built) ? 1 : 0
                color: view.visualAccepted ? "#14532d" : "#4c1d1d"
                Text {
                    anchors.centerIn: parent
                    text: view.visualAccepted ? "Accepting" : "Not Accepting"
                    color: view.visualAccepted ? "#86efac" : "#fca5a5"
                    font.pixelSize: 11; font.bold: true
                }
            }
            Sep {}
            // The run word as token chips: consumed (dim), current (accent), pending
            // (outlined). Click a chip to seek there; the × removes it. Type/edit the
            // word in Build ▸ Run or build it from the Steps palette.
            Item {
                anchors.verticalCenter: parent.verticalCenter
                implicitWidth: 230; implicitHeight: view.btnH
                Flickable {
                    id: chipFlick
                    anchors.fill: parent
                    contentWidth: chipRow.width; clip: true
                    interactive: contentWidth > width
                    boundsBehavior: Flickable.StopAtBounds
                    // Keep the highlighted (current) chip in view as playback advances,
                    // so it never scrolls off the clipped strip's edge.
                    function ensureVisible(cx, cw) {
                        var maxX = Math.max(0, contentWidth - width)
                        var nx = contentX
                        if (cx < contentX) nx = cx
                        else if (cx + cw > contentX + width) nx = cx + cw - width
                        contentX = Math.max(0, Math.min(nx, maxX))
                    }
                    Row {
                        id: chipRow
                        height: parent.height; spacing: 4
                        Text {
                            visible: root.wordTokens().length === 0
                            anchors.verticalCenter: parent.verticalCenter
                            text: "add from Steps ↓ or Build ▸ Run"
                            color: view.colMuted; font.pixelSize: 11; font.italic: true
                        }
                        Repeater {
                            model: root.wordTokens()
                            delegate: Rectangle {
                                id: chip
                                required property string modelData
                                required property int index
                                readonly property bool consumed: view.ctl && index < view.ctl.runCursor
                                readonly property bool current: view.ctl && index === view.ctl.runCursor
                                // The last chip once the whole word is consumed (cursor == len),
                                // where nothing is "current" — keeps the end in view while building.
                                readonly property bool atEnd: view.ctl && view.ctl.runCursor === view.ctl.runLen && index === view.ctl.runLen - 1
                                onCurrentChanged: if (current) chipFlick.ensureVisible(x, width)
                                onAtEndChanged: if (atEnd) chipFlick.ensureVisible(x, width)
                                anchors.verticalCenter: parent.verticalCenter
                                height: view.btnH - 6; radius: 4
                                width: chipLabel.implicitWidth + 16 + (chipHover.hovered ? 13 : 0)
                                color: chip.current ? view.colCurrent
                                     : chip.consumed ? Qt.rgba(view.colLabel.r, view.colLabel.g, view.colLabel.b, 0.12)
                                     : "transparent"
                                border.color: view.colPaneBorder; border.width: 1
                                HoverHandler { id: chipHover }
                                Text {
                                    id: chipLabel
                                    anchors.left: parent.left; anchors.leftMargin: 8
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: chip.modelData
                                    color: chip.current ? "#ffffff" : view.colLabel
                                    font.pixelSize: 12; font.bold: chip.current
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    anchors.rightMargin: chipHover.hovered ? 13 : 0
                                    cursorShape: Qt.PointingHandCursor
                                    enabled: view.ctl && view.ctl.built
                                    onClicked: if (view.ctl) view.ctl.seek(chip.index)
                                    ToolTip.visible: containsMouse; ToolTip.text: "Seek here"
                                }
                                Text {
                                    visible: chipHover.hovered
                                    anchors.right: parent.right; anchors.rightMargin: 3
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "×"; color: view.colMuted; font.pixelSize: 13
                                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.removeRunToken(chip.index) }
                                }
                            }
                        }
                    }
                }
            }
            PaneBtn {
                square: true
                enabled: root.wordTokens().length > 0
                onClicked: view.runWordClearRequested()
                Text { anchors.centerIn: parent; text: "⌫"; font.pixelSize: 15; color: parent.enabled ? view.colLabel : view.colMuted }
                ToolTip.visible: hovered; ToolTip.text: "Clear the run word (undoable)"
            }
            Sep {}
            // Playback transport: restart · step back · play/pause · step forward.
            // Play is the primary action: type a word, then press Play to trace it.
            TransportBtn { glyph: ""; tip: "Restart"; on: view.ctl && view.ctl.built && view.ctl.runLen > 0; onActivated: view.ctl.restart() }
            TransportBtn { glyph: ""; tip: "Step back"; on: view.ctl && view.ctl.built && view.ctl.runCursor > 0; onActivated: view.ctl.stepBack() }
            TransportBtn {
                glyph: (view.ctl && view.ctl.running) ? "" : ""
                tip: (view.ctl && view.ctl.running) ? "Pause" : "Play"
                highlighted: true
                on: view.ctl && view.ctl.built && view.ctl.runLen > 0
                onActivated: { if (view.ctl.running) view.ctl.pause(); else view.ctl.play() }
            }
            TransportBtn { glyph: ""; tip: "Step forward"; on: view.ctl && view.ctl.built && view.ctl.runCursor < view.ctl.runLen; onActivated: view.ctl.stepForward() }
            Label {
                anchors.verticalCenter: parent.verticalCenter
                width: 86; horizontalAlignment: Text.AlignHCenter
                text: (view.ctl && view.ctl.runLen > 0) ? ("step " + view.ctl.runCursor + " / " + view.ctl.runLen) : ""
                color: view.colMuted; font.pixelSize: 12
            }
            Sep {}
            PaneLabel { text: "speed" }
            Slider {
                anchors.verticalCenter: parent.verticalCenter; width: 80
                from: 1; to: 10; value: (view.ctl ? 1650 / view.ctl.stepInterval : 2.357)
                onMoved: if (view.ctl) view.ctl.stepInterval = Math.round(1650 / value)
            }
        }
    }

    // When all overlays are hidden, one small button stays (top-right) to show them.
    Rectangle {
        id: restorePane
        visible: !view.overlaysVisible
        z: 80; radius: 8
        width: view.paneH; height: view.paneH
        color: view.colPaneBg; border.color: view.colPaneBorder; border.width: 1
        anchors { right: parent.right; top: parent.top; rightMargin: 12; topMargin: 12 }
        Text { anchors.centerIn: parent; text: "⊙"; color: view.colLabel; font.pixelSize: 20 }
        MouseArea {
            anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
            onClicked: view.overlaysVisible = true
            ToolTip.visible: containsMouse; ToolTip.text: "Show canvas overlays"
        }
    }

}
