pragma ComponentBehavior: Bound
import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FsmStudio
import UiKit

// Docked content for the FSM Visualizer's "Practice" tab: auto-graded exercises,
// grouped into difficulty tiers (easy / medium / hard). Each exercise describes a
// target language in words; you build a machine for it in the Build tab and press
// Check. Grading is exact — your machine is compared to a reference (a regular
// expression) by language equivalence, so a wrong answer comes back with the
// shortest word you get wrong. Solved exercises are remembered across sessions
// and marked ✓; a tier filter narrows the list. Hints and a reference solution
// are revealed on demand.
Item {
    id: root
    property var ctl         // FsmViewModel
    property var win         // owning VisualizerWindow (for startExercise)
    property bool active: false

    // --- exercise bank (easy → medium → hard). `reference` is a regex using the
    // Regex field's syntax (| * + ? ( ), implicit concat, λ/ε); it is the grader's
    // source of truth, never shown unless the learner reveals the solution. Every
    // reference is verified against accept/reject probes before shipping. ---
    readonly property var exercises: [
        { title: "Starts with a",            level: "easy", symbols: "a, b",
          prompt: "Accept every word over {a, b} that **begins with** an `a`. (The empty word is rejected — it has no first symbol.)",
          reference: "a(a|b)*",
          hints: ["Two states are enough: 'seen a valid first symbol' vs. 'dead'.",
                  "From the start, `a` goes to an accepting state that then loops on both symbols; `b` goes to a non-accepting trap."] },
        { title: "Ends with ab",             level: "easy", symbols: "a, b",
          prompt: "Accept every word over {a, b} that **ends with** `ab`.",
          reference: "(a|b)*ab",
          hints: ["Track how much of the suffix `ab` you have just seen.",
                  "Three states: start, 'just saw a', 'just saw ab' (accepting). Mind what each symbol does from each."] },
        { title: "Contains aa",              level: "easy", symbols: "a, b",
          prompt: "Accept every word over {a, b} that **contains** `aa` as a substring (two `a`s in a row, anywhere).",
          reference: "(a|b)*aa(a|b)*",
          hints: ["Once you have seen `aa`, you accept forever.",
                  "States: 'no a pending', 'one a seen', 'aa seen' (accepting, absorbing)."] },
        { title: "Odd length",               level: "easy", symbols: "a, b",
          prompt: "Accept every word over {a, b} of **odd length** (1, 3, 5, … symbols).",
          reference: "(a|b)((a|b)(a|b))*",
          hints: ["Only the parity of the length matters — the symbols are irrelevant.",
                  "Two states that swap on every symbol; the 'odd' one is accepting."] },
        { title: "Even number of a’s",       level: "medium", symbols: "a, b",
          prompt: "Accept every word over {a, b} with an **even number of `a`s** (0 counts as even). `b`s don’t matter.",
          reference: "b*(ab*ab*)*",
          hints: ["Count `a`s modulo 2; `b` never changes the state.",
                  "Two states (even/odd a-count); `b` self-loops on both, `a` flips. Start = accepting."] },
        { title: "No two a’s in a row",       level: "medium", symbols: "a, b",
          prompt: "Accept every word over {a, b} that does **not** contain `aa` (no two consecutive `a`s). The empty word is accepted.",
          reference: "(b|ab)*(a|λ)",
          hints: ["This is the complement of ‘contains aa’ — but try building it directly.",
                  "Three states: 'ok, last wasn’t a', 'ok, last was a', and a dead trap you enter on a second a."] },
        { title: "Length a multiple of 3",   level: "medium", symbols: "a, b",
          prompt: "Accept every word over {a, b} whose **length is a multiple of 3** (0, 3, 6, …).",
          reference: "((a|b)(a|b)(a|b))*",
          hints: ["Count length modulo 3.",
                  "Three states in a cycle; only the 'length ≡ 0' state accepts (including the start)."] },
        { title: "Binary ending in 00",      level: "medium", symbols: "0, 1",
          prompt: "Over the alphabet {0, 1}, accept every word that **ends with** `00`.",
          reference: "(0|1)*00",
          hints: ["Track the last one or two symbols seen.",
                  "Three states: start, 'ends with one 0', 'ends with 00' (accepting). A `1` resets toward the start."] },
        { title: "Number of a’s ≡ 0 (mod 3)", level: "hard", symbols: "a, b",
          prompt: "Accept every word over {a, b} whose **number of `a`s is a multiple of 3** (0, 3, 6, …). `b`s don’t matter.",
          reference: "b*(ab*ab*ab*)*",
          hints: ["Count `a`s modulo 3; `b` self-loops everywhere.",
                  "Three states in a cycle on `a` (0→1→2→0); only the '≡ 0' state accepts.",
                  "This is ‘even number of a’s’ with three residues instead of two."] },
        { title: "Even a’s and even b’s",      level: "hard", symbols: "a, b",
          prompt: "Accept every word over {a, b} that has an **even number of `a`s and an even number of `b`s**.",
          reference: "(aa|bb|(ab|ba)(aa|bb)*(ab|ba))*",
          hints: ["Track two parities at once: (a-count mod 2, b-count mod 2).",
                  "Four states — a 2×2 grid of parities. The (even, even) corner is the start and the only accepting state; each symbol flips one coordinate."] },
        { title: "Binary divisible by 3",      level: "hard", symbols: "0, 1",
          prompt: "Over {0, 1}, read the word as a **binary number** (most-significant bit first) and accept it when that value is **divisible by 3**. The empty word and `0` count as 0.",
          reference: "(0|1(01*0)*1)*",
          hints: ["Track the running value **mod 3**. Reading a bit `d` updates it to (2·value + d) mod 3.",
                  "Three states for remainders 0, 1, 2; the start (remainder 0) accepts. Work out each state’s 0- and 1-moves.",
                  "From r: on `0` → (2r) mod 3, on `1` → (2r+1) mod 3."] },
        { title: "Third symbol from the end is a", level: "hard", symbols: "a, b",
          prompt: "Accept every word over {a, b} whose **third symbol from the end** is an `a` (so the word has length ≥ 3).",
          reference: "(a|b)*a(a|b)(a|b)",
          hints: ["A DFA must remember the **last three** symbols — that needs several states.",
                  "The NFA is tiny: loop on the start, then on `a` move through three more states (any, any). Try building the NFA, then Convert to DFA to see the blow-up."] }
    ]

    property string tier: "all"     // "all" | "easy" | "medium" | "hard"
    property int sel: 0             // index into `filtered`
    property int hintsShown: 0
    property bool showSolution: false
    property var result: null       // last grade result, or null
    // A freshly generated random exercise (from FsmViewModel.randomExercise), or null
    // when a bank exercise is selected. When set it becomes the active task; it is not
    // part of the bank, so it is never marked solved.
    property var randomEx: null

    // Solved-exercise memory (titles) + lifetime stats, persisted across sessions.
    Settings {
        id: progress
        category: "practice"
        property string solved: ""
        property int attempts: 0       // total "Check" presses
        property int bestStreak: 0     // longest run of consecutive passing checks
    }
    property int curStreak: 0          // current run (this session), resets on a miss

    function solvedList() { return progress.solved.length ? progress.solved.split("\n") : [] }
    function isSolved(t) { return root.solvedList().indexOf(t) >= 0 }
    function markSolved(t) {
        if (!t || root.isSolved(t)) return
        var l = root.solvedList(); l.push(t); progress.solved = l.join("\n")
    }
    function resetProgress() {
        progress.solved = ""
        progress.attempts = 0
        progress.bestStreak = 0
        root.curStreak = 0
    }

    // Solved / total per tier and overall; depends on progress.solved so the bars
    // refresh the instant an exercise is solved.
    readonly property var stats: {
        var sv = progress.solved           // dependency
        var r = { easy: { t: 0, s: 0 }, medium: { t: 0, s: 0 }, hard: { t: 0, s: 0 }, total: 0, solved: 0 }
        for (var i = 0; i < root.exercises.length; i++) {
            var e = root.exercises[i]
            r[e.level].t++
            if (root.solvedList().indexOf(e.title) >= 0) { r[e.level].s++; r.solved++ }
        }
        r.total = root.exercises.length
        return r
    }

    // Exercises in the current tier, each decorated with a ✓ label when solved.
    // Reads progress.solved so the ✓ marks stay live as you solve them.
    readonly property var filtered: {
        var sv = progress.solved            // dependency: refresh labels on solve
        var out = []
        for (var i = 0; i < root.exercises.length; i++) {
            var e = root.exercises[i]
            if (root.tier !== "all" && e.level !== root.tier) continue
            var s = root.solvedList().indexOf(e.title) >= 0
            out.push({ title: e.title, level: e.level, symbols: e.symbols, prompt: e.prompt,
                       reference: e.reference, hints: e.hints,
                       solved: s, label: (s ? "✓  " : "") + e.title })
        }
        return out
    }
    readonly property var ex: (root.sel >= 0 && root.sel < root.filtered.length)
                              ? root.filtered[root.sel] : null
    // The task actually shown / graded: a generated random one if present, else the
    // selected bank exercise.
    readonly property var activeEx: root.randomEx ? root.randomEx : root.ex

    // Progress within the current tier.
    readonly property int tierSolved: {
        var n = 0
        for (var i = 0; i < root.filtered.length; i++) if (root.filtered[i].solved) n++
        return n
    }

    function setTier(t) {
        root.randomEx = null          // choosing a tier means browsing the bank
        root.tier = t
        root.sel = 0
        root.hintsShown = 0
        root.showSolution = false
        root.result = null
    }
    function selectExercise(i) {
        root.randomEx = null          // picking from the bank leaves random mode
        root.sel = i
        root.hintsShown = 0
        root.showSolution = false
        root.result = null
    }
    // Generate a fresh random exercise at `level` and make it the active task.
    function generateRandom(level) {
        if (!root.ctl) return
        root.randomEx = root.ctl.randomExercise(level)
        root.hintsShown = 0
        root.showSolution = false
        root.result = null
    }
    function grade() {
        root.result = (root.ctl && root.ctl.built && root.activeEx)
                      ? root.ctl.gradeAgainstRegex(root.activeEx.reference) : null
        // Count only decided checks as attempts (ignore "too large"/parse errors).
        if (root.result && root.result.built && root.result.known) {
            progress.attempts += 1
            if (root.passed) {
                root.curStreak += 1
                if (root.curStreak > progress.bestStreak) progress.bestStreak = root.curStreak
                // Only bank exercises are tracked as "solved" (random ones aren't in the bank).
                if (!root.randomEx && root.ex) root.markSolved(root.ex.title)
            } else {
                root.curStreak = 0
            }
        }
    }
    readonly property bool passed: root.result && root.result.built && root.result.known && root.result.equal

    function tierColor(level) {
        return level === "easy" ? "#16a34a" : (level === "medium" ? "#d97706" : "#dc2626")
    }

    component SectionLabel: Label {
        color: Theme.textMuted; font.pixelSize: 11; font.bold: true
    }
    // One labelled progress bar: "<label>  s/t" with a tinted fill.
    component TierBar: RowLayout {
        id: bar
        property string label: ""
        property int solved: 0
        property int total: 0
        property color barColor: Theme.accent
        readonly property real frac: bar.total <= 0 ? 0
                                     : Math.max(0, Math.min(1, bar.solved / bar.total))
        Layout.fillWidth: true
        spacing: 8
        Label {
            text: bar.label; color: Theme.textMuted; font.pixelSize: 11
            Layout.preferredWidth: 72
        }
        Rectangle {
            id: track
            Layout.fillWidth: true
            implicitHeight: 8; radius: 4
            color: Theme.button
            border.color: Theme.panelBorder; border.width: 1
            Rectangle {
                anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
                anchors.margins: 1
                radius: 3
                width: (track.width - 2) * bar.frac
                color: bar.barColor
                Behavior on width { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
            }
        }
        Label {
            text: bar.solved + "/" + bar.total
            color: Theme.textPrimary; font.pixelSize: 11; font.bold: true
            Layout.preferredWidth: 34; horizontalAlignment: Text.AlignRight
        }
    }
    // A small tier-filter toggle button.
    component TierChip: Rectangle {
        id: chip
        property string value: ""
        property string label: ""
        readonly property bool on: root.tier === chip.value
        implicitHeight: 24
        implicitWidth: chipText.implicitWidth + 18
        radius: 12
        color: chip.on ? Theme.accent : Theme.button
        border.color: chip.on ? Theme.accent : Theme.panelBorder
        border.width: 1
        Text {
            id: chipText
            anchors.centerIn: parent
            text: chip.label
            color: chip.on ? "#ffffff" : Theme.textMuted
            font.pixelSize: 11; font.bold: chip.on
        }
        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: root.setTier(chip.value) }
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

        ColumnLayout {
            width: parent.width
            spacing: 10

            Label {
                Layout.fillWidth: true
                text: "Build a machine for the language below in the Build tab, then press Check. "
                      + "Your answer is graded by comparing its language to a reference — exactly, "
                      + "so a near-miss comes back with the shortest word you get wrong. "
                      + "Pick from the bank, or hit Random for an endless supply of fresh tasks."
                wrapMode: Text.WordWrap
                color: Theme.textMuted
                font.pixelSize: 11
            }

            // Progress & stats.
            Frame {
                Layout.fillWidth: true
                background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 6
                    RowLayout {
                        Layout.fillWidth: true
                        SectionLabel { text: "PROGRESS" }
                        Item { Layout.fillWidth: true }
                        Label {
                            text: root.stats.solved + " / " + root.stats.total + " solved"
                            color: "#16a34a"; font.pixelSize: 12; font.bold: true
                        }
                    }
                    TierBar { label: "Easy";   solved: root.stats.easy.s;   total: root.stats.easy.t;   barColor: "#16a34a" }
                    TierBar { label: "Medium"; solved: root.stats.medium.s; total: root.stats.medium.t; barColor: "#d97706" }
                    TierBar { label: "Hard";   solved: root.stats.hard.s;   total: root.stats.hard.t;   barColor: "#dc2626" }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 2
                        spacing: 10
                        Label {
                            text: "Streak " + root.curStreak + (root.curStreak > 0 ? " ✓" : "")
                            color: root.curStreak > 0 ? "#16a34a" : Theme.textMuted
                            font.pixelSize: 11; font.bold: root.curStreak > 0
                        }
                        Label { text: "Best " + progress.bestStreak; color: Theme.textMuted; font.pixelSize: 11 }
                        Label { text: "Attempts " + progress.attempts; color: Theme.textMuted; font.pixelSize: 11 }
                        Item { Layout.fillWidth: true }
                        Label {
                            text: "Reset"
                            color: Theme.textMuted; font.pixelSize: 11; font.underline: resetHover.hovered
                            HoverHandler { id: resetHover }
                            TapHandler { onTapped: root.resetProgress() }
                            ToolTip.visible: resetHover.hovered
                            ToolTip.text: "Clear solved marks, attempts and best streak"
                        }
                    }
                }
            }

            // Tier filter.
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                SectionLabel { text: "TIER" }
                TierChip { value: "all";    label: "All" }
                TierChip { value: "easy";   label: "Easy" }
                TierChip { value: "medium"; label: "Medium" }
                TierChip { value: "hard";   label: "Hard" }
                Item { Layout.fillWidth: true }
                Label {
                    text: root.tierSolved + " / " + root.filtered.length + " solved"
                    color: Theme.textMuted; font.pixelSize: 11; font.bold: true
                }
            }

            // Exercise picker.
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                UiComboBox {
                    id: pick
                    Layout.fillWidth: true
                    model: root.filtered
                    textRole: "label"
                    currentIndex: root.sel
                    onActivated: (i) => root.selectExercise(i)
                }
                Rectangle {
                    visible: !!root.activeEx
                    radius: 4
                    implicitHeight: 20
                    implicitWidth: lvl.implicitWidth + 14
                    color: "transparent"
                    border.color: root.activeEx ? root.tierColor(root.activeEx.level) : Theme.panelBorder
                    border.width: 1
                    Text {
                        id: lvl
                        anchors.centerIn: parent
                        text: root.activeEx ? root.activeEx.level : ""
                        color: root.activeEx ? root.tierColor(root.activeEx.level) : Theme.textMuted
                        font.pixelSize: 11; font.bold: true
                    }
                }
            }

            // Random generator: an endless supply of fresh, auto-graded tasks.
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                SectionLabel { text: "RANDOM" }
                UiButton { text: "Easy";   onClicked: root.generateRandom("easy") }
                UiButton { text: "Medium"; onClicked: root.generateRandom("medium") }
                UiButton { text: "Hard";   onClicked: root.generateRandom("hard") }
                UiButton { text: "Any";    onClicked: root.generateRandom("any") }
                Item { Layout.fillWidth: true }
            }

            // The task.
            Frame {
                Layout.fillWidth: true
                background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 6
                    spacing: 6
                    RowLayout {
                        Layout.fillWidth: true
                        SectionLabel { text: "TASK" }
                        Label {
                            visible: !!root.randomEx
                            text: "🎲 random"
                            color: Theme.accent; font.pixelSize: 11; font.bold: true
                        }
                        Item { Layout.fillWidth: true }
                        Label {
                            visible: !!(root.activeEx && root.activeEx.solved)
                            text: "✓ solved"
                            color: "#16a34a"; font.pixelSize: 11; font.bold: true
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        text: root.activeEx ? root.activeEx.prompt : ""
                        textFormat: Text.MarkdownText
                        wrapMode: Text.WordWrap
                        color: Theme.textPrimary
                        font.pixelSize: 13
                    }
                    Label {
                        Layout.fillWidth: true
                        text: root.activeEx ? ("Alphabet Σ = { " + root.activeEx.symbols + " }") : ""
                        color: Theme.textMuted
                        font.pixelSize: 11
                        font.family: "monospace"
                    }
                    UiButton {
                        text: "Start fresh (set Σ, clear the machine)"
                        enabled: !!root.activeEx
                        onClicked: if (root.win && root.activeEx) root.win.startExercise(root.activeEx.symbols)
                    }
                }
            }

            // Check + verdict.
            UiButton {
                text: "Check my machine"
                highlighted: true
                enabled: root.ctl && root.ctl.built && !!root.activeEx
                onClicked: root.grade()
            }
            Label {
                Layout.fillWidth: true
                visible: !root.ctl || !root.ctl.built
                text: "Build a machine first (give it states and transitions, then Build) to enable checking."
                wrapMode: Text.WordWrap
                color: Theme.textMuted
                font.pixelSize: 11
                font.italic: true
            }

            Frame {
                Layout.fillWidth: true
                visible: root.result !== null
                background: Rectangle {
                    radius: 8
                    readonly property bool ok: root.passed
                    readonly property bool bad: root.result && root.result.built
                                                && root.result.known && !root.result.equal
                    color: ok ? Qt.rgba(0.08, 0.64, 0.29, 0.12)
                                : (bad ? Qt.rgba(0.94, 0.27, 0.27, 0.12) : Theme.panelBg)
                    border.color: ok ? "#16a34a" : (bad ? "#ef4444" : Theme.panelBorder)
                    border.width: 1
                }
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 6
                    spacing: 6
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        Label {
                            text: root.passed ? "✓" : "✗"
                            color: root.passed ? "#16a34a" : "#ef4444"
                            font.pixelSize: 18; font.bold: true
                            visible: root.result && (root.passed || (root.result.known && root.result.built))
                        }
                        Label {
                            Layout.fillWidth: true
                            text: {
                                if (!root.result) return ""
                                if (root.result.referenceError !== undefined)
                                    return "Couldn’t load this exercise’s reference (" + root.result.referenceError + ")."
                                if (!root.result.built) return "Build a machine first."
                                if (!root.result.known) return "Your machine is too large to grade here."
                                return root.passed
                                       ? "Correct! Your machine accepts exactly this language."
                                       : "Not yet — here’s a word you get wrong:"
                            }
                            wrapMode: Text.WordWrap
                            color: Theme.textPrimary
                            font.pixelSize: 13; font.bold: true
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: root.result && root.result.hasCounterexample && !root.passed
                        spacing: 2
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
                                     ? "Your machine accepts it, but the target language does not — you’re accepting too much."
                                     : "The target language contains it, but your machine rejects it — you’re missing some words.")
                                  : ""
                            wrapMode: Text.WordWrap
                            color: Theme.textMuted
                            font.pixelSize: 11
                        }
                    }
                }
            }

            // Hints + solution.
            Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.panelBorder; Layout.topMargin: 4 }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                UiButton {
                    text: root.activeEx && root.hintsShown < root.activeEx.hints.length ? "Show a hint" : "No more hints"
                    enabled: root.activeEx && root.hintsShown < root.activeEx.hints.length
                    onClicked: root.hintsShown = Math.min(root.hintsShown + 1, root.activeEx.hints.length)
                }
                UiButton {
                    text: root.showSolution ? "Hide solution" : "Show a solution"
                    enabled: !!root.activeEx
                    onClicked: root.showSolution = !root.showSolution
                }
            }
            Repeater {
                model: root.hintsShown
                delegate: Label {
                    required property int index
                    Layout.fillWidth: true
                    text: "💡 " + (root.activeEx ? root.activeEx.hints[index] : "")
                    textFormat: Text.MarkdownText
                    wrapMode: Text.WordWrap
                    color: Theme.textMuted
                    font.pixelSize: 12
                }
            }
            Label {
                Layout.fillWidth: true
                visible: root.showSolution && !!root.activeEx
                text: root.activeEx ? ("One reference solution (as a regular expression — paste into the Regex "
                       + "field and press → NFA to see a machine):\n\n`" + root.activeEx.reference + "`") : ""
                textFormat: Text.MarkdownText
                wrapMode: Text.WrapAnywhere
                color: Theme.textPrimary
                font.pixelSize: 12
            }

            Item { Layout.fillHeight: true; implicitHeight: 4 }
        }
    }
}
