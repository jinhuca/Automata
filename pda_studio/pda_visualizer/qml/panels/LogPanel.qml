pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PdaStudio
import UiKit

// The Log tab (mirrors fsm_studio's LogPanel, adapted to PDA move-choice semantics).
// Four resizable regions, top to bottom:
//   1. Run word — the input string fed to the machine (edits reload + rewind).
//   2. Run Trace — the step-by-step path with the current step highlighted + a
//      cursor/length badge and a Copy button.
//   3. Moves — the currently-available moves as clickable chips; clicking one steps
//      the machine (PDA's analogue of fsm's input-symbol "Steps" chips — a PDA
//      advances by CHOOSING a move, not by appending a symbol).
//   4. Activity — the tagged build/run event log.
// `vm` is the PdaViewModel; `win` owns the shared input word.
SplitView {
    id: panel
    property var vm
    property var win
    orientation: Qt.Vertical

    // ---- Run-trace RichText builder (consumes the structured runTrace) ----
    function esc(s) { return ("" + s).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;") }
    function sp(n) { var s = ""; for (var k = 0; k < n; k++) s += "&nbsp;"; return s }
    // One line per applied move; the current step (index === cursor) is accent-bold
    // with a ▶ marker, the resulting config (stack ⟐ · remaining ⊳) muted after it.
    function traceHtml(rows, cursor, len) {
        if (!rows || rows.length === 0) return ""
        var accent = "" + Theme.accent
        var muted = "" + Theme.textMuted
        var out = []
        for (var i = 0; i < rows.length; i++) {
            var m = rows[i]
            var step = i + 1
            // `stack` arrives from C++ as a space-joined string (PdaMachine
            // records m_stack.join(' ')), not an array — use it as-is.
            var stackStr = (m.stack && ("" + m.stack).length) ? ("" + m.stack) : "–"
            var rem = (m.remaining && ("" + m.remaining).length) ? m.remaining : "ε"
            var core = "[" + step + "/" + len + "]" + panel.sp(2) + panel.esc(m.from)
                     + panel.sp(2) + panel.esc(m.label) + panel.sp(1) + "&#8594;" + panel.sp(1) + panel.esc(m.to)
            var suffix = "<span style='color:" + muted + "'>" + panel.sp(3) + "&#10192; " + panel.esc(stackStr)
                       + panel.sp(2) + "&#8883; " + panel.esc(rem) + "</span>"
            if (step === cursor)
                out.push("<span style='color:" + accent + "'><b>&#9654;" + panel.sp(1) + core + "</b></span>" + suffix)
            else
                out.push(panel.sp(2) + core + suffix)
        }
        return out.join("<br>")
    }
    // Auto-follow the run: pin the trace view to the bottom-left as rows arrive.
    function followTraceEnd() {
        if (!traceFlick) return
        traceFlick.contentX = 0
        traceFlick.contentY = Math.max(0, traceFlick.contentHeight - traceFlick.height)
    }

    handle: Rectangle {
        implicitWidth: 14; implicitHeight: 10
        color: "transparent"
        readonly property bool active: SplitHandle.hovered || SplitHandle.pressed
        Rectangle {
            anchors.centerIn: parent
            width: 30; height: 2; radius: 1
            color: parent.active ? Theme.accent : Theme.panelBorder
        }
    }

    component CopyBtn: UiButton {
        property string copyText: ""
        text: "Copy"
        implicitHeight: 26
        enabled: copyText.length > 0
        onClicked: if (panel.vm) panel.vm.copyToClipboard(copyText)
    }

    // ===== Run word editor =====
    Frame {
        SplitView.preferredHeight: 92
        SplitView.minimumHeight: 70
        background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
        ColumnLayout {
            anchors.fill: parent
            spacing: 6
            Label { text: "Run word"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 12 }
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.panelBorder }
            ScrollView {
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true
                TextArea {
                    id: wordArea
                    property bool _sync: false
                    enabled: panel.vm && panel.vm.built
                    placeholderText: "e.g. aabb"
                    wrapMode: TextEdit.WrapAnywhere
                    font.family: "Consolas"; font.pixelSize: 13
                    color: Theme.textPrimary
                    Component.onCompleted: if (panel.win) text = panel.win.inputWord
                    // Live edits set the shared word + reload the machine (rewinds to start).
                    onTextChanged: {
                        if (wordArea._sync || !panel.win) return
                        panel.win.inputWord = text
                        if (panel.vm) panel.vm.loadWord(text)
                    }
                    // Re-sync when the word changes elsewhere (Clear / New / load).
                    Connections {
                        target: panel.win
                        function onInputWordChanged() {
                            if (wordArea.text === panel.win.inputWord) return
                            wordArea._sync = true
                            wordArea.text = panel.win.inputWord
                            wordArea._sync = false
                        }
                    }
                }
            }
        }
    }

    // ===== Run Trace =====
    Frame {
        SplitView.preferredHeight: panel.height * 0.4
        SplitView.minimumHeight: 90
        background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
        ColumnLayout {
            anchors.fill: parent
            spacing: 6
            RowLayout {
                Layout.fillWidth: true
                Label { text: "Run Trace"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 12 }
                Rectangle {   // cursor / length badge
                    visible: panel.vm && panel.vm.built
                    radius: 4; color: Theme.panelBorder
                    implicitWidth: badge.implicitWidth + 12; implicitHeight: badge.implicitHeight + 4
                    Label {
                        id: badge; anchors.centerIn: parent
                        text: panel.vm ? (panel.vm.runCursor + " / " + panel.vm.runLen) : "0 / 0"
                        color: Theme.textPrimary; font.pixelSize: 11
                    }
                }
                Item { Layout.fillWidth: true }
                CopyBtn { copyText: panel.vm ? panel.vm.trace.join("\n") : "" }
            }
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.panelBorder }
            Flickable {
                id: traceFlick
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true
                contentWidth: traceText.implicitWidth
                contentHeight: traceText.implicitHeight
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
                // Column-aligned, selectable RichText trace built from the structured
                // runTrace; the current step is accent-bold with a ▶ marker.
                TextEdit {
                    id: traceText
                    readOnly: true
                    selectByMouse: true
                    textFormat: TextEdit.RichText
                    color: Theme.textPrimary
                    font.family: "Consolas"; font.pixelSize: 11
                    text: panel.vm ? panel.traceHtml(panel.vm.runTrace, panel.vm.runCursor, panel.vm.runLen) : ""
                    onTextChanged: Qt.callLater(panel.followTraceEnd)
                }
                Label {
                    anchors.centerIn: parent
                    width: traceFlick.width - 20
                    visible: !panel.vm || panel.vm.runLen === 0
                    text: "No run yet — type a word above, then step or play."
                    color: Theme.textMuted; font.pixelSize: 11
                    wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter
                }
            }
        }
    }

    // ===== Moves (available-move chips — PDA's step-by-choice) =====
    Frame {
        SplitView.preferredHeight: panel.height * 0.22
        SplitView.minimumHeight: 70
        background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
        ColumnLayout {
            anchors.fill: parent
            spacing: 6
            Label { text: "Moves"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 12 }
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.panelBorder }
            ScrollView {
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth
                Flow {
                    id: moveFlow
                    width: parent.width
                    spacing: 6
                    Repeater {
                        model: (panel.vm && panel.vm.built && !panel.vm.running) ? panel.vm.availableMoves : []
                        delegate: UiButton {
                            required property var modelData
                            required property int index
                            implicitHeight: 28
                            font.pixelSize: 11
                            text: modelData.label + "  ⇒ " + modelData.to
                            onClicked: if (panel.vm) panel.vm.stepMove(index)
                            ToolTip.visible: hovered
                            ToolTip.text: "Apply this move"
                        }
                    }
                }
            }
            Label {
                Layout.fillWidth: true
                visible: !panel.vm || !panel.vm.built || panel.vm.availableMoves.length === 0
                text: (panel.vm && panel.vm.built)
                      ? (panel.vm.running ? "running…" : "— no moves available —")
                      : "build a machine to see its moves"
                color: Theme.textMuted; font.pixelSize: 11
            }
        }
    }

    // ===== Activity =====
    Frame {
        SplitView.minimumHeight: 70
        background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
        ColumnLayout {
            anchors.fill: parent
            spacing: 6
            RowLayout {
                Layout.fillWidth: true
                Label { text: "Activity"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 12 }
                Item { Layout.fillWidth: true }
                CopyBtn { copyText: panel.vm ? panel.vm.log : "" }
            }
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.panelBorder }
            ListView {
                id: activityList
                Layout.fillWidth: true; Layout.fillHeight: true
                clip: true
                model: panel.vm && panel.vm.log.length ? panel.vm.log.split("\n") : []
                onCountChanged: positionViewAtEnd()
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                delegate: Label {
                    required property string modelData
                    width: ListView.view.width
                    text: modelData
                    color: Theme.textPrimary
                    wrapMode: Text.WrapAnywhere
                    font.family: "Consolas"; font.pixelSize: 11
                    bottomPadding: 2
                }
                Label {
                    anchors.centerIn: parent
                    width: parent.width - 20
                    visible: activityList.count === 0
                    text: "Build/run events appear here."
                    color: Theme.textMuted; font.pixelSize: 11
                    wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter
                }
            }
        }
    }
}
