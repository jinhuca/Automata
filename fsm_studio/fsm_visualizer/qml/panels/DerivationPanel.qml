pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FsmStudio
import UiKit

// Docked content for the FSM Visualizer's "Steps" tab: the step-by-step
// derivation recorded by a teaching transform (NFA→DFA subset construction or
// DFA minimization). Scrub the steps with the transport; each step narrates one
// stage (Markdown + an optional table) and tints the canvas by equivalence
// class. The transform is a *preview* over the current machine until "Apply
// result" loads it into the editor. Reads the derivation through `ctl`; the
// window owns the apply/dismiss of the pending result. Mirrors the sibling
// panels (LogPanel / StylePanel); content + highlight wiring only.
Item {
    id: root
    property var ctl        // FsmViewModel
    property var win        // VisualizerWindow (applyPending / cancelPending / pendingDef)
    property var graph      // GraphView2D (owns classColors for the tint)
    property var graph3     // GraphView3D (mirror property)

    // Distinct tints for equivalence-class groups, cycled by class index. Legible
    // on both light and dark themes.
    readonly property var classPalette: ["#2563eb", "#16a34a", "#d97706", "#9333ea",
                                          "#db2777", "#0891b2", "#65a30d", "#dc2626"]

    property var steps: root.ctl ? root.ctl.derivation : []
    property int index: 0
    readonly property var step: (root.steps && root.index >= 0 && root.index < root.steps.length)
                                ? root.steps[root.index] : null
    readonly property bool hasPending: !!(root.win && root.win.pendingDef)

    // A new derivation starts at the first step — unless the window asked to focus a
    // specific one (e.g. the Compare tab's product opens a "not equivalent" result on
    // its verdict step, so the distinguishing path is highlighted at once). The hint
    // is one-shot: consumed here so a later Convert/Minimize derivation starts at 0.
    onStepsChanged: {
        var f = (root.win && root.win.derivationFocus !== undefined) ? root.win.derivationFocus : -1
        root.index = (f >= 0 && f < root.steps.length) ? f : 0
        if (root.win && f >= 0) root.win.derivationFocus = -1
        root.applyHighlight()
    }
    onIndexChanged: root.applyHighlight()
    Component.onCompleted: root.applyHighlight()
    Component.onDestruction: root.clearHighlight()

    function clearHighlight() {
        if (root.graph) root.graph.classColors = ({})
        if (root.graph3) root.graph3.classColors = ({})
    }
    // Push the current step's equivalence classes onto the canvas as a name->colour
    // tint map (whole-object assignment so the node bindings update).
    function applyHighlight() {
        if (!root.step) { root.clearHighlight(); return }
        var classes = root.step.classes || []
        var map = ({})
        for (var c = 0; c < classes.length; c++) {
            var col = root.classPalette[c % root.classPalette.length]
            var members = classes[c] || []
            for (var m = 0; m < members.length; m++)
                map[members[m]] = col
        }
        if (root.graph) root.graph.classColors = map
        if (root.graph3) root.graph3.classColors = map
    }

    // ---- empty state ---------------------------------------------------------
    Label {
        anchors.fill: parent
        anchors.margins: 16
        visible: !root.steps || root.steps.length === 0
        text: "Run Convert to DFA or Minimize on the Build tab to see the step-by-step "
              + "derivation here — scrub the steps to watch the construction and the "
              + "equivalence classes light up on the canvas."
        wrapMode: Text.WordWrap
        color: Theme.textMuted
        font.pixelSize: 13
    }

    // ---- derivation view -----------------------------------------------------
    ColumnLayout {
        anchors.fill: parent
        spacing: 8
        visible: root.steps && root.steps.length > 0

        // Transport: step N of M, prev / next.
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            UiButton {
                text: "‹  Back"
                Layout.preferredWidth: 88
                enabled: root.index > 0
                onClicked: root.index = Math.max(0, root.index - 1)
            }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: "Step " + (root.index + 1) + " of " + (root.steps ? root.steps.length : 0)
                color: Theme.textMuted
                font.pixelSize: 12; font.bold: true
            }
            UiButton {
                text: "Next  ›"
                Layout.preferredWidth: 88
                enabled: root.steps && root.index < root.steps.length - 1
                onClicked: root.index = Math.min(root.steps.length - 1, root.index + 1)
            }
        }

        // Title + narration + optional table.
        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            // Reserve space for the vertical scrollbar so it sits beside the content
            // instead of overlaying the pane's right edge.
            ScrollBar.vertical.policy: ScrollBar.AsNeeded
            rightPadding: ScrollBar.vertical.visible ? ScrollBar.vertical.width + 4 : 0

            ColumnLayout {
                width: parent.width
                spacing: 10

                Label {
                    Layout.fillWidth: true
                    visible: !!root.step
                    text: root.step ? root.step.title : ""
                    color: Theme.textPrimary
                    font.pixelSize: 16; font.bold: true
                    wrapMode: Text.WordWrap
                }

                TextEdit {
                    Layout.fillWidth: true
                    visible: !!root.step && root.step.detail.length > 0
                    text: root.step ? root.step.detail : ""
                    textFormat: TextEdit.MarkdownText
                    wrapMode: TextEdit.WordWrap
                    readOnly: true
                    selectByMouse: true
                    color: Theme.textPrimary
                    selectionColor: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.35)
                    font.pixelSize: 13
                }

                // Step table (columns + rows), rendered as a simple grid. The flat
                // cell model puts the header cells first (styled bold).
                GridLayout {
                    id: tableGrid
                    Layout.fillWidth: true
                    visible: !!root.step && root.step.columns && root.step.columns.length > 0
                    readonly property var cols: (root.step && root.step.columns) ? root.step.columns : []
                    columns: Math.max(1, cols.length)
                    rowSpacing: 4
                    columnSpacing: 12

                    Repeater {
                        model: root.tableCells(root.step)
                        delegate: Label {
                            required property var modelData
                            text: modelData.text
                            color: modelData.header ? Theme.textMuted : Theme.textPrimary
                            font.pixelSize: 12
                            font.bold: modelData.header
                            elide: Text.ElideRight
                            Layout.maximumWidth: 180
                        }
                    }
                }
            }
        }

        // Apply / dismiss the previewed transform.
        RowLayout {
            Layout.fillWidth: true
            visible: root.hasPending
            spacing: 8
            UiButton {
                text: "Apply result"
                highlighted: true
                Layout.fillWidth: true
                onClicked: if (root.win) root.win.applyPending()
            }
            UiButton {
                text: "Dismiss"
                onClicked: if (root.win) root.win.cancelPending()
            }
        }
    }

    // Flatten a step's header + rows into one cell list for the GridLayout
    // ({ text, header }). Returns [] when the step has no table.
    function tableCells(s) {
        if (!s || !s.columns || s.columns.length === 0) return []
        var out = []
        for (var i = 0; i < s.columns.length; i++)
            out.push({ text: s.columns[i], header: true })
        var rows = s.rows || []
        for (var r = 0; r < rows.length; r++) {
            var row = rows[r] || []
            for (var c = 0; c < s.columns.length; c++)
                out.push({ text: c < row.length ? row[c] : "", header: false })
        }
        return out
    }
}
