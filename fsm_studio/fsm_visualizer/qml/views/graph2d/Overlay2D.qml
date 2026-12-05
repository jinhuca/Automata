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
    component Sep: ToolDivider { }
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
                Rectangle { width: 13; height: 13; radius: 7; color: "transparent"; border.color: gv.acceptColor; border.width: 2; anchors.verticalCenter: parent.verticalCenter }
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

    // ============================= Steps pane (available symbols) =============================
    // The input alphabet as clickable buttons. Long/many symbols (e.g. a console
    // model with 20 multi-word symbols) would overflow a single row, so the
    // buttons WRAP within the canvas width and the pane grows vertically (scrolls
    // past ~45% of the canvas height). It stays one compact row for small
    // alphabets — a hidden measuring row drives the natural width.
    Rectangle {
        id: stepsPane
        z: 60; radius: 8
        visible: gv.ctl && gv.ctl.built && gv.overlaysVisible
        color: gv.paneBg; border.color: gv.paneBorder; border.width: 1
        readonly property int pad: 8
        readonly property int innerMax: Math.max(140, gv.width - 24 - 2 * pad)
        readonly property int flowMaxH: Math.round(gv.height * 0.45)
        width: Math.min(innerMax, stepsMeasure.width) + 2 * pad
        height: stepsFlick.height + 2 * pad
        x: gv.paneClamp(gv.animX, (gv.width - width) / 2, gv.width - width)
        y: gv.paneClamp(gv.animY, gv.height - height - 12 - gv.paneH - 8, gv.height - height)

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
                Grip { gv: root.gv; pane: stepsPane; onMovedTo: function (nx, ny) { gv.animX = nx; gv.animY = ny } }
                Label {
                    text: "Steps:"; color: gv.paneText
                    font.pixelSize: 14; font.bold: true
                    height: gv.btnH; verticalAlignment: Text.AlignVCenter
                }
                Repeater {
                    model: gv.ctl ? gv.ctl.symbols : []
                    delegate: PaneBtn {
                        required property string modelData
                        text: modelData
                        enabled: gv.ctl && gv.ctl.built && !gv.ctl.running
                                 && gv.ctl.available.indexOf(modelData) >= 0
                        // Append this symbol to the run word and advance onto it.
                        onClicked: root.appendRunToken(modelData)
                        ToolTip.visible: hovered; ToolTip.text: "Append to the run word"
                    }
                }
            }
        }

        // Hidden: grip + heading + buttons on one line, to size the pane to content
        // for small alphabets (wrapping only kicks in past the canvas width).
        Row {
            id: stepsMeasure
            visible: false
            spacing: 6
            Item { width: 16; height: 1 }                               // grip proxy
            Label { text: "Steps:"; font.pixelSize: 14; font.bold: true }
            Repeater {
                model: gv.ctl ? gv.ctl.symbols : []
                delegate: PaneBtn { required property string modelData; text: modelData }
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
            Text {
                id: runStatus
                // invalid = a build was attempted but blocked by a validation error
                // (strict or fatal), distinct from the neutral "not built yet" state.
                readonly property bool invalid: gv.ctl && !gv.ctl.built && gv.ctl.error.length > 0
                width: 180; elide: Text.ElideRight
                anchors.verticalCenter: parent.verticalCenter
                text: (gv.ctl && gv.ctl.built)
                      ? ("Active: " + (gv.visualActive.length ? "{" + gv.visualActive.join(", ") + "}" : "∅"))
                      : (invalid ? "Invalid build" : "Not built")
                // Red matches the Build pane's validation-error accent.
                color: (gv.ctl && gv.ctl.built) ? gv.currentColor : (invalid ? "#b91c1c" : gv.paneTextMuted)
                font.bold: true; font.pixelSize: 13
                // Hover the badge to read the blocking error without opening the Build pane.
                MouseArea {
                    anchors.fill: parent; hoverEnabled: runStatus.invalid
                    ToolTip.visible: containsMouse && runStatus.invalid
                    ToolTip.text: gv.ctl ? gv.ctl.error : ""
                }
            }
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                radius: 4; opacity: (gv.ctl && gv.ctl.built) ? 1 : 0
                width: 94; height: 22
                color: gv.visualAccepted ? "#14532d" : "#4c1d1d"
                Text {
                    anchors.centerIn: parent
                    text: gv.visualAccepted ? "Accepting" : "Not Accepting"
                    color: gv.visualAccepted ? "#86efac" : "#fca5a5"
                    font.pixelSize: 11; font.bold: true
                }
            }
            Sep {}
            // The run word as token chips: consumed (dim), current (accent), pending
            // (outlined). Click a chip to seek there; the × removes it. Type/edit the
            // word in Build ▸ Run or build it from the Steps palette.
            Item {
                anchors.verticalCenter: parent.verticalCenter
                implicitWidth: 230; implicitHeight: gv.btnH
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
                            color: gv.paneTextMuted; font.pixelSize: 11; font.italic: true
                        }
                        Repeater {
                            model: root.wordTokens()
                            delegate: Rectangle {
                                id: chip
                                required property string modelData
                                required property int index
                                readonly property bool consumed: gv.ctl && index < gv.ctl.runCursor
                                readonly property bool current: gv.ctl && index === gv.ctl.runCursor
                                // The last chip once the whole word is consumed (cursor == len),
                                // where nothing is "current" — keeps the end in view while building.
                                readonly property bool atEnd: gv.ctl && gv.ctl.runCursor === gv.ctl.runLen && index === gv.ctl.runLen - 1
                                onCurrentChanged: if (current) chipFlick.ensureVisible(x, width)
                                onAtEndChanged: if (atEnd) chipFlick.ensureVisible(x, width)
                                anchors.verticalCenter: parent.verticalCenter
                                height: gv.btnH - 6; radius: 4
                                width: chipLabel.implicitWidth + 16 + (chipHover.hovered ? 13 : 0)
                                color: chip.current ? gv.currentColor
                                     : chip.consumed ? Qt.rgba(gv.paneText.r, gv.paneText.g, gv.paneText.b, 0.12)
                                     : "transparent"
                                border.color: gv.paneBorder; border.width: 1
                                HoverHandler { id: chipHover }
                                Text {
                                    id: chipLabel
                                    anchors.left: parent.left; anchors.leftMargin: 8
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: chip.modelData
                                    color: chip.current ? "#ffffff" : gv.paneText
                                    font.pixelSize: 12; font.bold: chip.current
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    anchors.rightMargin: chipHover.hovered ? 13 : 0
                                    cursorShape: Qt.PointingHandCursor
                                    enabled: gv.ctl && gv.ctl.built
                                    onClicked: if (gv.ctl) gv.ctl.seek(chip.index)
                                    ToolTip.visible: containsMouse; ToolTip.text: "Seek here"
                                }
                                Text {
                                    visible: chipHover.hovered
                                    anchors.right: parent.right; anchors.rightMargin: 3
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: "×"; color: gv.paneTextMuted; font.pixelSize: 13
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
                onClicked: gv.runWordClearRequested()
                Text { anchors.centerIn: parent; text: "⌫"; font.pixelSize: 15; color: parent.enabled ? gv.paneText : gv.paneTextMuted }
                ToolTip.visible: hovered; ToolTip.text: "Clear the run word (undoable)"
            }
            Sep {}
            // Playback transport: restart · step back · play/pause · step forward.
            // Play is the primary action: type a word, then press Play to trace it.
            TransportBtn { glyph: ""; tip: "Restart"; on: gv.ctl && gv.ctl.built && gv.ctl.runLen > 0; onActivated: gv.ctl.restart() }
            TransportBtn { glyph: ""; tip: "Step back"; on: gv.ctl && gv.ctl.built && gv.ctl.runCursor > 0; onActivated: gv.ctl.stepBack() }
            TransportBtn {
                glyph: (gv.ctl && gv.ctl.running) ? "" : ""
                tip: (gv.ctl && gv.ctl.running) ? "Pause" : "Play"
                highlighted: true
                on: gv.ctl && gv.ctl.built && gv.ctl.runLen > 0
                onActivated: { if (gv.ctl.running) gv.ctl.pause(); else gv.ctl.play() }
            }
            TransportBtn { glyph: ""; tip: "Step forward"; on: gv.ctl && gv.ctl.built && gv.ctl.runCursor < gv.ctl.runLen; onActivated: gv.ctl.stepForward() }
            Label {
                anchors.verticalCenter: parent.verticalCenter
                width: 86; horizontalAlignment: Text.AlignHCenter
                text: (gv.ctl && gv.ctl.runLen > 0) ? ("step " + gv.ctl.runCursor + " / " + gv.ctl.runLen) : ""
                color: gv.paneTextMuted; font.pixelSize: 12
            }
            Sep {}
            PaneLabel { text: "speed" }
            Slider {
                anchors.verticalCenter: parent.verticalCenter; width: 80
                from: 1; to: 10; value: (gv.ctl ? 1650 / gv.ctl.stepInterval : 2.357)
                onMoved: if (gv.ctl) gv.ctl.stepInterval = Math.round(1650 / value)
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
