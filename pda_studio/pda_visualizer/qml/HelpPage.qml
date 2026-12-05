pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PdaStudio

// Scrollable help content: what a PDA is + step-by-step usage. Shown inside the
// Help dialog in Main. Styled from the shared Theme tokens so it tracks light/dark.
ScrollView {
    id: help
    clip: true
    contentWidth: availableWidth

    component H: Label {
        Layout.fillWidth: true
        Layout.topMargin: 10
        color: Theme.textPrimary
        font.pixelSize: 15
        font.bold: true
        wrapMode: Text.WordWrap
    }
    component P: Label {
        Layout.fillWidth: true
        color: Theme.textMuted
        font.pixelSize: 13
        wrapMode: Text.WordWrap
        textFormat: Text.StyledText
        onLinkActivated: (l) => Qt.openUrlExternally(l)
    }
    component Code: Label {
        Layout.fillWidth: true
        color: Theme.textPrimary
        font.pixelSize: 13
        font.family: "Consolas"
        wrapMode: Text.WordWrap
        padding: 8
        background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
    }

    ColumnLayout {
        width: help.availableWidth
        spacing: 4

        Label {
            Layout.fillWidth: true
            text: "PDA Visualizer — Help"
            color: Theme.textPrimary
            font.pixelSize: 20
            font.bold: true
        }
        P {
            text: "This tool builds and animates a <b>pushdown automaton</b> (PDA): the 7-tuple "
                  + "M = (Q, Σ, Γ, δ, q₀, Z₀, F) — a finite-state machine with an unbounded "
                  + "<b>stack</b>. It recognises context-free languages such as aⁿbⁿ or balanced "
                  + "parentheses that a plain finite automaton cannot."
        }

        H { text: "1 · Describe the machine (Definition tab)" }
        P {
            text: "• <b>States (Q)</b>, <b>Input alphabet (Σ)</b>, <b>Stack alphabet (Γ)</b> — "
                  + "comma- or newline-separated.<br>"
                  + "• <b>Initial state (q₀)</b> and <b>Initial stack symbol (Z₀)</b> — the stack "
                  + "starts holding just Z₀.<br>"
                  + "• <b>Accept states (F)</b> — used by the <i>final-state</i> / <i>either</i> modes.<br>"
                  + "• <b>Accept by</b> — final state, empty stack, or either."
        }

        H { text: "2 · Write the transitions" }
        P { text: "One rule per line, in the form:" }
        Code { text: "from, input, pop  ->  to, push" }
        P {
            text: "• <b>input</b>: a single input symbol, or <b>e</b> / <b>ε</b> for an "
                  + "epsilon-move (reads nothing).<br>"
                  + "• <b>pop</b>: the stack symbol that must be on top (it is popped).<br>"
                  + "• <b>push</b>: the symbols to push, <b>top first</b>, space-separated; use "
                  + "<b>e</b> or <b>-</b> to push nothing (a plain pop).<br>"
                  + "Several rules may share the same (from, input, pop) — the PDA is "
                  + "nondeterministic, and you choose which move to take."
        }
        P { text: "Example (one 'A' pushed per 'a', popped per 'b'):" }
        Code { text: "q, a, Z -> q, A Z\nq, a, A -> q, A A\nq, b, A -> p\np, e, Z -> p" }

        H { text: "3 · Build" }
        P { text: "Click <b>Build / Update</b>. Warnings (undeclared symbols, nondeterminism) "
                  + "appear in the log; a fatal problem is shown in red." }

        H { text: "4 · Run it (Run tab)" }
        P {
            text: "• Type an input word and click <b>Load</b> (symbols split on spaces, else per "
                  + "character).<br>"
                  + "• <b>Available moves</b> lists every rule that applies to the current "
                  + "configuration — click one to take that step (this is how you resolve "
                  + "nondeterminism).<br>"
                  + "• <b>Run</b> animates a greedy path; <b>Stop</b> halts it; <b>Reset</b> "
                  + "returns to the start configuration.<br>"
                  + "• The word is accepted when the input is fully consumed and the chosen "
                  + "acceptance condition holds."
        }

        H { text: "5 · Read the canvas" }
        P {
            text: "• The highlighted circle is the <b>current state</b>; the orange arrow marks "
                  + "q₀; a double ring marks an accepting state.<br>"
                  + "• Edge labels read <b>input , pop → push</b>; the last-fired edge is "
                  + "highlighted.<br>"
                  + "• The <b>Stack</b> panel (top-right) shows the stack, top first, and animates "
                  + "pushes/pops; the strip at the bottom shows the remaining input.<br>"
                  + "• Drag a state to move it, drag the background to pan, use the wheel to zoom, "
                  + "and <b>Fit</b> / <b>Re-layout</b> to tidy up."
        }

        H { text: "Tip" }
        P { text: "Use <b>Load sample ▾</b> on the Definition tab to try ready-made machines, and "
                  + "<b>Export C++</b> to get the matching <tt>pda::npda</tt> builder code." }
        Item { Layout.preferredHeight: 8 }
    }
}
