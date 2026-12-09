pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Window
import PdaStudio

// Shared frameless-window chrome for every PDA Studio page window (Home +
// Designer / Visualizer / Knowledge). Owns the custom title bar, the theme-driven
// Controls palette, edge/corner resize handles, and maximize/move. The page window
// that extends this adds its own content as child items; the dark/light theme is
// app-global (the Home window is the source of truth and persists it).
ApplicationWindow {
    id: swin
    color: Theme.windowBg
    flags: Qt.Window | Qt.FramelessWindowHint

    property string pageId: "home"     // drives the title bar's document-action / help gates
    property string themeName: "light" // current app theme (shown in the title bar picker)
    property var themeNames: []         // available themes for the picker
    property string documentName: ""    // current file name (shown on the visualizer bar)
    property bool documentModified: false
    property alias titleBar: bar

    signal homeRequested()              // legacy (no Home window in the multi-doc shell)
    signal themeSelected(string name)
    signal helpRequested()
    signal newRequested()               // document actions (visualizer title bar)
    signal openRequested()
    signal saveRequested()
    signal saveAsRequested()
    signal exportCppRequested()         // title-bar Export ▾ / Import ▾ menus
    signal exportDotRequested()
    signal exportSvgRequested()
    signal importCppRequested()
    signal accentPickRequested()        // title-bar accent swatch (pick / reset)
    signal accentResetRequested()
    property bool canExport: true       // gates the Export ▾ menu (set to vm.built)
    property color accentColor: Theme.accent   // current accent, shown in the swatch
    property bool accentIsCustom: false        // true when an accent override is active

    // Drive the Controls palette from the theme (propagates to every child control).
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

    // Rescue the window onto a visible monitor whenever it is shown: if a restored
    // geometry lands off every currently-connected screen, recenter it (clamped to
    // size) on the primary screen so it can't open invisibly.
    function clampToScreen() {
        var screens = Application.screens
        if (!screens || screens.length === 0) return
        var need = 160
        var wr = swin.x + swin.width, wb = swin.y + swin.height
        for (var i = 0; i < screens.length; i++) {
            var s = screens[i]
            var ix = Math.max(swin.x, s.virtualX)
            var iy = Math.max(swin.y, s.virtualY)
            var ixr = Math.min(wr, s.virtualX + s.width)
            var iyb = Math.min(wb, s.virtualY + s.height)
            if (ixr - ix >= need && iyb - iy >= need)
                return
        }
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

    // Maximize/restore. Track state ourselves (frameless windows don't reliably
    // report Window.Maximized); kept in sync even after a NATIVE maximize/restore
    // (Win+Up, drag-to-top, Aero Snap) via WindowChrome. Windows only.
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
    Connections {
        target: WindowChrome
        function onMaximizedChanged(window, maximized) {
            if (window === swin) swin._maxed = maximized
        }
    }

    header: TitleBar {
        id: bar
        title: swin.title
        version: Qt.application.version
        page: swin.pageId
        themeName: swin.themeName
        themeNames: swin.themeNames
        documentName: swin.documentName
        documentModified: swin.documentModified
        canExport: swin.canExport
        accentColor: swin.accentColor
        accentIsCustom: swin.accentIsCustom
        maximized: swin._maxed
        onMoveRequested: swin.startSystemMove()
        onResizeRequested: (edges) => swin.startSystemResize(edges)
        onMinimizeRequested: swin.showMinimized()
        onMaximizeToggled: swin.toggleMaximize()
        onCloseRequested: swin.close()
        onThemeSelected: (name) => swin.themeSelected(name)
        onHelpRequested: swin.helpRequested()
        onNewRequested: swin.newRequested()
        onOpenRequested: swin.openRequested()
        onSaveRequested: swin.saveRequested()
        onSaveAsRequested: swin.saveAsRequested()
        onExportCppRequested: swin.exportCppRequested()
        onExportDotRequested: swin.exportDotRequested()
        onExportSvgRequested: swin.exportSvgRequested()
        onImportCppRequested: swin.importCppRequested()
        onAccentPickRequested: swin.accentPickRequested()
        onAccentResetRequested: swin.accentResetRequested()
    }

    // Frameless-window resize handles: thin strips on the side/bottom edges and the
    // bottom corners (the top edge is the title bar's own grip). z above page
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
    // the title bar would be left outside the frame. The overlay is created lazily,
    // so the reparent happens on completion rather than as a binding. A plain
    // Rectangle with no handler, so it never intercepts the title bar or the resize
    // strips beneath it. Hidden when maximized, where it would sit flush against the
    // screen edge.
    Rectangle {
        id: winBorder
        anchors.fill: parent
        color: "transparent"
        border.color: Theme.panelBorder
        border.width: swin._maxed ? 0 : 2
        Component.onCompleted: winBorder.parent = Overlay.overlay
    }
}
