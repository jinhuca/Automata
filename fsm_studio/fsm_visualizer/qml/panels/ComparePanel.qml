pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FsmStudio
import UiKit

// Docked content for the FSM Visualizer's "Compare" tab: decide whether this
// window's built machine accepts the same language as another open document's
// machine. Pick one of the other open (built) windows, hit "Check equivalence",
// and the panel reports equal / not-equal — and when they differ, the shortest
// word that tells them apart plus which machine accepts it. Comparison is over
// the union of the two alphabets, so machines on different alphabets compare
// sensibly. Works for DFAs and NFAs alike (both go through a subset product).
Item {
    id: root
    property var ctl         // this window's FsmViewModel
    property var win         // the owning VisualizerWindow (to reach win.app.windows)
    property bool active: false

    // Candidate windows = every *other* open document whose machine is built.
    property var candidates: []
    property int selected: -1
    property var result: null       // last checkEquivalence() result, or null

    function refresh() {
        var out = []
        if (root.win && root.win.app && root.win.app.windows) {
            var ws = root.win.app.windows
            for (var i = 0; i < ws.length; i++) {
                var w = ws[i]
                if (w === root.win) continue
                if (!w.controller || !w.controller.built) continue
                out.push({ "win": w, "name": (w.displayName() || "Untitled") })
            }
        }
        root.candidates = out
        if (root.selected >= out.length) root.selected = out.length - 1
        if (out.length > 0 && root.selected < 0) root.selected = 0
        // A stale result no longer refers to a current selection.
        root.result = null
    }

    // Recompute the candidate list whenever this tab is shown or the window set
    // changes (a window opened/closed reassigns win.app.windows).
    onActiveChanged: if (active) refresh()
    Connections {
        target: root.win && root.win.app ? root.win.app : null
        function onWindowsChanged() { if (root.active) root.refresh() }
    }

    function check() {
        root.result = null
        if (!root.ctl || !root.ctl.built) return
        if (root.selected < 0 || root.selected >= root.candidates.length) return
        var other = root.candidates[root.selected].win
        if (!other || !other.controller) return
        root.result = root.ctl.checkEquivalence(other.controller.definitionMap())
    }

    // ----- closure operations (results open in a new window) -----
    function thisName() {
        return (root.win && root.win.displayName && root.win.displayName()) || "A"
    }
    // Build the symmetric-difference product A △ B and open it in a new window, with a
    // Steps narration that explains the construction and highlights the distinguishing
    // path. Equivalent ⇔ the product has no reachable accepting pair.
    function productOp() {
        if (!root.ctl || !root.ctl.built) return
        if (root.selected < 0 || root.selected >= root.candidates.length) return
        var other = root.candidates[root.selected].win
        if (!other || !other.controller) return
        var res = root.ctl.symmetricDifferenceProduct(other.controller.definitionMap())
        if (!res || !res.machine) return
        var label = "(" + root.thisName() + ") △ (" + root.candidates[root.selected].name + ")"
        // When they differ, open on the verdict step so the distinguishing path is
        // highlighted immediately; when equivalent, start at the construction (step 0).
        var focus = (res.equivalent || !res.derivation) ? -1 : (res.derivation.length - 1)
        if (root.win && root.win.app) root.win.app.openComputed(res.machine, label, res.derivation, focus)
    }
    // Build the containment product A \ B and open it in a new window, with a Steps
    // narration that explains the construction and highlights a counterexample path.
    // Directional: `swap` tests the selected machine ⊆ this one instead. A ⊆ B ⇔ the
    // product has no reachable accepting pair (no word A accepts that B rejects).
    function containmentOp(swap) {
        if (!root.ctl || !root.ctl.built) return
        if (root.selected < 0 || root.selected >= root.candidates.length) return
        var other = root.candidates[root.selected].win
        if (!other || !other.controller) return
        var otherName = root.candidates[root.selected].name
        var res, label
        if (!swap) {                          // A = this, B = selected
            res = root.ctl.containmentProduct(other.controller.definitionMap())
            label = "(" + root.thisName() + ") \\ (" + otherName + ")"
        } else {                              // A = selected, B = this
            if (!other.controller.built) return
            res = other.controller.containmentProduct(root.ctl.definitionMap())
            label = "(" + otherName + ") \\ (" + root.thisName() + ")"
        }
        if (!res || !res.machine) return
        // When A ⊄ B, open on the verdict step so the counterexample path is highlighted
        // immediately; when contained, start at the construction (step 0).
        var focus = (res.contained || !res.derivation) ? -1 : (res.derivation.length - 1)
        if (root.win && root.win.app) root.win.app.openComputed(res.machine, label, res.derivation, focus)
    }
    function openResult(def, label) {
        if (!def || def.states === undefined) return
        if (root.win && root.win.app) root.win.app.openComputed(def, label)
    }
    function complement() {
        if (!root.ctl || !root.ctl.built) return
        root.openResult(root.ctl.complementMachine(), "¬ (" + root.thisName() + ")")
    }
    function combine(op, sym) {
        if (!root.ctl || !root.ctl.built) return
        if (root.selected < 0 || root.selected >= root.candidates.length) return
        var other = root.candidates[root.selected].win
        if (!other || !other.controller) return
        var label = "(" + root.thisName() + ") " + sym + " (" + root.candidates[root.selected].name + ")"
        var res = root.ctl.combineMachine(op, other.controller.definitionMap())
        if (!res || !res.machine) return
        // Open focused on the "reachable pairs" step (index 1), whose class tint shows
        // the accepting product states on the result canvas as the construction lands.
        var focus = (res.derivation && res.derivation.length >= 2) ? 1 : -1
        if (root.win && root.win.app) root.win.app.openComputed(res.machine, label, res.derivation, focus)
    }
    function reverseOp() {
        if (!root.ctl || !root.ctl.built) return
        root.openResult(root.ctl.reverseMachine(), "(" + root.thisName() + ")ᴿ")
    }
    function starOp() {
        if (!root.ctl || !root.ctl.built) return
        root.openResult(root.ctl.starMachine(), "(" + root.thisName() + ")*")
    }
    function concatOp() {
        if (!root.ctl || !root.ctl.built) return
        if (root.selected < 0 || root.selected >= root.candidates.length) return
        var other = root.candidates[root.selected].win
        if (!other || !other.controller) return
        var label = "(" + root.thisName() + ") · (" + root.candidates[root.selected].name + ")"
        root.openResult(root.ctl.concatMachine(other.controller.definitionMap()), label)
    }

    component SectionLabel: Label {
        color: Theme.textMuted; font.pixelSize: 11; font.bold: true
    }

    // Nothing to compare against yet.
    Label {
        anchors.fill: parent
        anchors.margins: 16
        visible: !root.ctl || !root.ctl.built
        text: "Build a machine in this window, then open a second document (File ▸ New, "
              + "or load another example) and build a machine there too. Come back here to "
              + "check whether the two machines accept the same language."
        wrapMode: Text.WordWrap
        color: Theme.textMuted
        font.pixelSize: 13
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10            // match the Build/Style/Log panes' content inset
        spacing: 10
        visible: root.ctl && root.ctl.built

        Label {
            Layout.fillWidth: true
            text: "Compare this window's machine against another open document's machine. "
                  + "They are equivalent when they accept exactly the same words (over the "
                  + "union of both alphabets)."
            wrapMode: Text.WordWrap
            color: Theme.textMuted
            font.pixelSize: 11
        }

        SectionLabel { text: "COMPARE AGAINST" }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            UiComboBox {
                id: pick
                Layout.fillWidth: true
                model: root.candidates
                textRole: "name"
                enabled: root.candidates.length > 0
                currentIndex: root.selected
                onActivated: (i) => { root.selected = i; root.result = null }
            }
            UiButton {
                text: "↻"
                ToolTip.visible: hovered
                ToolTip.text: "Refresh the list of open documents"
                onClicked: root.refresh()
            }
        }

        Label {
            Layout.fillWidth: true
            visible: root.candidates.length === 0
            text: "No other built machine is open. Open a second document and build a machine "
                  + "there, then press ↻."
            wrapMode: Text.WordWrap
            color: Theme.textMuted
            font.pixelSize: 11
            font.italic: true
        }

        UiButton {
            text: "Check equivalence"
            highlighted: true
            enabled: root.ctl && root.ctl.built && root.candidates.length > 0 && root.selected >= 0
            onClicked: root.check()
        }

        // ----- Result -----
        Frame {
            Layout.fillWidth: true
            visible: root.result !== null
            background: Rectangle {
                radius: 8
                readonly property bool eq: root.result && root.result.known && root.result.equal
                readonly property bool neq: root.result && root.result.known && !root.result.equal
                color: eq ? Qt.rgba(0.08, 0.64, 0.29, 0.12)
                            : (neq ? Qt.rgba(0.94, 0.27, 0.27, 0.12) : Theme.panelBg)
                border.color: eq ? "#16a34a" : (neq ? "#ef4444" : Theme.panelBorder)
                border.width: 1
            }
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 6
                spacing: 6

                // Headline verdict.
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    Label {
                        text: !root.result ? ""
                              : (!root.result.known ? "?"
                                 : (root.result.equal ? "✓" : "✗"))
                        color: !root.result ? Theme.textMuted
                               : (!root.result.known ? Theme.textMuted
                                  : (root.result.equal ? "#16a34a" : "#ef4444"))
                        font.pixelSize: 18; font.bold: true
                    }
                    Label {
                        Layout.fillWidth: true
                        text: !root.result ? ""
                              : (!root.result.known
                                 ? "Could not decide (the machines are too large for the search cap)."
                                 : (root.result.equal
                                    ? "Equivalent — the two machines accept the same language."
                                    : "Not equivalent — the machines differ."))
                        wrapMode: Text.WordWrap
                        color: Theme.textPrimary
                        font.pixelSize: 13; font.bold: true
                    }
                }

                // Counterexample (only when they differ).
                ColumnLayout {
                    Layout.fillWidth: true
                    visible: root.result && root.result.hasCounterexample
                    spacing: 2
                    SectionLabel { text: "DISTINGUISHING WORD" }
                    Label {
                        Layout.fillWidth: true
                        text: root.result ? root.result.counterexample : ""
                        font.family: "monospace"; font.pixelSize: 14; font.bold: true
                        color: Theme.textPrimary
                        wrapMode: Text.WrapAnywhere
                    }
                    Label {
                        Layout.fillWidth: true
                        text: root.result
                              ? (root.result.acceptedByThis
                                 ? "This window's machine accepts it; the other rejects it."
                                 : "The other machine accepts it; this window's rejects it.")
                              : ""
                        wrapMode: Text.WordWrap
                        color: Theme.textMuted
                        font.pixelSize: 11
                    }
                }
            }
        }

        // ----- Equivalence as a product (A △ B) -----
        Rectangle {
            Layout.fillWidth: true; Layout.topMargin: 6
            implicitHeight: 1; color: Theme.panelBorder
        }
        SectionLabel { text: "EQUIVALENCE AS A PRODUCT" }
        Label {
            Layout.fillWidth: true
            text: "See *why* two machines are (or aren't) equivalent. The **symmetric-difference "
                  + "product A △ B** runs both in lockstep; a state accepts when exactly one side "
                  + "does. The machines are equivalent exactly when this product has **no reachable "
                  + "accepting state** — and any accepted word is one that tells them apart. Opens "
                  + "in a new window with a Steps narration that highlights the distinguishing path."
            textFormat: Text.MarkdownText
            wrapMode: Text.WordWrap
            color: Theme.textMuted
            font.pixelSize: 11
            visible: root.candidates.length > 0
        }
        UiButton {
            Layout.fillWidth: true
            text: "Build product  A △ B"
            visible: root.candidates.length > 0
            enabled: root.ctl && root.ctl.built && root.selected >= 0
            ToolTip.visible: hovered
            ToolTip.text: "Build the symmetric-difference product and open it with a narrated distinguishing path"
            onClicked: root.productOp()
        }

        // ----- Language containment (A ⊆ B) -----
        Rectangle {
            Layout.fillWidth: true; Layout.topMargin: 6
            implicitHeight: 1; color: Theme.panelBorder
            visible: root.candidates.length > 0
        }
        SectionLabel { text: "LANGUAGE CONTAINMENT"; visible: root.candidates.length > 0 }
        Label {
            Layout.fillWidth: true
            text: "Ask whether one language sits **inside** the other — every word of A is also a "
                  + "word of B (A ⊆ B). The **product A \\ B** accepts a word iff A accepts it but "
                  + "B does not, so A ⊆ B exactly when it has **no reachable accepting state**; any "
                  + "accepted word is a **counterexample** A accepts but B rejects. Containment is "
                  + "one-directional — check both ways, and both holding means equivalence."
            textFormat: Text.MarkdownText
            wrapMode: Text.WordWrap
            color: Theme.textMuted
            font.pixelSize: 11
            visible: root.candidates.length > 0
        }
        UiButton {
            Layout.fillWidth: true
            text: "Is (this)  ⊆  (selected) ?"
            visible: root.candidates.length > 0
            enabled: root.ctl && root.ctl.built && root.selected >= 0
            ToolTip.visible: hovered
            ToolTip.text: "Build the product this \\ selected and open it with a narrated counterexample path"
            onClicked: root.containmentOp(false)
        }
        UiButton {
            Layout.fillWidth: true
            text: "Is (selected)  ⊆  (this) ?"
            visible: root.candidates.length > 0
            enabled: root.ctl && root.ctl.built && root.selected >= 0
            ToolTip.visible: hovered
            ToolTip.text: "Build the product selected \\ this and open it with a narrated counterexample path"
            onClicked: root.containmentOp(true)
        }

        // ----- Closure operations -----
        Rectangle {
            Layout.fillWidth: true; Layout.topMargin: 6
            implicitHeight: 1; color: Theme.panelBorder
        }
        SectionLabel { text: "CLOSURE OPERATIONS" }
        Label {
            Layout.fillWidth: true
            text: "Build a new regular language from these machines. The result is a DFA that "
                  + "opens in its own new window — the inputs here are left unchanged."
            wrapMode: Text.WordWrap
            color: Theme.textMuted
            font.pixelSize: 11
        }

        // Unary: complement of this window's machine.
        UiButton {
            text: "Complement  ¬  (this machine)"
            enabled: root.ctl && root.ctl.built
            onClicked: root.complement()
        }

        // Binary: combine with the machine selected above.
        Label {
            Layout.fillWidth: true
            text: "Combine this machine with the selected one above (over the union of their "
                  + "alphabets):"
            wrapMode: Text.WordWrap
            color: Theme.textMuted
            font.pixelSize: 11
            visible: root.candidates.length > 0
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            visible: root.candidates.length > 0
            enabled: root.ctl && root.ctl.built && root.selected >= 0
            UiButton { text: "Union  ∪"; Layout.fillWidth: true; onClicked: root.combine("union", "∪") }
            UiButton { text: "Intersection  ∩"; Layout.fillWidth: true; onClicked: root.combine("intersection", "∩") }
            UiButton { text: "Difference  ∖"; Layout.fillWidth: true; onClicked: root.combine("difference", "∖") }
        }

        // ----- Regular operations (reverse / star / concatenation) -----
        Rectangle {
            Layout.fillWidth: true; Layout.topMargin: 6
            implicitHeight: 1; color: Theme.panelBorder
        }
        SectionLabel { text: "REGULAR OPERATIONS" }
        Label {
            Layout.fillWidth: true
            text: "Build the reverse or Kleene star of this machine, or concatenate it with the "
                  + "selected one. These are the classic **ε-NFA** constructions — the result opens "
                  + "in a new window; convert or minimize it there to get a DFA."
            textFormat: Text.MarkdownText
            wrapMode: Text.WordWrap
            color: Theme.textMuted
            font.pixelSize: 11
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            enabled: root.ctl && root.ctl.built
            UiButton {
                text: "Reverse  ᴿ"; Layout.fillWidth: true
                ToolTip.visible: hovered; ToolTip.text: "Accept the reverse of every word this machine accepts"
                onClicked: root.reverseOp()
            }
            UiButton {
                text: "Star  *"; Layout.fillWidth: true
                ToolTip.visible: hovered; ToolTip.text: "Kleene star: ε and any concatenation of accepted words"
                onClicked: root.starOp()
            }
        }
        UiButton {
            Layout.fillWidth: true
            text: "Concatenate  (this) · (selected)"
            visible: root.candidates.length > 0
            enabled: root.ctl && root.ctl.built && root.selected >= 0
            ToolTip.visible: hovered
            ToolTip.text: "Accept uv where u is accepted here and v by the selected machine"
            onClicked: root.concatOp()
        }

        Item { Layout.fillHeight: true }
    }
}
