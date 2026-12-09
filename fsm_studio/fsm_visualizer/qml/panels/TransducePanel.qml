pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FsmStudio
import UiKit

// Docked content for the FSM Visualizer's "Transduce" tab: turn the current
// machine into a transducer — a machine that EMITS OUTPUT as it reads input.
// Choose Moore (output per state) or Mealy (output per transition), enter the
// outputs, and run a word to see the emitted string. Convert between the two
// kinds (Mealy→Moore may split states and opens as a new machine). The machine's
// structure is the one on the canvas; only the outputs are entered here.
Item {
    id: root
    property var ctl         // FsmViewModel
    property var win         // owning VisualizerWindow (for openComputed on Mealy→Moore)
    property bool active: false

    // The kind + both output buffers live on the view-model so they persist with
    // the document. The editor mirrors the active buffer.
    readonly property string kind: root.ctl ? root.ctl.transducerKind : "moore"
    property var trace: null             // last run result
    property var conv: null              // last conversion result
    property var min: null               // last minimization result

    // Equivalence: candidate windows to compare this transducer against.
    property var eqCandidates: []
    property int eqSelected: -1
    property var eqResult: null
    property var comp: null               // last composition result

    onActiveChanged: if (active) { root.syncEditor(); root.ensureFilled(); root.refreshCandidates() }
    onKindChanged: { root.trace = null; root.conv = null; root.min = null; root.syncEditor(); root.ensureFilled() }
    Component.onCompleted: root.syncEditor()

    function activeText() {
        if (!root.ctl) return ""
        return root.kind === "moore" ? root.ctl.mooreOutputs : root.ctl.mealyOutputs
    }
    function setActiveText(t) {
        if (!root.ctl) return
        if (root.kind === "moore") root.ctl.mooreOutputs = t
        else root.ctl.mealyOutputs = t
    }
    // Pull the editor from the active buffer (only when it actually differs, so the
    // caret isn't disturbed while typing — the editor pushes edits back on change).
    function syncEditor() {
        if (outEdit.text !== root.activeText()) outEdit.text = root.activeText()
    }
    // Prefill the active buffer from the machine's states/transitions if it's empty.
    function ensureFilled() {
        if (!root.ctl || !root.ctl.built) return
        if (root.activeText().trim().length === 0) {
            var def = root.ctl.defaultTransducerOutputs(root.kind)
            root.setActiveText(def)
            outEdit.text = def
        }
    }
    function run() {
        root.trace = root.ctl ? root.ctl.runTransducer(root.kind, outEdit.text, wordField.text) : null
    }
    function convert() {
        root.conv = root.ctl ? root.ctl.convertTransducer(root.kind, outEdit.text) : null
    }
    function openConverted() {
        if (root.conv && root.conv.machine && root.win && root.win.app)
            root.win.app.openComputed(root.conv.machine,
                (root.win.displayName && root.win.displayName() ? root.win.displayName() : "machine") + " · Moore")
    }
    function minimizeT() {
        root.min = root.ctl ? root.ctl.minimizeTransducer(root.kind, outEdit.text) : null
    }
    function openMinimized() {
        if (root.min && root.min.machine && root.win && root.win.app)
            root.win.app.openComputed(root.min.machine,
                (root.win.displayName && root.win.displayName() ? root.win.displayName() : "machine")
                + " · min " + (root.kind === "moore" ? "Moore" : "Mealy"))
    }
    // Other open, built documents this transducer can be compared against.
    function refreshCandidates() {
        var out = []
        if (root.win && root.win.app && root.win.app.windows) {
            var ws = root.win.app.windows
            for (var i = 0; i < ws.length; i++) {
                var wi = ws[i]
                if (wi === root.win) continue
                if (!wi.controller || !wi.controller.built) continue
                out.push({ "win": wi, "name": (wi.displayName() || "Untitled") })
            }
        }
        root.eqCandidates = out
        if (root.eqSelected >= out.length) root.eqSelected = out.length - 1
        if (out.length > 0 && root.eqSelected < 0) root.eqSelected = 0
        root.eqResult = null
        root.comp = null
    }
    function compareEquiv() {
        root.eqResult = null
        if (!root.ctl || !root.ctl.built) return
        if (root.eqSelected < 0 || root.eqSelected >= root.eqCandidates.length) return
        var other = root.eqCandidates[root.eqSelected].win
        if (!other || !other.controller) return
        var otherOut = root.kind === "moore" ? other.controller.mooreOutputs
                                             : other.controller.mealyOutputs
        root.eqResult = root.ctl.checkTransducerEquivalence(
            root.kind, outEdit.text, other.controller.definitionMap(), otherOut)
    }
    function composeT(order) {
        root.comp = null
        if (!root.ctl || !root.ctl.built) return
        if (root.eqSelected < 0 || root.eqSelected >= root.eqCandidates.length) return
        var other = root.eqCandidates[root.eqSelected].win
        if (!other || !other.controller) return
        var otherKind = other.controller.transducerKind
        var otherOut = otherKind === "moore" ? other.controller.mooreOutputs
                                             : other.controller.mealyOutputs
        root.comp = root.ctl.composeTransducer(order, root.kind, outEdit.text,
            other.controller.definitionMap(), otherKind, otherOut)
        if (root.comp && root.comp.ok) {
            var thisName = (root.win && root.win.displayName && root.win.displayName()) || "this"
            var otherName = root.eqCandidates[root.eqSelected].name
            // f(x) notation: "g ∘ f" means apply f first, then g.
            root.comp.label = order === "otherFirst" ? (thisName + " ∘ " + otherName)
                                                      : (otherName + " ∘ " + thisName)
        }
    }
    function openComposed() {
        if (root.comp && root.comp.ok && root.comp.machine && root.win && root.win.app)
            root.win.app.openComputed(root.comp.machine, root.comp.label || "cascade")
    }

    // Build per-step rows for the trace listing.
    readonly property var traceRows: {
        var r = root.trace
        if (!r || !r.ok) return []
        var rows = []
        var states = r.states || [], inputs = r.inputs || [], outputs = r.outputs || []
        if (root.kind === "moore") {
            for (var i = 0; i < states.length; i++)
                rows.push({ a: (i === 0 ? "(start)" : inputs[i - 1]),
                            b: states[i], c: outputs[i] })
        } else {
            for (var j = 0; j < inputs.length; j++)
                rows.push({ a: inputs[j], b: states[j] + " → " + states[j + 1], c: outputs[j] })
        }
        return rows
    }
    function outCell(s) { return (s && s.length) ? s : "λ" }

    component SectionLabel: Label { color: Theme.textMuted; font.pixelSize: 11; font.bold: true }
    component KindChip: Rectangle {
        id: chip
        property string value: ""
        property string label: ""
        readonly property bool on: root.kind === chip.value
        implicitHeight: 24; implicitWidth: chipText.implicitWidth + 18; radius: 12
        color: chip.on ? Theme.accent : Theme.button
        border.color: chip.on ? Theme.accent : Theme.panelBorder; border.width: 1
        Text {
            id: chipText; anchors.centerIn: parent; text: chip.label
            color: chip.on ? "#ffffff" : Theme.textMuted; font.pixelSize: 11; font.bold: chip.on
        }
        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: if (root.ctl) root.ctl.transducerKind = chip.value }
    }

    // Keep the compare-candidate list current as windows open/close.
    Connections {
        target: root.win && root.win.app ? root.win.app : null
        function onWindowsChanged() { if (root.active) root.refreshCandidates() }
    }

    // Empty state.
    Label {
        anchors.fill: parent; anchors.margins: 16
        visible: !root.ctl || !root.ctl.built
        text: "Build a machine first. Then choose Moore or Mealy, give each state (Moore) or "
              + "transition (Mealy) an output symbol, and run a word to see the output it emits."
        wrapMode: Text.WordWrap; color: Theme.textMuted; font.pixelSize: 13
    }

    ScrollView {
        anchors.fill: parent
        anchors.margins: 10            // match the Build/Style/Log panes' content inset
        clip: true
        contentWidth: availableWidth
        // Reserve space for the vertical scrollbar so it sits beside the content
        // instead of overlaying the pane's right edge.
        ScrollBar.vertical.policy: ScrollBar.AsNeeded
        rightPadding: ScrollBar.vertical.visible ? ScrollBar.vertical.width + 4 : 0
        visible: root.ctl && root.ctl.built

        ColumnLayout {
            width: parent.width
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                SectionLabel { text: "KIND" }
                KindChip { value: "moore"; label: "Moore (per state)" }
                KindChip { value: "mealy"; label: "Mealy (per transition)" }
            }
            Label {
                Layout.fillWidth: true
                text: root.kind === "moore"
                      ? "Moore: one output per **state**. For a word of length n the machine emits "
                        + "n+1 symbols (the start state's output, then one per state entered)."
                      : "Mealy: one output per **transition**. For a word of length n it emits n "
                        + "symbols (one per step)."
                textFormat: Text.MarkdownText
                wrapMode: Text.WordWrap; color: Theme.textMuted; font.pixelSize: 11
            }

            // Output editor.
            SectionLabel {
                text: root.kind === "moore" ? "OUTPUTS  (state : output)" : "OUTPUTS  (from, symbol : output)"
            }
            Frame {
                Layout.fillWidth: true
                Layout.preferredHeight: 130
                background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                ScrollView {
                    anchors.fill: parent
                    clip: true
                    TextArea {
                        id: outEdit
                        color: Theme.textPrimary
                        wrapMode: TextEdit.NoWrap
                        font.family: "monospace"
                        placeholderText: root.kind === "moore" ? "s0 : A\ns1 : B" : "s0, 0 : x\ns0, 1 : y"
                        onTextChanged: root.setActiveText(text)
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                UiButton { text: "Fill from machine"; onClicked: outEdit.text = root.ctl.defaultTransducerOutputs(root.kind) }
                Item { Layout.fillWidth: true }
                CheckBox {
                    text: "Show on canvas"
                    checked: root.ctl ? root.ctl.transducerOverlay : false
                    onToggled: if (root.ctl) root.ctl.transducerOverlay = checked
                    contentItem: Label {
                        text: parent.text; color: Theme.textMuted; font.pixelSize: 11
                        leftPadding: parent.indicator.width + 6; verticalAlignment: Text.AlignVCenter
                    }
                }
            }

            // Run.
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.panelBorder; Layout.topMargin: 2 }
            SectionLabel { text: "RUN" }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                TextField {
                    id: wordField
                    Layout.fillWidth: true
                    placeholderText: "input word (symbols separated by spaces)"
                    color: Theme.textPrimary
                    font.family: "monospace"
                    onAccepted: root.run()
                }
                UiButton { text: "Run"; highlighted: true; onClicked: root.run() }
            }
            // Output string + per-step trace.
            Frame {
                Layout.fillWidth: true
                visible: root.trace !== null
                background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 6; spacing: 6
                    Label {
                        Layout.fillWidth: true
                        visible: root.trace && !root.trace.ok
                        text: "The run got stuck — a move is undefined for this input."
                        wrapMode: Text.WordWrap; color: "#ef4444"; font.pixelSize: 12
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        visible: root.trace && root.trace.ok
                        spacing: 8
                        Label { text: "Output:"; color: Theme.textMuted; font.pixelSize: 12 }
                        Label {
                            Layout.fillWidth: true
                            text: root.trace ? (root.trace.output.length ? root.trace.output : "λ") : ""
                            color: Theme.textPrimary; font.family: "monospace"; font.pixelSize: 14; font.bold: true
                            wrapMode: Text.WrapAnywhere
                        }
                    }
                    // Per-step listing (one line per step).
                    Repeater {
                        model: root.trace && root.trace.ok ? root.traceRows : []
                        delegate: Label {
                            required property var modelData
                            Layout.fillWidth: true
                            text: root.kind === "moore"
                                  ? (modelData.a + "  ⟶  " + modelData.b + "   emits  " + root.outCell(modelData.c))
                                  : (modelData.b + "   on " + modelData.a + "  emits  " + root.outCell(modelData.c))
                            color: Theme.textPrimary; font.family: "monospace"; font.pixelSize: 12
                            wrapMode: Text.WrapAnywhere
                        }
                    }
                }
            }

            // Convert.
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.panelBorder; Layout.topMargin: 2 }
            SectionLabel { text: "CONVERT" }
            UiButton {
                text: root.kind === "moore" ? "Convert to Mealy" : "Convert to Moore"
                onClicked: root.convert()
            }
            Frame {
                Layout.fillWidth: true
                visible: root.conv !== null
                background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 6; spacing: 6
                    Label {
                        Layout.fillWidth: true
                        text: root.conv
                              ? (root.conv.kind === "mealy"
                                 ? "Equivalent **Mealy** outputs (a transition emits the output of the state it enters):"
                                 : ("Equivalent **Moore** machine" + (root.conv.split ? " — states were **split** (one copy per distinct incoming output):" : ":")))
                              : ""
                        textFormat: Text.MarkdownText
                        wrapMode: Text.WordWrap; color: Theme.textMuted; font.pixelSize: 11
                    }
                    TextArea {
                        Layout.fillWidth: true
                        readOnly: true
                        text: root.conv ? root.conv.outputsText : ""
                        color: Theme.textPrimary; font.family: "monospace"; font.pixelSize: 12
                        wrapMode: TextEdit.NoWrap
                        background: Rectangle { color: "transparent"; border.color: Theme.panelBorder; radius: 4 }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        visible: root.conv && root.conv.machine !== undefined
                        UiButton { text: "Open Moore machine in a new window"; onClicked: root.openConverted() }
                        Item { Layout.fillWidth: true }
                    }
                    Label {
                        Layout.fillWidth: true
                        visible: root.conv && root.conv.kind === "mealy"
                        text: "Switch to the Mealy tab and press Fill, or paste these in, to run it."
                        wrapMode: Text.WordWrap; color: Theme.textMuted; font.pixelSize: 11; font.italic: true
                    }
                }
            }

            // Minimize.
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.panelBorder; Layout.topMargin: 2 }
            SectionLabel { text: "MINIMIZE" }
            Label {
                Layout.fillWidth: true
                text: "Merge states that emit the same output from here on — the smallest machine "
                      + "with the same input→output behaviour. The merge steps appear in the Steps tab."
                wrapMode: Text.WordWrap; color: Theme.textMuted; font.pixelSize: 11
            }
            UiButton {
                text: root.kind === "moore" ? "Minimize Moore transducer" : "Minimize Mealy transducer"
                onClicked: root.minimizeT()
            }
            Frame {
                Layout.fillWidth: true
                visible: root.min !== null
                background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 6; spacing: 6
                    Label {
                        Layout.fillWidth: true
                        text: root.min
                              ? (root.min.merged
                                 ? "Minimized **" + (root.min.kind === "moore" ? "Moore" : "Mealy")
                                   + "** machine — equivalent states were merged:"
                                 : "Already minimal — no two states could be merged.")
                              : ""
                        textFormat: Text.MarkdownText
                        wrapMode: Text.WordWrap; color: Theme.textMuted; font.pixelSize: 11
                    }
                    TextArea {
                        Layout.fillWidth: true
                        visible: root.min && root.min.merged
                        readOnly: true
                        text: root.min ? root.min.outputsText : ""
                        color: Theme.textPrimary; font.family: "monospace"; font.pixelSize: 12
                        wrapMode: TextEdit.NoWrap
                        background: Rectangle { color: "transparent"; border.color: Theme.panelBorder; radius: 4 }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        visible: root.min && root.min.merged && root.min.machine !== undefined
                        UiButton { text: "Open minimized machine in a new window"; onClicked: root.openMinimized() }
                        Item { Layout.fillWidth: true }
                    }
                }
            }

            // Equivalence: same input→output function as another document?
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.panelBorder; Layout.topMargin: 2 }
            SectionLabel { text: "EQUIVALENCE" }
            Label {
                Layout.fillWidth: true
                text: "Check whether this transducer emits the **same output on every input** as "
                      + "another open document's, both read as " + (root.kind === "moore" ? "Moore" : "Mealy")
                      + ". When they differ you get the shortest input word that tells them apart "
                      + "and the output each one emits on it. The product walk appears in the Steps tab."
                textFormat: Text.MarkdownText
                wrapMode: Text.WordWrap; color: Theme.textMuted; font.pixelSize: 11
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                UiComboBox {
                    id: eqPick
                    Layout.fillWidth: true
                    model: root.eqCandidates
                    textRole: "name"
                    enabled: root.eqCandidates.length > 0
                    currentIndex: root.eqSelected
                    onActivated: (i) => { root.eqSelected = i; root.eqResult = null }
                }
                UiButton {
                    text: "↻"
                    ToolTip.visible: hovered
                    ToolTip.text: "Refresh the list of open documents"
                    onClicked: root.refreshCandidates()
                }
            }
            Label {
                Layout.fillWidth: true
                visible: root.eqCandidates.length === 0
                text: "No other built machine is open. Open a second document, build a machine and "
                      + "give it outputs, then press ↻."
                wrapMode: Text.WordWrap; color: Theme.textMuted; font.pixelSize: 11; font.italic: true
            }
            UiButton {
                text: "Check output equivalence"
                enabled: root.ctl && root.ctl.built && root.eqCandidates.length > 0 && root.eqSelected >= 0
                onClicked: root.compareEquiv()
            }
            Frame {
                Layout.fillWidth: true
                visible: root.eqResult !== null
                background: Rectangle {
                    radius: 8
                    readonly property bool eq: root.eqResult && root.eqResult.known && root.eqResult.equal
                    readonly property bool neq: root.eqResult && root.eqResult.known && !root.eqResult.equal
                    color: eq ? Qt.rgba(0.08, 0.64, 0.29, 0.12)
                              : (neq ? Qt.rgba(0.94, 0.27, 0.27, 0.12) : Theme.panelBg)
                    border.color: eq ? "#16a34a" : (neq ? "#ef4444" : Theme.panelBorder); border.width: 1
                }
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 6; spacing: 6
                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        Label {
                            text: !root.eqResult ? "" : (!root.eqResult.known ? "?" : (root.eqResult.equal ? "✓" : "✗"))
                            color: !root.eqResult ? Theme.textMuted
                                   : (!root.eqResult.known ? Theme.textMuted : (root.eqResult.equal ? "#16a34a" : "#ef4444"))
                            font.pixelSize: 18; font.bold: true
                        }
                        Label {
                            Layout.fillWidth: true
                            text: !root.eqResult ? ""
                                  : (!root.eqResult.known
                                     ? "Could not decide (the machines are too large for the search cap)."
                                     : (root.eqResult.equal
                                        ? "Equivalent — both emit the same output on every input."
                                        : "Not equivalent — " + (root.eqResult.reason || "the outputs differ") + "."))
                            wrapMode: Text.WordWrap; color: Theme.textPrimary; font.pixelSize: 13; font.bold: true
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: root.eqResult && root.eqResult.hasCounterexample
                        spacing: 2
                        SectionLabel { text: "DISTINGUISHING INPUT" }
                        Label {
                            Layout.fillWidth: true
                            text: root.eqResult ? root.eqResult.counterexample : ""
                            font.family: "monospace"; font.pixelSize: 14; font.bold: true
                            color: Theme.textPrimary; wrapMode: Text.WrapAnywhere
                        }
                        Label {
                            Layout.fillWidth: true
                            text: root.eqResult ? ("this  ⇒  " + root.eqResult.outThis) : ""
                            font.family: "monospace"; font.pixelSize: 12; color: Theme.textMuted
                            wrapMode: Text.WrapAnywhere
                        }
                        Label {
                            Layout.fillWidth: true
                            text: root.eqResult ? ("other ⇒  " + root.eqResult.outOther) : ""
                            font.family: "monospace"; font.pixelSize: 12; color: Theme.textMuted
                            wrapMode: Text.WrapAnywhere
                        }
                    }
                }
            }

            // Composition: cascade this transducer with the selected one.
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.panelBorder; Layout.topMargin: 2 }
            SectionLabel { text: "COMPOSE (CASCADE)" }
            Label {
                Layout.fillWidth: true
                text: "Feed one transducer's output straight into another. Composing an A→B map "
                      + "with a B→C map gives a single A→C Mealy machine, opened in a new window. "
                      + "Uses the document selected above; both sides are read as Mealy (a Moore "
                      + "machine is converted first). The build steps appear in the Steps tab."
                wrapMode: Text.WordWrap; color: Theme.textMuted; font.pixelSize: 11
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                enabled: root.ctl && root.ctl.built && root.eqCandidates.length > 0 && root.eqSelected >= 0
                UiButton {
                    Layout.fillWidth: true
                    text: "this ▸ other"
                    ToolTip.visible: hovered
                    ToolTip.text: "Run THIS machine first, feed its output into the selected one"
                    onClicked: root.composeT("thisFirst")
                }
                UiButton {
                    Layout.fillWidth: true
                    text: "other ▸ this"
                    ToolTip.visible: hovered
                    ToolTip.text: "Run the SELECTED machine first, feed its output into this one"
                    onClicked: root.composeT("otherFirst")
                }
            }
            Frame {
                Layout.fillWidth: true
                visible: root.comp !== null
                background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 6; spacing: 6
                    Label {
                        Layout.fillWidth: true
                        text: root.comp
                              ? (root.comp.ok
                                 ? ("Cascade **" + (root.comp.label || "") + "** — a Mealy machine:")
                                 : "The cascade is empty — the first machine's outputs are not inputs "
                                   + "the second can read (check the alphabets line up).")
                              : ""
                        textFormat: Text.MarkdownText
                        wrapMode: Text.WordWrap; color: Theme.textMuted; font.pixelSize: 11
                    }
                    TextArea {
                        Layout.fillWidth: true
                        visible: root.comp && root.comp.ok
                        readOnly: true
                        text: root.comp && root.comp.ok ? root.comp.outputsText : ""
                        color: Theme.textPrimary; font.family: "monospace"; font.pixelSize: 12
                        wrapMode: TextEdit.NoWrap
                        background: Rectangle { color: "transparent"; border.color: Theme.panelBorder; radius: 4 }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        visible: root.comp && root.comp.ok
                        UiButton { text: "Open cascade in a new window"; onClicked: root.openComposed() }
                        Item { Layout.fillWidth: true }
                    }
                }
            }

            Item { Layout.fillHeight: true; implicitHeight: 4 }
        }
    }
}
