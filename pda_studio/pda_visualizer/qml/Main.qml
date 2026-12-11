pragma ComponentBehavior: Bound

import QtCore
import QtQuick
import QtQuick.Dialogs
import QtQuick.Window
import PdaStudio
import UiKit

// PDA Studio application controller (non-visual root). PDA Studio is a multi-
// document application (MS Word-style): each open .json file lives in its own
// independent top-level VisualizerWindow, and this object owns the things that are
// app-global rather than per-document:
//   • the theme (single source of truth, persisted here and shared through the
//     UiKit.UiPalette singleton so every window restyles together),
//   • the window factory + the list of open document windows,
//   • the set of open documents, persisted so they all reopen on next launch,
//   • the single, shared PDA Knowledge window.
// The app quits when the last window (document or Knowledge) closes.
Item {
    id: app

    // ---- app-global theme state ----
    property string themeName: ""
    property color userAccent: "transparent"   // accent override ("transparent" = theme preset)
    // "neon" is an app-local theme (glowing navy/cyan HUD), appended to the shared list.
    readonly property var themeNames: UiPalette.themeNames.concat(["neon"])

    // Live document windows, plus the id counter + restore guard used while creating
    // them. _restoring suppresses open-document persistence during startup restore.
    property var windows: []
    property int _nextId: 1
    property bool _restoring: false

    // The selected theme + accent override flow into the shared palette (Theme
    // delegates to it), so every window restyles together.
    Binding { target: UiPalette; property: "themeName"; value: app.themeName }
    Binding { target: UiPalette; property: "accentOverride"; value: app.userAccent }

    // Persist the app-global theme + the default window geometry (mirrored from the
    // first document window so New/restore reopen where the app was last used).
    Settings {
        id: prefs
        property string themeName: ""
        property alias userAccent: app.userAccent
        property bool hasLaunched: false
        property real winX: 120
        property real winY: 80
        property real winWidth: 1180
        property real winHeight: 760
    }
    Connections {
        target: app.windows.length ? app.windows[0] : null
        function onXChanged() { prefs.winX = app.windows[0].x }
        function onYChanged() { prefs.winY = app.windows[0].y }
        function onWidthChanged() { prefs.winWidth = app.windows[0].width }
        function onHeightChanged() { prefs.winHeight = app.windows[0].height }
    }

    // The set of documents open at last quit, as a JSON array of document objects
    // (each window's full working state). Restored on launch so every window reopens.
    Settings {
        id: sessionStore
        category: "sessions"
        property string data: ""
    }

    // ---- theme + accent commands (invoked by each window's title bar) ----
    function setTheme(name) { app.themeName = name; prefs.themeName = name }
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
    function makeWindow(props) {
        var w = winComp.createObject(app, props)
        if (w) { var ws = app.windows.slice(); ws.push(w); app.windows = ws }
        return w
    }
    // Geometry for a newly created (non-restore) window: the remembered size/position,
    // cascaded by 30px per window already open so they don't stack exactly.
    function nextGeometry() {
        var off = 30 * app.windows.length
        return { x: prefs.winX + off, y: prefs.winY + off,
                 width: prefs.winWidth, height: prefs.winHeight }
    }

    // New blank document in its own window (New / Ctrl+N). Launched from an existing
    // window, the new one opens at that window's exact geometry; otherwise remembered.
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

    // Case-insensitive file-URL match (Windows paths aren't case-sensitive).
    function sameFile(a, b) {
        if (!a || !b) return false
        return ("" + a).toLowerCase() === ("" + b).toLowerCase()
    }
    function windowForFile(fileUrl) {
        for (var i = 0; i < app.windows.length; i++)
            if (app.sameFile(app.windows[i].currentFile, fileUrl)) return app.windows[i]
        return null
    }

    // Open a file (Open / Ctrl+O). A file may be open in only one window: if already
    // open, raise that window. Otherwise reuse `fromWin` when it is a blank, unsaved
    // document (MS Word-style), else open the file in a new window.
    function openFile(fileUrl, fromWin) {
        var existing = app.windowForFile(fileUrl)
        if (existing) {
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
    // "reopen the windows that were open" work, that final window is kept in the
    // restore set unless it was Discarded. `discarded` is true when the close came
    // through the unsaved-changes dialog's Discard.
    function windowClosed(w, discarded) {
        var ws = []
        for (var i = 0; i < app.windows.length; i++)
            if (app.windows[i] !== w) ws.push(app.windows[i])
        app.windows = ws
        if (ws.length === 0 && !discarded) {
            var d = w ? w.sessionDocument() : null
            sessionStore.data = d ? JSON.stringify([d]) : "[]"
        } else {
            app.saveSessions()
        }
        Qt.callLater(function () { if (w) w.destroy() })
        app.maybeQuit()
    }

    // Quit only when the LAST window is gone — counting the Knowledge window too, so
    // closing all document windows while Knowledge stays open keeps the app alive.
    function maybeQuit() {
        if (app.windows.length === 0 && !knowWin.visible)
            Qt.quit()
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

    // ===== PDA Knowledge: a modeless, singleton reference window =====
    // One instance for the whole app (shown/raised on demand via each window's "?").
    // It counts as a window for the app's lifetime: closing a document window while
    // Knowledge is open keeps the app alive, and closing Knowledge quits only if no
    // document window remains.
    KnowledgeWindow {
        id: knowWin
        transientParent: null
        themeName: app.themeName
        themeNames: app.themeNames
        accentColor: UiPalette.accent
        accentIsCustom: ("" + app.userAccent) !== "#00000000"   // transparent = no override
        onThemeSelected: (name) => app.setTheme(name)
        onAccentPickRequested: app.pickAccent()
        onAccentResetRequested: app.resetAccent()
        onOpenInVisualizerRequested: (def) => app.openExample(def)
        onClosing: Qt.callLater(app.maybeQuit)
    }
    function openHelp() { knowWin.show(); knowWin.raise(); knowWin.requestActivate() }

    // Open a Knowledge example in a fresh, untitled document window (cascaded from
    // the remembered geometry). The window stays unsaved so the user can tweak it
    // and Save under their own name.
    function openExample(def) {
        var w = makeWindow({ app: app, sessionId: app._nextId++, startDef: def })
        if (w) { w.show(); w.raise(); w.requestActivate() }
        app.saveSessions()
        return w
    }

    Component.onCompleted: {
        // Migrate the old single-window "appTheme" / default themeName.
        if (!app.themeName) app.themeName = prefs.themeName.length ? prefs.themeName : "light"

        // Restore every document that was open at last quit; each becomes its own
        // window. With nothing to restore, open a single fresh document window.
        app._restoring = true
        var restored = 0
        if (sessionStore.data && sessionStore.data.length) {
            try {
                var arr = JSON.parse(sessionStore.data)
                var seen = ({})   // one window per file
                for (var i = 0; i < arr.length; i++) {
                    var s = arr[i] || ({})
                    var key = s.file ? ("" + s.file).toLowerCase() : ""
                    if (key.length && seen[key]) continue
                    if (key.length) seen[key] = true
                    var w = app.makeWindow({ app: app, sessionId: app._nextId++, startSession: s })
                    if (w) { w.show(); restored++ }
                }
            } catch (e) { restored = 0 }
        }
        app._restoring = false
        if (restored === 0) {
            // First-ever run shows the prefilled starter example; later cold starts
            // (e.g. after the last session was Discarded) open a fresh blank document.
            if (prefs.hasLaunched)
                app.newWindow()
            else
                app.makeWindow({ app: app, sessionId: app._nextId++ }).show()
        }
        prefs.hasLaunched = true
        app.saveSessions()
    }
}
