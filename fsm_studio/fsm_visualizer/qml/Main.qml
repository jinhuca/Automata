pragma ComponentBehavior: Bound

import QtCore
import QtQuick
import QtQuick.Dialogs
import QtQuick.Window
import FsmStudio
import UiKit

// FSM Studio application controller (non-visual root). FSM Studio is now a
// multi-document application (MS Word-style): each open .json file lives in its
// own independent top-level VisualizerWindow, and this object owns the things
// that are app-global rather than per-document:
//   • the theme / accent (single source of truth, persisted here and shared
//     through the UiKit.UiPalette singleton so every window restyles together),
//   • the window factory + the list of open document windows,
//   • the set of open documents, persisted so they all reopen on next launch,
//   • the single, shared Help (FSM Knowledge) window.
// The app quits when the last document window closes.
Item {
    id: app

    // ---- app-global theme state ----
    // themeName is the live selection; darkMode is the legacy light/dark flag, kept
    // only to migrate old settings on first launch.
    property string themeName: ""
    property bool darkMode: false
    property color userAccent: "transparent"   // accent override ("transparent" = theme preset)
    // "neon" is an fsm-local theme (glowing navy/cyan HUD), appended to the shared list.
    readonly property var themeNames: UiPalette.themeNames.concat(["neon"])

    // Live document windows, and the id counter + restore guard used while creating
    // them. _restoring suppresses the open-document persistence during startup
    // restore (so the windows don't rewrite the list as they load).
    property var windows: []
    property int _nextId: 1
    property bool _restoring: false

    // The selected theme + accent override flow into the shared palette (Theme
    // delegates to it), so every window restyles together.
    Binding { target: UiPalette; property: "themeName"; value: app.themeName }
    Binding { target: UiPalette; property: "accentOverride"; value: app.userAccent }

    // Persist the app-global theme/accent (default settings group). The legacy
    // window-geometry keys (winX/.. read by main.cpp for splash placement) are
    // mirrored from the first document window below.
    Settings {
        id: prefs
        property alias darkMode: app.darkMode       // legacy (migrated to themeName)
        property alias themeName: app.themeName
        property alias userAccent: app.userAccent
        property bool hasLaunched: false            // false only on the first-ever run
        property real winX: 120
        property real winY: 80
        property real winWidth: 1200
        property real winHeight: 820
    }
    // Keep the splash-placement geometry in step with the first document window.
    Connections {
        target: app.windows.length ? app.windows[0] : null
        function onXChanged() { prefs.winX = app.windows[0].x }
        function onYChanged() { prefs.winY = app.windows[0].y }
        function onWidthChanged() { prefs.winWidth = app.windows[0].width }
        function onHeightChanged() { prefs.winHeight = app.windows[0].height }
    }

    // The set of documents open at last quit, as a JSON array of document objects
    // (each window's full working state). Restored on launch so every window
    // reopens. A fresh key ("sessions") so the old single-session data isn't read.
    Settings {
        id: sessionStore
        category: "sessions"
        property string data: ""
    }

    // ---- theme / accent commands (invoked by each window's title bar) ----
    function setTheme(name) { app.themeName = name }
    // `win` is the window whose title-bar swatch was clicked. The accent dialog
    // lives on this non-visual controller (it's shared by every window), so it has
    // no window ancestor to parent to on its own — without a transient parent the
    // native colour dialog opens behind the frameless window and seems to do
    // nothing. Hand it the requesting window so it shows in front and takes focus.
    function pickAccent(win) {
        if (win) accentDialog.parentWindow = win
        accentDialog.selectedColor = UiPalette.accent
        accentDialog.open()
    }
    function resetAccent() { app.userAccent = "transparent" }
    function setAccent(c) { app.userAccent = c }

    // Accent-colour picker: shared by every window's title-bar accent swatch; the
    // chosen colour becomes the app-global override.
    ColorDialog {
        id: accentDialog
        title: "Choose accent colour"
        onAccepted: app.userAccent = selectedColor
    }

    // ===== Document window factory =====
    Component {
        id: winComp
        VisualizerWindow {}
    }

    // Create a document window with the given creation properties and track it.
    function makeWindow(props) {
        var w = winComp.createObject(app, props)
        if (w) { var ws = app.windows.slice(); ws.push(w); app.windows = ws }
        return w
    }

    // Geometry for a newly created (non-session-restore) window: the remembered
    // size/position, cascaded by 30px per window already open so additional windows
    // don't land exactly on top of each other. Called from the window's onCompleted
    // before it is pushed to `windows`, so the count is "windows already open".
    function nextGeometry() {
        var off = 30 * app.windows.length
        return { x: prefs.winX + off, y: prefs.winY + off,
                 width: prefs.winWidth, height: prefs.winHeight }
    }

    // New blank document in its own window (New / Ctrl+N). When launched from an
    // existing window, the new one opens at that window's exact size/position;
    // otherwise it uses the remembered geometry.
    function newWindow(fromWin) {
        var props = { app: app, sessionId: app._nextId++, startBlank: true }
        if (fromWin)
            props.startGeometry = { x: fromWin.x, y: fromWin.y,
                                    width: fromWin.width, height: fromWin.height }
        var w = makeWindow(props)
        if (w) { w.show(); w.raise(); w.requestActivate() }
        app.saveSessions()
        return w
    }

    // Case-insensitive file-URL match (Windows paths aren't case-sensitive); the
    // URLs come through the same FileDialog/Qt conversion so encoding is consistent.
    function sameFile(a, b) {
        if (!a || !b) return false
        return ("" + a).toLowerCase() === ("" + b).toLowerCase()
    }
    // The open window currently showing `fileUrl`, if any (a file lives in at most
    // one window).
    function windowForFile(fileUrl) {
        for (var i = 0; i < app.windows.length; i++)
            if (app.sameFile(app.windows[i].currentFile, fileUrl)) return app.windows[i]
        return null
    }

    // Open a file (Open / Ctrl+O). A file may be open in only one window: if it's
    // already open, just raise that window and leave the requesting window as it
    // was. Otherwise reuse `fromWin` when it is a blank, unsaved document (MS
    // Word-style), else open the file in a new window.
    function openFile(fileUrl, fromWin) {
        var existing = app.windowForFile(fileUrl)
        if (existing) {
            // Already open: surface that window (don't load a duplicate). Only show()
            // when it isn't already on screen, and restore it if minimized — so a
            // visible window keeps its exact geometry instead of being nudged.
            if (existing.visibility === Window.Minimized) existing.showNormal()
            else if (!existing.visible) existing.show()
            existing.raise(); existing.requestActivate()
            return existing
        }
        if (fromWin && fromWin.isBlank()) {
            if (fromWin.loadDocument(fileUrl)) { fromWin.raise(); fromWin.requestActivate() }
            app.saveSessions()
            return fromWin
        }
        var w = makeWindow({ app: app, sessionId: app._nextId++, startFile: "" + fileUrl })
        if (w) { w.show(); w.raise(); w.requestActivate() }
        app.saveSessions()
        return w
    }

    // A document window has closed. Closing the LAST window quits the app; to make
    // "reopen the windows that were open" work (the app quits the moment the last
    // window goes), that final window is kept in the restore set unless it was
    // Discarded — so a normal quit resumes where you left off, while Discard (or
    // closing one of several windows) drops that document. `discarded` is true when
    // the close came through the unsaved-changes dialog's Discard.
    function windowClosed(w, discarded) {
        var ws = []
        for (var i = 0; i < app.windows.length; i++)
            if (app.windows[i] !== w) ws.push(app.windows[i])
        app.windows = ws
        if (ws.length === 0 && !discarded) {
            // Quitting with this as the last window: remember it so it reopens.
            var d = w ? w.sessionDocument() : null
            sessionStore.data = d ? JSON.stringify([d]) : "[]"
        } else {
            app.saveSessions()   // persist the windows that remain (w excluded)
        }
        Qt.callLater(function () { if (w) w.destroy() })
        app.maybeQuit()
    }

    // Quit only when the LAST window is gone — counting the Knowledge window too, so
    // closing all document windows while Knowledge stays open keeps the app alive
    // (and vice-versa). Called after any window (document or Knowledge) closes.
    function maybeQuit() {
        if (app.windows.length === 0 && !helpWin.visible)
            Qt.quit()
    }

    // The document window currently showing Knowledge example `name`, if any.
    function windowForExample(name) {
        if (!name) return null
        for (var i = 0; i < app.windows.length; i++)
            if (app.windows[i].exampleName === name) return app.windows[i]
        return null
    }

    // Open a Knowledge example (from the Help window) in ONE titled window: if that
    // example is already open, raise it; otherwise reuse a blank, unsaved window (or
    // make one), load the definition, and name the window after the example file.
    function openExample(def, name) {
        var existing = app.windowForExample(name)
        if (existing) {
            if (existing.visibility === Window.Minimized) existing.showNormal()
            else if (!existing.visible) existing.show()
            existing.raise(); existing.requestActivate()
            return existing
        }
        var w = null
        for (var i = 0; i < app.windows.length; i++)
            if (app.windows[i].isBlank()) { w = app.windows[i]; break }
        if (!w) w = app.makeWindow({ app: app, sessionId: app._nextId++, startBlank: true })
        if (w) {
            w.openExample(def, name)
            w.show(); w.raise(); w.requestActivate()
        }
        app.saveSessions()
        return w
    }

    // Open a computed machine (a closure-operation result from the Compare tab) in a
    // brand-new window, labelled `label` (e.g. "A ∪ B") so the title identifies it.
    // Always a fresh window — the inputs stay open and untouched — and never deduped
    // against existing windows (each computation is its own result). It behaves like
    // an unsaved example: first Save opens Save As.
    // `derivation` (optional) is a Steps narration to install in the new window — the
    // Compare tab's product construction passes one so the result window narrates the
    // build and tints the distinguishing path on its canvas. `focusStep` opens the
    // Steps panel on a specific step (e.g. the verdict, so the highlight shows at once).
    function openComputed(def, label, derivation, focusStep) {
        var w = app.makeWindow({ app: app, sessionId: app._nextId++, startBlank: true })
        if (w) {
            w.openDefinition(def)      // load + build the computed machine (clears exampleName)
            w.exampleName = label      // then label the window after the operation
            if (derivation && derivation.length) w.installDerivation(derivation, focusStep)  // after openDefinition (which clears it)
            w.show(); w.raise(); w.requestActivate()
        }
        app.saveSessions()
        return w
    }

    // Persist the full working state of every open document for next-launch restore.
    function saveSessions() {
        if (app._restoring) return
        var arr = []
        for (var i = 0; i < app.windows.length; i++) {
            var d = app.windows[i].sessionDocument()
            if (d) arr.push(d)
        }
        sessionStore.data = JSON.stringify(arr)
    }

    // ===== Help: the FSM Knowledge reference as a modeless, singleton window =====
    // One instance for the whole app (shown/raised on demand). It counts as a window
    // for the app's lifetime: closing a document window while Knowledge is open keeps
    // the app alive, and closing Knowledge quits only if no document window remains.
    // Shares the app theme/accent; its "Open in Studio" deep-link opens the example
    // (by name) in a single document window.
    HelpWindow {
        id: helpWin
        transientParent: null
        themeName: app.themeName
        themeNames: app.themeNames
        accentColor: UiPalette.accent
        accentIsCustom: app.userAccent.a > 0
        onThemeSelected: (name) => app.setTheme(name)
        onAccentPickRequested: app.pickAccent()
        onAccentResetRequested: app.resetAccent()
        onOpenInVisualizerRequested: (def, name) => app.openExample(def, name)
        // Closing Knowledge hides it; quit if it was the last window open.
        onClosing: Qt.callLater(app.maybeQuit)
    }
    function openHelp() { helpWin.show(); helpWin.raise(); helpWin.requestActivate() }

    Component.onCompleted: {
        // One-time migration: older installs persisted only the darkMode bool.
        if (!app.themeName) app.themeName = app.darkMode ? "dark" : "light"

        // Restore every document that was open at last quit; each becomes its own
        // window. With nothing to restore, open a single window: the prefilled
        // starter example on the genuine first-ever run (onboarding), otherwise a
        // fresh blank document (e.g. after the last session was Discarded).
        app._restoring = true
        var restored = 0
        if (sessionStore.data && sessionStore.data.length) {
            try {
                var arr = JSON.parse(sessionStore.data)
                var seen = ({})   // one window per file / per example
                for (var i = 0; i < arr.length; i++) {
                    var s = arr[i] || ({})
                    var key = s.file ? ("" + s.file).toLowerCase()
                            : (s.exampleName ? ("ex:" + s.exampleName) : "")
                    if (key.length && seen[key]) continue
                    if (key.length) seen[key] = true
                    var w = app.makeWindow({ app: app, sessionId: app._nextId++, startSession: s })
                    if (w) { w.show(); restored++ }
                }
            } catch (e) { restored = 0 }
        }
        app._restoring = false
        if (restored === 0) {
            if (prefs.hasLaunched)
                app.newWindow()                                             // blank document
            else
                app.makeWindow({ app: app, sessionId: app._nextId++ }).show()  // example starter
        }
        prefs.hasLaunched = true
        app.saveSessions()
    }
}
