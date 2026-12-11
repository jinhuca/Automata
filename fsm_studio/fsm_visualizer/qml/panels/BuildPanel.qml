pragma ComponentBehavior: Bound

import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FsmStudio
import UiKit

// The Build tab: the FSM definition form — regex / grammar entry, the Σ / S / δ / s₀ / F
// editors, the transform actions (NFA→DFA, minimize, learn) and the display aliases.
// Extracted from VisualizerWindow for readability. `win` is the owning window (the
// build actions and the regex/grammar error state live there), `ctl` is the
// FsmViewModel, `graph` is the 2D canvas, `focusSink` is the window's focus target.
ColumnLayout {
    id: buildPanel
    property var win
    property var ctl
    property var graph
    property Item focusSink

    // The definition form is the source of truth for the machine text; the window's
    // build / load / save / clear logic reads and writes these through the instance.
    property alias symbolsText: symbolsField.text
    property alias statesText: statesField.text
    property alias transitionsText: transitionsArea.text
    property alias initialText: initialField.text
    property alias acceptText: acceptField.text
    property alias actionsText: actionsArea.text
    property alias strict: strictToggle.checked
    property alias regexText: regexField.text
    property alias grammarText: grammarField.text
    property alias buildScroll: defScroll   // for the window's scroll-to-bottom helpers

    // Regex ≟ regex: last { known, equal, counterexample, acceptedByThis } | { error }
    // from comparing the two regex fields, or null when not yet run / inputs changed.
    property var regexEqResult: null
    function compareRegexes() {
        buildPanel.regexEqResult = buildPanel.ctl
            ? buildPanel.ctl.regexEquivalence(regexField.text, regex2Field.text)
            : null
    }

    // Per-section heights of the Build-pane editors — drag-resizable via the grips
    // below each box (HeightGrip) and persisted so a layout you like survives restarts.
    Settings {
        id: buildLayout
        category: "buildPane"
        property int regexH: 38
        property int grammarH: 92
        property int symbolsH: 96
        property int statesH: 96
        property int transitionsH: 150
        property int actionsH: 90
        property int aliasSymbolH: 70
        property int aliasStateH: 70
        property int aliasEdgeH: 70
    }

    // A slim horizontal drag handle under a resizable editor; reports the drag in the
    // form column's own coordinates (`space`) so it stays correct at any zoom level.
    component HeightGrip: Item {
        id: grip
        signal dragged(real dy)
        property Item space
        Layout.fillWidth: true
        Layout.preferredHeight: 12
        Rectangle {
            anchors.centerIn: parent
            width: 44; height: 3; radius: 1.5
            color: gripMa.pressed ? "#2563eb" : (gripMa.containsMouse ? "#cbd5e1" : Theme.panelBorder)
        }
        MouseArea {
            id: gripMa
            anchors.fill: parent
            anchors.margins: -3
            hoverEnabled: true
            cursorShape: Qt.SizeVerCursor
            property real lastY: 0
            onPressed: function (m) { gripMa.lastY = grip.mapToItem(grip.space, m.x, m.y).y }
            onPositionChanged: function (m) {
                if (!gripMa.pressed) return
                var y = grip.mapToItem(grip.space, m.x, m.y).y
                grip.dragged(y - gripMa.lastY)
                gripMa.lastY = y
            }
        }
    }

    spacing: 8

    ScrollView {
        id: defScroll
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        contentWidth: availableWidth
        // Reserve space for the vertical scrollbar so it sits beside the
        // form instead of overlaying the panes' right edge.
        ScrollBar.vertical.policy: ScrollBar.AsNeeded
        rightPadding: ScrollBar.vertical.visible ? ScrollBar.vertical.width + 4 : 0
        Item {
            id: defContent
            width: defScroll.availableWidth
            implicitHeight: fieldsCol.implicitHeight

            // Clicking an empty area of the form (a label or gap) drops
            // text focus so a box no longer traps the wheel after you've
            // edited it. The text boxes sit on top and consume their own
            // clicks, so only empty-area clicks reach this MouseArea;
            // accepted=false leaves drag-to-flick on the pane intact.
            MouseArea {
                anchors.fill: parent
                onPressed: function (m) { focusSink.forceActiveFocus(); m.accepted = false }
            }

            ColumnLayout {
                id: fieldsCol
                anchors { left: parent.left; right: parent.right; top: parent.top }
                spacing: 10

                // Generate an ε-NFA from a regular expression (Thompson's
                // construction). Single-character symbols; operators | * + ? ( )
                // and ε. Fills the form below and narrates the build in Steps.
                Label { text: "Regular expression  (→ NFA, Thompson)"; color: Theme.textMuted; font.pixelSize: 12 }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Frame {
                        Layout.fillWidth: true
                        Layout.preferredHeight: buildLayout.regexH
                        background: Rectangle {
                            color: Theme.panelBg; radius: 6
                            border.color: win.regexError.length ? "#ef4444" : Theme.panelBorder
                        }
                        TextField {
                            id: regexField
                            anchors.fill: parent
                            anchors.margins: 2
                            background: null
                            color: Theme.textPrimary
                            verticalAlignment: TextInput.AlignVCenter
                            placeholderText: "e.g. (a|b)*abb"
                            selectByMouse: true
                            onAccepted: win.buildFromRegex()
                            onTextChanged: { if (win.regexError.length) win.regexError = ""; buildPanel.regexEqResult = null }
                        }
                    }
                    UiButton { text: "→ NFA"; Layout.alignment: Qt.AlignTop; onClicked: win.buildFromRegex() }
                }
                HeightGrip { space: fieldsCol; onDragged: function (dy) { buildLayout.regexH = Math.max(34, Math.min(300, buildLayout.regexH + dy)) } }
                Label {
                    Layout.fillWidth: true
                    visible: win.regexError.length > 0
                    text: "Regex error: " + win.regexError
                    color: "#ef4444"; font.pixelSize: 11
                    wrapMode: Text.WordWrap
                }

                // Regex ≟ regex: is the regex above equivalent to another one?
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Label { text: "≟"; color: Theme.textMuted; font.pixelSize: 14; Layout.preferredWidth: 12 }
                    Frame {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 34
                        background: Rectangle { color: Theme.panelBg; radius: 6; border.color: Theme.panelBorder }
                        TextField {
                            id: regex2Field
                            anchors.fill: parent; anchors.margins: 2
                            background: null
                            color: Theme.textPrimary
                            verticalAlignment: TextInput.AlignVCenter
                            placeholderText: "another regex to compare"
                            selectByMouse: true
                            onAccepted: buildPanel.compareRegexes()
                            onTextChanged: buildPanel.regexEqResult = null
                        }
                    }
                    UiButton {
                        text: "Compare"
                        enabled: regexField.text.length > 0 && regex2Field.text.length > 0
                        onClicked: buildPanel.compareRegexes()
                    }
                }
                Label {
                    Layout.fillWidth: true
                    visible: buildPanel.regexEqResult !== null
                    wrapMode: Text.WordWrap
                    font.pixelSize: 11
                    textFormat: Text.StyledText
                    text: {
                        var r = buildPanel.regexEqResult
                        if (!r) return ""
                        if (r.error !== undefined)
                            return "<font color='#ef4444'>Regex error (" + r.error + ").</font>"
                        if (!r.known)
                            return "<font color='#d9920a'>Couldn’t decide within the search cap.</font>"
                        if (r.equal)
                            return "<font color='#16a34a'>✓ Equivalent — both regexes denote the same language.</font>"
                        var w = ("" + r.counterexample).length ? ("“" + r.counterexample + "”") : "ε"
                        return "<font color='#ef4444'>✗ Not equivalent.</font> " + w
                               + " is matched by the <b>" + (r.acceptedByThis ? "left (above)" : "right")
                               + "</b> regex only."
                    }
                }
                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.panelBorder }

                // Right-linear grammar ⇄ NFA. "→ NFA" builds the machine from the
                // grammar (nonterminal per state); "FSM →" derives a grammar from the
                // current machine. Completes the automata ⇄ regex ⇄ grammar trio.
                Label { text: "Right-linear grammar  (⇄ NFA)"; color: Theme.textMuted; font.pixelSize: 12 }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 6
                    Frame {
                        Layout.fillWidth: true
                        Layout.preferredHeight: buildLayout.grammarH
                        background: Rectangle {
                            color: Theme.panelBg; radius: 6
                            border.color: win.grammarError.length ? "#ef4444" : Theme.panelBorder
                        }
                        ScrollView {
                            anchors.fill: parent
                            anchors.margins: 2
                            clip: true
                            TextArea {
                                id: grammarField
                                WheelHandler { enabled: !grammarField.activeFocus; onWheel: function (ev) { win.scrollBuildPane(ev.angleDelta.y) } }
                                background: null
                                color: Theme.textPrimary
                                wrapMode: TextEdit.NoWrap
                                font.family: "Consolas"
                                placeholderText: "S → a S | b A | ε\nA → b A | a S     (→ or -> ; | separates choices)"
                                onTextChanged: if (win.grammarError.length) win.grammarError = ""
                            }
                        }
                    }
                    ColumnLayout {
                        spacing: 6
                        UiButton {
                            id: grammarToNfaBtn
                            text: "→ NFA"
                            onClicked: win.buildFromGrammar()
                            ToolTip.visible: grammarToNfaBtn.hovered
                            ToolTip.text: "Build an ε-NFA from this right-linear grammar"
                        }
                        UiButton {
                            id: toGrammarBtn
                            text: "FSM →"
                            enabled: ctl.built
                            onClicked: win.toGrammar()
                            ToolTip.visible: toGrammarBtn.hovered
                            ToolTip.text: "Derive a right-linear grammar from the current machine"
                        }
                    }
                }
                HeightGrip { space: fieldsCol; onDragged: function (dy) { buildLayout.grammarH = Math.max(48, Math.min(900, buildLayout.grammarH + dy)) } }
                Label {
                    Layout.fillWidth: true
                    visible: win.grammarError.length > 0
                    text: "Grammar error: " + win.grammarError
                    color: "#ef4444"; font.pixelSize: 11
                    wrapMode: Text.WordWrap
                }
                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.panelBorder }

                Label { text: "Symbols  (Σ, comma- or newline-separated)"; color: Theme.textMuted; font.pixelSize: 12 }
                Frame {
                    Layout.fillWidth: true
                    Layout.preferredHeight: buildLayout.symbolsH
                    background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                    ScrollView {
                        anchors.fill: parent
                        clip: true
                        TextArea {
                            id: symbolsField
                            WheelHandler { enabled: !symbolsField.activeFocus; onWheel: function (ev) { win.scrollBuildPane(ev.angleDelta.y) } }
                            color: Theme.textPrimary
                            wrapMode: TextEdit.Wrap
                            text: ctl.savedSymbols
                            placeholderText: "e.g. 0, 1  (or one per line)"
                            onTextChanged: win.markModified()
                        }
                    }
                }
                HeightGrip { space: fieldsCol; onDragged: function (dy) { buildLayout.symbolsH = Math.max(40, Math.min(700, buildLayout.symbolsH + dy)) } }

                Label { text: "States  (S, comma- or newline-separated)"; color: Theme.textMuted; font.pixelSize: 12 }
                Frame {
                    Layout.fillWidth: true
                    Layout.preferredHeight: buildLayout.statesH
                    background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                    ScrollView {
                        anchors.fill: parent
                        clip: true
                        TextArea {
                            id: statesField
                            WheelHandler { enabled: !statesField.activeFocus; onWheel: function (ev) { win.scrollBuildPane(ev.angleDelta.y) } }
                            color: Theme.textPrimary
                            wrapMode: TextEdit.Wrap
                            text: ctl.savedStates
                            placeholderText: "e.g. even, odd  (or one per line)"
                            onTextChanged: win.markModified()
                        }
                    }
                }
                HeightGrip { space: fieldsCol; onDragged: function (dy) { buildLayout.statesH = Math.max(40, Math.min(700, buildLayout.statesH + dy)) } }

                Label {
                    text: "Transitions  (δ: from, symbol, to — one per line; repeat (from, symbol) for NFA; use ε / eps for empty-string moves)"
                    color: Theme.textMuted; font.pixelSize: 12
                    Layout.fillWidth: true; wrapMode: Text.WordWrap
                }
                Frame {
                    Layout.fillWidth: true
                    Layout.preferredHeight: buildLayout.transitionsH
                    background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                    ScrollView {
                        anchors.fill: parent
                        clip: true
                        TextArea {
                            id: transitionsArea
                            WheelHandler { enabled: !transitionsArea.activeFocus; onWheel: function (ev) { win.scrollBuildPane(ev.angleDelta.y) } }
                            color: Theme.textPrimary
                            wrapMode: TextEdit.NoWrap
                            text: ctl.savedTransitions
                            onTextChanged: win.markModified()
                            // Underline the lines the last build flagged (red = error, amber = warning).
                            LineHighlighter {
                                textDocument: transitionsArea.textDocument
                                errorLines: ctl.transitionErrorLines
                                warningLines: ctl.transitionWarningLines
                            }
                            // Hover a flagged line to read its message(s).
                            HoverHandler {
                                id: txHover
                                onPointChanged: win.updateDiagTip(transitionsArea, txDiagTip, point.position, hovered, "transitions")
                                onHoveredChanged: if (!hovered) txDiagTip.visible = false
                            }
                            ToolTip {
                                id: txDiagTip
                                property int diagLine: -1
                                padding: 8
                                contentItem: Text {
                                    text: txDiagTip.text; color: "#f1f5f9"
                                    font.pixelSize: 12; wrapMode: Text.WordWrap
                                    width: Math.min(implicitWidth, 360)
                                }
                                background: Rectangle { color: "#1f2937"; border.color: "#b91c1c"; radius: 4 }
                            }
                        }
                    }
                }

                HeightGrip { space: fieldsCol; onDragged: function (dy) { buildLayout.transitionsH = Math.max(60, Math.min(1400, buildLayout.transitionsH + dy)) } }

                Label { text: "Initial state  (s₀)"; color: Theme.textMuted; font.pixelSize: 12 }
                Frame {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 60
                    background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                    ScrollView {
                        anchors.fill: parent
                        clip: true
                        TextArea {
                            id: initialField
                            WheelHandler { enabled: !initialField.activeFocus; onWheel: function (ev) { win.scrollBuildPane(ev.angleDelta.y) } }
                            color: Theme.textPrimary
                            wrapMode: TextEdit.Wrap
                            text: ctl.savedInitial
                            placeholderText: "e.g. even"
                            onTextChanged: win.markModified()
                        }
                    }
                }

                Label { text: "Final / accept states  (F, comma-separated)"; color: Theme.textMuted; font.pixelSize: 12 }
                Frame {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 60
                    background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                    ScrollView {
                        anchors.fill: parent
                        clip: true
                        TextArea {
                            id: acceptField
                            WheelHandler { enabled: !acceptField.activeFocus; onWheel: function (ev) { win.scrollBuildPane(ev.angleDelta.y) } }
                            color: Theme.textPrimary
                            wrapMode: TextEdit.Wrap
                            text: ctl.savedAccept
                            placeholderText: "e.g. even  (or one per line)"
                            onTextChanged: win.markModified()
                        }
                    }
                }

                Label { text: "State actions  (state : entry : exit — one per line)"; color: Theme.textMuted; font.pixelSize: 12 }
                Frame {
                    Layout.fillWidth: true
                    Layout.preferredHeight: buildLayout.actionsH
                    background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                    ScrollView {
                        anchors.fill: parent
                        clip: true
                        TextArea {
                            id: actionsArea
                            WheelHandler { enabled: !actionsArea.activeFocus; onWheel: function (ev) { win.scrollBuildPane(ev.angleDelta.y) } }
                            color: Theme.textPrimary
                            wrapMode: TextEdit.NoWrap
                            text: ctl.savedActions
                            placeholderText: "e.g. odd : parity = 1 :\n     even :  : reset counter"
                            onTextChanged: win.markModified()
                            // Underline the lines the last build flagged (red = error, amber = warning).
                            LineHighlighter {
                                textDocument: actionsArea.textDocument
                                errorLines: ctl.actionErrorLines
                                warningLines: ctl.actionWarningLines
                            }
                            // Hover a flagged line to read its message(s).
                            HoverHandler {
                                id: actHover
                                onPointChanged: win.updateDiagTip(actionsArea, actDiagTip, point.position, hovered, "actions")
                                onHoveredChanged: if (!hovered) actDiagTip.visible = false
                            }
                            ToolTip {
                                id: actDiagTip
                                property int diagLine: -1
                                padding: 8
                                contentItem: Text {
                                    text: actDiagTip.text; color: "#f1f5f9"
                                    font.pixelSize: 12; wrapMode: Text.WordWrap
                                    width: Math.min(implicitWidth, 360)
                                }
                                background: Rectangle { color: "#1f2937"; border.color: "#b91c1c"; radius: 4 }
                            }
                        }
                    }
                }

                HeightGrip { space: fieldsCol; onDragged: function (dy) { buildLayout.actionsH = Math.max(40, Math.min(800, buildLayout.actionsH + dy)) } }

                // (The Run word editor moved to the Log tab — see LogPanel's
                //  "Run word" field — so the input, Steps, trace and transport sit together.)

                // ── Display aliases (UI-only; NOT part of the definition). Shown on
                //    the canvas in place of the full name/symbol and keyed under the
                //    legend. Edits apply on focus-out; also editable inline on the
                //    canvas panes. Set visually apart from the definition fields
                //    above: a divider + accent heading, and an accent-tinted border
                //    on the fields. Ordered Symbol · State · Transition to match the
                //    definition fields' Symbols · States · Transitions order.
                Rectangle { Layout.fillWidth: true; Layout.topMargin: 6; implicitHeight: 1; color: Theme.panelBorder }
                Label {
                    text: "Display abbreviations  ·  canvas only"
                    color: Theme.accent; font.pixelSize: 12; font.bold: true
                    Layout.fillWidth: true
                }

                Label { text: "Symbol abbreviations  (symbol = alias — one per line)"; color: Theme.textMuted; font.pixelSize: 12 }
                Frame {
                    Layout.fillWidth: true
                    Layout.preferredHeight: buildLayout.aliasSymbolH
                    background: Rectangle { color: Theme.panelBg; border.color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.45); radius: 6 }
                    ScrollView {
                        anchors.fill: parent
                        clip: true
                        TextArea {
                            id: symbolAbbrevArea
                            WheelHandler { enabled: !symbolAbbrevArea.activeFocus; onWheel: function (ev) { win.scrollBuildPane(ev.angleDelta.y) } }
                            color: Theme.textPrimary
                            wrapMode: TextEdit.NoWrap
                            text: graph.symbolAbbrevText()
                            placeholderText: "e.g. temperature OK = tOK"
                            // Commit on focus-out; re-sync (sorted/validated) after.
                            onActiveFocusChanged: if (!activeFocus) {
                                                      var w = graph.applySymbolAbbrevText(text)
                                                      text = graph.symbolAbbrevText()
                                                      for (var i = 0; i < w.length; i++) ctl.logMessage("[abbrev] " + w[i])
                                                  }
                            // Reflect inline/canvas edits when not being typed into.
                            Connections { target: graph; function onRevChanged() { if (!symbolAbbrevArea.activeFocus) symbolAbbrevArea.text = graph.symbolAbbrevText() } }
                        }
                    }
                }
                HeightGrip { space: fieldsCol; onDragged: function (dy) { buildLayout.aliasSymbolH = Math.max(40, Math.min(700, buildLayout.aliasSymbolH + dy)) } }

                Label { text: "State abbreviations  (full name = alias — one per line)"; color: Theme.textMuted; font.pixelSize: 12 }
                Frame {
                    Layout.fillWidth: true
                    Layout.preferredHeight: buildLayout.aliasStateH
                    background: Rectangle { color: Theme.panelBg; border.color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.45); radius: 6 }
                    ScrollView {
                        anchors.fill: parent
                        clip: true
                        TextArea {
                            id: stateAbbrevArea
                            WheelHandler { enabled: !stateAbbrevArea.activeFocus; onWheel: function (ev) { win.scrollBuildPane(ev.angleDelta.y) } }
                            color: Theme.textPrimary
                            wrapMode: TextEdit.NoWrap
                            text: graph.stateAbbrevText()
                            placeholderText: "e.g. Ablation Completion = AC"
                            onActiveFocusChanged: if (!activeFocus) {
                                                      var w = graph.applyStateAbbrevText(text)
                                                      text = graph.stateAbbrevText()
                                                      for (var i = 0; i < w.length; i++) ctl.logMessage("[abbrev] " + w[i])
                                                  }
                            Connections { target: graph; function onRevChanged() { if (!stateAbbrevArea.activeFocus) stateAbbrevArea.text = graph.stateAbbrevText() } }
                        }
                    }
                }
                HeightGrip { space: fieldsCol; onDragged: function (dy) { buildLayout.aliasStateH = Math.max(40, Math.min(700, buildLayout.aliasStateH + dy)) } }

                Label { text: "Transition abbreviations  (from, symbol, to = alias — overrides the symbol on just that edge)"; color: Theme.textMuted; font.pixelSize: 12; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                Frame {
                    Layout.fillWidth: true
                    Layout.preferredHeight: buildLayout.aliasEdgeH
                    background: Rectangle { color: Theme.panelBg; border.color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.45); radius: 6 }
                    ScrollView {
                        anchors.fill: parent
                        clip: true
                        TextArea {
                            id: edgeAbbrevArea
                            WheelHandler { enabled: !edgeAbbrevArea.activeFocus; onWheel: function (ev) { win.scrollBuildPane(ev.angleDelta.y) } }
                            color: Theme.textPrimary
                            wrapMode: TextEdit.NoWrap
                            text: graph.edgeAbbrevText()
                            placeholderText: "e.g. Idle, Prepare, Priming = t1"
                            onActiveFocusChanged: if (!activeFocus) {
                                                      var w = graph.applyEdgeAbbrevText(text)
                                                      text = graph.edgeAbbrevText()
                                                      for (var i = 0; i < w.length; i++) ctl.logMessage("[abbrev] " + w[i])
                                                  }
                            Connections { target: graph; function onRevChanged() { if (!edgeAbbrevArea.activeFocus) edgeAbbrevArea.text = graph.edgeAbbrevText() } }
                        }
                    }
                }
                HeightGrip { space: fieldsCol; onDragged: function (dy) { buildLayout.aliasEdgeH = Math.max(40, Math.min(700, buildLayout.aliasEdgeH + dy)) } }

                Frame {
                    Layout.fillWidth: true
                    visible: ctl.error.length > 0
                    background: Rectangle { color: "#fef2f2"; border.color: "#b91c1c"; radius: 6 }
                    Label {
                        anchors.fill: parent
                        text: "✕  " + ctl.error
                        color: "#b91c1c"; font.pixelSize: 12; font.bold: true; wrapMode: Text.WordWrap
                    }
                }

                Frame {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.min(ctl.warnings.length * 20 + 34, 150)
                    visible: ctl.warnings.length > 0
                    background: Rectangle { color: "#fffbeb"; border.color: "#f59e0b"; radius: 6 }
                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 2
                        Label {
                            text: "⚠  " + ctl.warnings.length + " warning(s)"
                            color: "#b45309"; font.pixelSize: 12; font.bold: true
                        }
                        ListView {
                            Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                            model: ctl.warnings
                            delegate: Label {
                                required property string modelData
                                width: ListView.view.width
                                text: "• " + modelData
                                color: "#92400e"; font.pixelSize: 11; wrapMode: Text.WordWrap
                            }
                        }
                    }
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        // Strict toggle: sets the validation mode; the next Build
        // applies it (restores from QSettings via savedStrict).
        UiButton {
            id: strictToggle
            text: "Strict"
            checkable: true
            checked: ctl.savedStrict
            ToolTip.visible: strictToggle.hovered
            ToolTip.text: strictToggle.checked
                ? "Strict: undeclared names, malformed/duplicate lines and unknown accept/action states block the build (NFAs still allowed). Press Build to apply."
                : "Permissive: unknown names are inferred and bad lines skipped with warnings"
        }
        UiButton {
            text: "Build / Update"
            Layout.fillWidth: true
            highlighted: true
            onClicked: { win.clearTransform(); win.rebuild() }
        }
    }
    // DFA / NFA badge + teaching transforms (shown once built):
    // Convert to DFA for an NFA, Minimize for a non-minimal DFA.
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        visible: ctl.built
        Rectangle {
            radius: 4
            Layout.preferredHeight: 22
            Layout.preferredWidth: badgeText.implicitWidth + 18
            color: ctl.deterministic ? "#14532d" : "#4c2a67"
            Text {
                id: badgeText
                anchors.centerIn: parent
                text: ctl.deterministic ? "DFA" : "NFA"
                color: "#ffffff"; font.bold: true; font.pixelSize: 12
            }
        }
        // "minimal" chip: this DFA is already the unique minimal one.
        Rectangle {
            radius: 4
            visible: ctl.deterministic && ctl.minimal
            Layout.preferredHeight: 22
            Layout.preferredWidth: minimalText.implicitWidth + 18
            color: Theme.button
            border.color: Theme.panelBorder; border.width: 1
            Text {
                id: minimalText
                anchors.centerIn: parent
                text: "minimal"
                color: Theme.textMuted; font.pixelSize: 11
            }
        }
        Item { Layout.fillWidth: true }
        UiButton {
            id: toRegexBtn
            text: "To regex"
            onClicked: win.toRegex()
            ToolTip.visible: toRegexBtn.hovered
            ToolTip.text: "Derive a regular expression (state elimination)"
        }
        UiButton {
            id: distinguishBtn
            text: "Distinguish"
            visible: ctl.deterministic
            onClicked: win.distinguish()
            ToolTip.visible: distinguishBtn.hovered
            ToolTip.text: "Myhill–Nerode table: which states are distinguishable, and why"
        }
        UiButton {
            id: learnBtn
            text: "Learn (L✶)"
            onClicked: win.learnDfa()
            ToolTip.visible: learnBtn.hovered
            ToolTip.text: "Angluin's L✶: actively learn the minimal DFA from membership + equivalence queries"
        }
        UiButton {
            id: completeBtn
            text: "Complete"
            visible: ctl.deterministic && !ctl.analysis.total
            onClicked: win.completeDfa()
            ToolTip.visible: completeBtn.hovered
            ToolTip.text: "Complete the partial DFA: route missing moves to a ∅ dead state (same language)"
        }
        UiButton {
            text: "Minimize"
            visible: ctl.deterministic && !ctl.minimal
            onClicked: win.minimize()
        }
        UiButton {
            id: removeEpsBtn
            text: "Remove ε"
            visible: ctl.hasEpsilon
            onClicked: win.removeEpsilon()
            ToolTip.visible: removeEpsBtn.hovered
            ToolTip.text: "Remove ε-moves: build an equivalent NFA with no empty-string transitions"
        }
        UiButton {
            text: "Convert to DFA"
            visible: !ctl.deterministic
            onClicked: win.convertToDfa()
        }
    }
    Label {
        Layout.fillWidth: true
        text: "File:  " + (win.currentFileName() || "(none — not saved)") + (win.modified ? "   •  modified" : "")
        color: win.modified ? "#f59e0b" : Theme.textMuted
        font.pixelSize: 11; elide: Text.ElideMiddle
    }
}
