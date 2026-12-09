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
    component Sep: ToolDivider { anchors.verticalCenter: parent.verticalCenter }   // centre in its row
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

    // (The Steps palette — the input alphabet as clickable chips — moved off the
    // canvas into the Log pane's "Steps" section; see LogPanel.qml. appendRunToken()
    // is still the shared append-and-advance entry point, now driven from that pane.)

    // ===================== Input tape (read-head strip, above the Run pane) =============
    // The same teaching aid as the 2D canvas (Overlay2D): the loaded word laid out as a
    // tape of cells with a read head (▾) on the symbol about to be consumed. Cells left
    // of the head are already read (dimmed); cells to the right are pending; a trailing
    // ⊣ end-marker lights green/red once the last symbol is read. Click any cell to
    // scrub there. Follows the Run pane (anchored above it). Shown only while a word is
    // loaded.
    Rectangle {
        id: tapePane
        visible: view.overlaysVisible && view.ctl && view.ctl.built && view.ctl.runLen > 0
        z: 61; radius: 8; height: view.paneH
        color: view.colPaneBg; border.color: view.colPaneBorder; border.width: 1
        readonly property int cur: view.ctl ? view.ctl.runCursor : 0
        readonly property int len: view.ctl ? view.ctl.runLen : 0
        readonly property bool atEnd: cur >= len
        width: Math.min(tapeContent.width + 20, view.width - 24)
        anchors.horizontalCenter: runPane.horizontalCenter
        y: runPane.y - height - 6
        // Actual content-space geometry of the read-head cell, reported by the head
        // delegate, so auto-scroll follows the exact cell and keeps it on screen.
        property real headX: 0
        property real headW: 0
        function ensureHeadVisible() {
            if (tapePane.atEnd) {                       // past the last symbol → reveal the ⊣ marker
                tapeFlick.contentX = Math.max(0, tapeContent.width - tapeFlick.width)
                return
            }
            var left = tapePane.headX, right = left + tapePane.headW
            if (left < tapeFlick.contentX)
                tapeFlick.contentX = Math.max(0, left - 12)
            else if (right > tapeFlick.contentX + tapeFlick.width)
                tapeFlick.contentX = Math.min(Math.max(0, tapeContent.width - tapeFlick.width),
                                              right - tapeFlick.width + 12)
        }
        onHeadXChanged: ensureHeadVisible()
        onCurChanged: Qt.callLater(ensureHeadVisible)
        // While the pointer is over the tape, suppress the scene orbit so a horizontal
        // drag scrolls the tape (Flickable) instead of rotating the camera — matching
        // the 2D canvas, where the word can be dragged back and forth.
        onVisibleChanged: if (!visible) view.tapeHot = false
        HoverHandler { onHoveredChanged: view.tapeHot = hovered }

        Flickable {
            id: tapeFlick
            anchors.fill: parent; anchors.margins: 6
            contentWidth: tapeContent.width; contentHeight: height
            clip: true; boundsBehavior: Flickable.StopAtBounds
            flickableDirection: Flickable.HorizontalFlick
            Row {
                id: tapeContent
                height: parent.height; spacing: 4
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "input"; color: view.colMuted; font.pixelSize: 10
                    rightPadding: 4
                }
                Repeater {
                    model: view.ctl ? view.ctl.runTape : []
                    delegate: Rectangle {
                        id: cell
                        required property int index
                        required property string modelData
                        readonly property bool consumed: index < tapePane.cur
                        readonly property bool head: index === tapePane.cur
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.max(22, cellText.implicitWidth + 12); height: view.btnH - 4
                        radius: 4
                        color: consumed ? Qt.rgba(view.colLabel.r, view.colLabel.g, view.colLabel.b, 0.10)
                                        : (head ? Qt.rgba(view.colToken.r, view.colToken.g, view.colToken.b, 0.18)
                                                : "transparent")
                        border.color: head ? view.colToken
                                           : (consumed ? Qt.rgba(view.colLabel.r, view.colLabel.g, view.colLabel.b, 0.25)
                                                       : view.colPaneBorder)
                        border.width: head ? 2 : 1
                        // Report geometry to the tape while this cell is the head.
                        onHeadChanged: if (head) { tapePane.headX = x; tapePane.headW = width }
                        onXChanged: if (head) tapePane.headX = x
                        onWidthChanged: if (head) tapePane.headW = width
                        Component.onCompleted: if (head) { tapePane.headX = x; tapePane.headW = width }
                        Text {
                            visible: cell.head
                            anchors.top: parent.top; anchors.topMargin: 0
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "▾"; color: view.colToken; font.pixelSize: 8
                        }
                        Text {
                            id: cellText
                            anchors.centerIn: parent
                            text: cell.modelData
                            color: cell.consumed ? view.colMuted : view.colLabel
                            font.bold: cell.head; font.pixelSize: 13
                        }
                        MouseArea {
                            anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                            hoverEnabled: true
                            onClicked: if (view.ctl) view.ctl.seek(cell.index)
                            ToolTip.visible: containsMouse
                            ToolTip.text: "Scrub to position " + cell.index
                        }
                    }
                }
                // End-of-input marker ⊣: lit green (accepting) / red (rejecting) once the
                // whole word has been read; neutral while symbols remain.
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 22; height: view.btnH - 4; radius: 4
                    color: tapePane.atEnd ? Qt.rgba(view.visualAccepted ? 0.13 : 0.72,
                                                    view.visualAccepted ? 0.77 : 0.11,
                                                    view.visualAccepted ? 0.37 : 0.11, 0.18)
                                          : "transparent"
                    border.color: tapePane.atEnd ? (view.visualAccepted ? "#22c55e" : "#b91c1c") : view.colPaneBorder
                    border.width: tapePane.atEnd ? 2 : 1
                    Text {
                        anchors.centerIn: parent; text: "⊣"
                        color: tapePane.atEnd ? (view.visualAccepted ? "#22c55e" : "#b91c1c") : view.colMuted
                        font.pixelSize: 13; font.bold: tapePane.atEnd
                    }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                onClicked: if (view.ctl) view.ctl.seek(tapePane.len) }
                }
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
            // Accept state as a colour dot — green = accepting, dark red = not
            // (hover for the word). Shown before the state name.
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 14; height: 14; radius: 7
                opacity: (view.ctl && view.ctl.built) ? 1 : 0
                color: view.visualAccepted ? "#22c55e" : "#b91c1c"
                border.color: Qt.rgba(0, 0, 0, 0.25); border.width: 1
                HoverHandler { id: acceptHover }
                ToolTip.visible: acceptHover.hovered && view.ctl && view.ctl.built
                ToolTip.text: view.visualAccepted ? "Accepting" : "Not accepting"
            }
            Text {
                id: runStatus
                // invalid = a build was attempted but blocked by a validation error
                // (strict or fatal), distinct from the neutral "not built yet" state.
                readonly property bool invalid: view.ctl && !view.ctl.built && view.ctl.error.length > 0
                width: 120; elide: Text.ElideRight
                anchors.verticalCenter: parent.verticalCenter
                text: (view.ctl && view.ctl.built)
                      ? (view.visualActive.length ? view.visualActive.join(", ") : "∅")
                      : (invalid ? "Invalid build" : "Not built")
                // Active set coloured like the accept dot: green = accepting, red =
                // not; dark red for an invalid build; muted when not built.
                color: (view.ctl && view.ctl.built) ? (view.visualAccepted ? "#22c55e" : "#b91c1c")
                                                     : (invalid ? "#b91c1c" : view.colMuted)
                font.bold: true; font.pixelSize: 13
                // Hover the badge to read the blocking error without opening the Build pane.
                MouseArea {
                    anchors.fill: parent; hoverEnabled: runStatus.invalid
                    ToolTip.visible: containsMouse && runStatus.invalid
                    ToolTip.text: view.ctl ? view.ctl.error : ""
                }
            }
            Sep {}
            // Current-step indicator (single, fixed width): the symbol at the play
            // cursor. Replaces the scrollable per-token chip list; the run word is
            // edited in Build ▸ Run (or appended from the Log ▸ Steps pane), so the
            // separate Clear button is gone too.
            Rectangle {
                id: stepIndicator
                anchors.verticalCenter: parent.verticalCenter
                width: 120; height: view.btnH - 6; radius: 4
                readonly property var toks: root.wordTokens()
                readonly property int cur: view.ctl ? view.ctl.runCursor : 0
                readonly property bool active: toks.length > 0 && cur < toks.length
                readonly property string sym: toks.length === 0 ? "" : (active ? toks[cur] : toks[toks.length - 1])
                color: "transparent"   // plain label, not a button (no border/fill)
                Text {
                    anchors.fill: parent; anchors.margins: 6
                    horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                    text: stepIndicator.sym.length ? stepIndicator.sym : "—"
                    elide: Text.ElideRight
                    color: stepIndicator.sym.length ? view.colLabel : view.colMuted   // white (theme text)
                    font.pixelSize: 12; font.bold: stepIndicator.active
                }
                HoverHandler { id: stepHover }
                ToolTip.visible: stepHover.hovered
                ToolTip.text: stepIndicator.sym.length ? ("Current step: " + stepIndicator.sym)
                                                       : "No run word — add from Build ▸ Run or Log ▸ Steps"
            }
            Sep {}
            // Playback transport: restart · step back · play/pause · step forward.
            // Play is the primary action: type a word, then press Play to trace it.
            TransportBtn { glyph: ""; tip: "Restart"; on: view.ctl && view.ctl.built && view.ctl.runLen > 0 && (view.ctl.runCursor > 0 || view.ctl.running); onActivated: view.ctl.restart() }
            TransportBtn { glyph: ""; tip: "Step back"; on: view.ctl && view.ctl.built && view.ctl.runCursor > 0; onActivated: view.ctl.stepBack() }
            TransportBtn {
                glyph: (view.ctl && view.ctl.running) ? "" : ""
                tip: (view.ctl && view.ctl.running) ? "Pause" : "Play"
                highlighted: true
                on: view.ctl && view.ctl.built && view.ctl.runLen > 0
                onActivated: { if (view.ctl.running) view.ctl.pause(); else view.ctl.play() }
            }
            TransportBtn { glyph: ""; tip: "Step forward"; on: view.ctl && view.ctl.built && view.ctl.runCursor < view.ctl.runLen; onActivated: view.ctl.stepForward() }
            Sep {}
            // Step counter — compact "cursor / len", styled like the speed value.
            Label {
                anchors.verticalCenter: parent.verticalCenter
                width: 60; horizontalAlignment: Text.AlignHCenter
                text: (view.ctl && view.ctl.runLen > 0) ? (view.ctl.runCursor + " / " + view.ctl.runLen) : ""
                color: view.colLabel; font.bold: true; font.pixelSize: 14
            }
            // Transducer emission: the output string produced for the consumed
            // prefix, shown only while a transducer overlay is active ("emit as
            // you scrub"). The explicit transducer deps keep it live when the
            // Moore/Mealy outputs are edited mid-run.
            Sep { visible: emitOut3d.text.length > 0 }
            Row {
                visible: emitOut3d.text.length > 0
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "⇒"; color: view.colMuted; font.pixelSize: 13
                }
                Text {
                    id: emitOut3d
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, 260); elide: Text.ElideLeft
                    textFormat: Text.PlainText
                    text: (view.ctl ? view.ctl.transducerOverlay : false,
                           view.ctl ? view.ctl.transducerKind : "",
                           view.ctl ? view.ctl.mooreOutputs : "",
                           view.ctl ? view.ctl.mealyOutputs : "",
                           view.ctl ? view.ctl.runOutput : "")
                    color: Theme.accent; font.bold: true; font.pixelSize: 13
                    HoverHandler { id: emitHover3d }
                    ToolTip.visible: emitHover3d.hovered
                    ToolTip.text: "Transducer output so far: " + emitOut3d.text
                }
            }
            Sep {}
            // Speed level spinner (1 = slowest … 9 = fastest), replacing the slider.
            // Chevron glyphs match the transport buttons' enabled/disabled look
            // (bright when enabled, muted when at a limit); the value box carries the
            // accent border.
            Row {
                id: speedSpin
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4
                readonly property int level: view.ctl ? Math.max(1, Math.min(9, Math.round(1650 / view.ctl.stepInterval))) : 2
                function setLevel(n) { if (view.ctl) view.ctl.stepInterval = Math.round(1650 / Math.max(1, Math.min(9, n))) }
                PaneBtn {
                    square: true
                    enabled: speedSpin.level > 1
                    onClicked: speedSpin.setLevel(speedSpin.level - 1)
                    ToolTip.visible: hovered; ToolTip.text: "Slower"
                    Text { anchors.centerIn: parent; text: ""; font.family: "Segoe Fluent Icons"
                           font.pixelSize: 16; color: parent.enabled ? view.colLabel : view.colMuted }
                }
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: view.btnH + 8; height: view.btnH; radius: 4
                    color: view.colPaneBg; border.color: Theme.accent; border.width: 1
                    Text { anchors.centerIn: parent; text: "" + speedSpin.level
                           color: view.colLabel; font.bold: true; font.pixelSize: 14 }
                }
                PaneBtn {
                    square: true
                    enabled: speedSpin.level < 9
                    onClicked: speedSpin.setLevel(speedSpin.level + 1)
                    ToolTip.visible: hovered; ToolTip.text: "Faster"
                    Text { anchors.centerIn: parent; text: ""; font.family: "Segoe Fluent Icons"
                           font.pixelSize: 16; color: parent.enabled ? view.colLabel : view.colMuted }
                }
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
