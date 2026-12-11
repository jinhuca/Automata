pragma ComponentBehavior: Bound

import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import TmStudio
import UiKit

// The TM Visualizer workspace as an independent top-level window: define a Turing
// machine, run a string step by step (watching the tape + head), and export.
// Window chrome (frameless title bar, palette, resize handles, light/dark switch)
// comes from TmStudioWindow; this adds the view model, the definition/run UI, the
// document + undo logic, and the samples.
TmStudioWindow {
    id: vwin
    pageId: "visualizer"
    title: "TM Studio"
    width: 1180
    height: 760

    // ---- Controller API (Main creates one of these per open document) ----
    property var app: null
    property int sessionId: 0
    property var startSession: null    // restore a persisted document (full working state)
    property string startFile: ""      // open this file on launch
    property bool startBlank: false    // start as a fresh, empty document
    property var startGeometry: null   // {x,y,width,height} to open at (New clones its source window)
    property var startDef: null        // open a ready-made definition (Knowledge "Open in Studio")

    // Theme is owned app-globally by Main and shown in this window's title bar.
    themeName: vwin.app ? vwin.app.themeName : "light"
    themeNames: vwin.app ? vwin.app.themeNames : []
    documentName: vwin.displayName()
    documentModified: vwin.modified
    onThemeSelected: (name) => { if (vwin.app) vwin.app.setTheme(name) }
    accentColor: UiPalette.accent
    accentIsCustom: vwin.app ? ("" + vwin.app.userAccent) !== "#00000000" : false
    onAccentPickRequested: { if (vwin.app) vwin.app.pickAccent(vwin) }
    onAccentResetRequested: { if (vwin.app) vwin.app.resetAccent() }
    onNewRequested: { if (vwin.app) vwin.app.newWindow(vwin); else vwin.newDocument() }
    onOpenRequested: dlgs.load()
    onSaveRequested: vwin.save()
    onSaveAsRequested: dlgs.saveAs()
    onExportCppRequested: dlgs.exportCpp()
    onExportDotRequested: dlgs.exportDot()
    onExportSvgRequested: dlgs.exportSvg()
    onImportCppRequested: dlgs.importCpp()
    canExport: vm.built
    onHelpRequested: { if (vwin.app) vwin.app.openHelp() }

    property url currentFile: ""
    property bool modified: false       // in-app state has diverged from the saved file
    property bool _applying: false      // suppress change-tracking during (re)load
    property bool _ready: false         // true once startup has settled
    property bool _forceClose: false    // second close pass (after the guard)
    property bool _discarding: false    // closing via Discard (drop from the restore set)
    property bool canvasFull: false     // maximise the canvas, hiding the side panel
    property bool leftCollapsed: false  // collapse the left control panel to a strip
    property real leftExpandedWidth: 340
    property string leftTab: "build"    // active control-pane tab: "build" | "style" | "log"
    // Visual-Studio-style docking for the left control pane (mirrors fsm_studio).
    // Pinned = docked: the pane sits beside the strip and pushes the canvas. Unpinned
    // = auto-hide: it floats over the canvas as a flyout, opened by clicking a tab and
    // dismissed by clicking the canvas. `leftExpandedWidth` is the drag-resizable width.
    property bool leftPinned: true
    readonly property bool leftDockVisible: leftPinned && !leftCollapsed && !canvasFull
    readonly property bool leftFlyoutOpen: !leftPinned && !leftCollapsed && !canvasFull
    readonly property string leftTabTitle: ({
        "build": "Build", "style": "Style", "log": "Log", "history": "History", "batch": "Batch"
    })[leftTab] || "Build"
    function togglePinned() { vwin.leftPinned = !vwin.leftPinned; vwin.leftCollapsed = false }
    function selectTab(t) {
        if (!vwin.leftPinned && !vwin.leftCollapsed && vwin.leftTab === t) { vwin.leftCollapsed = true; return }
        vwin.leftTab = t
        vwin.leftCollapsed = false
    }
    property bool use3D: false          // show the Quick3D canvas instead of the 2D one
    property string inputWord: ""       // the run input word (edited in the Log tab, played by the overlay)
    property real overlayX: -1          // dragged run-overlay position (< 0 = default bottom-centre)
    property real overlayY: -1

    // Persist the dragged run-overlay position across sessions (shared by all windows).
    Settings {
        category: "pdaOverlay"
        property alias overlayX: vwin.overlayX
        property alias overlayY: vwin.overlayY
    }
    Shortcut { sequence: "Esc"; onActivated: vwin.canvasFull = false }
    Shortcut { sequences: [StandardKey.New];  onActivated: { if (vwin.app) vwin.app.newWindow(vwin); else vwin.newDocument() } }
    Shortcut { sequences: [StandardKey.Open]; onActivated: dlgs.load() }
    Shortcut { sequences: [StandardKey.Save]; onActivated: vwin.save() }
    // Zoom the left control pane (Build / Style / Log), mirroring its Ctrl+wheel.
    Shortcut { sequences: ["Ctrl++", "Ctrl+="]; onActivated: leftZoomPane.zoomIn() }
    Shortcut { sequence: "Ctrl+-"; onActivated: leftZoomPane.zoomOut() }
    Shortcut { sequence: "Ctrl+0"; onActivated: leftZoomPane.resetZoom() }

    // Playback transport from the keyboard (mirrors the on-canvas Run pane):
    // Space = play/pause, ←/→ = step back/forward, Home = restart. All gated on
    // `editingText` so they never steal keys from the Build/Run-word text boxes,
    // and on the same built/cursor conditions as the transport buttons.
    // Conditions mirror pda's on-canvas transport buttons (Overlay2D): the path is
    // recorded lazily, so Play is gated on `built` alone (runLen grows as it runs),
    // while step-back / restart need a non-zero cursor and step-forward a cursor
    // behind the recorded frontier.
    Shortcut {
        sequence: "Space"; autoRepeat: false
        enabled: !vwin.editingText && vm.built
        onActivated: { if (vm.running) vm.pause(); else vm.play() }
    }
    Shortcut {
        sequence: "Left"
        enabled: !vwin.editingText && vm.built && vm.runCursor > 0
        onActivated: vm.stepBack()
    }
    Shortcut {
        sequence: "Right"
        enabled: !vwin.editingText && vm.built && vm.runCursor < vm.runLen
        onActivated: vm.stepForward()
    }
    Shortcut {
        sequence: "Home"; autoRepeat: false
        enabled: !vwin.editingText && vm.built && vm.runCursor > 0
        onActivated: vm.restart()
    }

    function currentFileName() {
        return currentFile.toString().length
             ? decodeURIComponent(currentFile.toString().split('/').pop()) : ""
    }
    function displayName() { return vwin.currentFileName() }
    // A fresh, unsaved document — no file, no edits. Open reuses such a window.
    function isBlank() { return vwin.currentFile.toString().length === 0 && !vwin.modified }
    // Mark the document dirty on a genuine user edit (not during load/startup).
    function markModified() {
        if (vwin._applying || !vwin._ready) return
        vwin.modified = true
        autosaveTimer.restart()
    }
    Timer { id: autosaveTimer; interval: 800; onTriggered: if (vwin.app) vwin.app.saveSessions() }

    // Default example (bit-flipper: rewrite 0↔1 then accept) shown on first launch.
    readonly property string exStates: "q0, qacc"
    readonly property string exInput: "0, 1"
    readonly property string exTape: "0, 1, _"
    readonly property string exBlank: "_"
    readonly property string exTransitions:
        "q0, 0 -> q0, 1, R\nq0, 1 -> q0, 0, R\nq0, _ -> qacc, _, S"
    readonly property string exInitial: "q0"
    readonly property string exAccept: "qacc"
    readonly property string exReject: ""

    TmViewModel { id: vm }

    // Neutral place to park keyboard focus. Clicking an empty area of the Build
    // form focuses this, dropping any text box's focus so the pane scrolls again.
    // A top-level, size-less item so it never affects layout.
    Item { id: focusSink }

    // True while a text box owns the focus (TextField derives from TextInput,
    // TextArea from TextEdit) — gates the single-key transport shortcuts below so
    // Space / arrows / Home type into the field instead of driving playback.
    // Reactive: activeFocusItem notifies, so the shortcut `enabled` bindings follow.
    readonly property bool editingText: {
        const fi = vwin.activeFocusItem
        return !!fi && (fi instanceof TextInput || fi instanceof TextEdit)
    }

    function rebuild() {
        vm.build(statesField.text, inputField.text, tapeField.text, blankField.text,
                 transitionsArea.text, initialField.text, acceptField.text, rejectField.text,
                 strictToggle.checked)
        // A blocked or warned build shows its messages at the bottom of the Build
        // form; bring them into view (deferred so heights lay out first).
        if (vm.error.length > 0 || vm.warnings.length > 0)
            Qt.callLater(vwin.scrollBuildToBottom)
    }

    // Scroll the Build form fully down to reveal the error/warning panes.
    function scrollBuildToBottom() {
        var f = defScroll.contentItem   // the ScrollView's internal Flickable
        if (!f) return
        f.contentY = Math.max(0, f.contentHeight - f.height)
    }
    // Scroll the Build form by `dy` wheel units. The form's text boxes otherwise
    // trap the wheel; each unfocused box forwards here so hovering-and-scrolling
    // moves the whole pane. A box only scrolls itself once it has focus (clicked).
    function scrollBuildPane(dy) {
        var f = defScroll.contentItem
        if (!f) return
        f.contentY = Math.max(0, Math.min(Math.max(0, f.contentHeight - f.height), f.contentY - dy))
    }

    // --- unified undo/redo: snapshots the whole document (definition form text +
    // canvas view state), so one ↶ reverts the last definition edit OR view change.
    property var undoStack: []
    property var redoStack: []
    readonly property bool canUndo: undoStack.length > 0
    readonly property bool canRedo: redoStack.length > 0
    function snapshot() {
        return JSON.stringify({
            def: { states: statesField.text, input: inputField.text, tape: tapeField.text,
                   blank: blankField.text, transitions: transitionsArea.text,
                   initial: initialField.text, accept: acceptField.text, reject: rejectField.text },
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
                || d.tape !== tapeField.text || d.transitions !== transitionsArea.text
                || d.initial !== initialField.text || d.blank !== blankField.text
                || d.accept !== acceptField.text || d.reject !== rejectField.text
        statesField.text = d.states; inputField.text = d.input; tapeField.text = d.tape
        transitionsArea.text = d.transitions; initialField.text = d.initial
        blankField.text = d.blank; acceptField.text = d.accept; rejectField.text = d.reject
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
    // ---- Document model (one open .json per window) ----
    // The full working state this window represents: the definition form + the canvas
    // view state + the panel/UI prefs. Saved to file and reported up to Main for the
    // session-restore set.
    function documentData() {
        return {
            states: statesField.text, input: inputField.text, tape: tapeField.text,
            blank: blankField.text, transitions: transitionsArea.text, initial: initialField.text,
            accept: acceptField.text, reject: rejectField.text,
            ui: { theme: UiPalette.themeName },
            view: graph.exportState(),
            panels: { leftCollapsed: vwin.leftCollapsed, leftExpandedWidth: vwin.leftExpandedWidth,
                      leftTab: vwin.leftTab, leftZoom: leftZoomPane.zoom, use3D: vwin.use3D }
        }
    }
    // Apply a loaded/restored document object into the form + view. Returns true when
    // it carried a definition. Guards change-tracking so applying isn't "modified".
    function applyDocument(d) {
        if (!d) return false
        vwin._applying = true
        if (d.states !== undefined) statesField.text = d.states
        if (d.input !== undefined) inputField.text = d.input
        if (d.tape !== undefined) tapeField.text = d.tape
        if (d.blank !== undefined) blankField.text = d.blank
        if (d.transitions !== undefined) transitionsArea.text = d.transitions
        if (d.initial !== undefined) initialField.text = d.initial
        if (d.accept !== undefined) acceptField.text = d.accept
        if (d.reject !== undefined) rejectField.text = d.reject
        if (d.panels) {
            if (d.panels.leftCollapsed !== undefined) vwin.leftCollapsed = d.panels.leftCollapsed
            if (d.panels.leftExpandedWidth !== undefined) vwin.leftExpandedWidth = d.panels.leftExpandedWidth
            if (d.panels.leftTab !== undefined) vwin.leftTab = d.panels.leftTab
            if (d.panels.leftZoom !== undefined) leftZoomPane.zoom = d.panels.leftZoom
            if (d.panels.use3D !== undefined) vwin.use3D = d.panels.use3D
        }
        // Restore the app-global theme (new docs store a theme name; older docs a dark flag).
        if (d.ui) {
            if (d.ui.theme !== undefined) vwin.themeSelected(d.ui.theme)
            else if (d.ui.dark !== undefined) vwin.themeSelected(d.ui.dark ? "dark" : "light")
        }
        rebuild()
        if (d.view) graph.importState(d.view)
        vwin._applying = false
        return d.transitions !== undefined || d.states !== undefined
    }

    function saveDocument(url) {
        if (!vm.saveToFile(url, documentData())) return
        vwin.currentFile = url
        vwin.modified = false
        if (vwin.app) vwin.app.saveSessions()
        if (vwin._savePending) Qt.callLater(vwin._finishSaveProceed)
    }
    function save() {
        if (vwin.currentFile.toString().length) saveDocument(vwin.currentFile)
        else dlgs.saveAs()
    }
    function loadDocument(url) {
        if (!applyDocument(vm.loadFromFile(url))) return false
        vwin.currentFile = url
        vwin.modified = false
        if (vwin.app) vwin.app.saveSessions()
        return true
    }
    // Route an Open-dialog choice through Main so it opens in a new window (or reuses
    // this one when blank). Falls back to in-place load if detached from Main.
    function openFromDialog(url) {
        if (vwin.app) vwin.app.openFile(url, vwin)
        else vwin.loadDocument(url)
    }
    function clearDocument() {
        vwin._applying = true
        statesField.text = ""; inputField.text = ""; tapeField.text = ""; blankField.text = ""
        transitionsArea.text = ""; initialField.text = ""
        acceptField.text = ""; rejectField.text = ""
        vwin.inputWord = ""
        vm.clearAll()
        vwin.currentFile = ""
        vwin.modified = false
        vwin._applying = false
    }
    function newDocument() { clearDocument() }
    // The document object Main persists for this window (so it reopens on launch).
    function sessionDocument() {
        var d = documentData()
        d.file = vwin.currentFile.toString()
        d.modified = vwin.modified
        d.window = { x: vwin.x, y: vwin.y, width: vwin.width, height: vwin.height }
        return d
    }
    function applyGeometry(w) {
        if (!w) return
        if (w.width) vwin.width = w.width
        if (w.height) vwin.height = w.height
        if (w.x !== undefined) vwin.x = w.x
        if (w.y !== undefined) vwin.y = w.y
    }
    // Apply a form field-map parsed from imported C++ (tmcodecs::importCpp) into the
    // Build form, then rebuild. Keys mirror the exporter.
    function applyImported(d) {
        if (!d || d.transitions === undefined) { vm.logMessage("Import: nothing recognisable in the C++."); return }
        vwin.pushUndo()
        if (d.states !== undefined) statesField.text = d.states
        if (d.input !== undefined) inputField.text = d.input
        if (d.tape !== undefined) tapeField.text = d.tape
        if (d.blank !== undefined) blankField.text = d.blank
        if (d.transitions !== undefined) transitionsArea.text = d.transitions
        if (d.initial !== undefined) initialField.text = d.initial
        if (d.accept !== undefined) acceptField.text = d.accept
        if (d.reject !== undefined) rejectField.text = d.reject
        vwin.currentFile = ""
        rebuild()
        vwin.markModified()
    }

    // On launch, start up per how Main created this window: restore a persisted
    // document, open a given file, start blank, or (first-run fallback) build the
    // prefilled starter example. Runs while the window is still hidden.
    Component.onCompleted: {
        var ok = false
        if (vwin.startSession) {
            ok = applyDocument(vwin.startSession)
            if (ok) {
                vwin.currentFile = vwin.startSession.file || ""
                vwin.modified = !!vwin.startSession.modified
                vwin.applyGeometry(vwin.startSession.window)
            }
        } else {
            if (vwin.startGeometry) vwin.applyGeometry(vwin.startGeometry)
            else if (vwin.app) vwin.applyGeometry(vwin.app.nextGeometry())
            if (vwin.startFile.length) ok = loadDocument(vwin.startFile)
            else if (vwin.startDef) { ok = applyDocument(vwin.startDef); vwin.currentFile = "" }
            else if (vwin.startBlank) { clearDocument(); ok = true }
        }
        if (!ok) {
            // First-run starter example (also the fallback when nothing else applied).
            vwin._applying = true
            statesField.text = vm.savedStates.length ? vm.savedStates : exStates
            inputField.text = vm.savedStates.length ? vm.savedInput : exInput
            tapeField.text = vm.savedStates.length ? vm.savedTape : exTape
            blankField.text = vm.savedStates.length ? vm.savedBlank : exBlank
            transitionsArea.text = vm.savedTransitions.length ? vm.savedTransitions : exTransitions
            initialField.text = vm.savedInitial.length ? vm.savedInitial : exInitial
            acceptField.text = vm.savedStates.length ? vm.savedAccept : exAccept
            rejectField.text = vm.savedStates.length ? vm.savedReject : exReject
            strictToggle.checked = vm.savedStrict
            rebuild()
            vwin._applying = false
        }
        Qt.callLater(function () { vwin._ready = true })
    }

    Connections {
        target: graph
        function onViewChanged() { vwin.markModified() }   // view edits persist via the session doc
    }

    // Note: playback/stepping no longer force the Log tab into view (mirrors fsm/pda).
    // The pane stays where the user left it; the auto-hide flyout would otherwise be
    // yanked to Log on every tick. Open Log via its TabToggle when wanted.

    // ---- Unsaved-changes guard (veto the first close while modified) ----
    property var _closeProceed: null
    property bool _savePending: false
    function _finishSaveProceed() {
        vwin._savePending = false
        var p = vwin._closeProceed; vwin._closeProceed = null
        if (p) p()
    }
    onClosing: function (close) {
        if (vwin.modified && !vwin._forceClose) {
            close.accepted = false
            vwin._closeProceed = function () { vwin._forceClose = true; vwin.close() }
            unsavedDlg.open()
            return
        }
        autosaveTimer.stop()
        if (vwin.app) vwin.app.windowClosed(vwin, vwin._discarding)
    }
    Dialog {
        id: unsavedDlg
        modal: true
        title: "Unsaved changes"
        width: 380
        x: Math.round((vwin.width - width) / 2)
        y: Math.round((vwin.height - height) / 2)
        closePolicy: Popup.CloseOnEscape
        background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 10 }
        contentItem: ColumnLayout {
            spacing: 12
            Label {
                Layout.fillWidth: true; wrapMode: Text.WordWrap
                text: "“" + (vwin.displayName() || "Untitled")
                      + "” has unsaved changes. Save before closing?"
                color: Theme.textPrimary; font.pixelSize: 13
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 8
                UiButton {
                    text: "Save"; highlighted: true
                    onClicked: {
                        unsavedDlg.close(); vwin._savePending = true
                        if (vwin.currentFile.toString().length) vwin.saveDocument(vwin.currentFile)
                        else dlgs.saveAs()
                    }
                }
                UiButton {
                    text: "Discard"
                    onClicked: { unsavedDlg.close(); vwin._discarding = true; vwin._forceClose = true; vwin.close() }
                }
                Item { Layout.fillWidth: true }
                UiButton { text: "Cancel"; onClicked: { vwin._closeProceed = null; unsavedDlg.close() } }
            }
        }
    }

    Dialogs { id: dlgs; win: vwin; vm: vm; graph: graph }

    // Ready-made sample machines (name + the TM form fields).
    readonly property var samples: [
        { name: "Bit flipper  (0↔1)", states: "q0, qacc", input: "0, 1", tape: "0, 1, _", blank: "_",
          transitions: "q0, 0 -> q0, 1, R\nq0, 1 -> q0, 0, R\nq0, _ -> qacc, _, S",
          initial: "q0", accept: "qacc", reject: "" },
        { name: "Replace every a with b", states: "q0, qacc", input: "a, b", tape: "a, b, _", blank: "_",
          transitions: "q0, a -> q0, b, R\nq0, b -> q0, b, R\nq0, _ -> qacc, _, S",
          initial: "q0", accept: "qacc", reject: "" },
        { name: "Contains a 1  (accept / reject states)", states: "q0, qacc, qrej", input: "0, 1",
          tape: "0, 1, _", blank: "_",
          transitions: "q0, 0 -> q0, 0, R\nq0, 1 -> qacc, 1, S\nq0, _ -> qrej, _, S",
          initial: "q0", accept: "qacc", reject: "qrej" },
        { name: "Binary increment  (+1)", states: "q0, q1, qacc", input: "0, 1", tape: "0, 1, _", blank: "_",
          transitions: "q0, 0 -> q0, 0, R\nq0, 1 -> q0, 1, R\nq0, _ -> q1, _, L\n"
                     + "q1, 1 -> q1, 0, L\nq1, 0 -> qacc, 1, S\nq1, _ -> qacc, 1, S",
          initial: "q0", accept: "qacc", reject: "" },
        { name: "aⁿbⁿ  (cross off, n ≥ 1)", states: "q0, q1, q2, q3, qacc", input: "a, b",
          tape: "a, b, X, Y, _", blank: "_",
          transitions: "q0, a -> q1, X, R\nq0, Y -> q3, Y, R\n"
                     + "q1, a -> q1, a, R\nq1, Y -> q1, Y, R\nq1, b -> q2, Y, L\n"
                     + "q2, a -> q2, a, L\nq2, Y -> q2, Y, L\nq2, X -> q0, X, R\n"
                     + "q3, Y -> q3, Y, R\nq3, _ -> qacc, _, S",
          initial: "q0", accept: "qacc", reject: "" }
    ]
    function loadSample(s) {
        vwin.pushUndo()
        statesField.text = s.states
        inputField.text = s.input
        tapeField.text = s.tape
        blankField.text = s.blank
        transitionsArea.text = s.transitions
        initialField.text = s.initial
        acceptField.text = s.accept
        rejectField.text = s.reject
        vwin.currentFile = ""
        rebuild()
    }

    // Vertical Build / Control / Log tab toggle (rotated label; accent when active).
    component TabToggle: Rectangle {
        property string label: ""
        property bool checked: false
        signal clicked()
        Layout.fillWidth: true
        Layout.preferredHeight: _t.implicitWidth + 30
        radius: 6
        color: checked ? Theme.accent : Theme.button
        border.color: checked ? Theme.accent : Theme.panelBorder
        border.width: 1
        Label {
            id: _t; anchors.centerIn: parent; text: parent.label; rotation: -90
            color: parent.checked ? "#ffffff" : Theme.textPrimary; font.pixelSize: 13; font.bold: true
        }
        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: parent.clicked() }
    }

    // ===== Left tab strip · control pane · canvas =====
    // Vertical tab strip (Build / Control / Log), anchored to the window's left edge;
    // the SplitView fills the remainder. Mirrors fsm_visualizer's layout.
    ColumnLayout {
        id: tabStrip
        visible: !vwin.canvasFull
        anchors { left: parent.left; top: parent.top; bottom: parent.bottom; leftMargin: 4; topMargin: 14; bottomMargin: 14 }
        width: 24
        spacing: 8
        // Collapse / expand the control pane (VS-style); the strip itself stays put.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 22
            radius: 6
            color: collapseBtn.containsMouse ? Theme.button : "transparent"
            border.color: Theme.panelBorder; border.width: 1
            Label {
                anchors.centerIn: parent
                text: vwin.leftCollapsed ? "›" : "‹"   // › expand / ‹ collapse
                color: Theme.textPrimary; font.pixelSize: 20; font.bold: true
            }
            MouseArea {
                id: collapseBtn
                anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                onClicked: vwin.leftCollapsed = !vwin.leftCollapsed
                ToolTip.visible: containsMouse
                ToolTip.text: vwin.leftCollapsed ? "Expand panel" : "Collapse panel"
            }
        }
        TabToggle { label: "Build"; checked: vwin.leftTab === "build" && !vwin.leftCollapsed; onClicked: vwin.selectTab("build") }
        TabToggle { label: "Style"; checked: vwin.leftTab === "style" && !vwin.leftCollapsed; onClicked: vwin.selectTab("style") }
        TabToggle { label: "Log"; checked: vwin.leftTab === "log" && !vwin.leftCollapsed; onClicked: vwin.selectTab("log") }
        TabToggle { label: "History"; checked: vwin.leftTab === "history" && !vwin.leftCollapsed; onClicked: vwin.selectTab("history") }
        TabToggle { label: "Batch"; checked: vwin.leftTab === "batch" && !vwin.leftCollapsed; onClicked: vwin.selectTab("batch") }
        Item { Layout.fillHeight: true }
    }

        // ===== Left control pane — Visual-Studio-style dock / auto-hide =====
        // Pinned (default): docks beside the tab strip and pushes the canvas (canvasPane
        // reserves its width). Auto-hide (unpinned): floats over the canvas as a flyout
        // that slides in on a tab click and slides off when the canvas is clicked. Width
        // is drag-resizable via paneResizer — these replace the former SplitView.
        Frame {
            id: controlPane
            readonly property int baseLeft: tabStrip.visible ? 34 : 14
            width: vwin.leftExpandedWidth
            anchors.top: parent.top; anchors.bottom: parent.bottom
            anchors.topMargin: 14; anchors.bottomMargin: 14
            x: (vwin.leftDockVisible || vwin.leftFlyoutOpen) ? baseLeft : (baseLeft - width - 48)
            visible: !vwin.canvasFull && (vwin.leftPinned ? !vwin.leftCollapsed : true)
            z: vwin.leftPinned ? 1 : 50   // a flyout rides above the canvas
            Behavior on x { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
            // Inset the (clip:true) ZoomPane off the rounded border; flush against it
            // the square clip cut the top edge, making the border look broken.
            padding: 6
            background: Rectangle {
                color: Theme.panelBg; border.color: Theme.panelBorder; radius: 8
                NeonGlow { anchors.fill: parent; radius: 8 }   // neon: lit-border frame
            }

            // VS-style pane header: active-tab title + pin (dock/auto-hide) + hide.
            RowLayout {
                id: paneHeader
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top
                height: 24
                spacing: 2
                Label {
                    Layout.fillWidth: true; Layout.leftMargin: 2
                    text: vwin.leftTabTitle
                    color: Theme.textPrimary; font.pixelSize: 12; font.bold: true
                    elide: Text.ElideRight
                }
                Rectangle {   // pin: upright when docked, tilted when auto-hide
                    Layout.preferredWidth: 22; Layout.preferredHeight: 22; radius: 5
                    color: pinMa.containsMouse ? Theme.button : "transparent"
                    Label {
                        anchors.centerIn: parent; text: "📌"; font.pixelSize: 13
                        rotation: vwin.leftPinned ? 0 : -45
                        Behavior on rotation { NumberAnimation { duration: 120 } }
                    }
                    MouseArea {
                        id: pinMa; anchors.fill: parent; hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor; onClicked: vwin.togglePinned()
                        ToolTip.visible: containsMouse
                        ToolTip.text: vwin.leftPinned ? "Auto-hide this panel" : "Dock this panel"
                    }
                }
                Rectangle {   // hide: collapse to the tab strip
                    Layout.preferredWidth: 22; Layout.preferredHeight: 22; radius: 5
                    color: closeMa.containsMouse ? Theme.button : "transparent"
                    Label { anchors.centerIn: parent; text: "✕"; color: Theme.textPrimary; font.pixelSize: 12 }
                    MouseArea {
                        id: closeMa; anchors.fill: parent; hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor; onClicked: vwin.leftCollapsed = true
                        ToolTip.visible: containsMouse; ToolTip.text: "Hide panel"
                    }
                }
            }

            // Ctrl+wheel (or Ctrl +/-/0) scales the whole Build / Control / Log
            // content — fonts, spacing and controls together.
            ZoomPane {
                id: leftZoomPane
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                anchors.top: paneHeader.bottom; anchors.topMargin: 6

                StackLayout {
                anchors.fill: parent
                currentIndex: vwin.leftTab === "build" ? 0 : (vwin.leftTab === "style" ? 1 : (vwin.leftTab === "log" ? 2 : (vwin.leftTab === "history" ? 3 : 4)))

                // ---- Definition tab ----
                ScrollView {
                    id: defScroll
                    clip: true
                    contentWidth: availableWidth
                    // Reserve space for the vertical scrollbar so it sits beside the
                    // form instead of overlaying the fields' right edge.
                    ScrollBar.vertical.policy: ScrollBar.AsNeeded
                    rightPadding: ScrollBar.vertical.visible ? ScrollBar.vertical.width + 4 : 0
                    Item {
                        id: defContent
                        width: defScroll.availableWidth
                        implicitHeight: fieldsCol.implicitHeight + 24
                        // Clicking an empty area of the form (a label or gap) drops
                        // text focus so a box no longer traps the wheel after editing.
                        // The boxes sit on top and consume their own clicks, so only
                        // empty-area clicks reach here; accepted=false keeps flicking.
                        MouseArea {
                            anchors.fill: parent
                            onPressed: function (m) { focusSink.forceActiveFocus(); m.accepted = false }
                        }
                        ColumnLayout {
                            id: fieldsCol
                            anchors { left: parent.left; right: parent.right; top: parent.top
                                      leftMargin: 12; rightMargin: 12; topMargin: 12 }
                            spacing: 8

                        Label { text: "States (Q)  — comma- or newline-separated"; color: Theme.textMuted; font.pixelSize: 12 }
                        Frame {
                            Layout.fillWidth: true; Layout.preferredHeight: 66
                            background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                            ScrollView {
                                anchors.fill: parent; clip: true
                                TextArea {
                                    id: statesField
                                    WheelHandler { enabled: !statesField.activeFocus; onWheel: function (ev) { vwin.scrollBuildPane(ev.angleDelta.y) } }
                                    color: Theme.textPrimary; wrapMode: TextEdit.Wrap
                                    placeholderText: "q, p"
                                    onTextChanged: vwin.markModified()
                                }
                            }
                        }

                        Label { text: "Input alphabet (Σ)  — comma- or newline-separated"; color: Theme.textMuted; font.pixelSize: 12 }
                        Frame {
                            Layout.fillWidth: true; Layout.preferredHeight: 66
                            background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                            ScrollView {
                                anchors.fill: parent; clip: true
                                TextArea {
                                    id: inputField
                                    WheelHandler { enabled: !inputField.activeFocus; onWheel: function (ev) { vwin.scrollBuildPane(ev.angleDelta.y) } }
                                    color: Theme.textPrimary; wrapMode: TextEdit.Wrap
                                    placeholderText: "a, b"
                                    onTextChanged: vwin.markModified()
                                }
                            }
                        }

                        Label { text: "Tape alphabet (Γ)  — includes the blank; input symbols auto-added"; color: Theme.textMuted; font.pixelSize: 12 }
                        Frame {
                            Layout.fillWidth: true; Layout.preferredHeight: 66
                            background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                            ScrollView {
                                anchors.fill: parent; clip: true
                                TextArea {
                                    id: tapeField
                                    WheelHandler { enabled: !tapeField.activeFocus; onWheel: function (ev) { vwin.scrollBuildPane(ev.angleDelta.y) } }
                                    color: Theme.textPrimary; wrapMode: TextEdit.Wrap
                                    placeholderText: "0, 1, _"
                                    onTextChanged: vwin.markModified()
                                }
                            }
                        }

                        Label {
                            text: "Transitions  (from, read -> to, write, move)"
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
                                    property int hoverLine: -1    // transition line under the cursor
                                    WheelHandler { enabled: !transitionsArea.activeFocus; onWheel: function (ev) { vwin.scrollBuildPane(ev.angleDelta.y) } }
                                    wrapMode: TextEdit.NoWrap
                                    font.family: "Consolas"; font.pixelSize: 13
                                    color: Theme.textPrimary
                                    onTextChanged: vwin.markModified()
                                    placeholderText: "q0, 0 -> q0, 1, R\nq0, 1 -> q0, 0, R\nq0, _ -> qacc, _, S"
                                    // Underline the exact transition lines a build diagnostic
                                    // refers to (red = error, amber = warning).
                                    LineHighlighter {
                                        textDocument: transitionsArea.textDocument
                                        errorLines: vm.transitionErrorLines
                                        warningLines: vm.transitionWarningLines
                                    }
                                    // Hover a line to read its diagnostic message.
                                    HoverHandler {
                                        id: txHover
                                        onPointChanged: {
                                            var pos = transitionsArea.positionAt(point.position.x, point.position.y)
                                            transitionsArea.hoverLine = transitionsArea.getText(0, pos).split("\n").length - 1
                                        }
                                    }
                                    ToolTip {
                                        visible: txHover.hovered && text.length > 0
                                        delay: 350
                                        text: vm.transitionMessageAt(transitionsArea.hoverLine)
                                    }
                                }
                            }
                        }
                        Label {
                            Layout.fillWidth: true; wrapMode: Text.WordWrap
                            text: "read / write: one tape symbol (_ = blank) · move: L (left), R (right) or S (stay)"
                            color: Theme.textMuted; font.pixelSize: 11
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            ColumnLayout {
                                Layout.fillWidth: true
                                Label { text: "Initial state (q₀)"; color: Theme.textMuted; font.pixelSize: 12 }
                                TextField { id: initialField; Layout.fillWidth: true; placeholderText: "q"
                                             WheelHandler { enabled: !initialField.activeFocus; onWheel: function (ev) { vwin.scrollBuildPane(ev.angleDelta.y) } }
                                             onTextChanged: vwin.markModified() }
                            }
                            ColumnLayout {
                                Layout.fillWidth: true
                                Label { text: "Blank symbol"; color: Theme.textMuted; font.pixelSize: 12 }
                                TextField { id: blankField; Layout.fillWidth: true; placeholderText: "_"
                                             WheelHandler { enabled: !blankField.activeFocus; onWheel: function (ev) { vwin.scrollBuildPane(ev.angleDelta.y) } }
                                             onTextChanged: vwin.markModified() }
                            }
                        }

                        Label { text: "Accept (halting) states  — comma- or newline-separated"; color: Theme.textMuted; font.pixelSize: 12 }
                        Frame {
                            Layout.fillWidth: true; Layout.preferredHeight: 54
                            background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                            ScrollView {
                                anchors.fill: parent; clip: true
                                TextArea {
                                    id: acceptField
                                    WheelHandler { enabled: !acceptField.activeFocus; onWheel: function (ev) { vwin.scrollBuildPane(ev.angleDelta.y) } }
                                    color: Theme.textPrimary; wrapMode: TextEdit.Wrap
                                    placeholderText: "qacc"
                                    onTextChanged: vwin.markModified()
                                }
                            }
                        }

                        Label { text: "Reject (halting) states  — optional, comma- or newline-separated"; color: Theme.textMuted; font.pixelSize: 12 }
                        Frame {
                            Layout.fillWidth: true; Layout.preferredHeight: 54
                            background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                            ScrollView {
                                anchors.fill: parent; clip: true
                                TextArea {
                                    id: rejectField
                                    WheelHandler { enabled: !rejectField.activeFocus; onWheel: function (ev) { vwin.scrollBuildPane(ev.angleDelta.y) } }
                                    color: Theme.textPrimary; wrapMode: TextEdit.Wrap
                                    placeholderText: "qrej"
                                    onTextChanged: vwin.markModified()
                                }
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true; spacing: 8
                            UiButton {
                                id: strictToggle
                                text: "Strict"
                                checkable: true
                                implicitHeight: 28; font.pixelSize: 12
                                onToggled: { vwin.markModified(); if (vwin._ready) vwin.rebuild() }
                                ToolTip.visible: hovered
                                ToolTip.text: "Strict: undeclared names / malformed rules fail the build. "
                                              + "Off = permissive (infer and warn)."
                            }
                            Label {
                                Layout.fillWidth: true; wrapMode: Text.WordWrap
                                text: strictToggle.checked ? "strict — warnings block the build"
                                                           : "permissive — infer and warn"
                                color: Theme.textMuted; font.pixelSize: 11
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
                                statesField.text = ""; inputField.text = ""; tapeField.text = ""; blankField.text = ""
                                transitionsArea.text = ""; initialField.text = ""
                                acceptField.text = ""; rejectField.text = ""; vwin.inputWord = ""; vm.clearAll(); vwin.currentFile = "" } }
                        }
                        // File actions (Save / Open / Export ▾ / Import ▾) live in the
                        // title bar — see TitleBar.qml. "Load sample" and Build stay here.

                        // Inline build error (fatal) + a collapsible warnings list.
                        Label {
                            Layout.fillWidth: true; wrapMode: Text.WordWrap
                            visible: vm.error.length > 0
                            text: "✕ " + vm.error
                            color: "#ef4444"; font.pixelSize: 12
                        }
                        Frame {
                            Layout.fillWidth: true
                            visible: vm.warnings.length > 0
                            background: Rectangle {
                                color: Qt.rgba(0.96, 0.62, 0.04, 0.10)
                                border.color: "#d9920a"; radius: 6
                            }
                            ColumnLayout {
                                anchors.fill: parent; spacing: 3
                                Label {
                                    text: "⚠ " + vm.warnings.length + " warning" + (vm.warnings.length === 1 ? "" : "s")
                                    color: "#d9920a"; font.pixelSize: 12; font.bold: true
                                }
                                Repeater {
                                    model: vm.warnings
                                    delegate: Label {
                                        required property string modelData
                                        Layout.fillWidth: true; wrapMode: Text.WordWrap
                                        text: "• " + modelData
                                        color: Theme.textMuted; font.pixelSize: 11
                                    }
                                }
                            }
                        }

                        // ---- Display abbreviations (canvas-only aliases) ----
                        // Short names shown on the canvas without changing the real
                        // state/symbol names. One "full = alias" per line; committed on
                        // focus-out and re-synced from the view after a build.
                        Rectangle { Layout.fillWidth: true; Layout.topMargin: 4; implicitHeight: 1; color: Theme.panelBorder }
                        Label { text: "Display abbreviations · canvas only"; color: Theme.accent
                                font.pixelSize: 12; font.bold: true }
                        Label { text: "State aliases  (one \"full = alias\" per line)"
                                color: Theme.textMuted; font.pixelSize: 11 }
                        Frame {
                            Layout.fillWidth: true; Layout.preferredHeight: 54
                            background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                            ScrollView {
                                anchors.fill: parent; clip: true
                                TextArea {
                                    id: stateAbbrevArea
                                    WheelHandler { enabled: !stateAbbrevArea.activeFocus; onWheel: function (ev) { vwin.scrollBuildPane(ev.angleDelta.y) } }
                                    color: Theme.textPrimary; wrapMode: TextEdit.Wrap
                                    font.family: "Consolas"; font.pixelSize: 12
                                    placeholderText: "qInit = q₀"
                                    onActiveFocusChanged: if (!activeFocus && graph) graph.applyStateAbbrevText(text)
                                    Component.onCompleted: if (graph) text = graph.stateAbbrevText()
                                    Connections {
                                        target: graph
                                        function onAbbrevRevChanged() {
                                            if (!stateAbbrevArea.activeFocus && stateAbbrevArea.text !== graph.stateAbbrevText())
                                                stateAbbrevArea.text = graph.stateAbbrevText()
                                        }
                                    }
                                }
                            }
                        }
                        Label { text: "Symbol aliases  (tape symbols)"
                                color: Theme.textMuted; font.pixelSize: 11 }
                        Frame {
                            Layout.fillWidth: true; Layout.preferredHeight: 54
                            background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                            ScrollView {
                                anchors.fill: parent; clip: true
                                TextArea {
                                    id: symbolAbbrevArea
                                    WheelHandler { enabled: !symbolAbbrevArea.activeFocus; onWheel: function (ev) { vwin.scrollBuildPane(ev.angleDelta.y) } }
                                    color: Theme.textPrimary; wrapMode: TextEdit.Wrap
                                    font.family: "Consolas"; font.pixelSize: 12
                                    placeholderText: "Z = ⊥"
                                    onActiveFocusChanged: if (!activeFocus && graph) graph.applySymbolAbbrevText(text)
                                    Component.onCompleted: if (graph) text = graph.symbolAbbrevText()
                                    Connections {
                                        target: graph
                                        function onAbbrevRevChanged() {
                                            if (!symbolAbbrevArea.activeFocus && symbolAbbrevArea.text !== graph.symbolAbbrevText())
                                                symbolAbbrevArea.text = graph.symbolAbbrevText()
                                        }
                                    }
                                }
                            }
                        }

                        // Current document name + modified marker (mirrors fsm).
                        Rectangle { Layout.fillWidth: true; Layout.topMargin: 2; implicitHeight: 1; color: Theme.panelBorder }
                        Label {
                            Layout.fillWidth: true; elide: Text.ElideRight
                            text: "File: " + (vwin.currentFileName().length ? vwin.currentFileName() : "Untitled")
                                  + (vwin.modified ? "  •  modified" : "")
                            color: Theme.textMuted; font.pixelSize: 11
                        }
                        }
                    }
                }

                // ---- Style tab (appearance / view) ----
                ScrollView {
                    id: styleScroll
                    clip: true
                    contentWidth: availableWidth
                    ColumnLayout {
                        width: styleScroll.availableWidth
                        StylePanel { Layout.fillWidth: true; Layout.margins: 12; vm: vm; gv: graph; gv3: graph3d; use3D: vwin.use3D; win: vwin }
                    }
                }

                // ---- Log tab (run word · trace · moves · activity) ----
                LogPanel { vm: vm; win: vwin }

                // ---- History tab (instantaneous-description sequence) ----
                Item {
                    HistoryPanel { anchors.fill: parent; anchors.margins: 8; vm: vm; win: vwin }
                }

                // ---- Batch tab (run many words · accept / reject / loop) ----
                Item {
                    BatchPanel { anchors.fill: parent; anchors.margins: 8; vm: vm; win: vwin }
                }
                }
            }
        }

        // ===== Right: canvas + live-run overlays =====
        // A rounded, bordered frame (matching the control pane and fsm_visualizer's
        // graph pane) so the canvas reads as its own panel beside the controls rather
        // than a borderless surface the controls appear to float over.
        Frame {
            id: canvasPane
            anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
            anchors.rightMargin: 14; anchors.topMargin: 14; anchors.bottomMargin: 14
            anchors.left: parent.left
            // Reserve the pane's width only when docked (pinned); a flyout overlays.
            anchors.leftMargin: vwin.leftDockVisible
                                ? (controlPane.baseLeft + controlPane.width + 10)
                                : (tabStrip.visible ? 34 : 14)
            clip: true
            padding: 0
            background: Rectangle {
                color: Theme.panelBg; border.color: Theme.panelBorder; radius: 8
                NeonGlow { anchors.fill: parent; radius: 8 }   // neon: lit-border frame
            }
            // The canvas + overlays, inset so the frame's border/matte shows around them.
            Item {
                anchors.fill: parent
                anchors.margins: 6

                // 2D and 3D canvases coexist; only one is shown. The 2D view stays
                // loaded even while 3D is visible so the Control-tab style/colour
                // bindings (which target `graph`) keep working.
                GraphView2D { id: graph; anchors.fill: parent; vm: vm; visible: !vwin.use3D }
                GraphView3D { id: graph3d; anchors.fill: parent; vm: vm; visible: vwin.use3D }
                // Tape + head HUD floats over whichever canvas is shown.
                CanvasPanes { vm: vm }
                // On-canvas run transport (play/scrub the move path), bottom-centre.
                Overlay2D { vm: vm; gv: graph; win: vwin }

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

        // Flyout scrim: clicking the canvas dismisses an auto-hide (unpinned) pane.
        MouseArea {
            id: flyoutScrim
            anchors.fill: parent
            anchors.leftMargin: tabStrip.visible ? 34 : 14
            anchors.topMargin: 14; anchors.bottomMargin: 14; anchors.rightMargin: 14
            visible: vwin.leftFlyoutOpen
            enabled: visible
            z: 40
            onClicked: vwin.leftCollapsed = true
            Rectangle { anchors.fill: parent; color: "#000000"; opacity: 0.05 }
        }

        // Drag the pane's right edge to resize it (docked or flyout).
        MouseArea {
            id: paneResizer
            visible: !vwin.canvasFull && (vwin.leftDockVisible || vwin.leftFlyoutOpen)
            enabled: visible
            z: controlPane.z + 1
            width: 10
            anchors.top: controlPane.top; anchors.bottom: controlPane.bottom
            x: controlPane.x + controlPane.width - 5
            cursorShape: Qt.SizeHorCursor
            onPositionChanged: function (m) {
                if (!pressed) return
                var p = mapToItem(controlPane.parent, m.x, m.y)
                vwin.leftExpandedWidth = Math.max(280, Math.min(680, p.x - controlPane.x))
            }
        }
}
