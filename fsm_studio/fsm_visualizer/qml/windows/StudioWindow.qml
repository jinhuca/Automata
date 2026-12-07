pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Window
import FsmStudio
import UiKit

// Shared frameless-window chrome for the FSM Studio windows (the main window and
// the modeless Help window). Owns the custom title bar, the theme-driven Controls
// palette, the edge/corner resize handles, and maximize/move. The window that
// extends this adds its own content as child items; theme + accent live
// app-globally and are plumbed through the properties/signals below (the main
// window is the single source of truth and persists them).
ApplicationWindow {
    id: swin
    color: Theme.windowBg
    flags: Qt.Window | Qt.FramelessWindowHint   // single custom title bar (the header)

    // Which window this is — drives the title bar's document-action / help gates
    // (see TitleBar.qml).
    property string pageId: "visualizer"
    // Title-bar labels: the app/page name (left, bold) and, on the visualizer, the
    // current file (right, after the actions). appName defaults to the window title,
    // so a window that only sets `title` (e.g. Help) still names itself.
    property string appName: swin.title
    property string documentName: ""
    property bool documentModified: false
    property bool documentIsExample: false
    // Shared theme state (fed in by the main window); the title bar displays these.
    property string themeName: ""
    property var themeNames: []
    property color accentColor: "transparent"
    property bool accentIsCustom: false
    // So a window can connect page-specific title-bar signals (the doc actions).
    property alias titleBar: bar

    signal themeSelected(string name)      // theme picker
    signal accentPickRequested()           // accent swatch — open the colour picker
    signal accentResetRequested()          // accent swatch right-click — reset
    signal accentSelected(color c)         // set a specific accent (e.g. doc restore)
    signal helpRequested()                 // "?" (only shown on the visualizer)

    // Drive the Controls palette from the theme so buttons, combo boxes and sliders
    // follow the theme (propagates to every child control).
    palette.window: Theme.windowBg
    palette.windowText: Theme.textPrimary
    palette.base: Theme.panelBg
    palette.alternateBase: Theme.windowBg
    palette.text: Theme.textPrimary
    palette.button: Theme.button
    palette.buttonText: Theme.textPrimary
    palette.highlight: Theme.accent
    palette.highlightedText: "#ffffff"
    palette.placeholderText: Theme.textMuted
    palette.mid: Theme.panelBorder
    palette.midlight: Theme.panelBorder
    palette.light: Theme.panelBg
    palette.dark: Theme.panelBorder

    // Maximize/restore. Track state ourselves (frameless windows don't reliably
    // report Window.Maximized); Qt maximizes to the current monitor's work area.
    property bool _maxed: false
    function toggleMaximize() {
        // Prefer the native toggle (Windows): it maximizes on the monitor the window
        // is actually on, and _maxed follows via WindowChrome.maximizedChanged. Fall
        // back to Qt on other platforms.
        if (WindowChrome.toggleMaximize(swin))
            return
        if (swin._maxed) { swin.showNormal(); swin._maxed = false }
        else { swin.showMaximized(); swin._maxed = true }
    }
    // Keep _maxed in sync with the true window state, so the title bar's maximize
    // button is correct even after a NATIVE maximize/restore (Win+Up, drag-to-top,
    // Aero Snap) — see WindowChrome. Windows only; harmless elsewhere.
    Connections {
        target: WindowChrome
        function onMaximizedChanged(window, maximized) {
            if (window === swin) swin._maxed = maximized
        }
    }

    // Rescue the window onto a visible monitor whenever it is shown. A restored
    // geometry can land off every currently-connected screen (a monitor that was
    // present last session but isn't now, or stale negative coords) — then the
    // window is running but invisible. If too little of it shows on ANY connected
    // screen, recenter it (clamped to size) on the primary screen.
    function clampToScreen() {
        var screens = Application.screens
        if (!screens || screens.length === 0) return
        var need = 160                                   // px that must stay visible
        var wr = swin.x + swin.width, wb = swin.y + swin.height
        for (var i = 0; i < screens.length; i++) {
            var s = screens[i]
            var ix = Math.max(swin.x, s.virtualX)
            var iy = Math.max(swin.y, s.virtualY)
            var ixr = Math.min(wr, s.virtualX + s.width)
            var iyb = Math.min(wb, s.virtualY + s.height)
            if (ixr - ix >= need && iyb - iy >= need)
                return                                   // enough of it shows here — keep it
        }
        // Off every connected screen: clamp the size to the primary screen and recentre.
        var p = screens[0]
        swin.width = Math.min(swin.width, p.width - 80)
        swin.height = Math.min(swin.height, p.height - 80)
        swin.x = p.virtualX + Math.round((p.width - swin.width) / 2)
        swin.y = p.virtualY + Math.round((p.height - swin.height) / 2)
    }
    onVisibleChanged: if (visible) {
        Qt.callLater(clampToScreen)
        // Restore native Aero Snap / Win+Arrow for this frameless window (Windows
        // only; no-op elsewhere). Deferred so the native handle exists and Qt has
        // finished applying its own window flags for this show.
        Qt.callLater(function () { WindowChrome.enableSnap(swin) })
    }

    header: TitleBar {
        id: bar
        title: swin.title
        appName: swin.appName
        documentName: swin.documentName
        documentModified: swin.documentModified
        documentIsExample: swin.documentIsExample
        version: "v" + Qt.application.version
        page: swin.pageId
        themeName: swin.themeName
        themeNames: swin.themeNames
        accentColor: swin.accentColor
        accentIsCustom: swin.accentIsCustom
        maximized: swin._maxed
        onMoveRequested: swin.startSystemMove()
        onResizeRequested: (edges) => swin.startSystemResize(edges)
        onMaximizeToggled: swin.toggleMaximize()
        onMinimizeRequested: swin.showMinimized()
        onCloseRequested: swin.close()
        onThemeSelected: (name) => swin.themeSelected(name)
        onAccentPickRequested: swin.accentPickRequested()
        onAccentResetRequested: swin.accentResetRequested()
        onHelpRequested: swin.helpRequested()
    }

    // Frameless-window resize handles: thin strips on the side/bottom edges and the
    // bottom corners (the top edge is the title bar's own grip). z above the page
    // content so the edges stay grabbable.
    Item {
        anchors.fill: parent
        z: 100
        MouseArea { width: 6; anchors { top: parent.top; bottom: parent.bottom; left: parent.left }
            cursorShape: Qt.SizeHorCursor; onPressed: swin.startSystemResize(Qt.LeftEdge) }
        MouseArea { width: 6; anchors { top: parent.top; bottom: parent.bottom; right: parent.right }
            cursorShape: Qt.SizeHorCursor; onPressed: swin.startSystemResize(Qt.RightEdge) }
        MouseArea { height: 6; anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            cursorShape: Qt.SizeVerCursor; onPressed: swin.startSystemResize(Qt.BottomEdge) }
        MouseArea { width: 12; height: 12; anchors { left: parent.left; bottom: parent.bottom }
            cursorShape: Qt.SizeBDiagCursor; onPressed: swin.startSystemResize(Qt.LeftEdge | Qt.BottomEdge) }
        MouseArea { width: 12; height: 12; anchors { right: parent.right; bottom: parent.bottom }
            cursorShape: Qt.SizeFDiagCursor; onPressed: swin.startSystemResize(Qt.RightEdge | Qt.BottomEdge) }
    }

    // Thin themed border around the whole frameless window — including the custom
    // title bar. Reparented to the window overlay (which spans header + content);
    // a plain child of the window fills only the content area below the header, so
    // the title bar would be left outside the frame. The overlay is created
    // lazily, so the reparent happens on completion rather than as a binding.
    // A plain Rectangle with no handler, so it never intercepts the title bar or
    // the resize strips beneath it. Hidden when maximized, where it would sit
    // flush against the screen edge.
    Rectangle {
        id: winBorder
        anchors.fill: parent
        color: "transparent"
        border.color: Theme.panelBorder
        border.width: swin._maxed ? 0 : 2
        Component.onCompleted: winBorder.parent = Overlay.overlay
    }
}
