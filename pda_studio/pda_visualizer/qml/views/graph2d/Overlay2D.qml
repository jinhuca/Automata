pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PdaStudio
import UiKit

// On-canvas run transport (mirrors fsm_studio's Overlay2D Run pane): a floating
// pane, bottom-centre over the 2D/3D canvas by default, driving the seekable
// move-path transport — restart / step back / play·pause / step forward, a scrub
// slider, the cursor/length counter, a current-config readout, a speed spinner and
// reset. The pane is draggable by its ⠿ grip (position persisted on the window) and
// hideable; a small ⊙ restores it. An optional legend keys the run colours. The
// input word itself is edited in the Log tab; this pane plays/scrubs the path.
// `vm` is the view-model, `gv` the 2D view (for role colours), `win` owns the input
// word + the persisted pane position.
Item {
    id: ov
    property var vm
    property var gv
    property var win
    anchors.fill: parent

    property bool overlaysVisible: true
    property bool showLegend: false

    function clamp(v, lo, hi) { return Math.max(lo, Math.min(hi, v)) }
    // A dragged position is persisted on the window (< 0 = use the default anchor).
    readonly property bool placed: !!win && win.overlayX >= 0 && win.overlayY >= 0

    // 1 (slow) .. 9 (fast) maps to stepInterval = 1650 / level.
    readonly property int speedLevel: ov.vm ? ov.clamp(Math.round(1650 / ov.vm.stepInterval), 1, 9) : 2
    function setSpeed(n) { if (ov.vm) ov.vm.stepInterval = Math.round(1650 / ov.clamp(n, 1, 9)) }

    component TBtn: UiButton {
        implicitWidth: 34; implicitHeight: 30
        font.pixelSize: 15
    }

    Frame {
        id: runPane
        visible: !!ov.vm && ov.overlaysVisible
        x: ov.placed ? ov.clamp(ov.win.overlayX, 0, ov.width - width) : (ov.width - width) / 2
        y: ov.placed ? ov.clamp(ov.win.overlayY, 0, ov.height - height) : (ov.height - height - 12)
        padding: 10
        background: Rectangle {
            color: Theme.panelBg; border.color: Theme.panelBorder
            border.width: 1; radius: 10; opacity: 0.97
        }

        ColumnLayout {
            spacing: 6

            // ---- status + current-config readout ----
            RowLayout {
                Layout.fillWidth: true; spacing: 8
                // Drag grip — move the pane; double-click to re-dock bottom-centre.
                Label {
                    text: "⠿"; color: Theme.textMuted; font.pixelSize: 14
                    MouseArea {
                        anchors.fill: parent; anchors.margins: -3
                        cursorShape: Qt.SizeAllCursor; preventStealing: true
                        property real ox: 0; property real oy: 0
                        onPressed: function (m) { var g = mapToItem(ov, m.x, m.y); ox = g.x - runPane.x; oy = g.y - runPane.y }
                        onPositionChanged: function (m) {
                            if (!pressed || !ov.win) return
                            var g = mapToItem(ov, m.x, m.y)
                            ov.win.overlayX = ov.clamp(g.x - ox, 0, ov.width - runPane.width)
                            ov.win.overlayY = ov.clamp(g.y - oy, 0, ov.height - runPane.height)
                        }
                        onDoubleClicked: { if (ov.win) { ov.win.overlayX = -1; ov.win.overlayY = -1 } }
                        ToolTip.visible: containsMouse; ToolTip.text: "Drag to move · double-click to re-dock"
                        hoverEnabled: true
                    }
                }
                Rectangle {
                    implicitWidth: 10; implicitHeight: 10; radius: 5
                    opacity: ov.vm && ov.vm.built ? 1 : 0.35
                    color: ov.vm && ov.vm.accepted ? Theme.acceptRing
                           : (ov.vm && ov.vm.stuck ? "#ef4444" : Theme.textMuted)
                }
                Label {
                    id: statusLabel
                    // invalid = a build was attempted but blocked by a validation
                    // error, distinct from the neutral "not built yet" state.
                    readonly property bool invalid: ov.vm && !ov.vm.built && ov.vm.error.length > 0
                    text: {
                        if (!ov.vm || !ov.vm.built) return statusLabel.invalid ? "✕ invalid build" : "not built"
                        if (ov.vm.accepted) return "✓ accepted"
                        if (ov.vm.stuck) return "✗ stuck — no moves"
                        if (ov.vm.running) return "running…"
                        return "state " + ov.vm.current
                    }
                    color: ov.vm && ov.vm.accepted ? Theme.acceptRing
                           : (((ov.vm && ov.vm.stuck) || statusLabel.invalid) ? "#ef4444" : Theme.textPrimary)
                    font.pixelSize: 12; font.bold: true
                    // Hover the badge to read the blocking build error without
                    // opening the Build pane.
                    MouseArea {
                        anchors.fill: parent; hoverEnabled: statusLabel.invalid
                        ToolTip.visible: containsMouse && statusLabel.invalid
                        ToolTip.text: ov.vm ? ov.vm.error : ""
                    }
                }
                Item { Layout.fillWidth: true }
                // Next input symbol about to be consumed on the next move (accent
                // chip; ε once the input is exhausted). PDA analogue of fsm's
                // current-step indicator.
                Rectangle {
                    visible: ov.vm && ov.vm.built && !ov.vm.accepted && !ov.vm.stuck
                    implicitWidth: nextLabel.implicitWidth + 12; implicitHeight: 18; radius: 4
                    color: "transparent"; border.color: Theme.accent; border.width: 1
                    Label {
                        id: nextLabel
                        anchors.centerIn: parent
                        readonly property string sym: ov.vm && ov.vm.remainingInput.length ? ov.vm.remainingInput.charAt(0) : "ε"
                        text: "next " + sym
                        color: Theme.accent; font.pixelSize: 11; font.bold: true; font.family: "Consolas"
                    }
                }
                Label {   // top of stack ⟐ · remaining input ⊳
                    text: ov.vm ? ("⟐ " + (ov.vm.stack.length ? ov.vm.stack[0] : "–")
                                   + "   ⊳ " + (ov.vm.remainingInput.length ? ov.vm.remainingInput : "–")) : ""
                    color: Theme.textMuted; font.pixelSize: 11; font.family: "Consolas"
                }
                // Hide the overlay (a ⊙ button restores it).
                TBtn {
                    implicitWidth: 24; implicitHeight: 22; text: "✕"; font.pixelSize: 11
                    onClicked: ov.overlaysVisible = false
                    ToolTip.visible: hovered; ToolTip.text: "Hide overlay"
                }
            }

            // ---- transport + scrubber + speed ----
            RowLayout {
                Layout.fillWidth: true; spacing: 6
                TBtn { text: "⏮"; enabled: ov.vm && ov.vm.runCursor > 0; onClicked: ov.vm.restart()
                       ToolTip.visible: hovered; ToolTip.text: "Restart (rewind to start)" }
                TBtn { text: "◀"; enabled: ov.vm && ov.vm.runCursor > 0; onClicked: ov.vm.stepBack()
                       ToolTip.visible: hovered; ToolTip.text: "Step back" }
                TBtn { text: ov.vm && ov.vm.running ? "⏸" : "▶"; highlighted: true
                       enabled: ov.vm && ov.vm.built
                       onClicked: if (ov.vm) { if (ov.vm.running) ov.vm.pause(); else ov.vm.play() }
                       ToolTip.visible: hovered; ToolTip.text: ov.vm && ov.vm.running ? "Pause" : "Play" }
                TBtn { text: "⏭"; enabled: ov.vm && ov.vm.runCursor < ov.vm.runLen; onClicked: if (ov.vm) ov.vm.stepForward()
                       ToolTip.visible: hovered; ToolTip.text: "Step forward" }
                Slider {
                    Layout.fillWidth: true; Layout.minimumWidth: 150
                    from: 0; to: ov.vm ? Math.max(1, ov.vm.runLen) : 1
                    value: ov.vm ? ov.vm.runCursor : 0
                    onMoved: if (ov.vm) ov.vm.seek(Math.round(value))
                }
                Label {
                    Layout.preferredWidth: 46; horizontalAlignment: Text.AlignRight
                    text: ov.vm ? (ov.vm.runCursor + "/" + ov.vm.runLen) : "0/0"
                    color: Theme.textMuted; font.pixelSize: 11
                }
                Rectangle { implicitWidth: 1; implicitHeight: 20; color: Theme.panelBorder }
                Label { text: "speed"; color: Theme.textMuted; font.pixelSize: 11 }
                // Chevron speed spinner (1..9) — replaces the stock SpinBox; the value
                // box carries the accent border, matching fsm's transport look.
                RowLayout {
                    spacing: 3
                    TBtn {
                        implicitWidth: 22; text: "‹"; enabled: ov.speedLevel > 1
                        onClicked: ov.setSpeed(ov.speedLevel - 1)
                        ToolTip.visible: hovered; ToolTip.text: "Slower"
                    }
                    Rectangle {
                        implicitWidth: 26; implicitHeight: 28; radius: 4
                        color: "transparent"; border.color: Theme.accent; border.width: 1
                        Label { anchors.centerIn: parent; text: "" + ov.speedLevel
                                color: Theme.textPrimary; font.bold: true; font.pixelSize: 14 }
                    }
                    TBtn {
                        implicitWidth: 22; text: "›"; enabled: ov.speedLevel < 9
                        onClicked: ov.setSpeed(ov.speedLevel + 1)
                        ToolTip.visible: hovered; ToolTip.text: "Faster"
                    }
                }
                TBtn { text: "☰"; checkable: true; checked: ov.showLegend
                       onToggled: ov.showLegend = checked
                       ToolTip.visible: hovered; ToolTip.text: "Toggle run legend" }
                TBtn { text: "⟲"; onClicked: if (ov.vm) ov.vm.reset()
                       ToolTip.visible: hovered; ToolTip.text: "Reset to start" }
            }
        }
    }

    // ---- run legend (keys the run colours; toggled from the run pane) ----
    Rectangle {
        id: legendPane
        visible: ov.showLegend && ov.overlaysVisible && ov.gv
        z: 60; radius: 8
        color: Theme.panelBg; border.color: Theme.panelBorder; border.width: 1
        anchors { left: parent.left; top: parent.top; leftMargin: 12; topMargin: 12 }
        width: legendCol.width + 20
        height: legendCol.height + 12
        component LegendRow: Row {
            property color swatch: "#000"
            property string label: ""
            property bool ring: false
            spacing: 8
            Rectangle {
                width: 13; height: 13; radius: parent.ring ? 7 : 3
                color: parent.ring ? "transparent" : parent.swatch
                border.color: parent.swatch; border.width: parent.ring ? 2 : 0
                anchors.verticalCenter: parent.verticalCenter
            }
            Label { text: parent.label; color: Theme.textMuted; font.pixelSize: 12
                    anchors.verticalCenter: parent.verticalCenter }
        }
        Column {
            id: legendCol; anchors.centerIn: parent; spacing: 5
            LegendRow { swatch: ov.gv ? ov.gv.cInitial : Theme.initialMark; label: "initial state" }
            LegendRow { swatch: ov.gv ? ov.gv.cAccept : Theme.acceptRing; label: "accepting state"; ring: true }
            LegendRow { swatch: ov.gv ? ov.gv.cCurrent : Theme.currentFill; label: "active (current)" }
            LegendRow { swatch: ov.gv ? ov.gv.cToken : Theme.edgeActive; label: "run token" }
        }
    }

    // ---- restore button (shown when the overlay is hidden) ----
    Rectangle {
        visible: !ov.overlaysVisible
        z: 80; radius: 8; width: 34; height: 34
        color: Theme.panelBg; border.color: Theme.panelBorder; border.width: 1
        anchors { right: parent.right; top: parent.top; rightMargin: 12; topMargin: 12 }
        Text { anchors.centerIn: parent; text: "⊙"; color: Theme.textPrimary; font.pixelSize: 20 }
        MouseArea {
            anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
            onClicked: ov.overlaysVisible = true
            ToolTip.visible: containsMouse; ToolTip.text: "Show run overlay"
        }
    }
}
