pragma ComponentBehavior: Bound

import QtCore
import QtQuick
import QtQuick.Dialogs
import FsmStudio
import UiKit

// FSM Studio root = the single application window (the former FSM Visualizer,
// now renamed "FSM Studio"). It owns the app-global theme/accent (the single
// source of truth, persisted here and shared through the UiKit.UiPalette
// singleton) and the window geometry (read by main.cpp for splash placement).
// The Knowledge reference is no longer a workspace page — it opens on demand as
// a modeless Help window (a singleton: shown/raised, closing it leaves the app
// running). Closing this window exits the app.
VisualizerWindow {
    id: win
    title: "FSM Studio"
    visible: true
    x: 120
    y: 80
    width: 1200
    height: 820

    // Theme/accent shown in the title bar (fed from the state below). "neon" is an
    // fsm-local theme (glowing navy/cyan HUD), appended to the shared list; see Theme.qml.
    themeNames: UiPalette.themeNames.concat(["neon"])
    accentColor: UiPalette.accent
    accentIsCustom: win.userAccent.a > 0

    // ---- app-global theme state ----
    // themeName (inherited from StudioWindow) is the live selection; darkMode is the
    // legacy light/dark flag, kept only to migrate old settings on first launch.
    property bool darkMode: false
    property color userAccent: "transparent"   // accent override ("transparent" = theme preset)

    onThemeSelected: (name) => win.themeName = name
    onAccentPickRequested: { accentDialog.selectedColor = UiPalette.accent; accentDialog.open() }
    onAccentResetRequested: win.userAccent = "transparent"
    onAccentSelected: (c) => win.userAccent = c
    onHelpRequested: { helpWin.show(); helpWin.raise(); helpWin.requestActivate() }

    // The selected theme + accent override flow into the shared palette (Theme
    // delegates to it), so this window and the Help window restyle together.
    Binding { target: UiPalette; property: "themeName"; value: win.themeName }
    Binding { target: UiPalette; property: "accentOverride"; value: win.userAccent }

    // Persist the window geometry (read by main.cpp for splash placement) and the
    // app-global theme/accent, in the default settings group.
    Settings {
        property alias winX: win.x
        property alias winY: win.y
        property alias winWidth: win.width
        property alias winHeight: win.height
        property alias darkMode: win.darkMode        // legacy (migrated to themeName)
        property alias themeName: win.themeName
        property alias userAccent: win.userAccent
    }

    Component.onCompleted: {
        // One-time migration: older installs persisted only the darkMode bool.
        if (!win.themeName) win.themeName = win.darkMode ? "dark" : "light"
    }

    // Accent-colour picker: the title-bar accent swatch opens this; the chosen
    // colour becomes the app-global override.
    ColorDialog {
        id: accentDialog
        title: "Choose accent colour"
        onAccepted: win.userAccent = selectedColor
    }

    // ===== Help: the FSM Knowledge reference as a modeless, singleton window =====
    // Shares the app theme/accent; its "Open in Visualizer" deep-link loads the
    // definition into this window's Build tab and raises it.
    HelpWindow {
        id: helpWin
        transientParent: null
        themeName: win.themeName
        themeNames: UiPalette.themeNames.concat(["neon"])
        accentColor: UiPalette.accent
        accentIsCustom: win.userAccent.a > 0
        onThemeSelected: (name) => win.themeName = name
        onAccentPickRequested: { accentDialog.selectedColor = UiPalette.accent; accentDialog.open() }
        onAccentResetRequested: win.userAccent = "transparent"
        // Re-show the Studio window first: the user may have closed it while the
        // Help window kept the app alive, so it exists but is hidden.
        onOpenInVisualizerRequested: (def) => { win.show(); win.openDefinition(def); win.raise(); win.requestActivate() }
    }
}
