pragma ComponentBehavior: Bound

import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import PdaStudio
import UiKit

// The PDA Visualizer workspace as an independent top-level window: define a
// pushdown automaton, run a string step by step (watching the stack), and export.
// Window chrome (frameless title bar, palette, resize handles, light/dark switch)
// comes from PdaStudioWindow; this adds the view model, the definition/run UI, the
// document + undo logic, and the samples.
PdaStudioWindow {
    id: vwin
    pageId: "visualizer"
    title: "PDA Visualizer"
    width: 1180
    height: 760

    onHelpRequested: helpDialog.open()

    // Persist this window's own geometry (separate from the Home window).
    Settings {
        id: geom
        category: "visualizerWindow"
        property alias x: vwin.x
        property alias y: vwin.y
        property alias width: vwin.width
        property alias height: vwin.height
    }
    // Persist the canvas view style (colours, sizes, edge/token style, positions).
    Settings {
        category: "view"
        property alias viewState: vwin.viewStateJson
    }
    property string viewStateJson: ""
    // Persist the left-panel collapsed state + its expanded width.
    Settings {
        category: "panels"
        property alias leftCollapsed: vwin.leftCollapsed
        property alias leftExpandedWidth: vwin.leftExpandedWidth
    }

    property url currentFile: ""
    property bool canvasFull: false   // maximise the canvas, hiding the side panel
    property bool leftCollapsed: false     // collapse the left control panel to a strip
    property real leftExpandedWidth: 380   // remembered width of the expanded panel
    Shortcut { sequence: "Esc"; onActivated: vwin.canvasFull = false }

    // Default example (aⁿbⁿ by empty stack) shown on first launch.
    readonly property string exStates: "q, p"
    readonly property string exInput: "a, b"
    readonly property string exStack: "Z, A"
    readonly property string exTransitions:
        "q, a, Z -> q, A Z\nq, a, A -> q, A A\nq, e, Z -> q\nq, b, A -> p\np, b, A -> p\np, e, Z -> p"
    readonly property string exInitial: "q"
    readonly property string exInitialStack: "Z"
    readonly property string exAccept: ""
    readonly property int exMode: 1   // empty_stack

    PdaViewModel { id: vm }

    function rebuild() {
        vm.build(statesField.text, inputField.text, stackField.text, transitionsArea.text,
                 initialField.text, initialStackField.text, acceptField.text, modeCombo.currentIndex)
    }

    // --- unified undo/redo: snapshots the whole document (definition form text +
    // canvas view state), so one ↶ reverts the last definition edit OR view change.
    property var undoStack: []
    property var redoStack: []
    readonly property bool canUndo: undoStack.length > 0
    readonly property bool canRedo: redoStack.length > 0
    function snapshot() {
        return JSON.stringify({
            def: { states: statesField.text, input: inputField.text, stack: stackField.text,
                   transitions: transitionsArea.text, initial: initialField.text,
                   initialStack: initialStackField.text, accept: acceptField.text,
                   acceptMode: modeCombo.currentIndex },
            view: graph.exportState()
        })
    }
    function pushUndo() {
        undoStack = undoStack.concat([snapshot()])
        redoStack = []
    }
    function applySnapshot(json) {
        var s = JSON.parse(json), d = s.def
        var defChanged = d.states !== statesField.text || d.input !== inputField.text
                || d.stack !== stackField.text || d.transitions !== transitionsArea.text
                || d.initial !== initialField.text || d.initialStack !== initialStackField.text
                || d.accept !== acceptField.text || d.acceptMode !== modeCombo.currentIndex
        statesField.text = d.states; inputField.text = d.input; stackField.text = d.stack
        transitionsArea.text = d.transitions; initialField.text = d.initial
        initialStackField.text = d.initialStack; acceptField.text = d.accept
        modeCombo.currentIndex = d.acceptMode
        if (defChanged) rebuild()
        graph.importState(s.view)
    }
    function undo() {
        if (undoStack.length === 0) return
        redoStack = redoStack.concat([snapshot()])
        var s = undoStack.slice(); var prev = s.pop(); undoStack = s
        applySnapshot(prev)
    }
    function redo() {
        if (redoStack.length === 0) return
        undoStack = undoStack.concat([snapshot()])
        var r = redoStack.slice(); var nxt = r.pop(); redoStack = r
        applySnapshot(nxt)
    }
    Connections {
        target: graph
        function onPushUndoRequested() { vwin.pushUndo() }
    }
    function saveDocument(url) {
        var data = {
            states: statesField.text, input: inputField.text, stack: stackField.text,
            transitions: transitionsArea.text, initial: initialField.text,
            initialStack: initialStackField.text, accept: acceptField.text,
            acceptMode: modeCombo.currentIndex, ui: { dark: vwin.dark },
            view: graph.exportState()
        }
        if (vm.saveToFile(url, data)) vwin.currentFile = url
    }
    function loadDocument(url) {
        var d = vm.loadFromFile(url)
        vwin.pushUndo()
        if (d.states !== undefined) statesField.text = d.states
        if (d.input !== undefined) inputField.text = d.input
        if (d.stack !== undefined) stackField.text = d.stack
        if (d.transitions !== undefined) transitionsArea.text = d.transitions
        if (d.initial !== undefined) initialField.text = d.initial
        if (d.initialStack !== undefined) initialStackField.text = d.initialStack
        if (d.accept !== undefined) acceptField.text = d.accept
        if (d.acceptMode !== undefined) modeCombo.currentIndex = d.acceptMode
        if (d.ui && d.ui.dark !== undefined) vwin.themeToggled(d.ui.dark)   // app-global theme
        vwin.currentFile = url
        rebuild()
        if (d.view) graph.importState(d.view)
    }

    Component.onCompleted: {
        statesField.text = vm.savedStates.length ? vm.savedStates : exStates
        inputField.text = vm.savedInput.length ? vm.savedInput : exInput
        stackField.text = vm.savedStack.length ? vm.savedStack : exStack
        transitionsArea.text = vm.savedTransitions.length ? vm.savedTransitions : exTransitions
        initialField.text = vm.savedInitial.length ? vm.savedInitial : exInitial
        initialStackField.text = vm.savedInitialStack.length ? vm.savedInitialStack : exInitialStack
        acceptField.text = vm.savedAccept.length ? vm.savedAccept : exAccept
        modeCombo.currentIndex = vm.savedStates.length ? vm.savedAcceptMode : exMode
        rebuild()
        if (vwin.viewStateJson.length) {
            try { graph.importState(JSON.parse(vwin.viewStateJson)) } catch (e) {}
        }
    }

    Connections {
        target: graph
        function onViewChanged() { vwin.viewStateJson = JSON.stringify(graph.exportState()) }
    }

    Dialogs { id: dlgs; win: vwin; vm: vm }

    // Help dialog (opened from the title bar's "?").
    Dialog {
        id: helpDialog
        modal: true
        title: ""
        width: Math.min(640, vwin.width - 80)
        height: Math.min(680, vwin.height - 80)
        x: (vwin.width - width) / 2
        y: (vwin.height - height) / 2
        background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 10 }
        contentItem: ColumnLayout {
            spacing: 8
            HelpPage { Layout.fillWidth: true; Layout.fillHeight: true }
            RowLayout {
                Layout.fillWidth: true
                Item { Layout.fillWidth: true }
                UiButton { text: "Close"; highlighted: true; onClicked: helpDialog.close() }
            }
        }
    }

    // Ready-made sample machines (name + the six form fields + accept mode).
    readonly property var samples: [
        { name: "aⁿbⁿ  (empty stack)", states: "q, p", input: "a, b", stack: "Z, A",
          transitions: "q, a, Z -> q, A Z\nq, a, A -> q, A A\nq, e, Z -> q\nq, b, A -> p\np, b, A -> p\np, e, Z -> p",
          initial: "q", initialStack: "Z", accept: "", acceptMode: 1 },
        { name: "Balanced parentheses", states: "q", input: "(, )", stack: "Z, P",
          transitions: "q, (, Z -> q, P Z\nq, (, P -> q, P P\nq, ), P -> q\nq, e, Z -> q",
          initial: "q", initialStack: "Z", accept: "", acceptMode: 1 },
        { name: "Equal a's and b's", states: "q", input: "a, b", stack: "Z, A, B",
          transitions: "q, a, Z -> q, A Z\nq, a, A -> q, A A\nq, a, B -> q\nq, b, Z -> q, B Z\nq, b, B -> q, B B\nq, b, A -> q\nq, e, Z -> q",
          initial: "q", initialStack: "Z", accept: "", acceptMode: 1 },
        { name: "w c wᴿ  (palindrome, centre c)", states: "q, r", input: "a, b, c", stack: "Z, A, B",
          transitions: "q, a, Z -> q, A Z\nq, a, A -> q, A A\nq, a, B -> q, A B\nq, b, Z -> q, B Z\nq, b, A -> q, B A\nq, b, B -> q, B B\nq, c, Z -> r, Z\nq, c, A -> r, A\nq, c, B -> r, B\nr, a, A -> r\nr, b, B -> r\nr, e, Z -> r",
          initial: "q", initialStack: "Z", accept: "", acceptMode: 1 },
        { name: "aⁿb²ⁿ  (final state)", states: "q, p, f", input: "a, b", stack: "Z, A",
          transitions: "q, a, Z -> q, A A Z\nq, a, A -> q, A A A\nq, e, Z -> f, Z\nq, b, A -> p\np, b, A -> p\np, e, Z -> f, Z",
          initial: "q", initialStack: "Z", accept: "f", acceptMode: 0 },
        { name: "Even palindromes wwᴿ  (nondet.)", states: "q, r", input: "a, b", stack: "Z, A, B",
          transitions: "q, a, Z -> q, A Z\nq, a, A -> q, A A\nq, a, B -> q, A B\nq, b, Z -> q, B Z\nq, b, A -> q, B A\nq, b, B -> q, B B\nq, e, A -> r, A\nq, e, B -> r, B\nr, a, A -> r\nr, b, B -> r\nr, e, Z -> r",
          initial: "q", initialStack: "Z", accept: "", acceptMode: 1 }
    ]
    function loadSample(s) {
        vwin.pushUndo()
        statesField.text = s.states
        inputField.text = s.input
        stackField.text = s.stack
        transitionsArea.text = s.transitions
        initialField.text = s.initial
        initialStackField.text = s.initialStack
        acceptField.text = s.accept
        modeCombo.currentIndex = s.acceptMode
        vwin.currentFile = ""
        rebuild()
    }

    SplitView {
        anchors.fill: parent
        orientation: Qt.Horizontal
        // Remember the expanded panel width (collapse/expand restores to this).
        onResizingChanged: if (!resizing && !vwin.leftCollapsed) vwin.leftExpandedWidth = leftPanel.width

        // ===== Left: definition form + run controls (tabbed), collapsible =====
        Item {
            id: leftPanel
            visible: !vwin.canvasFull
            SplitView.preferredWidth: vwin.leftCollapsed ? 28 : vwin.leftExpandedWidth
            SplitView.minimumWidth: vwin.leftCollapsed ? 28 : 320
            SplitView.maximumWidth: vwin.leftCollapsed ? 28 : 460

            // Collapsed: a thin strip with an expand chevron (VS-style).
            Rectangle {
                visible: vwin.leftCollapsed
                anchors { top: parent.top; left: parent.left; right: parent.right; margins: 4 }
                height: 24
                radius: 6
                color: expandBtn.containsMouse ? Theme.button : "transparent"
                border.color: Theme.panelBorder; border.width: 1
                Label { anchors.centerIn: parent; text: "›"; color: Theme.textPrimary; font.pixelSize: 15; font.bold: true }
                MouseArea {
                    id: expandBtn
                    anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                    onClicked: vwin.leftCollapsed = false
                    ToolTip.visible: containsMouse; ToolTip.text: "Expand panel"
                }
            }

            ColumnLayout {
            visible: !vwin.leftCollapsed
            anchors.fill: parent
            spacing: 0

            // Tab row + a chevron that collapses the panel to the strip.
            RowLayout {
                Layout.fillWidth: true
                spacing: 0
                TabBar {
                    id: tabs
                    Layout.fillWidth: true
                    TabButton { text: "Definition" }
                    TabButton { text: "Control" }
                }
                Rectangle {
                    Layout.preferredWidth: 28
                    Layout.fillHeight: true
                    color: collapseBtn.containsMouse ? Theme.button : "transparent"
                    Label { anchors.centerIn: parent; text: "‹"; color: Theme.textPrimary; font.pixelSize: 15; font.bold: true }
                    MouseArea {
                        id: collapseBtn
                        anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                        onClicked: vwin.leftCollapsed = true
                        ToolTip.visible: containsMouse; ToolTip.text: "Collapse panel"
                    }
                }
            }

            StackLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                currentIndex: tabs.currentIndex

                // ---- Definition tab ----
                ScrollView {
                    id: defScroll
                    clip: true
                    contentWidth: availableWidth
                    ColumnLayout {
                        width: defScroll.availableWidth
                        anchors.margins: 12
                        anchors.left: parent.left
                        anchors.right: parent.right
                        spacing: 8

                        Label { text: "States (Q)"; color: Theme.textMuted; font.pixelSize: 12 }
                        TextField { id: statesField; Layout.fillWidth: true; placeholderText: "q, p" }

                        Label { text: "Input alphabet (Σ)"; color: Theme.textMuted; font.pixelSize: 12 }
                        TextField { id: inputField; Layout.fillWidth: true; placeholderText: "a, b" }

                        Label { text: "Stack alphabet (Γ)"; color: Theme.textMuted; font.pixelSize: 12 }
                        TextField { id: stackField; Layout.fillWidth: true; placeholderText: "Z, A" }

                        Label {
                            text: "Transitions  (from, input, pop -> to, push)"
                            color: Theme.textMuted; font.pixelSize: 12
                        }
                        Frame {
                            Layout.fillWidth: true
                            background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                            ScrollView {
                                anchors.fill: parent
                                implicitHeight: 170
                                clip: true
                                TextArea {
                                    id: transitionsArea
                                    wrapMode: TextEdit.NoWrap
                                    font.family: "Consolas"; font.pixelSize: 13
                                    color: Theme.textPrimary
                                    placeholderText: "q, a, Z -> q, A Z\nq, b, A -> p\np, e, Z -> p"
                                }
                            }
                        }
                        Label {
                            Layout.fillWidth: true; wrapMode: Text.WordWrap
                            text: "input: a symbol or e/ε for epsilon · push: space-separated, top first, or e/- for pop-only"
                            color: Theme.textMuted; font.pixelSize: 11
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            ColumnLayout {
                                Layout.fillWidth: true
                                Label { text: "Initial state (q₀)"; color: Theme.textMuted; font.pixelSize: 12 }
                                TextField { id: initialField; Layout.fillWidth: true; placeholderText: "q" }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                Label { text: "Initial stack (Z₀)"; color: Theme.textMuted; font.pixelSize: 12 }
                                TextField { id: initialStackField; Layout.fillWidth: true; placeholderText: "Z" }
                            }
                        }

                        Label { text: "Accept states (F)"; color: Theme.textMuted; font.pixelSize: 12 }
                        TextField { id: acceptField; Layout.fillWidth: true; placeholderText: "(final-state mode)" }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            Label { text: "Accept by"; color: Theme.textMuted; font.pixelSize: 12 }
                            UiComboBox {
                                id: modeCombo
                                Layout.fillWidth: true
                                model: ["Final state", "Empty stack", "Either"]
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            UiButton {
                                id: samplesBtn
                                Layout.fillWidth: true
                                text: "Load sample ▾"
                                onClicked: samplesMenu.open()
                                Menu {
                                    id: samplesMenu
                                    y: samplesBtn.height
                                    Repeater {
                                        model: vwin.samples
                                        delegate: MenuItem {
                                            required property var modelData
                                            text: modelData.name
                                            onTriggered: vwin.loadSample(modelData)
                                        }
                                    }
                                }
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            UiButton { text: "Build / Update"; Layout.fillWidth: true; highlighted: true
                                       onClicked: { vwin.pushUndo(); vwin.rebuild() } }
                            UiButton { text: "Clear"; onClicked: {
                                vwin.pushUndo()
                                statesField.text = ""; inputField.text = ""; stackField.text = ""
                                transitionsArea.text = ""; initialField.text = ""; initialStackField.text = ""
                                acceptField.text = ""; vm.clearAll(); vwin.currentFile = "" } }
                        }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            UiButton { text: "Save…"; Layout.fillWidth: true; onClicked: dlgs.saveAs() }
                            UiButton { text: "Load…"; Layout.fillWidth: true; onClicked: dlgs.load() }
                            UiButton { text: "Export C++"; Layout.fillWidth: true
                                       enabled: vm.built; onClicked: dlgs.exportCpp() }
                        }
                        Label {
                            Layout.fillWidth: true; wrapMode: Text.WordWrap
                            visible: vm.error.length > 0
                            text: "⚠ " + vm.error
                            color: "#ef4444"; font.pixelSize: 12
                        }
                    }
                }

                // ---- Run tab ----
                ScrollView {
                    id: runScroll
                    clip: true
                    contentWidth: availableWidth
                    ColumnLayout {
                        width: runScroll.availableWidth
                        Controls2D { Layout.fillWidth: true; Layout.margins: 12; vm: vm; gv: graph; win: vwin }
                    }
                }
            }
            }
        }

        // ===== Right: canvas + live-run overlays =====
        Item {
            SplitView.fillWidth: true
            SplitView.minimumWidth: 400

            GraphView { id: graph; anchors.fill: parent; vm: vm }
            CanvasPanes { vm: vm }

            UiButton {
                visible: vwin.canvasFull
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 12
                text: "Exit full screen"
                onClicked: vwin.canvasFull = false
            }
        }
    }
}
