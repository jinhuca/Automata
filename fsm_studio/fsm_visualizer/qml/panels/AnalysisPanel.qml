pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FsmStudio
import UiKit

// Docked content for the FSM Visualizer's "Analysis" tab: a read-only report of
// language properties of the built machine (empty / finite / universal, DFA
// totality & minimality, and shortest accepted / rejected words). It answers
// "questions about the language" rather than editing it. The report is pulled
// from ctl.analysis only while this tab is `active`, so the (potentially heavier)
// computation is skipped when the tab is hidden.
Item {
    id: root
    property var ctl         // FsmViewModel
    property bool active: false

    // Pulled only when the tab is active + a machine is built (lazy: when inactive
    // the condition short-circuits and ctl.analysis is never read).
    readonly property var a: (root.active && root.ctl && root.ctl.built) ? root.ctl.analysis : null

    // Language sample (accepted / rejected words). Depends on ctl.analysis so it
    // re-runs when the machine is rebuilt; lazy on `active` like `a` above. The
    // reach — maximum word length and how many words per list — is user-adjustable
    // below; changing either re-runs enumerateLanguage through the binding.
    property int explCount: 24
    property int explLen: 14
    readonly property var expl: (root.active && root.ctl && root.ctl.built)
        ? (root.ctl.analysis, root.ctl.enumerateLanguage(root.explCount, root.explLen))
        : null

    // Pumping-lemma demonstration; same lazy/reactive pattern as `expl`.
    readonly property var pump: (root.active && root.ctl && root.ctl.built)
        ? (root.ctl.analysis, root.ctl.pumpingAnalysis(4))
        : null
    property int pumpI: 2

    // Load a sampled word into the run transport (ε → the empty word).
    function pickWord(w) {
        if (root.ctl) root.ctl.loadWord(w === "ε" ? "" : w)
    }
    // A symbol array as a display string ("ε" when empty).
    function arr(a) { return (a && a.length) ? a.join(" ") : "ε" }
    // Build x yⁱ z from the decomposition and load it into the run transport.
    function loadPumped(i) {
        if (!root.pump || !root.pump.found || !root.ctl) return
        var w = root.pump.x.slice()
        for (var t = 0; t < i; t++) w = w.concat(root.pump.y)
        w = w.concat(root.pump.z)
        root.ctl.loadWord(w.join(" "))
    }

    function yesNo(b) { return b ? "Yes" : "No" }
    function wordText(list, has) {
        if (!has) return "—"
        return (list && list.length) ? list.join(" ") : "ε  (empty word)"
    }

    // A label : value row.
    component PropRow: RowLayout {
        property string label: ""
        property string value: ""
        property color valueColor: Theme.textPrimary
        Layout.fillWidth: true
        spacing: 8
        Label { text: label; color: Theme.textMuted; font.pixelSize: 12; Layout.preferredWidth: 150 }
        Label {
            text: value; color: valueColor; font.pixelSize: 12
            Layout.fillWidth: true; wrapMode: Text.WordWrap; font.bold: true
        }
    }
    component SectionLabel: Label {
        color: Theme.textMuted; font.pixelSize: 11; font.bold: true; Layout.topMargin: 8
    }
    // A clickable sampled word; `accepted` tints it green, otherwise red.
    component WordChip: Rectangle {
        id: chip
        property string word: ""
        property bool accepted: true
        implicitHeight: 22
        implicitWidth: chipText.implicitWidth + 16
        radius: 11
        color: chip.accepted ? Qt.rgba(0.08, 0.64, 0.29, 0.14) : Qt.rgba(0.94, 0.27, 0.27, 0.12)
        border.width: 1
        border.color: chip.accepted ? "#16a34a" : "#ef4444"
        Text {
            id: chipText
            anchors.centerIn: parent
            text: chip.word
            color: Theme.textPrimary
            font.family: "monospace"; font.pixelSize: 12
        }
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: root.pickWord(chip.word)
            ToolTip.visible: containsMouse
            ToolTip.text: "Load as the run word"
            hoverEnabled: true
        }
    }
    // A "+ more" pill shown when a list is truncated.
    component MoreChip: Label {
        text: "+ more…"
        color: Theme.textMuted; font.pixelSize: 11; font.italic: true
        leftPadding: 6; topPadding: 3
    }

    Label {
        anchors.fill: parent
        anchors.margins: 16
        visible: !root.a
        text: "Build a machine to see its language properties here — whether the language is "
              + "empty, finite or infinite, whether it accepts everything, and the shortest "
              + "accepted and rejected words."
        wrapMode: Text.WordWrap
        color: Theme.textMuted
        font.pixelSize: 13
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
        visible: !!root.a

        ColumnLayout {
            width: parent.width
            spacing: 4

            SectionLabel { text: "MACHINE"; Layout.topMargin: 0 }
            PropRow { label: "Type"; value: root.a ? (root.a.deterministic ? "DFA" : "NFA") : "" }
            PropRow { label: "States"
                value: root.a ? (root.a.stateCount + "  (" + root.a.reachableCount + " reachable)") : "" }
            PropRow { label: "Symbols (Σ)"; value: root.a ? ("" + root.a.symbolCount) : "" }
            PropRow { label: "Transitions"; value: root.a ? ("" + root.a.transitionCount) : "" }
            PropRow { label: "Accepting states"; value: root.a ? ("" + root.a.acceptCount) : "" }

            SectionLabel { text: "LANGUAGE" }
            PropRow {
                label: "Empty"
                value: root.a ? root.yesNo(root.a.empty) : ""
                valueColor: root.a && root.a.empty ? "#ef4444" : Theme.textPrimary
            }
            PropRow {
                label: "Size"
                value: root.a ? (root.a.empty ? "—" : (root.a.finite ? "Finite" : "Infinite")) : ""
            }
            PropRow {
                label: "Accepts everything (Σ*)"
                value: root.a ? (root.a.universalKnown ? root.yesNo(root.a.universal) : "unknown (too large)") : ""
            }

            SectionLabel { text: "DFA PROPERTIES"; visible: root.a && root.a.deterministic }
            PropRow {
                visible: root.a && root.a.deterministic
                label: "Total (complete)"; value: root.a ? root.yesNo(root.a.total) : ""
            }
            PropRow {
                visible: root.a && root.a.deterministic
                label: "Minimal"; value: root.a ? root.yesNo(root.a.minimal) : ""
            }

            SectionLabel { text: "WITNESS WORDS" }
            PropRow {
                label: "Shortest accepted"
                value: root.a ? root.wordText(root.a.shortestAccepted, root.a.hasShortestAccepted) : ""
                valueColor: "#16a34a"
            }
            PropRow {
                label: "Shortest rejected"
                value: root.a
                       ? (root.a.hasShortestRejected
                          ? root.wordText(root.a.shortestRejected, true)
                          : (root.a.universalKnown && root.a.universal ? "— (accepts everything)" : "unknown"))
                       : ""
                valueColor: "#ef4444"
            }

            SectionLabel { text: "LANGUAGE EXPLORER" }
            Label {
                Layout.fillWidth: true
                text: "A sample of the language, shortest first. Click a word to load it into the "
                      + "run transport and trace it on the canvas."
                wrapMode: Text.WordWrap; color: Theme.textMuted; font.pixelSize: 11
            }

            // How far to look: the maximum word length to walk to, and how many words
            // to list per group. Raising these widens the search (bounded internally).
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 2
                spacing: 8
                Label { text: "Up to length"; color: Theme.textMuted; font.pixelSize: 12 }
                SpinBox {
                    from: 1; to: 24; value: root.explLen
                    onValueModified: root.explLen = value
                    ToolTip.visible: hovered
                    ToolTip.text: "Longest word the explorer walks to"
                }
                Label { text: "Max words"; color: Theme.textMuted; font.pixelSize: 12; Layout.leftMargin: 4 }
                SpinBox {
                    from: 4; to: 200; stepSize: 4; value: root.explCount
                    onValueModified: root.explCount = value
                    ToolTip.visible: hovered
                    ToolTip.text: "Most words shown in each list"
                }
                Item { Layout.fillWidth: true }
            }

            Label {
                Layout.topMargin: 4
                text: root.expl
                      ? ("In the language" + (root.expl.moreAccepted ? "  (first " + root.explCount + ")" : ""))
                      : ""
                color: "#16a34a"; font.pixelSize: 11; font.bold: true
            }
            Flow {
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: root.expl ? root.expl.accepted : []
                    delegate: WordChip {
                        required property var modelData
                        word: modelData; accepted: true
                    }
                }
                MoreChip { visible: root.expl && root.expl.moreAccepted }
                Label {
                    visible: root.expl && root.expl.accepted.length === 0
                    text: "— none (empty language)"
                    color: Theme.textMuted; font.pixelSize: 12; font.italic: true
                }
            }

            Label {
                Layout.topMargin: 6
                text: root.expl
                      ? ("Not in the language" + (root.expl.moreRejected ? "  (first " + root.explCount + ")" : ""))
                      : ""
                color: "#ef4444"; font.pixelSize: 11; font.bold: true
            }
            Flow {
                Layout.fillWidth: true
                spacing: 6
                Repeater {
                    model: root.expl ? root.expl.rejected : []
                    delegate: WordChip {
                        required property var modelData
                        word: modelData; accepted: false
                    }
                }
                MoreChip { visible: root.expl && root.expl.moreRejected }
                Label {
                    visible: root.expl && root.expl.rejected.length === 0
                    text: "— none (accepts everything)"
                    color: Theme.textMuted; font.pixelSize: 12; font.italic: true
                }
            }

            Label {
                Layout.fillWidth: true; Layout.topMargin: 4
                visible: root.expl && root.expl.boundHit
                text: "Search bounded at length " + root.explLen + " — longer words are not shown."
                wrapMode: Text.WordWrap; color: Theme.textMuted; font.pixelSize: 10; font.italic: true
            }

            SectionLabel { text: "PUMPING LEMMA" }
            Label {
                Layout.fillWidth: true
                text: "Because this is a finite automaton, its language is regular and the pumping "
                      + "lemma holds. With pumping length **p = " + (root.pump ? root.pump.pumpingLength : 0)
                      + "**, any accepted word of length ≥ p splits as **x·y·z** (|xy| ≤ p, |y| ≥ 1) "
                      + "where **y** is a loop — so **x yⁱ z** stays in the language for every i."
                textFormat: Text.MarkdownText
                wrapMode: Text.WordWrap; color: Theme.textMuted; font.pixelSize: 11
            }

            // Not pumpable (empty / finite language): just the explanation.
            Label {
                Layout.fillWidth: true
                visible: root.pump && !root.pump.found
                text: root.pump ? root.pump.note : ""
                wrapMode: Text.WordWrap; color: Theme.textMuted; font.pixelSize: 12; font.italic: true
            }

            // The decomposition x·y·z, y highlighted as the loop.
            Flow {
                Layout.fillWidth: true
                visible: root.pump && root.pump.found
                spacing: 6
                Label { text: "w ="; color: Theme.textMuted; font.pixelSize: 13 }
                Label {
                    text: root.pump ? root.arr(root.pump.x) : ""
                    color: Theme.textPrimary; font.family: "monospace"; font.pixelSize: 13
                }
                Label {
                    text: root.pump ? ("( " + root.arr(root.pump.y) + " )↺") : ""
                    color: Theme.accent; font.family: "monospace"; font.pixelSize: 13; font.bold: true
                }
                Label {
                    text: root.pump ? root.arr(root.pump.z) : ""
                    color: Theme.textPrimary; font.family: "monospace"; font.pixelSize: 13
                }
            }

            // Pumped samples x yⁱ z — click to load and trace. All are accepted.
            Flow {
                Layout.fillWidth: true
                visible: root.pump && root.pump.found
                spacing: 6
                Repeater {
                    model: root.pump && root.pump.found ? root.pump.samples : []
                    delegate: WordChip {
                        required property var modelData
                        word: "i=" + modelData.i + ": " + modelData.text
                        accepted: modelData.accepted
                    }
                }
            }

            // Pump to an arbitrary i and load it.
            RowLayout {
                Layout.fillWidth: true
                visible: root.pump && root.pump.found
                spacing: 8
                Label { text: "Pump i ="; color: Theme.textMuted; font.pixelSize: 12 }
                SpinBox {
                    from: 0; to: 50; value: root.pumpI
                    onValueModified: root.pumpI = value
                }
                UiButton { text: "Load x yⁱ z"; onClicked: root.loadPumped(root.pumpI) }
                Item { Layout.fillWidth: true }
            }

            Item { Layout.fillHeight: true }
        }
    }
}
