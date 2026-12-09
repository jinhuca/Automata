pragma ComponentBehavior: Bound
import QtCore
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
    property var win       // VisualizerWindow (used by the Steps chips -> appendRunToken)
    property var graph     // GraphView2D — owns the shared run word (the Run word editor below)

    // Persist the user-dragged proportions of the Run Trace / Activity / Steps
    // sections across sessions (same "panels" group the window's other splits use).
    Settings {
        id: logLayout
        category: "panels"
        property var logSplitV2    // 4-region layout (Run word · Run Trace · Activity · Steps)
    }

    // Uniform width for every Steps chip: symbol names are unbounded (and the alias
    // mechanism can make them longer still), so size all chips to the widest symbol
    // but clamp to a cap — longer labels then elide ("CatheterDisconnected" ->
    // "CatheterDisc…"). Re-evaluates when the alphabet changes.
    TextMetrics { id: chipMetrics; font.pixelSize: 13 }
    // Updated imperatively (not a reactive binding): the measurement both writes
    // chipMetrics.text and reads chipMetrics.advanceWidth, which as a binding is a
    // self-dependency (binding loop). Recomputed when the alphabet changes instead.
    property int stepChipW: 96
    function _recomputeChipW() {
        var syms = root.ctl ? root.ctl.symbols : []
        var w = 0
        for (var i = 0; i < syms.length; i++) {
            chipMetrics.text = "" + syms[i]
            if (chipMetrics.advanceWidth > w) w = chipMetrics.advanceWidth
        }
        root.stepChipW = Math.min(110, Math.max(56, Math.ceil(w) + 22))   // + padding + slack (narrowed)
    }
    Connections {
        target: root.ctl
        ignoreUnknownSignals: true
        function onDefinitionChanged() { root._recomputeChipW() }   // symbols change here
    }
    Component.onCompleted: root._recomputeChipW()

    // Monospace metrics used to size the horizontal-scroll width of the Run Trace and
    // Activity views. We measure the widest line here instead of reading the TextArea's
    // implicitWidth: a RichText implicitWidth depends on the set width, so feeding it
    // back into contentWidth (and contentWidth back into the TextArea width) forms a
    // binding loop — the engine then strands the view at a stale, clipped width. A
    // measured width is independent of the TextArea geometry, so no loop and resizing
    // re-lays-out at once. Recomputed imperatively (reads advanceWidth) for the same
    // self-dependency reason as stepChipW.
    TextMetrics { id: traceMetrics; font.family: "Consolas"; font.pixelSize: 13 }
    TextMetrics { id: activityMetrics; font.family: "Consolas"; font.pixelSize: 11 }
    property real traceContentW: 0
    property real activityContentW: 0
    function _recomputeTraceW() {
        var rows = root.ctl ? root.ctl.runTrace : []
        var maxw = 0
        for (var i = 0; i < rows.length; i++) {
            var m = rows[i]
            traceMetrics.text = "▶ " + root.stepLine(m)   // current-step marker is the widest prefix
            if (traceMetrics.advanceWidth > maxw) maxw = traceMetrics.advanceWidth
            for (var e = 0; e < m.entry.length; e++) {
                traceMetrics.text = "      ≫ entry  " + m.entry[e]
                if (traceMetrics.advanceWidth > maxw) maxw = traceMetrics.advanceWidth
            }
            for (var x = 0; x < m.exit.length; x++) {
                traceMetrics.text = "      ≫ exit   " + m.exit[x]
                if (traceMetrics.advanceWidth > maxw) maxw = traceMetrics.advanceWidth
            }
        }
        root.traceContentW = maxw > 0 ? Math.ceil(maxw) + 24 : 0
    }
    function _recomputeActivityW() {
        var lines = ("" + (root.ctl ? root.ctl.log : "")).split("\n")
        var maxw = 0
        for (var i = 0; i < lines.length; i++) {
            activityMetrics.text = lines[i]
            if (activityMetrics.advanceWidth > maxw) maxw = activityMetrics.advanceWidth
        }
        root.activityContentW = maxw > 0 ? Math.ceil(maxw) + 24 : 0
    }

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

    // A single Steps chip: one input symbol. Enabled only when it's a valid next
    // step (machine built, not auto-playing, symbol currently available); clicking
    // appends it to the run word and advances onto it. Mirrors the old canvas Steps
    // palette, now docked in this pane.
    component StepBtn: UiButton {
        property string sym: ""
        text: sym
        implicitHeight: 28
        width: root.stepChipW            // uniform across all chips; a long label elides
        leftPadding: 12; rightPadding: 12
        font.pixelSize: 13
        enabled: !!root.ctl && root.ctl.built && !root.ctl.running
                 && root.ctl.available.indexOf(sym) >= 0
        onClicked: if (root.win) root.win.appendRunToken(sym)
        // Show the full (untruncated) name on hover, since long labels are elided.
        ToolTip.visible: hovered; ToolTip.text: sym + "  ·  append to the run word"
    }

    // Run word · Run Trace · Activity · Steps — all four stack in one vertical
    // SplitView so every section is resizable; the dragged sizes are saved/restored.
    SplitView {
        id: logSplit
        anchors.fill: parent
        anchors.margins: 8
        orientation: Qt.Vertical
        Component.onCompleted: if (logLayout.logSplitV2 !== undefined) restoreState(logLayout.logSplitV2)
        onResizingChanged: if (!resizing) logLayout.logSplitV2 = saveState()

        // Themed grab bar between regions.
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

        // ===== Run word region — the input fed to the machine (drives the transport) =====
        ColumnLayout {
            SplitView.preferredHeight: 92
            SplitView.minimumHeight: 60
            spacing: 6

            Label { text: "Run word"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 13 }
            Frame {
                Layout.fillWidth: true
                Layout.fillHeight: true
                padding: 2
                background: Rectangle { color: Theme.canvasBg; border.color: Theme.panelBorder; radius: 6 }
                ScrollView {
                    anchors.fill: parent
                    clip: true
                    TextArea {
                        id: runWordArea
                        enabled: !!root.graph
                        color: Theme.textPrimary
                        wrapMode: TextEdit.WordWrap
                        placeholderText: "e.g. Prepare ChargeComplete"
                        text: root.graph ? root.graph.runWord : ""
                        // Live edit -> update the shared run word + reload (rewinds to start).
                        onTextChanged: if (activeFocus && root.graph && text !== root.graph.runWord) {
                                           root.graph.runWord = text
                                           if (root.ctl) root.ctl.loadWord(text)
                                       }
                        // Re-sync when the word changes elsewhere (Steps chips, Clear, load).
                        Connections {
                            target: root.graph
                            function onRunWordChanged() {
                                if (!runWordArea.activeFocus && root.graph && runWordArea.text !== root.graph.runWord)
                                    runWordArea.text = root.graph.runWord
                            }
                        }
                    }
                }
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
                    // contentWidth tracks the viewport AND a text-MEASURED width
                    // (root.traceContentW) — not traceArea.implicitWidth, which would form a
                    // binding loop (see _recomputeTraceW). This stays reactive to resizes
                    // without the loop, so widening the panel re-lays-out immediately.
                    contentWidth: Math.max(width, root.traceContentW)
                    contentHeight: Math.max(height, traceArea.implicitHeight)
                    onWidthChanged: Qt.callLater(returnToBounds)
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
                    TextArea.flickable: TextArea {
                        id: traceArea
                        // As wide as the content so NoWrap lines render in full (not clipped
                        // at the viewport width); the Flickable scrolls them horizontally.
                        width: traceFlick.contentWidth
                        readOnly: true
                        selectByMouse: true
                        textFormat: TextEdit.RichText
                        text: root.traceHtml(root.ctl ? root.ctl.runTrace : [], root.ctl ? root.ctl.runCursor : -1)
                        color: Theme.textPrimary
                        font.family: "Consolas"; font.pixelSize: 13
                        // Keep each entry on one line; scroll horizontally to read long ones.
                        wrapMode: TextEdit.NoWrap
                        background: null
                        // Refresh the measured width, then follow the run to the bottom.
                        onTextChanged: { root._recomputeTraceW(); Qt.callLater(root.followTraceEnd) }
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
            // Plain initial size (NOT bound to root.height): a live binding here would
            // re-fire on layout and overwrite the user's restored split sizes.
            SplitView.preferredHeight: 200
            SplitView.minimumHeight: 48
            spacing: 6

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                // Same title font as Run Trace / Steps.
                Label { text: "Activity"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 13 }
                Item { Layout.fillWidth: true }
                CopyBtn { area: activityArea }
            }
            // Same framed box as Run Trace (border + canvas background).
            Frame {
                Layout.fillWidth: true
                Layout.fillHeight: true
                padding: 2
                background: Rectangle { color: Theme.canvasBg; border.color: Theme.panelBorder; radius: 6 }
                Flickable {
                    id: activityFlick
                    anchors.fill: parent
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    // Same measured-width scheme as Run Trace (see _recomputeActivityW) so
                    // resizing re-lays-out the NoWrap lines immediately with no binding loop.
                    contentWidth: Math.max(width, root.activityContentW)
                    contentHeight: Math.max(height, activityArea.implicitHeight)
                    onWidthChanged: Qt.callLater(returnToBounds)
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
                    TextArea.flickable: TextArea {
                        id: activityArea
                        width: activityFlick.contentWidth
                        readOnly: true
                        selectByMouse: true
                        text: root.ctl ? root.ctl.log : ""
                        color: Theme.textMuted; font.family: "Consolas"; font.pixelSize: 11
                        // Keep each entry on one line; scroll horizontally to read long ones.
                        wrapMode: TextEdit.NoWrap
                        background: null
                        onTextChanged: { root._recomputeActivityW(); Qt.callLater(root.followActivityEnd) }
                    }
                }
            }
        }

        // ===== Steps region (the input alphabet as clickable chips) =====
        // Moved here from the floating canvas overlay: a scrollable, wrapping grid of
        // the machine's symbols; click one to append it to the run word.
        ColumnLayout {
            // Plain initial size (see Activity): a root.height binding would clobber
            // the restored split sizes on layout.
            SplitView.preferredHeight: 150
            SplitView.minimumHeight: 56
            spacing: 6

            Label { text: "Steps"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 13 }

            Frame {
                Layout.fillWidth: true
                Layout.fillHeight: true
                padding: 6
                background: Rectangle { color: Theme.canvasBg; border.color: Theme.panelBorder; radius: 6 }

                Flickable {
                    id: stepsFlick
                    anchors.fill: parent
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    contentHeight: stepsFlow.height
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                    Flow {
                        id: stepsFlow
                        width: stepsFlick.width
                        spacing: 6
                        Repeater {
                            model: root.ctl ? root.ctl.symbols : []
                            delegate: StepBtn { required property string modelData; sym: modelData }
                        }
                    }
                }

                // Empty-state hint (no machine yet).
                Label {
                    anchors.centerIn: parent
                    visible: !(root.ctl && root.ctl.built)
                    text: "Build a machine to see its input symbols."
                    color: Theme.textMuted; font.pixelSize: 12; font.italic: true
                }
            }
        }
    }
}
