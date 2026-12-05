pragma ComponentBehavior: Bound

import QtCore
import QtQuick
import PdaStudio
import UiKit

// PDA Studio root = the Home (launcher) window. It owns the app-global dark/light
// theme (persisted here and shared with every window through the UiPalette.themeName
// binding that drives Theme), and declares the three workspace windows as
// independent top-level windows (own taskbar entries). Each page is a singleton:
// created once, hidden, and shown/raised on demand — closing a window just hides it,
// and the app exits when the last open window is closed.
PdaStudioWindow {
    id: win
    pageId: "home"
    title: "PDA Studio"
    visible: true
    width: 1100
    height: 720

    // app-global dark/light (the title bar switch in any window toggles this)
    property bool darkMode: false
    dark: win.darkMode
    onThemeToggled: (checked) => win.darkMode = checked

    // The flag flows into the shared palette (Theme delegates to it) so every window
    // restyles together.
    Binding { target: UiPalette; property: "themeName"; value: win.darkMode ? "dark" : "light" }

    // Persist the Home window geometry + the app-global theme.
    Settings {
        category: "window"
        property alias x: win.x
        property alias y: win.y
        property alias width: win.width
        property alias height: win.height
        property alias darkMode: win.darkMode
    }

    // ---- Home content: the three workspace cards ----
    HomePage {
        anchors.fill: parent
        onDesignerRequested:   { designWin.show(); designWin.raise(); designWin.requestActivate() }
        onVisualizerRequested: { visWin.show(); visWin.raise(); visWin.requestActivate() }
        onKnowledgeRequested:  { knowWin.show(); knowWin.raise(); knowWin.requestActivate() }
    }

    // ===== Independent workspace windows (singletons; own taskbar entries) =====
    VisualizerWindow {
        id: visWin
        transientParent: null
        dark: win.darkMode
        onThemeToggled: (checked) => win.darkMode = checked
        onHomeRequested: { win.show(); win.raise(); win.requestActivate() }
    }
    DesignerWindow {
        id: designWin
        transientParent: null
        dark: win.darkMode
        onThemeToggled: (checked) => win.darkMode = checked
        onHomeRequested: { win.show(); win.raise(); win.requestActivate() }
    }
    KnowledgeWindow {
        id: knowWin
        transientParent: null
        dark: win.darkMode
        onThemeToggled: (checked) => win.darkMode = checked
        onHomeRequested: { win.show(); win.raise(); win.requestActivate() }
    }
}
