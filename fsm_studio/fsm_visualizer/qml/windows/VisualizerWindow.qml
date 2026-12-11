pragma ComponentBehavior: Bound

import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import FsmStudio
import UiKit

// One FSM Studio document, as an independent top-level window: define a DFA,
// lay it out (2D/3D), run a word step by step, and import/export. FSM Studio is
// multi-document (MS Word-style) — many of these windows coexist, one per open
// file — so this is created and tracked by the Main application controller, which
// owns the app-global theme/accent and the open-document set. Window chrome
// (frameless title bar, palette, resize handles, theme/accent pickers) comes from
// StudioWindow; this adds the view model, the definition/canvas UI, the document +
// undo + session logic, and the unsaved-changes guard. The title carries the
// current file so each window is identifiable (req 1).
StudioWindow {
    id: vwin
    pageId: "visualizer"
    // OS / taskbar title carries the document so each window is identifiable (req 1):
    // "<file / example / Untitled> [•]  —  FSM Studio".
    title: (vwin.displayName() || "Untitled") + (vwin.modified ? " *" : "") + "   —   FSM Studio"
    // Title-bar labels: the app name on the left, the document name on the right (after
    // the Import action) with a modified marker.
    appName: "FSM Studio"
    documentName: vwin.displayName() || "Untitled"
    documentModified: vwin.modified
    // An unsaved Knowledge example (named but not bound to a file): the title bar
    // shows an "example" tag so the first Save opening Save As isn't a surprise.
    readonly property bool isExample: vwin.exampleName.length > 0 && vwin.currentFile.length === 0
    documentIsExample: vwin.isExample
    width: 1200
    height: 820

    // The application controller (Main) + how this window should start up. These
    // are set at creation by Main.makeWindow(); exactly one of startSession /
    // startFile / startBlank is used (none => the prefilled starter example).
    property var app: null
    property int sessionId: 0
    property var startSession: null      // restore a persisted document (full working state)
    property string startFile: ""        // open this file on launch
    property bool startBlank: false      // start as a fresh, empty document
    property var startGeometry: null     // {x,y,width,height} to open at (New clones its source window)

    // ---- theme/accent (owned app-globally by Main; shown in this window's bar) ----
    themeName: vwin.app ? vwin.app.themeName : ""
    themeNames: vwin.app ? vwin.app.themeNames : []
    accentColor: UiPalette.accent
    accentIsCustom: vwin.app ? vwin.app.userAccent.a > 0 : false
    onThemeSelected: (name) => { if (vwin.app) vwin.app.setTheme(name) }
    onAccentPickRequested: { if (vwin.app) vwin.app.pickAccent(vwin) }
    onAccentResetRequested: { if (vwin.app) vwin.app.resetAccent() }
    onAccentSelected: (c) => { if (vwin.app) vwin.app.setAccent(c) }
    onHelpRequested: { if (vwin.app) vwin.app.openHelp() }

    // Path (URL string) of the document last saved or loaded; "" if none.
    property string currentFile: ""
    // Name of the Knowledge example loaded into this (unsaved) window, if any — drives
    // the title/dedup when there's no saved file. Cleared once a real file is saved/loaded.
    property string exampleName: ""
    property bool modified: false        // in-app state has diverged from the saved file
    property bool _applying: false       // suppresses change tracking while (re)loading
    property bool _ready: false          // true once startup has fully settled
    // Close-confirmation flow: veto the first close when there are unsaved changes.
    property bool _forceClose: false
    property bool _discarding: false     // closing via Discard (drop this document from restore)
    property bool canvasFull: false      // full-screen canvas
    property bool use3D: false           // swap the 2D canvas for the 3D view
    property bool editLocked: false      // scene lock (2D + 3D): block accidental node drags
    property string leftTab: "build"     // left control panel tab: "build" | "style" | "log" | "steps"
    property bool leftCollapsed: false   // control pane hidden down to the tab strip
    // Visual-Studio-style docking for the left control pane. Pinned = docked: the
    // pane sits beside the strip and pushes the graph. Unpinned = auto-hide: the
    // pane floats over the graph as a flyout, opened by clicking a tab and dismissed
    // by clicking the graph. Both states + the (drag-resizable) width persist.
    property bool leftPinned: true
    property real leftPaneWidth: 340
    readonly property bool leftDockVisible: leftPinned && !leftCollapsed && !canvasFull
    readonly property bool leftFlyoutOpen: !leftPinned && !leftCollapsed && !canvasFull
    readonly property string leftTabTitle: ({
        "build": "Build", "style": "Style", "log": "Log", "steps": "Steps",
        "analysis": "Analysis", "test": "Test", "compare": "Compare",
        "practice": "Practice", "transduce": "Transduce"
    })[leftTab] || "Build"
    // Pin/unpin keeps the pane open (so unpinning turns a dock straight into a flyout).
    function togglePinned() { vwin.leftPinned = !vwin.leftPinned; vwin.leftCollapsed = false }
    // Tab-strip click: open the tab; in auto-hide, clicking the already-open tab closes it.
    function selectTab(t) {
        if (!vwin.leftPinned && !vwin.leftCollapsed && vwin.leftTab === t) { vwin.leftCollapsed = true; return }
        vwin.leftTab = t
        vwin.leftCollapsed = false
    }
    // A previewed teaching transform (NFA→DFA / minimize): the result form-map
    // awaiting Apply, plus a label for the Steps panel. Null when none is pending.
    // The machine on the canvas is unchanged until applyPending() loads this.
    property var pendingDef: null
    property string pendingKind: ""      // "convert" | "minimize" (for the Steps header)
    property string regexError: ""       // last Regex → NFA parse error (shown by the field)
    property string grammarError: ""     // last Grammar → NFA parse error (shown by the field)

    function currentFileName() {
        return currentFile.length ? decodeURIComponent(currentFile.toString().split('/').pop()) : ""
    }
    // Title / identity: the saved file name, else the loaded example name, else "".
    function displayName() { return vwin.currentFileName() || vwin.exampleName }

    // A fresh, unsaved document — no file, no example, no edits. Opening a file (or an
    // example) reuses such a window instead of spawning another empty one.
    function isBlank() {
        return vwin.currentFile.length === 0 && vwin.exampleName.length === 0 && !vwin.modified
    }

    // Load a Knowledge example as a named, unsaved document: reuse openDefinition, then
    // tag it with the example file name (for the title + single-window dedup in Main).
    // Not marked modified — it's a pristine example until the user edits it.
    function openExample(def, name) {
        vwin.openDefinition(def)
        vwin.exampleName = name || ""
        vwin.modified = false
    }

    // Append a symbol to the run word and advance onto it. Used by the Log pane's
    // Steps chips (the run word lives in `graph`, the single source of truth); mirrors
    // the former canvas Steps palette's appendRunToken.
    function appendRunToken(sym) {
        if (!ctl) return
        var w = graph.runWord.trim()
        graph.runWord = (w.length ? w + " " : "") + sym
        ctl.loadWord(graph.runWord)
        ctl.seek(ctl.runLen)
    }

    FsmViewModel { id: ctl }
    // Expose the view-model so sibling windows (the Compare tab) can read this
    // document's built machine via app.windows[i].controller.
    property alias controller: ctl

    // Neutral place to park keyboard focus. Clicking an empty area of the Build
    // form focuses this (via a TapHandler), which deselects any text box so the
    // pane scrolls again. A top-level, size-less item so it never affects layout.
    Item { id: focusSink }

    // True while a text box owns the focus (TextField derives from TextInput,
    // TextArea from TextEdit) — gates the single-key transport shortcuts below so
    // Space / arrows / Home type into the field instead of driving playback.
    // Reactive: activeFocusItem notifies, so the shortcut `enabled` bindings follow.
    readonly property bool editingText: {
        const fi = vwin.activeFocusItem
        return !!fi && (fi instanceof TextInput || fi instanceof TextEdit)
    }

    // Zoom the left control pane (Build / Style / Log) from the keyboard, mirroring
    // the Ctrl+wheel zoom handled inside ZoomPane. Window-scoped so they fire
    // regardless of which field has focus.
    Shortcut { sequences: ["Ctrl++", "Ctrl+="]; onActivated: leftZoomPane.zoomIn() }
    Shortcut { sequence: "Ctrl+-"; onActivated: leftZoomPane.zoomOut() }
    Shortcut { sequence: "Ctrl+0"; onActivated: leftZoomPane.resetZoom() }

    // The per-document working state is persisted centrally by Main (which stores
    // every open window's document so they all reopen on next launch); this window
    // just reports its state up through sessionDocument() / autosaveSession().
    //
    // Persist the draggable canvas panes' positions across sessions.
    Settings {
        category: "canvasPanes"
        property alias infoX: graph.infoX
        property alias infoY: graph.infoY
        property alias legendX: graph.legendX
        property alias legendY: graph.legendY
        property alias edgeEditX: graph.edgeEditX
        property alias edgeEditY: graph.edgeEditY
        property alias layoutX: graph.layoutX
        property alias layoutY: graph.layoutY
        property alias zoomX: graph.zoomX
        property alias zoomY: graph.zoomY
        property alias ctrlX: graph.ctrlX
        property alias ctrlY: graph.ctrlY
        property alias animX: graph.animX
        property alias animY: graph.animY
    }
    // Persist the split sizes (fresh keys so the pre-redesign layout isn't restored)
    // and the active left tab.
    Settings {
        id: panelLayout
        category: "panels"
        property alias leftPinned: vwin.leftPinned        // docked vs auto-hide
        property alias leftPaneWidth: vwin.leftPaneWidth  // drag-resized pane width
        property alias leftTab: vwin.leftTab
        property alias leftCollapsed: vwin.leftCollapsed
        property alias leftZoom: leftZoomPane.zoom   // control-pane zoom level
    }

    function rebuild() {
        // Re-derive the machine + visualization from the current form text. On their
        // own, ctl.build() calls stopRun() and clears the loaded word, and graph's
        // populate() fires its change hooks — so a bare Build/Update (or an export's
        // reflect-the-form rebuild) would kill the Run overlay's transport
        // (runLen -> 0, the "step N / M" badge blanks) and flag the document modified
        // even when nothing actually changed. So snapshot the run word + step cursor
        // and the modified flag, guard change-tracking across the rebuild, then
        // restore them. Form *edits* still mark the document modified through the
        // fields' onTextChanged; the act of building does not. Callers that mean to
        // change the run (convertToDfa, openDefinition, applyDocument) set
        // graph.runWord to the new word and reload it around this.
        var word = graph.runWord
        var cursor = ctl.runCursor
        var wasModified = vwin.modified
        var prevApplying = vwin._applying     // applyDocument() already guards; don't clear its guard
        vwin._applying = true
        // Gate progressive instantiation around the build: renderCount drops to 0
        // before definitionChanged publishes the transitions, then populate() ramps
        // them in across event-loop ticks. Small machines show at once.
        graph.beginLoad()
        ctl.build(buildTab.symbolsText, buildTab.statesText, buildTab.transitionsText,
                  buildTab.initialText, buildTab.acceptText, buildTab.actionsText, buildTab.strict)
        graph.populate()
        // Re-load the run word against the freshly built machine so the transport
        // survives the rebuild. Only when the build succeeded — a failed build leaves
        // no machine, so the word stays cleared (runLen 0) and the transport reads as
        // dead, matching the invalid state. The textbox keeps the word either way.
        if (ctl.built) {
            ctl.loadWord(word)
            if (cursor > 0) ctl.seek(cursor)
        }
        vwin._applying = prevApplying
        vwin.modified = wasModified
        // A blocked or warned build shows its messages at the bottom of the Build
        // form; bring them into view (deferred so the frames' height is laid out
        // first) so the user isn't left staring at an unchanged form.
        if (ctl.error.length > 0 || ctl.warnings.length > 0)
            Qt.callLater(scrollBuildToBottom)
    }

    // Scroll the Build form all the way down — used to reveal the error/warning
    // panes after a build that reported problems.
    function scrollBuildToBottom() {
        var f = buildTab.buildScroll.contentItem   // the ScrollView's internal Flickable
        if (!f) return
        f.contentY = Math.max(0, f.contentHeight - f.height)
    }

    // The 0-based text line under point `pt` (in `area`'s local coordinates). With
    // NoWrap this is the paragraph/block index, matching the parser's line numbers.
    function lineAtPoint(area, pt) {
        var pos = area.positionAt(pt.x, pt.y)
        return area.text.substring(0, pos).split('\n').length - 1
    }

    // Drive a diagnostic hover tooltip: show the last build's message(s) for the
    // line under the cursor, or hide it on a clean line / when not hovering.
    // `field` selects the view-model lookup ("transitions" or "actions").
    function updateDiagTip(area, tip, pt, hovered, field) {
        if (!hovered) { tip.visible = false; return }
        var line = vwin.lineAtPoint(area, pt)
        var msg = (field === "actions") ? ctl.actionMessageAt(line) : ctl.transitionMessageAt(line)
        if (msg.length === 0) { tip.visible = false; tip.diagLine = -1; return }
        tip.text = msg
        tip.x = pt.x + 14
        tip.y = pt.y + 16
        tip.diagLine = line
        tip.visible = true
    }

    // Scroll the Build form by `dy` wheel units. The form's text boxes otherwise
    // trap the wheel; each unfocused box forwards here so hovering-and-scrolling
    // moves the whole pane. A box only scrolls itself once it has focus (clicked).
    function scrollBuildPane(dy) {
        var f = buildTab.buildScroll.contentItem   // the ScrollView's internal Flickable
        if (!f) return
        f.contentY = Math.max(0, Math.min(Math.max(0, f.contentHeight - f.height), f.contentY - dy))
    }

    // Preview the equivalent DFA (subset construction): record the derivation and
    // open the Steps tab, leaving the current NFA on the canvas until Apply. No-op
    // when nothing is built / already a DFA.
    function convertToDfa() {
        var def = ctl.convertToDfa()
        if (!def || def.states === undefined) return
        vwin.pendingDef = def
        vwin.pendingKind = "convert"
        vwin.leftTab = "steps"
        vwin.leftCollapsed = false
    }

    // Preview the ε-free NFA (ε-removal) the same preview-then-Apply way as Convert.
    function removeEpsilon() {
        var def = ctl.removeEpsilon()
        if (!def || def.states === undefined) return
        vwin.pendingDef = def
        vwin.pendingKind = "removeEps"
        vwin.leftTab = "steps"
        vwin.leftCollapsed = false
    }

    // Preview the completed (total) DFA — missing moves routed to a ∅ dead state.
    function completeDfa() {
        var def = ctl.completeDfa()
        if (!def || def.states === undefined) return
        vwin.pendingDef = def
        vwin.pendingKind = "complete"
        vwin.leftTab = "steps"
        vwin.leftCollapsed = false
    }

    // Preview the minimal DFA (Moore partition refinement) the same way.
    function minimize() {
        var def = ctl.minimize()
        if (!def || def.states === undefined) return
        vwin.pendingDef = def
        vwin.pendingKind = "minimize"
        vwin.leftTab = "steps"
        vwin.leftCollapsed = false
    }

    // Preview the DFA learned by Angluin's L✶ (active learning from membership +
    // equivalence queries). Same preview-then-Apply flow as Convert / Minimize; the
    // Steps tab narrates the observation table. A safety-cap error is just logged.
    function learnDfa() {
        var def = ctl.learnDfa()
        if (def && def.error !== undefined) { ctl.logMessage("[learn] " + def.error); return }
        if (!def || def.states === undefined) return
        vwin.pendingDef = def
        vwin.pendingKind = "learn"
        vwin.leftTab = "steps"
        vwin.leftCollapsed = false
    }

    // Load the previewed transform's result into the form and rebuild, then clear
    // the preview (the canvas now shows the result, so the class tint no longer
    // applies). Returns to the Build tab.
    function applyPending() {
        var def = vwin.pendingDef
        if (!def) return
        buildTab.symbolsText = def.symbols || ""
        buildTab.statesText = def.states || ""
        buildTab.transitionsText = def.transitions || ""
        buildTab.initialText = def.initial || ""
        buildTab.acceptText = def.accept || ""
        buildTab.actionsText = ""
        graph.runWord = ""
        ctl.logMessage(vwin.pendingKind === "minimize"
                       ? "[minimize] minimal DFA via partition refinement"
                       : vwin.pendingKind === "learn"
                         ? "[learn] minimal DFA via Angluin L✶"
                         : vwin.pendingKind === "removeEps"
                           ? "[ε-removal] ε-NFA → equivalent ε-free NFA"
                           : vwin.pendingKind === "complete"
                             ? "[complete] partial DFA → total DFA (added ∅ dead state)"
                             : "[convert] NFA → DFA via subset construction")
        vwin.clearTransform()
        vwin.rebuild()
        ctl.loadWord("")
    }

    // Dismiss a previewed transform without applying it.
    function cancelPending() {
        vwin.clearTransform()
    }

    // Build an ε-NFA from the Regex field (Thompson's construction) and load it
    // into the form. Unlike Convert/Minimize this applies immediately (there is no
    // prior machine to preview over); the recorded derivation then narrates the
    // construction in the Steps tab and highlights the new NFA's states. A parse
    // error is shown under the field and nothing is built.
    function buildFromRegex() {
        var def = ctl.regexToNfa(buildTab.regexText)
        if (def && def.error !== undefined) { vwin.regexError = def.error; return }
        vwin.regexError = ""
        if (!def || def.states === undefined) return
        buildTab.symbolsText = def.symbols || ""
        buildTab.statesText = def.states || ""
        buildTab.transitionsText = def.transitions || ""
        buildTab.initialText = def.initial || ""
        buildTab.acceptText = def.accept || ""
        buildTab.actionsText = ""
        graph.runWord = ""
        graph.clearAbbrev()
        vwin.pendingDef = null       // applied directly; the derivation highlights the result
        vwin.pendingKind = ""
        ctl.logMessage("[regex] " + buildTab.regexText + " → NFA (Thompson)")
        vwin.rebuild()
        ctl.loadWord("")
        vwin.leftTab = "steps"
        vwin.leftCollapsed = false
    }

    // Derive a regular expression from the current machine (state elimination) and
    // put it in the Regex field — copyable, and ready to round-trip with → NFA.
    // The machine on the canvas is unchanged; the Steps tab narrates the
    // elimination and highlights each state as it is removed.
    function toRegex() {
        if (!ctl.built) return
        var rx = ctl.toRegex()
        if (rx.length === 0) return
        buildTab.regexText = rx
        vwin.regexError = ""
        vwin.pendingDef = null       // no form change; the derivation is over the current machine
        vwin.pendingKind = ""
        ctl.logMessage("[regex] FSM → " + rx + "  (state elimination)")
        vwin.leftTab = "steps"
        vwin.leftCollapsed = false
    }

    // Build an ε-NFA from the Grammar field (right-linear grammar → NFA) and load it
    // into the form, exactly like buildFromRegex. The derivation narrates the
    // nonterminal→state mapping in the Steps tab; a parse / non-right-linear error is
    // shown under the field and nothing is built.
    function buildFromGrammar() {
        var def = ctl.grammarToNfa(buildTab.grammarText)
        if (def && def.error !== undefined) { vwin.grammarError = def.error; return }
        vwin.grammarError = ""
        if (!def || def.states === undefined) return
        buildTab.symbolsText = def.symbols || ""
        buildTab.statesText = def.states || ""
        buildTab.transitionsText = def.transitions || ""
        buildTab.initialText = def.initial || ""
        buildTab.acceptText = def.accept || ""
        buildTab.actionsText = ""
        graph.runWord = ""
        graph.clearAbbrev()
        vwin.pendingDef = null       // applied directly; the derivation highlights the result
        vwin.pendingKind = ""
        ctl.logMessage("[grammar] right-linear grammar → NFA")
        vwin.rebuild()
        ctl.loadWord("")
        vwin.leftTab = "steps"
        vwin.leftCollapsed = false
    }

    // Derive a right-linear grammar from the current machine and put it in the Grammar
    // field — copyable, and ready to round-trip with → NFA. The machine on the canvas
    // is unchanged; the Steps tab narrates the state→nonterminal mapping.
    function toGrammar() {
        if (!ctl.built) return
        var g = ctl.toGrammar()
        if (g.length === 0) return
        buildTab.grammarText = g
        vwin.grammarError = ""
        vwin.pendingDef = null       // no form change; the derivation is over the current machine
        vwin.pendingKind = ""
        ctl.logMessage("[grammar] FSM → right-linear grammar")
        vwin.leftTab = "steps"
        vwin.leftCollapsed = false
    }

    // Narrate the Myhill–Nerode distinguishability table over the current machine in
    // the Steps tab (no machine change — it explains what Minimize would merge). The
    // derivation tints the canvas by equivalence class as you scrub.
    function distinguish() {
        if (!ctl.built) return
        ctl.showDistinguishability()
        vwin.pendingDef = null       // pure insight; nothing to apply
        vwin.pendingKind = ""
        ctl.logMessage("[nerode] distinguishability table")
        vwin.leftTab = "steps"
        vwin.leftCollapsed = false
    }

    // Drop any previewed transform + its derivation and the canvas class tint.
    // Called on Apply/Dismiss and on any manual Build / Open / Clear so a stale
    // preview never lingers. Returns the Steps tab to Build.
    function clearTransform() {
        vwin.pendingDef = null
        vwin.pendingKind = ""
        ctl.clearDerivation()
        if (graph) graph.classColors = ({})
        if (graph3d) graph3d.classColors = ({})
        if (vwin.leftTab === "steps") vwin.leftTab = "build"
    }

    // One-shot hint for the Steps panel: which step to open a freshly installed
    // derivation on (-1 = the first, the default). Consumed by DerivationPanel.
    property int derivationFocus: -1

    // Install a derivation computed elsewhere (the Compare tab's product construction)
    // as this window's Steps narration and jump to the Steps tab, so a freshly opened
    // result window narrates the build and tints the distinguishing path on its canvas.
    // `focusStep` opens the panel on a specific step (e.g. the verdict). Called by
    // Main.openComputed after openDefinition (which clears any derivation).
    function installDerivation(steps, focusStep) {
        if (!steps || !steps.length) return
        vwin.derivationFocus = (focusStep !== undefined) ? focusStep : -1   // set before setDerivation fires onStepsChanged
        ctl.setDerivation(steps)
        vwin.leftTab = "steps"
        vwin.leftCollapsed = false
    }

    // Load an Example's definition (from the Knowledge window's deep-link) into the
    // form and build it; the caller shows/raises this window.
    function openDefinition(def) {
        vwin.clearTransform()       // drop any previewed transform from the previous machine
        buildTab.symbolsText = def.symbols || ""
        buildTab.statesText = def.states || ""
        buildTab.transitionsText = def.transitions || ""
        buildTab.initialText = def.initial || ""
        buildTab.acceptText = def.accept || ""
        buildTab.actionsText = def.actions || ""           // examples may ship entry/exit actions
        graph.runWord = def.word || ""                 // ...and a preloaded run word
        graph.clearAbbrev()         // a fresh machine: no carried-over display aliases
        vwin.currentFile = ""       // a fresh, unsaved machine from the library
        vwin.exampleName = ""       // openExample re-tags; a bare call resets the name
        vwin.rebuild()
        // Transducer examples ship their outputs (Moore/Mealy) alongside the
        // structure; a plain example clears any carried-over outputs.
        if (def.transducer) {
            ctl.transducerKind = def.transducer.kind || "moore"
            ctl.mooreOutputs = def.transducer.moore || ""
            ctl.mealyOutputs = def.transducer.mealy || ""
            ctl.transducerOverlay = !!def.transducer.overlay
        } else {
            ctl.mooreOutputs = ""; ctl.mealyOutputs = ""; ctl.transducerOverlay = false
        }
        ctl.loadWord(def.word || "")
    }

    // On launch, start up per how Main created this window: restore a persisted
    // document (latest in-app edits), open a given file, start blank, or — the
    // first-launch fallback — build the prefilled starter example. Runs while the
    // window is still hidden.
    Component.onCompleted: {
        var ok = false
        if (vwin.startSession) {
            ok = applyDocument(vwin.startSession)
            if (ok) {
                vwin.currentFile = vwin.startSession.file || ""
                vwin.exampleName = vwin.startSession.exampleName || ""
                vwin.modified = !!vwin.startSession.modified
                vwin.restoreGeometry(vwin.startSession.window)   // reopen where it was
            }
        } else {
            // A new window (blank / opened file / first-run example). New clones its
            // source window's geometry (startGeometry); otherwise open at the
            // remembered size/position (cascaded for extra windows). A restored
            // session instead keeps its own geometry (above).
            if (vwin.startGeometry) vwin.restoreGeometry(vwin.startGeometry)
            else if (vwin.app) vwin.restoreGeometry(vwin.app.nextGeometry())
            if (vwin.startFile.length) ok = loadDocument(vwin.startFile)
            else if (vwin.startBlank) { clearDocument(); ok = true }   // fresh, empty (MS Word's New)
        }
        if (!ok) rebuild()                  // first-run example: build the prefilled form
        Qt.callLater(function () { vwin._ready = true })
    }
    onClosing: function (close) {        // confirm before losing unsaved changes
        // Skip the guard for a read-only example (no file to save back to — the user
        // must Save As to keep edits, so closing just drops them, no prompt).
        if (vwin.modified && !vwin.isExample && !vwin._forceClose) {
            close.accepted = false
            // Save first-then-close, vs Discard (drop this document so it isn't
            // restored). Both proceed to close; the flag tells Main which it was.
            confirmUnsaved(function () { vwin._forceClose = true; vwin.close() },
                           function () { vwin._discarding = true; vwin._forceClose = true; vwin.close() })
            return
        }
        autosaveTimer.stop()   // no late autosave can resurrect a discarded document
        if (vwin.app) vwin.app.windowClosed(vwin, vwin._discarding)
    }

    // ---- Generic "unsaved changes" guard (used by close and Load) ----
    property var _saveProceed: null
    property var _discardProceed: null
    property bool _savePending: false
    function confirmUnsaved(proceed, onDiscard) {
        if (!vwin.modified) { proceed(); return }
        vwin._saveProceed = proceed
        vwin._discardProceed = onDiscard || proceed
        unsavedDlg.open()
    }
    function _doSaveProceed() {
        vwin._savePending = true
        if (vwin.currentFile.length) saveDocument(vwin.currentFile)
        else dlgs.saveAs()
    }
    function _finishSaveProceed() {
        vwin._savePending = false
        var p = vwin._saveProceed; vwin._saveProceed = null; vwin._discardProceed = null
        if (p) p()
    }
    function _doDiscardProceed() {
        var p = vwin._discardProceed; vwin._saveProceed = null; vwin._discardProceed = null
        if (p) p()
    }
    function _cancelGuard() { vwin._saveProceed = null; vwin._discardProceed = null; vwin._savePending = false }
    Dialog {
        id: unsavedDlg
        modal: true
        padding: 0
        width: 400
        closePolicy: Popup.CloseOnEscape          // Esc = cancel; the 3 buttons are the way out
        // Centre on open; once the user drags the header we honour _x/_y instead.
        property bool _dragged: false
        property real _x: 0
        property real _y: 0
        x: _dragged ? _x : Math.round((vwin.width - width) / 2)
        y: _dragged ? _y : Math.round((vwin.height - height) / 2)
        onAboutToShow: _dragged = false
        onRejected: vwin._cancelGuard()            // Escape key path

        background: Rectangle {
            color: Theme.panelBg
            border.color: Theme.panelBorder
            border.width: 1
            radius: 10
        }

        // Title bar: accent background, left-aligned title, and a drag region so the
        // dialog can be moved.
        header: Item {
            implicitHeight: 42
            Rectangle {                       // accent bar, top corners rounded to match the dialog
                anchors.fill: parent
                anchors { topMargin: 1; leftMargin: 1; rightMargin: 1 }
                color: Theme.accent
                radius: 9
                Rectangle {                   // square off the bottom so only the top is rounded
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                    height: parent.radius; color: Theme.accent
                }
            }
            Label {
                anchors { left: parent.left; leftMargin: 16; verticalCenter: parent.verticalCenter }
                text: "Unsaved changes"
                color: Theme.accentText; font.bold: true; font.pixelSize: 14
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.SizeAllCursor
                property real sx: 0
                property real sy: 0
                onPressed: function (mouse) {
                    sx = mouse.x; sy = mouse.y
                    unsavedDlg._x = unsavedDlg.x; unsavedDlg._y = unsavedDlg.y
                    unsavedDlg._dragged = true
                }
                onPositionChanged: function (mouse) {
                    unsavedDlg._x += mouse.x - sx     // self-correcting: the header moves with the dialog
                    unsavedDlg._y += mouse.y - sy
                }
            }
        }

        // Centred message (title stays left, per request).
        contentItem: Label {
            padding: 22
            text: "“" + (vwin.currentFileName() || "Untitled") + "” has unsaved changes.\nSave them before continuing?"
            color: Theme.textPrimary
            wrapMode: Text.WordWrap
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }

        // Themed buttons (UiKit), right-aligned with Save as the primary action. All
        // three share the widest button's width so they line up evenly.
        footer: Item {
            implicitHeight: 58
            RowLayout {
                id: btnRow
                anchors { fill: parent; leftMargin: 16; rightMargin: 16; topMargin: 4; bottomMargin: 14 }
                spacing: 8
                readonly property real btnW: Math.max(cancelBtn.implicitWidth, discardBtn.implicitWidth, saveBtn.implicitWidth)
                Item { Layout.fillWidth: true }
                UiButton { id: cancelBtn; text: "Cancel"; Layout.preferredWidth: btnRow.btnW; onClicked: { unsavedDlg.close(); vwin._cancelGuard() } }
                UiButton { id: discardBtn; text: "Discard"; Layout.preferredWidth: btnRow.btnW; onClicked: { unsavedDlg.close(); vwin._doDiscardProceed() } }
                UiButton { id: saveBtn; text: "Save"; highlighted: true; Layout.preferredWidth: btnRow.btnW; onClicked: { unsavedDlg.close(); vwin._doSaveProceed() } }
            }
        }
    }

    // Track user edits -> session autosave + "modified" flag.
    Connections { target: graph; function onChanged() { vwin.markModified() } }
    Connections { target: graph; function onRunWordChanged() { vwin.markModified() } }
    Connections { target: graph3d; function onChanged() { vwin.markModified() } }
    Connections { target: ctl; function onStepIntervalChanged() { vwin.markModified() } }

    // Note: playback/stepping no longer force the Log tab into view. The pane stays
    // wherever the user left it — auto-revealing it was noisy and clashed with
    // full-screen playback. The user opens Log via its TabToggle when they want it.
    // The theme is an app-global preference, not document state, so changing it
    // must not flag the document modified (and it isn't saved into the file).

    onCanvasFullChanged: {
        visibility = canvasFull ? Window.FullScreen : Window.Windowed
        graph.fitMode = true     // re-fit the diagram to the new canvas size after switching
    }
    Shortcut { sequence: "Escape"; enabled: vwin.canvasFull; onActivated: vwin.canvasFull = false }
    Shortcut { sequences: [ StandardKey.Undo ]; onActivated: vwin.undo() }
    Shortcut { sequences: [ StandardKey.Redo ]; onActivated: vwin.redo() }
    // Multi-document shortcuts (MS Word-style): new window, open a file, save.
    // sequences:[] binds every platform combo a StandardKey carries (some map to
    // more than one), avoiding the "only binding to one of multiple" warning.
    Shortcut { sequences: [ StandardKey.New ]; onActivated: if (vwin.app) vwin.app.newWindow(vwin) }
    Shortcut { sequences: [ StandardKey.Open ]; onActivated: dlgs.load() }
    Shortcut { sequences: [ StandardKey.Save ]; onActivated: vwin.save() }

    // Playback transport from the keyboard (mirrors the on-canvas Run pane):
    // Space = play/pause, ←/→ = step back/forward, Home = restart. All gated on
    // `editingText` so they never steal keys from the Build/Run-word text boxes,
    // and on the same built/cursor conditions as the transport buttons.
    Shortcut {
        sequence: "Space"; autoRepeat: false
        enabled: !vwin.editingText && ctl.built && ctl.runLen > 0
        onActivated: { if (ctl.running) ctl.pause(); else ctl.play() }
    }
    Shortcut {
        sequence: "Left"
        enabled: !vwin.editingText && ctl.built && ctl.runCursor > 0
        onActivated: ctl.stepBack()
    }
    Shortcut {
        sequence: "Right"
        enabled: !vwin.editingText && ctl.built && ctl.runCursor < ctl.runLen
        onActivated: ctl.stepForward()
    }
    Shortcut {
        sequence: "Home"; autoRepeat: false
        enabled: !vwin.editingText && ctl.built && ctl.runLen > 0 && (ctl.runCursor > 0 || ctl.running)
        onActivated: ctl.restart()
    }

    // All dialogs (colour pickers, save/load, code preview, import/export pickers).
    Dialogs { id: dlgs; win: vwin; ctl: ctl; graph: graph; graph3d: graph3d }

    // The full document (definition + layout + colors + run + theme + window).
    function documentData() {
        return {
            version: 1,
            definition: {
                symbols: buildTab.symbolsText, states: buildTab.statesText,
                transitions: buildTab.transitionsText, initial: buildTab.initialText, accept: buildTab.acceptText,
                actions: buildTab.actionsText
            },
            view: graph.exportState(),
            view3d: graph3d.exportState3D(),
            run: { stepInterval: ctl.stepInterval, word: graph.runWord },
            // Transducer outputs layered on the machine (Moore per-state / Mealy
            // per-transition text), plus the kind and canvas-overlay toggle.
            transducer: { kind: ctl.transducerKind, moore: ctl.mooreOutputs,
                          mealy: ctl.mealyOutputs, overlay: ctl.transducerOverlay },
            // Theme + accent are app-global preferences (persisted in Main's Settings),
            // deliberately NOT per-document: a machine's file shouldn't carry — or, on
            // load, hijack — the user's chosen theme/accent. Only genuine per-machine
            // view state (3D toggle, scene lock) lives here.
            ui: { use3D: vwin.use3D, locked: vwin.editLocked },
            window: { x: vwin.x, y: vwin.y, width: vwin.width, height: vwin.height }
        }
    }

    // Apply a document object to the UI. Guarded so it doesn't flag "modified".
    function applyDocument(d) {
        if (!d || !d.definition)
            return false
        vwin.clearTransform()       // a restored/opened document drops any live preview
        vwin._applying = true
        var def = d.definition
        buildTab.symbolsText = def.symbols || ""
        buildTab.statesText = def.states || ""
        buildTab.transitionsText = def.transitions || ""
        buildTab.initialText = def.initial || ""
        buildTab.acceptText = def.accept || ""
        buildTab.actionsText = def.actions || ""
        rebuild()
        if (d.run && d.run.stepInterval) ctl.stepInterval = d.run.stepInterval
        if (d.transducer) {
            ctl.transducerKind = d.transducer.kind || "moore"
            ctl.mooreOutputs = d.transducer.moore || ""
            ctl.mealyOutputs = d.transducer.mealy || ""
            ctl.transducerOverlay = !!d.transducer.overlay
        } else {
            ctl.mooreOutputs = ""; ctl.mealyOutputs = ""; ctl.transducerOverlay = false
        }
        graph.importState(d.view)
        graph3d.importState3D(d.view3d)
        graph.runWord = (d.run && d.run.word !== undefined) ? d.run.word : ""
        ctl.loadWord(graph.runWord)
        // Theme + accent are app-global; the live selection is kept, not overridden
        // by the document. (Legacy files may still carry ui.themeName/accent; ignored.)
        if (d.ui && d.ui.use3D !== undefined) vwin.use3D = d.ui.use3D
        if (d.ui && d.ui.locked !== undefined) vwin.editLocked = d.ui.locked
        vwin._applying = false
        return true
    }

    // Restore this window's own geometry (per-document now that many windows
    // coexist). Only used on session restore — opening a file into an existing
    // window shouldn't make it jump. clampToScreen() (StudioWindow) rescues it if
    // the saved rect lands off-screen.
    function restoreGeometry(w) {
        if (!w) return
        if (w.width) vwin.width = w.width
        if (w.height) vwin.height = w.height
        if (w.x !== undefined) vwin.x = w.x
        if (w.y !== undefined) vwin.y = w.y
    }

    function saveDocument(url) {
        ctl.saveToFile(url, documentData())
        vwin.currentFile = "" + url
        vwin.exampleName = ""         // now a real saved file, not an example
        vwin.modified = false
        autosaveSession()
        if (vwin._savePending) Qt.callLater(vwin._finishSaveProceed)
    }

    function save() {
        if (vwin.currentFile.length) saveDocument(vwin.currentFile)
        else dlgs.saveAs()
    }

    function clearDocument() {
        vwin.clearTransform()
        vwin._applying = true          // wiping the fields must not flag the doc modified
        buildTab.symbolsText = ""; buildTab.statesText = ""
        buildTab.transitionsText = ""; buildTab.initialText = ""
        buildTab.acceptText = ""; buildTab.actionsText = ""
        graph.runWord = ""
        ctl.clearAll()
        ctl.loadWord("")
        vwin.currentFile = ""
        vwin.exampleName = ""
        vwin._applying = false
        // A cleared document is a fresh blank slate — like a New window, not an
        // edited file — so it reads as isBlank() and Open loads into THIS window
        // instead of spawning another (and the title drops the unsaved "*").
        vwin.modified = false
        autosaveSession()
    }

    // Start a Practice exercise from a blank slate: clear the machine, prefill the
    // alphabet Σ the exercise works over, and switch to the Build tab so the user
    // can design their answer. The Practice tab keeps the task + Check button.
    function startExercise(symbolsCsv) {
        vwin.clearTransform()
        buildTab.symbolsText = symbolsCsv || ""
        buildTab.statesText = ""
        buildTab.transitionsText = ""
        buildTab.initialText = ""
        buildTab.acceptText = ""
        buildTab.actionsText = ""
        graph.runWord = ""
        ctl.clearAll()
        ctl.loadWord("")
        vwin.leftTab = "build"
        vwin.leftCollapsed = false
    }

    function loadDocument(url) {
        if (!applyDocument(ctl.loadFromFile(url)))
            return false
        vwin.currentFile = "" + url
        vwin.exampleName = ""         // a real file now, not an example
        vwin.modified = false
        autosaveSession()
        return true
    }

    function importDefFromUrl(url, format) {
        var text = ctl.readTextFromFile(url)
        var def = (format === "jflap") ? ctl.importJflap(text)
                  : (format === "dot") ? ctl.importDot(text)
                  : ctl.importCpp(text)
        if (!def || def.states === undefined) {
            var what = format === "jflap" ? "JFLAP automaton"
                       : (format === "dot" ? "DOT graph" : "fsm::dfa definition")
            ctl.logMessage("[import] no " + what + " recognised")
            return false
        }
        buildTab.symbolsText = def.symbols || ""
        buildTab.statesText = def.states || ""
        buildTab.transitionsText = def.transitions || ""
        buildTab.initialText = def.initial || ""
        buildTab.acceptText = def.accept || ""
        rebuild()
        vwin.markModified()
        return true
    }

    function exportPng(url) {
        var path = decodeURIComponent(("" + url).replace(/^file:\/\/\/?/, ""))
        var scale = Math.min(2, 4096 / Math.max(1, graph.width, graph.height))
        var ok = graph.grabToImage(function (result) {
            if (result && result.saveToFile(path))
                ctl.logMessage("[export] wrote " + path)
            else
                ctl.logMessage("[export] PNG save failed: " + path)
        }, Qt.size(Math.round(graph.width * scale), Math.round(graph.height * scale)))
        if (!ok) ctl.logMessage("[export] could not grab the diagram")
    }

    // Export a printable PDF handout: grab the active canvas (2D or 3D) to a temp
    // PNG, then let the view-model lay out the title + diagram + definition (+ a
    // language-property summary) and write the PDF. `url` is the chosen .pdf path.
    function exportHandout(url) {
        rebuild()
        var view = vwin.use3D ? graph3d : graph
        var title = (vwin.displayName && vwin.displayName()) || "Finite automaton"
        var png = ctl.tempFilePath("png")
        var scale = Math.min(2, 4096 / Math.max(1, view.width, view.height))
        var ok = view.grabToImage(function (result) {
            var saved = !!(result && result.saveToFile(png))
            ctl.exportHandoutPdf(url, title, saved ? png : "", true)
        }, Qt.size(Math.round(view.width * scale), Math.round(view.height * scale)))
        if (!ok) ctl.logMessage("[export] could not grab the diagram for the handout")
    }

    // ---- Session autosave (full working state) ----
    // The document object Main persists for this window (so it reopens on launch).
    function sessionDocument() {
        var d = documentData()
        d.file = vwin.currentFile
        d.exampleName = vwin.exampleName
        d.modified = vwin.modified
        return d
    }
    // Re-persist the whole open-document set through Main (debounced by the caller).
    function autosaveSession() {
        if (vwin.app) vwin.app.saveSessions()
    }
    // Route an Open-dialog choice through Main so it opens in a new window (or
    // reuses this one when it's blank). Falls back to in-place load if detached.
    function openFromDialog(url) {
        if (vwin.app) vwin.app.openFile(url, vwin)
        else vwin.loadDocument(url)
    }
    function markModified() {
        if (vwin._applying || !vwin._ready) return
        vwin.modified = true
        autosaveTimer.restart()
    }
    Timer {
        id: autosaveTimer; interval: 800
        onTriggered: { vwin.autosaveSession(); vwin.pushUndo() }
    }

    // ---- Undo / redo of the view layout (positions, edge overrides, style, colors) ----
    property var _undo: []
    property var _redo: []
    readonly property bool canUndo: _undo.length > 1
    readonly property bool canRedo: _redo.length > 0

    function _viewStr() {
        var v3 = graph3d.exportState3D()
        delete v3.camPos; delete v3.camOrigin
        // Include the run word so clearing / editing it is undoable too.
        return JSON.stringify({ v2: graph.exportState(), v3: v3, word: graph.runWord })
    }
    function initUndo() { _undo = [_viewStr()]; _redo = [] }
    function pushUndo() {
        var s = _viewStr()
        if (_undo.length && _undo[_undo.length - 1] === s) return
        var u = _undo.slice(); u.push(s); if (u.length > 60) u.shift()
        _undo = u; _redo = []
    }
    function _applyView(s) {
        vwin._applying = true
        var o = JSON.parse(s)
        // Only re-import a view that actually changed. importState3D re-runs the 3D
        // layout, so re-importing an unchanged view on a word-only undo step would
        // reframe the 3D scene for no reason. Compare against the current state
        // (v3 with camera stripped, matching _viewStr()).
        if (JSON.stringify(o.v2) !== JSON.stringify(graph.exportState()))
            graph.importState(o.v2)
        var cur3 = graph3d.exportState3D(); delete cur3.camPos; delete cur3.camOrigin
        if (JSON.stringify(o.v3) !== JSON.stringify(cur3))
            graph3d.importState3D(o.v3)
        if (o.word !== undefined && o.word !== graph.runWord) {
            graph.runWord = o.word
            ctl.loadWord(o.word)
        }
        vwin._applying = false
        vwin.modified = true
        autosaveSession()
    }
    function flushUndo() {
        if (vwin._applying || !vwin._ready) return
        autosaveTimer.stop()
        autosaveSession()
        pushUndo()
    }
    Connections { target: graph; function onCommitted() { vwin.flushUndo() } }
    Connections { target: graph3d; function onCommitted() { vwin.flushUndo() } }

    // Clear the run word as a single, undoable action: snapshot the current word,
    // clear it, then snapshot the empty state — so Ctrl+Z restores it even if the
    // word was edited within the autosave debounce window (a mispressed Clear).
    function clearRunWordUndoable() {
        if (!graph.runWord.length) return
        pushUndo()                 // checkpoint the current (pre-clear) word
        graph.runWord = ""
        ctl.loadWord("")
        flushUndo()                // checkpoint the empty (post-clear) word
    }
    Connections { target: graph; function onRunWordClearRequested() { vwin.clearRunWordUndoable() } }
    Connections { target: graph3d; function onRunWordClearRequested() { vwin.clearRunWordUndoable() } }
    function undo() {
        if (_undo.length < 2) return
        var u = _undo.slice(); var cur = u.pop()
        var r = _redo.slice(); r.push(cur)
        _undo = u; _redo = r
        _applyView(u[u.length - 1])
    }
    function redo() {
        if (!_redo.length) return
        var r = _redo.slice(); var s = r.pop()
        var u = _undo.slice(); u.push(s)
        _undo = u; _redo = r
        _applyView(s)
    }
    Connections { target: ctl; function onDefinitionChanged() { Qt.callLater(vwin.initUndo) } }

    // The C++ exporter emits fsm::dfa for a deterministic definition and fsm::nfa
    // otherwise; keep the Export menu's label in step with the current machine.
    Binding { target: vwin.titleBar; property: "exportIsDeterministic"; value: ctl.deterministic }

    // Document actions live in the (shared) title bar; wire them here.
    Connections {
        target: vwin.titleBar
        function onNewRequested() { if (vwin.app) vwin.app.newWindow(vwin) }
        function onSaveRequested() { vwin.save() }
        function onSaveAsRequested() { dlgs.saveAs() }
        // Open picks a file; Main opens it in a new window (or reuses this one when
        // it's blank), so the current document is never disturbed — no unsaved guard.
        function onLoadRequested() { dlgs.load() }
        function onCloseFileRequested() { vwin.clearDocument() }   // close file → blank slate
        function onClearRequested() { vwin.clearDocument() }
        function onExportRequested(fmt) {
            if (fmt === "cpp") dlgs.exportCpp()
            else if (fmt === "dot") dlgs.exportDot()
            else if (fmt === "jflap") dlgs.exportJflap()
            else if (fmt === "tikz") dlgs.exportTikz()
            else if (fmt === "handout") dlgs.exportHandout()
            else if (fmt === "png") dlgs.exportPng()
            else if (fmt === "svg") dlgs.exportSvg()
        }
        function onImportRequested(fmt) {
            if (fmt === "cpp") dlgs.importCpp()
            else if (fmt === "jflap") dlgs.importJflap()
            else dlgs.importDot()
        }
    }

    // (Help moved to the FSM Knowledge window — see KnowledgeContent's
    // "Using FSM Studio" topic. The "?" button is gone from the title bar.)

    // Vertical Build / Style tab toggle (rotated label; accent when active).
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

    // ===== Build/Style tabs · canvas · log =====
    // Left tab strip (Build / Style), anchored; the SplitView fills the remainder.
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
        // Steps (derivation) tab — only present once a transform has recorded one.
        TabToggle { label: "Steps"; visible: ctl.derivation.length > 0; checked: vwin.leftTab === "steps" && !vwin.leftCollapsed; onClicked: vwin.selectTab("steps") }
        // Analysis tab — language properties of the built machine.
        TabToggle { label: "Analysis"; visible: ctl.built; checked: vwin.leftTab === "analysis" && !vwin.leftCollapsed; onClicked: vwin.selectTab("analysis") }
        // Test tab — batch word tester.
        TabToggle { label: "Test"; visible: ctl.built; checked: vwin.leftTab === "test" && !vwin.leftCollapsed; onClicked: vwin.selectTab("test") }
        // Compare tab — language equivalence against another open document.
        TabToggle { label: "Compare"; visible: ctl.built; checked: vwin.leftTab === "compare" && !vwin.leftCollapsed; onClicked: vwin.selectTab("compare") }
        // Practice tab — auto-graded exercises (always available; read the task, then build).
        TabToggle { label: "Practice"; checked: vwin.leftTab === "practice" && !vwin.leftCollapsed; onClicked: vwin.selectTab("practice") }
        // Transduce tab — turn the machine into a Moore/Mealy transducer (needs a built machine).
        TabToggle { label: "Transduce"; visible: ctl.built; checked: vwin.leftTab === "transduce" && !vwin.leftCollapsed; onClicked: vwin.selectTab("transduce") }
        Item { Layout.fillHeight: true }
    }

        // ===== Left control pane — Visual-Studio-style dock / auto-hide =====
        // Pinned (default): docks beside the tab strip and pushes the graph (graphPane
        // reserves its width). Auto-hide (unpinned): floats over the graph as a flyout
        // that slides in when a tab is clicked and slides off when the graph is clicked.
        // Width is drag-resizable via paneResizer — together these replace the former
        // SplitView between the pane and the canvas.
        Frame {
            id: controlPane
            readonly property int baseLeft: tabStrip.visible ? 34 : 14
            width: vwin.leftPaneWidth
            anchors.top: parent.top; anchors.bottom: parent.bottom
            anchors.topMargin: 14; anchors.bottomMargin: 14
            // Dock / flyout-open: sit just right of the strip. Flyout-closed: slide off-left.
            x: (vwin.leftDockVisible || vwin.leftFlyoutOpen) ? baseLeft : (baseLeft - width - 48)
            visible: !vwin.canvasFull && (vwin.leftPinned ? !vwin.leftCollapsed : true)
            z: vwin.leftPinned ? 1 : 50   // a flyout rides above the graph
            Behavior on x { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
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
                // Pin: upright when docked, tilted when auto-hide (the VS cue).
                Rectangle {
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
                // Hide: collapse the pane down to the tab strip.
                Rectangle {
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

            // Zoomable control pane: Ctrl+wheel (or Ctrl +/-/0) scales the whole
            // Build / Style / Log content — fonts, spacing and controls together.
            ZoomPane {
                id: leftZoomPane
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                anchors.top: paneHeader.bottom; anchors.topMargin: 6

                StackLayout {
                    anchors.fill: parent
                    currentIndex: vwin.leftTab === "build" ? 0
                                  : (vwin.leftTab === "style" ? 1
                                  : (vwin.leftTab === "log" ? 2
                                  : (vwin.leftTab === "steps" ? 3
                                  : (vwin.leftTab === "analysis" ? 4
                                  : (vwin.leftTab === "test" ? 5
                                  : (vwin.leftTab === "compare" ? 6
                                  : (vwin.leftTab === "practice" ? 7 : 8)))))))

                    // ----- Build tab: the definition form (extracted to BuildPanel) -----
                    BuildPanel { id: buildTab; win: vwin; ctl: ctl; graph: graph; focusSink: focusSink }

                    // ----- Style tab: appearance controls (2D or 3D per the view) -----
                    StylePanel { gv: graph; gv3: graph3d; use3D: vwin.use3D }

                    // ----- Log tab: per-step run trace + muted activity events -----
                    LogPanel { ctl: ctl; win: vwin; graph: graph }

                    // ----- Steps tab: the recorded derivation of a transform -----
                    DerivationPanel { ctl: ctl; win: vwin; graph: graph; graph3: graph3d }

                    // ----- Analysis tab: language properties of the built machine -----
                    AnalysisPanel { ctl: ctl; active: vwin.leftTab === "analysis" && !vwin.leftCollapsed }

                    // ----- Test tab: batch word tester -----
                    BatchTestPanel { ctl: ctl; win: vwin }

                    // ----- Compare tab: language equivalence vs another window -----
                    ComparePanel { ctl: ctl; win: vwin; active: vwin.leftTab === "compare" && !vwin.leftCollapsed }

                    // ----- Practice tab: auto-graded exercises -----
                    PracticePanel { ctl: ctl; win: vwin; active: vwin.leftTab === "practice" && !vwin.leftCollapsed }

                    // ----- Transduce tab: Moore/Mealy transducers -----
                    TransducePanel { ctl: ctl; win: vwin; active: vwin.leftTab === "transduce" && !vwin.leftCollapsed }
                }   // end StackLayout
            }   // end ZoomPane (control pane)
        }   // end control panel

        // ===== Canvas (fills the right side; the run trace + activity log
        // now live in the left "Log" tab, so there's no pane under the canvas).
        Frame {
            id: graphPane
            anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
            anchors.rightMargin: 14; anchors.topMargin: 14; anchors.bottomMargin: 14
            anchors.left: parent.left
            // Reserve the pane's actual (clamped) width only when docked; a flyout overlays.
            anchors.leftMargin: vwin.leftDockVisible
                                ? (controlPane.baseLeft + controlPane.width + 10)
                                : (tabStrip.visible ? 34 : 14)
            clip: true
            background: Rectangle {
                color: Theme.panelBg; border.color: Theme.panelBorder; radius: 8
                NeonGlow { anchors.fill: parent; radius: 8 }   // neon: lit-border frame
            }
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 6
                spacing: 6

                GraphView2D {
                    id: graph
                    visible: !vwin.use3D
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    ctl: ctl
                    canvasBg: Theme.canvasBg   // match the 3D scene background (GraphView3D.colBg)
                    nodeFill: Theme.nodeFill
                    nodeBorder: Theme.nodeBorder
                    nodeText: Theme.nodeText
                    edgeColor: Theme.edge
                    labelBg: Theme.labelBg
                    labelBorder: Theme.labelBorder
                    labelText: Theme.labelText
                    gridMinor: Theme.gridMinor
                    gridMajor: Theme.gridMajor
                    paneBg: Qt.rgba(Theme.panelBg.r, Theme.panelBg.g, Theme.panelBg.b, 0.92)
                    paneBorder: Theme.panelBorder
                    paneText: Theme.textPrimary
                    paneTextMuted: Theme.textMuted
                    glow: Theme.glow
                    glowStrength: Theme.glowStrength
                    glowWidth: Theme.glowWidth
                    canvasFull: vwin.canvasFull
                    use3D: vwin.use3D
                    locked: vwin.editLocked
                    // Transducer output overlay (opt-in via the Transduce tab).
                    transducerOverlay: ctl.transducerOverlay ? ctl.transducerKind : ""
                    transducerStateOut: ctl.transducerStateOutputs
                    transducerEdgeOut: ctl.transducerEdgeOutputs
                    docName: vwin.currentFileName().replace(/\.json$/i, "")
                    canUndo: vwin.canUndo
                    canRedo: vwin.canRedo
                    onUndoRequested: vwin.undo()
                    onRedoRequested: vwin.redo()
                    onFullScreenToggleRequested: vwin.canvasFull = !vwin.canvasFull
                    onView3DToggleRequested: vwin.use3D = !vwin.use3D
                    onLockToggleRequested: vwin.editLocked = !vwin.editLocked
                    onColorEditRequested: function (role) { dlgs.openColor(role, graph.colorForRole(role)) }
                }

                GraphView3D {
                    id: graph3d
                    visible: vwin.use3D
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    ctl: ctl
                    runWord: graph.runWord
                    onRunWordEdited: function (w) { graph.runWord = w }
                    // Display aliases are owned by the 2D view (single source,
                    // persisted there); the 3D view reads them for its labels.
                    stateAbbrev: graph.stateAbbrev
                    symbolAbbrev: graph.symbolAbbrev
                    edgeAbbrev: graph.edgeAbbrev
                    graph2d: graph                       // edit aliases through the 2D view (canonical owner)
                    // Transducer output overlay (shared source with the 2D view).
                    transducerOverlay: ctl.transducerOverlay ? ctl.transducerKind : ""
                    transducerStateOut: ctl.transducerStateOutputs
                    transducerEdgeOut: ctl.transducerEdgeOutputs
                    canvasFull: vwin.canvasFull
                    use3D: vwin.use3D
                    locked: vwin.editLocked
                    docName: vwin.currentFileName().replace(/\.json$/i, "")
                    onFullScreenToggleRequested: vwin.canvasFull = !vwin.canvasFull
                    onView3DToggleRequested: vwin.use3D = !vwin.use3D
                    onLockToggleRequested: vwin.editLocked = !vwin.editLocked
                    canUndo: vwin.canUndo
                    canRedo: vwin.canRedo
                    onUndoRequested: vwin.undo()
                    onRedoRequested: vwin.redo()
                    colInitial: graph.initialColor
                    colAccept: graph.acceptColor
                    colCurrent: graph.currentColor
                    colToken: graph.tokenColor
                    colNode: Theme.nodeBorder
                    colEdge: Theme.edge
                    colBg: Theme.canvasBg
                    colLabel: Theme.textPrimary
                    colMuted: Theme.textMuted
                    colPaneBg: Qt.rgba(Theme.panelBg.r, Theme.panelBg.g, Theme.panelBg.b, 0.92)
                    colPaneBorder: Theme.panelBorder
                    glow: Theme.glow
                    workingColor: graph.workingColor
                    onAccentColorRequested: function (role, c) { graph.applyColor(role, c) }
                    onColorEditRequested: function (role) { dlgs.openColor(role, graph3d.colorForRole3D(role)) }
                }
            }
        }

        // Flyout scrim: clicking the graph dismisses an auto-hide (unpinned) pane.
        // It sits above the graph but below the flyout, so pane clicks are unaffected.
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

        // Drag the pane's right edge to resize it (docked or flyout). Only live while
        // the pane is actually on screen, so it never sits over the collapsed strip.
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
                // controlPane.x is fixed while resizing, so width = pointer − pane-left.
                var p = mapToItem(controlPane.parent, m.x, m.y)
                vwin.leftPaneWidth = Math.max(280, Math.min(680, p.x - controlPane.x))
            }
        }
}
