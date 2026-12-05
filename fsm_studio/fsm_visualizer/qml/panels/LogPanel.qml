pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FsmStudio
import UiKit

// Docked content for the FSM Visualizer's "Log" tab. Top: the per-step run trace
// (one row per consumed symbol, formatted "[ nn/NN ] from --sym--> to" with indented
// entry/exit action lines, current step highlighted). Bottom: a dim "Activity"
// subsection with the tagged event log ([build]/[save]/[load]/...). Replaces the old
// pane that used to sit under the canvas; reads everything through `ctl`.
Item {
    id: root
    property var ctl       // FsmViewModel
    property var win       // VisualizerWindow (unused for now; kept for symmetry)

    function fmtSet(a) { return (a && a.length === 1) ? a[0] : "{" + (a ? a.join(",") : "") + "}" }
    function pad(n, w) { var s = "" + n; while (s.length < w) s = "0" + s; return s }
    function stepLine(m) {
        var w = ("" + m.total).length
        return "[ " + pad(m.index, w) + "/" + m.total + " ]  "
                + fmtSet(m.from) + " --" + m.symbol + "--> " + fmtSet(m.to)
    }
    // HTML-escape a trace fragment for the RichText trace view.
    function esc(s) { return ("" + s).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;") }
    function sp(n) { var s = ""; for (var k = 0; k < n; k++) s += "&nbsp;"; return s }
    // Build the whole run trace as RichText so it reads selectable/copyable (like the
    // Activity log) while keeping the current step emphasised and entry/exit muted.
    // `rows`/`cursor` are passed in so the binding re-evaluates on runChanged.
    function traceHtml(rows, cursor) {
        if (!rows || rows.length === 0) return ""
        var accent = "" + Theme.accent
        var muted = "" + Theme.textMuted
        var lines = []
        for (var i = 0; i < rows.length; i++) {
            var m = rows[i]
            var s = root.esc(root.stepLine(m))
            if (m.index === cursor)
                lines.push("<span style='color:" + accent + "'><b>&#9654;" + root.sp(1) + s + "</b></span>")
            else
                lines.push(root.sp(2) + s)
            for (var e = 0; e < m.entry.length; e++)
                lines.push("<span style='color:" + muted + "'>" + root.sp(6) + "&#8811;" + root.sp(1) + "entry" + root.sp(2) + root.esc(m.entry[e]) + "</span>")
            for (var x = 0; x < m.exit.length; x++)
                lines.push("<span style='color:" + muted + "'>" + root.sp(6) + "&#8811;" + root.sp(1) + "exit" + root.sp(3) + root.esc(m.exit[x]) + "</span>")
        }
        return lines.join("<br>")
    }
    // Auto-follow the run: scroll the trace view to the bottom while keeping it
    // pinned to the left, without touching the cursor/selection (moving the cursor
    // to the end makes the view jump right on any relayout). The user can still
    // scroll horizontally by hand once output stops changing.
    function followTraceEnd() {
        traceFlick.contentX = 0
        traceFlick.contentY = Math.max(0, traceFlick.contentHeight - traceFlick.height)
    }
    // Same idea for the Activity log.
    function followActivityEnd() {
        activityFlick.contentX = 0
        activityFlick.contentY = Math.max(0, activityFlick.contentHeight - activityFlick.height)
    }

    // Compact "Copy" button that copies all of a text area's contents to the
    // clipboard. Pulls the plain text via getText() and sets the clipboard through
    // the view model, so it never selects/scrolls the on-screen text. Disabled when
    // the area is empty.
    component CopyBtn: UiButton {
        property var area
        text: "Copy"
        enabled: !!(area && area.text)
        implicitHeight: 24
        leftPadding: 12; rightPadding: 12
        font.pixelSize: 11
        onClicked: if (root.ctl && area) root.ctl.copyToClipboard(area.getText(0, area.length))
    }

    // Run Trace (top) and Activity (bottom) share the tab via a draggable divider.
    SplitView {
        anchors.fill: parent
        anchors.margins: 8
        orientation: Qt.Vertical

        // Themed grab bar between the two regions.
        handle: Rectangle {
            id: splitHandle
            implicitWidth: 14
            implicitHeight: 14
            color: "transparent"
            readonly property bool active: SplitHandle.hovered || SplitHandle.pressed
            readonly property bool held: SplitHandle.pressed
            Rectangle {
                anchors.centerIn: parent
                width: 36; height: 2; radius: 1
                color: splitHandle.held ? "#2563eb" : (splitHandle.active ? "#cbd5e1" : Theme.panelBorder)
            }
        }

        // ===== Run Trace region =====
        ColumnLayout {
            SplitView.fillHeight: true
            SplitView.minimumHeight: 80
            spacing: 6

            // ----- Run trace header -----
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Label { text: "Run Trace"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 13 }
                Item { Layout.fillWidth: true }
                Label {
                    text: root.ctl ? (root.ctl.runCursor + " / " + root.ctl.runLen) : ""
                    color: Theme.textMuted; font.pixelSize: 12; font.family: "Consolas"
                }
                CopyBtn { area: traceArea }
            }

            // ----- Step list: selectable/copyable RichText (current step emphasised,
            //        entry/exit muted). -----
            Frame {
                Layout.fillWidth: true
                Layout.fillHeight: true
                padding: 2
                background: Rectangle { color: Theme.canvasBg; border.color: Theme.panelBorder; radius: 6 }

                // Flickable + TextArea.flickable (rather than ScrollView) so NoWrap
                // entries stay on one line and the panel gains a real horizontal
                // scrollbar: the Flickable's content size tracks the text's full width,
                // so narrowing the panel scrolls instead of clipping.
                Flickable {
                    id: traceFlick
                    anchors.fill: parent
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
                    TextArea.flickable: TextArea {
                        id: traceArea
                        readOnly: true
                        selectByMouse: true
                        textFormat: TextEdit.RichText
                        text: root.traceHtml(root.ctl ? root.ctl.runTrace : [], root.ctl ? root.ctl.runCursor : -1)
                        color: Theme.textPrimary
                        font.family: "Consolas"; font.pixelSize: 13
                        // Keep each entry on one line; scroll horizontally to read long ones.
                        wrapMode: TextEdit.NoWrap
                        background: null
                        // Follow the run by scrolling the view to the bottom (pinned left).
                        onTextChanged: Qt.callLater(root.followTraceEnd)
                    }
                }

                // Empty-state hint.
                Label {
                    anchors.centerIn: parent
                    visible: !traceArea.text
                    text: "No run yet — load a word and play."
                    color: Theme.textMuted; font.pixelSize: 12; font.italic: true
                }
            }
        }

        // ===== Activity region (tagged event log) =====
        ColumnLayout {
            SplitView.preferredHeight: Math.round(root.height * 0.28)
            SplitView.minimumHeight: 48
            spacing: 4

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Label { text: "Activity"; color: Theme.textMuted; font.pixelSize: 11; font.bold: true }
                Item { Layout.fillWidth: true }
                CopyBtn { area: activityArea }
            }
            Flickable {
                id: activityFlick
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
                TextArea.flickable: TextArea {
                    id: activityArea
                    readOnly: true
                    selectByMouse: true
                    text: root.ctl ? root.ctl.log : ""
                    color: Theme.textMuted; font.family: "Consolas"; font.pixelSize: 11
                    // Keep each entry on one line; scroll horizontally to read long ones.
                    wrapMode: TextEdit.NoWrap
                    background: null
                    onTextChanged: Qt.callLater(root.followActivityEnd)
                }
            }
        }
    }
}
