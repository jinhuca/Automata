pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FsmStudio
import UiKit

// On-canvas overlay controls for the 2D DFA view — mirrors graph_algo's canvas
// overlays. ALL visual controls (tools, style, selection) and the run/playback
// controls live here as draggable panes instead of a side panel. `gv` is the
// GraphView root; panes read its theme/state and persist their positions through
// gv's pane-position properties (gv.infoX, …) and paneClamp()/realign().
Item {
    id: root
    property var gv
    anchors.fill: parent

    // ---- shared helpers (same recipe as graph_algo Grip / PaneBtn / ToolDivider) ----
    component Grip: MouseArea {
        property var gv
        property Item pane
        signal movedTo(real nx, real ny)
        width: 16; height: root.gv.btnH
        cursorShape: Qt.SizeAllCursor
        preventStealing: true
        property real ox: 0; property real oy: 0
        onPressed: function (m) { var g = mapToItem(root.gv, m.x, m.y); ox = g.x - pane.x; oy = g.y - pane.y; }
        onPositionChanged: function (m) {
            if (!pressed) return;
            var g = mapToItem(root.gv, m.x, m.y);
            movedTo(Math.max(0, Math.min(root.gv.width - pane.width, g.x - ox)),
                    Math.max(0, Math.min(root.gv.height - pane.height, g.y - oy)));
        }
        Text { anchors.centerIn: parent; text: "⠿"; color: root.gv.paneTextMuted; font.pixelSize: 14 }
    }
    // Pane button — the shared UiButton, so the overlay matches the sibling Graph
    // Algorithm Studio's control style exactly (filled pill, accent when checked).
    component PaneBtn: UiButton {
        implicitHeight: root.gv.btnH
        property bool square: false
        implicitWidth: square ? root.gv.btnH : implicitContentWidth + leftPadding + rightPadding
        font.pixelSize: square ? 15 : 13
    }
    component Sep: ToolDivider { anchors.verticalCenter: parent.verticalCenter }   // centre in its row
    // Playback-transport button (mirrors graph_algo's RunBar): a PaneBtn with a
    // Segoe Fluent Icons glyph; greys the glyph when disabled and shows a plain
    // cursor (a sibling MouseArea) so a disabled button never falls through to drag.
    component TransportBtn: Item {
        id: tb
        property string glyph
        property string tip
        property bool on: true
        property bool highlighted: false      // accent fill (the primary Play control)
        signal activated()
        width: 34; height: root.gv.btnH
        PaneBtn {
            id: tbInner
            anchors.fill: parent
            enabled: tb.on
            highlighted: tb.highlighted
            onClicked: tb.activated()
            Text {
                text: tb.glyph
                font.family: "Segoe Fluent Icons"; font.pixelSize: 16
                color: !tbInner.enabled ? root.gv.paneTextMuted : (tb.highlighted ? "white" : root.gv.paneText)
                anchors.centerIn: parent
            }
            ToolTip.visible: tbInner.hovered; ToolTip.text: tb.tip
        }
        MouseArea { anchors.fill: parent; enabled: !tb.on; hoverEnabled: true; cursorShape: Qt.ArrowCursor }
    }
    // Button widths + glyph font sizes, matching graph_algo's overlay toolbar.
    QtObject {
        id: _defs
        readonly property real iconW: 38
        readonly property real textW: 52
        readonly property real zoomLabelW: 44
        readonly property real undoRedoFont: 26
        readonly property real plusMinusFont: 22
        readonly property real gridFont: 26
        readonly property real actionsFont: 18
        readonly property real labelsFont: 15     // Ⓢ  state-label toggle (matches the 3D toolbar)
        readonly property real axesFont: 34
        readonly property real legendFont: 34
        readonly property real resetFont: 22
        readonly property real styleFont: 18
        readonly property real fitFont: 36        // ▣  Fit (tuned so its display size matches the other glyphs)
        readonly property real relayoutFont: 22   // ❖  Re-layout
    }
    component PaneLabel: Label { color: root.gv.paneTextMuted; font.pixelSize: 11; anchors.verticalCenter: parent.verticalCenter }

    // --- run-word builder (the word is gv.runWord; the Run chips and the Steps
    // palette both edit it, so it stays the single source of truth). Appending a
    // symbol then seeking to the end advances the machine so the Steps palette
    // keeps offering valid continuations.
    function wordTokens() {
        return gv.runWord.split(/[\s,]+/).filter(function (t) { return t.length > 0 })
    }
    function appendRunToken(sym) {
        if (!gv.ctl) return
        var w = gv.runWord.trim()
        gv.runWord = (w.length ? w + " " : "") + sym
        gv.ctl.loadWord(gv.runWord)
        gv.ctl.seek(gv.ctl.runLen)
    }
    function removeRunToken(i) {
        var t = root.wordTokens()
        if (i < 0 || i >= t.length) return
        t.splice(i, 1)
        gv.runWord = t.join(" ")
        if (gv.ctl) { gv.ctl.loadWord(gv.runWord); gv.ctl.seek(gv.ctl.runLen) }
    }


    // ============================= Info pane (top-left) =============================
    Rectangle {
        id: infoPane
        visible: gv.overlaysVisible
        z: 60; radius: 8; height: gv.paneH
        color: gv.paneBg; border.color: gv.paneBorder; border.width: 1
        width: infoRow.width + 16
        x: gv.paneClamp(gv.infoX, 12, gv.width - width)
        y: gv.paneClamp(gv.infoY, 12, gv.height - height)
        Row {
            id: infoRow; anchors.centerIn: parent; spacing: 8
            Grip { gv: root.gv; pane: infoPane; onMovedTo: function (nx, ny) { gv.infoX = nx; gv.infoY = ny } }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: (gv.docName.length ? gv.docName : "(unsaved)")
                color: gv.paneText; font.pixelSize: 13; font.bold: true
            }
            Sep {}
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: (gv.ctl ? gv.ctl.states.length : 0) + " states · "
                      + (gv.ctl ? gv.ctl.symbols.length : 0) + " symbols · "
                      + gv.transList.length + " transitions"
                color: gv.paneTextMuted; font.pixelSize: 12
            }
        }
    }

    // ============================= Legend pane (under the info pane; ◉ toggles) =============================
    Rectangle {
        id: legendPane
        visible: gv.showLegend && gv.overlaysVisible
        z: 60; radius: 8
        color: gv.paneBg; border.color: gv.paneBorder; border.width: 1
        x: infoPane.x
        y: infoPane.y + infoPane.height + 8
        width: legendCol.width + 20
        height: legendCol.height + 12
        Column {
            id: legendCol; anchors.centerIn: parent; spacing: 5
            Row { spacing: 8
                Rectangle { width: 13; height: 13; radius: 3; color: gv.initialColor; anchors.verticalCenter: parent.verticalCenter }
                Text { text: "initial state"; color: gv.paneTextMuted; font.pixelSize: 12; anchors.verticalCenter: parent.verticalCenter }
            }
            Row { spacing: 8
                Rectangle {  // disc with an inner concentric ring, matching the canvas
                    width: 13; height: 13; radius: 7
                    color: gv.nodeFillEff; border.color: gv.nodeBorder; border.width: 1
                    anchors.verticalCenter: parent.verticalCenter
                    Rectangle { anchors.centerIn: parent; width: 8; height: 8; radius: 4
                        color: "transparent"; border.color: gv.acceptColor; border.width: 1.5 }
                }
                Text { text: "accepting state"; color: gv.paneTextMuted; font.pixelSize: 12; anchors.verticalCenter: parent.verticalCenter }
            }
            Row { spacing: 8
                Rectangle { width: 13; height: 13; radius: 7; color: gv.currentColor; anchors.verticalCenter: parent.verticalCenter }
                Text { text: "active (current)"; color: gv.paneTextMuted; font.pixelSize: 12; anchors.verticalCenter: parent.verticalCenter }
            }
            Row { spacing: 8
                Rectangle { width: 13; height: 13; radius: 7; color: gv.tokenColor; anchors.verticalCenter: parent.verticalCenter }
                Text { text: "run token"; color: gv.paneTextMuted; font.pixelSize: 12; anchors.verticalCenter: parent.verticalCenter }
            }
            // Abbreviation key (requirement 3): "ABBR — Full Name" rows for every
            // defined state/symbol alias, shown under the legend when any exist.
            Rectangle {
                visible: gv.stateAbbrevList().length > 0 || gv.symbolAbbrevList().length > 0 || gv.edgeAbbrevList().length > 0
                width: Math.max(1, legendCol.width); height: 1; color: gv.paneBorder; opacity: 0.6
            }
            // Grouped alias key — Symbols, States, Transitions (each shown only when
            // it has entries, with a heading and indented rows).
            Text { visible: gv.symbolAbbrevList().length > 0; text: "Symbols:"; color: gv.paneText; font.pixelSize: 12; font.bold: true }
            Repeater {
                model: gv.symbolAbbrevList()
                delegate: Row {
                    required property var modelData
                    spacing: 6
                    Text { leftPadding: 12; text: modelData.abbrev + "  —  " + modelData.full; color: gv.paneTextMuted; font.pixelSize: 12 }
                }
            }
            Text { visible: gv.stateAbbrevList().length > 0; text: "States:"; color: gv.paneText; font.pixelSize: 12; font.bold: true }
            Repeater {
                model: gv.stateAbbrevList()
                delegate: Row {
                    required property var modelData
                    spacing: 6
                    Text { leftPadding: 12; text: modelData.abbrev + "  —  " + modelData.full; color: gv.paneTextMuted; font.pixelSize: 12 }
                }
            }
            Text { visible: gv.edgeAbbrevList().length > 0; text: "Transitions:"; color: gv.paneText; font.pixelSize: 12; font.bold: true }
            Repeater {
                model: gv.edgeAbbrevList()
                delegate: Row {
                    required property var modelData
                    spacing: 6
                    Text { leftPadding: 12; text: modelData.abbrev + "  —  " + modelData.full; color: gv.paneTextMuted; font.pixelSize: 12 }
                }
            }
        }
    }

    // ============================= Tools pane (top-right) =============================
    Rectangle {
        id: toolsPane
        visible: gv.overlaysVisible
        z: 60; radius: 8; height: gv.paneH
        color: gv.paneBg; border.color: gv.paneBorder; border.width: 1
        width: toolsRow.width + 16
        x: gv.paneClamp(gv.layoutX, gv.width - width - 12, gv.width - width)
        y: gv.paneClamp(gv.layoutY, 12, gv.height - height)
        Row {
            id: toolsRow; anchors.centerIn: parent; spacing: 4
            Grip { gv: root.gv; pane: toolsPane; onMovedTo: function (nx, ny) { gv.layoutX = nx; gv.layoutY = ny } }
            PaneBtn {
                width: 64; text: gv.locked ? "Locked" : "Lock"
                checkable: true; checked: gv.locked; onToggled: gv.lockToggleRequested()
                ToolTip.visible: hovered
                ToolTip.text: gv.locked ? "Canvas locked — click to allow dragging"
                                        : "Lock the canvas to prevent accidental state dragging"
            }
            Sep {}
            PaneBtn {
                width: 44; text: gv.use3D ? "3D" : "2D"
                onClicked: gv.view3DToggleRequested()
                ToolTip.visible: hovered; ToolTip.text: "Switch between the 2D and 3D canvas"
            }
            Sep {}
            PaneBtn { width: _defs.iconW; text: "↶"; font.pixelSize: _defs.undoRedoFont; enabled: gv.canUndo; onClicked: gv.undoRequested()
                ToolTip.visible: hovered; ToolTip.text: "Undo (Ctrl+Z)" }
            PaneBtn { width: _defs.iconW; text: "↷"; font.pixelSize: _defs.undoRedoFont; enabled: gv.canRedo; onClicked: gv.redoRequested()
                ToolTip.visible: hovered; ToolTip.text: "Redo (Ctrl+Y)" }
            Sep {}
            PaneBtn { width: _defs.iconW; text: "−"; font.pixelSize: _defs.plusMinusFont; onClicked: gv.zoomBy(1 / 1.2)
                ToolTip.visible: hovered; ToolTip.text: "Zoom out" }
            Label {
                anchors.verticalCenter: parent.verticalCenter
                width: _defs.zoomLabelW; height: gv.btnH; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                text: Math.round(gv.zoom * 100) + "%"; color: gv.paneText; font.pixelSize: 13
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: gv.fitView() }
            }
            PaneBtn { width: _defs.iconW; text: "+"; font.pixelSize: _defs.plusMinusFont; onClicked: gv.zoomBy(1.2)
                ToolTip.visible: hovered; ToolTip.text: "Zoom in" }
            PaneBtn { width: _defs.iconW; text: "▣"; font.pixelSize: _defs.fitFont; onClicked: gv.fitView()
                ToolTip.visible: hovered; ToolTip.text: "Fit diagram to view" }
            PaneBtn { width: _defs.iconW; text: "❖"; font.pixelSize: _defs.relayoutFont; onClicked: gv.relayoutAll()
                ToolTip.visible: hovered; ToolTip.text: "Auto-arrange the states on a grid" }
            Sep {}
            PaneBtn { width: _defs.iconW; text: "▦"; font.pixelSize: _defs.gridFont; checkable: true; checked: gv.showGrid; onToggled: gv.showGrid = checked
                ToolTip.visible: hovered; ToolTip.text: "Toggle background grid" }
            PaneBtn { width: _defs.iconW; text: "Ⓢ"; font.pixelSize: _defs.labelsFont; checkable: true; checked: gv.showNodeLabels; onToggled: gv.showNodeLabels = checked
                ToolTip.visible: hovered; ToolTip.text: "Toggle state labels" }
            PaneBtn { width: _defs.iconW; text: "Ⓛ"; font.pixelSize: _defs.labelsFont; checkable: true; checked: gv.showEdgeLabels; onToggled: gv.showEdgeLabels = checked
                ToolTip.visible: hovered; ToolTip.text: "Toggle transition labels" }
            PaneBtn { width: _defs.iconW; text: "⏎"; font.pixelSize: _defs.actionsFont; checkable: true; checked: gv.showActions; onToggled: gv.showActions = checked
                ToolTip.visible: hovered; ToolTip.text: "Toggle entry/exit action labels" }
            PaneBtn { width: _defs.iconW; text: "◉"; font.pixelSize: _defs.legendFont; checkable: true; checked: gv.showLegend; onToggled: gv.showLegend = checked
                ToolTip.visible: hovered; ToolTip.text: "Toggle the state legend" }
            PaneBtn { width: _defs.iconW; text: "↺"; font.pixelSize: _defs.resetFont; onClicked: gv.realign()
                ToolTip.visible: hovered; ToolTip.text: "Re-align panes to their default positions" }
            PaneBtn { width: _defs.iconW; text: "⊘"; font.pixelSize: _defs.legendFont; onClicked: gv.overlaysVisible = false
                ToolTip.visible: hovered; ToolTip.text: "Hide all canvas overlays" }
            Sep {}
            PaneBtn { width: _defs.textW; text: "⛶"; onClicked: gv.fullScreenToggleRequested()
                ToolTip.visible: hovered; ToolTip.text: gv.canvasFull ? "Leave full screen (Esc)" : "Full screen (Esc to exit)" }
        }
    }

    // ============================= Selection pane (when a state is selected) =============================
    Rectangle {
        id: selPane
        z: 61; radius: 8; height: gv.paneH
        visible: gv.selectedState !== "" && !gv.locked && gv.overlaysVisible   // hidden while locked (no editing)
        color: gv.paneBg; border.color: gv.paneBorder; border.width: 1
        width: selRow.width + 16
        x: gv.paneClamp(gv.edgeEditX, gv.width - width - 12, gv.width - width)
        y: gv.paneClamp(gv.edgeEditY, gv.height - height - 12 - gv.paneH - 8, gv.height - height)
        Row {
            id: selRow; anchors.centerIn: parent; spacing: 8
            Grip { gv: root.gv; pane: selPane; onMovedTo: function (nx, ny) { gv.edgeEditX = nx; gv.edgeEditY = ny } }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "state: " + gv.selectedState; color: gv.paneText; font.pixelSize: 12; font.bold: true
            }
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 20; height: 20; radius: 4
                color: gv.selectedStateColor(); border.color: gv.paneBorder; border.width: 1
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: gv.colorEditRequested("state2d") }
            }
            PaneLabel { text: "abbr" }
            TextField {
                id: abbrField
                property string abbrErr: ""
                anchors.verticalCenter: parent.verticalCenter
                implicitWidth: 90; implicitHeight: gv.btnH
                placeholderText: "alias"
                color: abbrErr.length ? "#fca5a5" : gv.paneText
                text: gv.stateAbbrev[gv.selectedState] || ""
                // Editing breaks the declarative binding, so re-sync when the
                // selection changes or the map is edited elsewhere (not while typing).
                Connections {
                    target: gv
                    function onSelectedStateChanged() { abbrField.abbrErr = ""; abbrField.text = gv.stateAbbrev[gv.selectedState] || "" }
                    function onRevChanged() { if (!abbrField.activeFocus) abbrField.text = gv.stateAbbrev[gv.selectedState] || "" }
                }
                onEditingFinished: {
                    abbrErr = gv.setStateAbbrev(gv.selectedState, text)
                    if (abbrErr.length && gv.ctl) gv.ctl.logMessage("[abbrev] " + abbrErr)
                }
                background: Rectangle { color: "transparent"; border.color: abbrField.abbrErr.length ? "#b91c1c" : gv.paneBorder; border.width: 1; radius: 4 }
                ToolTip.visible: abbrField.abbrErr.length > 0; ToolTip.text: abbrField.abbrErr
            }
            PaneLabel { text: "size" }
            Slider {
                anchors.verticalCenter: parent.verticalCenter; width: 110
                from: 0.5; to: 2.0; value: (gv.rev, gv.selectedStateSize()); onMoved: gv.setSelectedStateSize(value)
            }
            // Position sliders (content coords) — parity with the 3D X/Y/Z sliders.
            PaneLabel { text: "X" }
            Slider { anchors.verticalCenter: parent.verticalCenter; width: 70
                from: 0; to: gv.width; value: (gv.rev, gv.selectedStatePos().x); onMoved: gv.setSelectedStatePosAxis("x", value) }
            PaneLabel { text: "Y" }
            Slider { anchors.verticalCenter: parent.verticalCenter; width: 70
                from: 0; to: gv.height; value: (gv.rev, gv.selectedStatePos().y); onMoved: gv.setSelectedStatePosAxis("y", value) }
            PaneBtn { text: "Reset"; onClicked: gv.resetSelectedState() }
            Sep {}
            PaneLabel { text: "label" }
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 20; height: 20; radius: 4
                color: gv.selectedStateLabelColor(); border.color: gv.paneBorder; border.width: 1
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: gv.colorEditRequested("statelabel2d") }
            }
            PaneLabel { text: "x" }
            Slider { anchors.verticalCenter: parent.verticalCenter; width: 70
                from: -120; to: 120; value: (gv.rev, gv.selectedStateLabelOffset().x); onMoved: gv.setSelectedStateLabelAxis("x", value) }
            PaneLabel { text: "y" }
            Slider { anchors.verticalCenter: parent.verticalCenter; width: 70
                from: -120; to: 120; value: (gv.rev, gv.selectedStateLabelOffset().y); onMoved: gv.setSelectedStateLabelAxis("y", value) }
            PaneBtn { text: "Reset"; onClicked: gv.resetSelectedStateLabel()
                ToolTip.visible: hovered; ToolTip.text: "Reset the state label's colour and position" }
        }
    }

    // ===================== Edge pane (when a transition is selected) =====================
    // Mutually exclusive with the state pane (selecting one clears the other), so it
    // reuses the same persisted position slot. Two aliases: the SYMBOL alias (every
    // edge carrying that symbol) and a per-EDGE alias (this one transition only,
    // which wins over the symbol alias on this edge).
    Rectangle {
        id: edgePane
        z: 61; radius: 8; height: gv.paneH
        visible: gv.selectedEdgeSymbol !== "" && !gv.locked && gv.overlaysVisible
        color: gv.paneBg; border.color: gv.paneBorder; border.width: 1
        width: edgeRow.width + 16
        x: gv.paneClamp(gv.edgeEditX, gv.width - width - 12, gv.width - width)
        y: gv.paneClamp(gv.edgeEditY, gv.height - height - 12 - gv.paneH - 8, gv.height - height)
        Row {
            id: edgeRow; anchors.centerIn: parent; spacing: 8
            Grip { gv: root.gv; pane: edgePane; onMovedTo: function (nx, ny) { gv.edgeEditX = nx; gv.edgeEditY = ny } }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: "symbol: " + gv.selectedEdgeSymbol; color: gv.paneText; font.pixelSize: 12; font.bold: true
            }
            TextField {
                id: symAbbrField
                property string abbrErr: ""
                anchors.verticalCenter: parent.verticalCenter
                implicitWidth: 80; implicitHeight: gv.btnH
                placeholderText: "alias"
                color: abbrErr.length ? "#fca5a5" : gv.paneText
                text: gv.symbolAbbrev[gv.selectedEdgeSymbol] || ""
                Connections {
                    target: gv
                    function onSelectedEdgeSymbolChanged() { symAbbrField.abbrErr = ""; symAbbrField.text = gv.symbolAbbrev[gv.selectedEdgeSymbol] || "" }
                    function onRevChanged() { if (!symAbbrField.activeFocus) symAbbrField.text = gv.symbolAbbrev[gv.selectedEdgeSymbol] || "" }
                }
                onEditingFinished: {
                    abbrErr = gv.setSymbolAbbrev(gv.selectedEdgeSymbol, text)
                    if (abbrErr.length && gv.ctl) gv.ctl.logMessage("[abbrev] " + abbrErr)
                }
                background: Rectangle { color: "transparent"; border.color: symAbbrField.abbrErr.length ? "#b91c1c" : gv.paneBorder; border.width: 1; radius: 4 }
                ToolTip.visible: symAbbrField.hovered || symAbbrField.abbrErr.length > 0
                ToolTip.text: symAbbrField.abbrErr.length ? symAbbrField.abbrErr : "Alias for this symbol (all edges carrying it)"
            }
            Sep {}
            PaneLabel { text: "this edge" }
            TextField {
                id: edgeAbbrField
                property string abbrErr: ""
                anchors.verticalCenter: parent.verticalCenter
                implicitWidth: 80; implicitHeight: gv.btnH
                placeholderText: "alias"
                color: abbrErr.length ? "#fca5a5" : gv.paneText
                text: gv.edgeAbbrev[gv.selectedKey] || ""
                Connections {
                    target: gv
                    function onSelectedKeyChanged() { edgeAbbrField.abbrErr = ""; edgeAbbrField.text = gv.edgeAbbrev[gv.selectedKey] || "" }
                    function onRevChanged() { if (!edgeAbbrField.activeFocus) edgeAbbrField.text = gv.edgeAbbrev[gv.selectedKey] || "" }
                }
                onEditingFinished: {
                    abbrErr = gv.setEdgeAbbrev(gv.selectedKey, text)
                    if (abbrErr.length && gv.ctl) gv.ctl.logMessage("[abbrev] " + abbrErr)
                }
                background: Rectangle { color: "transparent"; border.color: edgeAbbrField.abbrErr.length ? "#b91c1c" : gv.paneBorder; border.width: 1; radius: 4 }
                ToolTip.visible: edgeAbbrField.hovered || edgeAbbrField.abbrErr.length > 0
                ToolTip.text: edgeAbbrField.abbrErr.length ? edgeAbbrField.abbrErr : "Alias for just this transition (overrides the symbol alias here)"
            }
            Sep {}
            PaneLabel { text: "label" }
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 20; height: 20; radius: 4
                color: gv.selectedEdgeLabelColor(); border.color: gv.paneBorder; border.width: 1
                MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: gv.colorEditRequested("edgelabel2d") }
            }
            PaneLabel { text: "x" }
            Slider { anchors.verticalCenter: parent.verticalCenter; width: 70
                from: -120; to: 120; value: (gv.rev, gv.selectedEdgeLabelOffset().x); onMoved: gv.setSelectedEdgeLabelAxis("x", value) }
            PaneLabel { text: "y" }
            Slider { anchors.verticalCenter: parent.verticalCenter; width: 70
                from: -120; to: 120; value: (gv.rev, gv.selectedEdgeLabelOffset().y); onMoved: gv.setSelectedEdgeLabelAxis("y", value) }
            PaneBtn { text: "Reset"; onClicked: gv.resetSelectedEdgeLabel()
                ToolTip.visible: hovered; ToolTip.text: "Reset the transition label's colour and position" }
        }
    }

    // (The Steps palette — the input alphabet as clickable chips — moved off the
    // canvas into the Log pane's "Steps" section; see LogPanel.qml. appendRunToken()
    // above is still the shared append-and-advance entry point, now called from
    // VisualizerWindow.appendRunToken via that pane.)

    // ===================== Input tape (read-head strip, above the Run pane) =============
    // The classic automata teaching aid: the loaded word laid out as a tape with a
    // read head on the symbol about to be consumed. Cells left of the head are already
    // read (dimmed); the head cell is accented and carries a caret; cells to the right
    // are pending; a trailing ⊣ end-marker lights green/red once the whole word is read
    // (accept/reject). Click any cell to scrub there. Shown only while a word is loaded.
    Rectangle {
        id: tapePane
        visible: gv.overlaysVisible && gv.ctl && gv.ctl.built && gv.ctl.runLen > 0
        z: 61; radius: 8; height: gv.paneH
        color: gv.paneBg; border.color: gv.paneBorder; border.width: 1
        readonly property int cur: gv.ctl ? gv.ctl.runCursor : 0
        readonly property int len: gv.ctl ? gv.ctl.runLen : 0
        readonly property bool atEnd: cur >= len
        width: Math.min(tapeContent.width + 20, gv.width - 24)
        anchors.horizontalCenter: runPane.horizontalCenter
        y: runPane.y - height - 6
        // Actual content-space geometry of the read-head cell, reported by the head
        // delegate, so auto-scroll follows the exact cell (symbols vary in width) and
        // keeps it on screen as you step / play.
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
        onCurChanged: Qt.callLater(ensureHeadVisible)   // backstop (also handles the end marker)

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
                    text: "input"; color: gv.paneTextMuted; font.pixelSize: 10
                    rightPadding: 4
                }
                Repeater {
                    model: gv.ctl ? gv.ctl.runTape : []
                    delegate: Rectangle {
                        id: cell
                        required property int index
                        required property string modelData
                        readonly property bool consumed: index < tapePane.cur
                        readonly property bool head: index === tapePane.cur
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.max(22, cellText.implicitWidth + 12); height: gv.btnH - 4
                        radius: 4
                        color: consumed ? Qt.rgba(gv.paneText.r, gv.paneText.g, gv.paneText.b, 0.10)
                                        : (head ? Qt.rgba(gv.tokenColor.r, gv.tokenColor.g, gv.tokenColor.b, 0.18)
                                                : "transparent")
                        border.color: head ? gv.tokenColor
                                           : (consumed ? Qt.rgba(gv.paneText.r, gv.paneText.g, gv.paneText.b, 0.25)
                                                       : gv.paneBorder)
                        border.width: head ? 2 : 1
                        // Report this cell's geometry to the tape while it is the head,
                        // so auto-scroll tracks the exact position (widths vary).
                        onHeadChanged: if (head) { tapePane.headX = x; tapePane.headW = width }
                        onXChanged: if (head) tapePane.headX = x
                        onWidthChanged: if (head) tapePane.headW = width
                        Component.onCompleted: if (head) { tapePane.headX = x; tapePane.headW = width }
                        // Caret inside the cell (top) so it never clips in the Flickable.
                        Text {
                            visible: cell.head
                            anchors.top: parent.top; anchors.topMargin: 0
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "▾"; color: gv.tokenColor; font.pixelSize: 8
                        }
                        Text {
                            id: cellText
                            anchors.centerIn: parent
                            text: cell.modelData
                            color: cell.consumed ? gv.paneTextMuted : gv.paneText
                            font.bold: cell.head; font.pixelSize: 13
                        }
                        MouseArea {
                            anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                            hoverEnabled: true
                            onClicked: if (gv.ctl) gv.ctl.seek(cell.index)
                            ToolTip.visible: containsMouse
                            ToolTip.text: "Scrub to position " + cell.index
                        }
                    }
                }
                // End-of-input marker ⊣: lit green (accepting) / red (rejecting) once the
                // whole word has been read; neutral while symbols remain.
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 22; height: gv.btnH - 4; radius: 4
                    color: tapePane.atEnd ? Qt.rgba(gv.visualAccepted ? 0.13 : 0.72,
                                                    gv.visualAccepted ? 0.77 : 0.11,
                                                    gv.visualAccepted ? 0.37 : 0.11, 0.18)
                                          : "transparent"
                    border.color: tapePane.atEnd ? (gv.visualAccepted ? "#22c55e" : "#b91c1c") : gv.paneBorder
                    border.width: tapePane.atEnd ? 2 : 1
                    Text {
                        anchors.centerIn: parent; text: "⊣"
                        color: tapePane.atEnd ? (gv.visualAccepted ? "#22c55e" : "#b91c1c") : gv.paneTextMuted
                        font.pixelSize: 13; font.bold: tapePane.atEnd
                    }
                    MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                onClicked: if (gv.ctl) gv.ctl.seek(tapePane.len) }
                }
            }
        }
    }

    // ============================= Run pane (bottom-centre) =============================
    Rectangle {
        id: runPane
        visible: gv.overlaysVisible
        z: 61; radius: 8; height: gv.paneH
        color: gv.paneBg; border.color: gv.paneBorder; border.width: 1
        width: runRow.width + 16
        x: gv.paneClamp(gv.ctrlX, (gv.width - width) / 2, gv.width - width)
        y: gv.paneClamp(gv.ctrlY, gv.height - height - 12, gv.height - height)
        Row {
            id: runRow; anchors.centerIn: parent; spacing: 8
            Grip { gv: root.gv; pane: runPane; onMovedTo: function (nx, ny) { gv.ctrlX = nx; gv.ctrlY = ny } }
            // Accept state as a colour dot — green = accepting, dark red = not
            // (hover for the word). Shown before the state name.
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: 14; height: 14; radius: 7
                opacity: (gv.ctl && gv.ctl.built) ? 1 : 0
                color: gv.visualAccepted ? "#22c55e" : "#b91c1c"
                border.color: Qt.rgba(0, 0, 0, 0.25); border.width: 1
                HoverHandler { id: acceptHover }
                ToolTip.visible: acceptHover.hovered && gv.ctl && gv.ctl.built
                ToolTip.text: gv.visualAccepted ? "Accepting" : "Not accepting"
            }
            Text {
                id: runStatus
                // invalid = a build was attempted but blocked by a validation error
                // (strict or fatal), distinct from the neutral "not built yet" state.
                readonly property bool invalid: gv.ctl && !gv.ctl.built && gv.ctl.error.length > 0
                width: 120; elide: Text.ElideRight
                anchors.verticalCenter: parent.verticalCenter
                text: (gv.ctl && gv.ctl.built)
                      ? (gv.visualActive.length ? gv.visualActive.join(", ") : "∅")
                      : (invalid ? "Invalid build" : "Not built")
                // Active set coloured like the accept dot: green = accepting, red =
                // not; dark red for an invalid build; muted when not built.
                color: (gv.ctl && gv.ctl.built) ? (gv.visualAccepted ? "#22c55e" : "#b91c1c")
                                                 : (invalid ? "#b91c1c" : gv.paneTextMuted)
                font.bold: true; font.pixelSize: 13
                // Hover the badge to read the blocking error without opening the Build pane.
                MouseArea {
                    anchors.fill: parent; hoverEnabled: runStatus.invalid
                    ToolTip.visible: containsMouse && runStatus.invalid
                    ToolTip.text: gv.ctl ? gv.ctl.error : ""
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
                width: 120; height: gv.btnH - 6; radius: 4
                readonly property var toks: root.wordTokens()
                readonly property int cur: gv.ctl ? gv.ctl.runCursor : 0
                readonly property bool active: toks.length > 0 && cur < toks.length
                readonly property string sym: toks.length === 0 ? "" : (active ? toks[cur] : toks[toks.length - 1])
                color: "transparent"   // plain label, not a button (no border/fill)
                Text {
                    anchors.fill: parent; anchors.margins: 6
                    horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                    text: stepIndicator.sym.length ? stepIndicator.sym : "—"
                    elide: Text.ElideRight
                    color: stepIndicator.sym.length ? gv.paneText : gv.paneTextMuted   // white (theme text)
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
            TransportBtn { glyph: ""; tip: "Restart"; on: gv.ctl && gv.ctl.built && gv.ctl.runLen > 0 && (gv.ctl.runCursor > 0 || gv.ctl.running); onActivated: gv.ctl.restart() }
            TransportBtn { glyph: ""; tip: "Step back"; on: gv.ctl && gv.ctl.built && gv.ctl.runCursor > 0; onActivated: gv.ctl.stepBack() }
            TransportBtn {
                glyph: (gv.ctl && gv.ctl.running) ? "" : ""
                tip: (gv.ctl && gv.ctl.running) ? "Pause" : "Play"
                highlighted: true
                on: gv.ctl && gv.ctl.built && gv.ctl.runLen > 0
                onActivated: { if (gv.ctl.running) gv.ctl.pause(); else gv.ctl.play() }
            }
            TransportBtn { glyph: ""; tip: "Step forward"; on: gv.ctl && gv.ctl.built && gv.ctl.runCursor < gv.ctl.runLen; onActivated: gv.ctl.stepForward() }
            Sep {}
            // Step counter — compact "cursor / len", styled like the speed value.
            Label {
                anchors.verticalCenter: parent.verticalCenter
                width: 60; horizontalAlignment: Text.AlignHCenter
                text: (gv.ctl && gv.ctl.runLen > 0) ? (gv.ctl.runCursor + " / " + gv.ctl.runLen) : ""
                color: gv.paneText; font.bold: true; font.pixelSize: 14
            }
            // Transducer emission: the output string produced for the consumed
            // prefix, shown only while a transducer overlay is active ("emit as
            // you scrub"). The explicit transducer deps keep it live when the
            // Moore/Mealy outputs are edited mid-run.
            Sep { visible: emitOut.text.length > 0 }
            Row {
                visible: emitOut.text.length > 0
                anchors.verticalCenter: parent.verticalCenter
                spacing: 4
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "⇒"; color: gv.paneTextMuted; font.pixelSize: 13
                }
                Text {
                    id: emitOut
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, 260); elide: Text.ElideLeft
                    textFormat: Text.PlainText
                    text: (gv.ctl ? gv.ctl.transducerOverlay : false,
                           gv.ctl ? gv.ctl.transducerKind : "",
                           gv.ctl ? gv.ctl.mooreOutputs : "",
                           gv.ctl ? gv.ctl.mealyOutputs : "",
                           gv.ctl ? gv.ctl.runOutput : "")
                    color: Theme.accent; font.bold: true; font.pixelSize: 13
                    HoverHandler { id: emitHover }
                    ToolTip.visible: emitHover.hovered
                    ToolTip.text: "Transducer output so far: " + emitOut.text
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
                readonly property int level: gv.ctl ? Math.max(1, Math.min(9, Math.round(1650 / gv.ctl.stepInterval))) : 2
                function setLevel(n) { if (gv.ctl) gv.ctl.stepInterval = Math.round(1650 / Math.max(1, Math.min(9, n))) }
                PaneBtn {
                    square: true
                    enabled: speedSpin.level > 1
                    onClicked: speedSpin.setLevel(speedSpin.level - 1)
                    ToolTip.visible: hovered; ToolTip.text: "Slower"
                    Text { anchors.centerIn: parent; text: ""; font.family: "Segoe Fluent Icons"
                           font.pixelSize: 16; color: parent.enabled ? gv.paneText : gv.paneTextMuted }
                }
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: gv.btnH + 8; height: gv.btnH; radius: 4
                    color: gv.paneBg; border.color: Theme.accent; border.width: 1
                    Text { anchors.centerIn: parent; text: "" + speedSpin.level
                           color: gv.paneText; font.bold: true; font.pixelSize: 14 }
                }
                PaneBtn {
                    square: true
                    enabled: speedSpin.level < 9
                    onClicked: speedSpin.setLevel(speedSpin.level + 1)
                    ToolTip.visible: hovered; ToolTip.text: "Faster"
                    Text { anchors.centerIn: parent; text: ""; font.family: "Segoe Fluent Icons"
                           font.pixelSize: 16; color: parent.enabled ? gv.paneText : gv.paneTextMuted }
                }
            }
        }
    }

    // When all overlays are hidden, one small button stays (top-right) to show them.
    Rectangle {
        id: restorePane
        visible: !gv.overlaysVisible
        z: 80; radius: 8
        width: gv.paneH; height: gv.paneH
        color: gv.paneBg; border.color: gv.paneBorder; border.width: 1
        anchors { right: parent.right; top: parent.top; rightMargin: 12; topMargin: 12 }
        Text { anchors.centerIn: parent; text: "⊙"; color: gv.paneText; font.pixelSize: 20 }
        MouseArea {
            anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
            onClicked: gv.overlaysVisible = true
            ToolTip.visible: containsMouse; ToolTip.text: "Show canvas overlays"
        }
    }

}
