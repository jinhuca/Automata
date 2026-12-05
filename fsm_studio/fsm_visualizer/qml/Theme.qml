pragma Singleton
import QtQuick
import UiKit

// App theme. GENERIC colours are delegated to the shared UiKit.UiPalette (driven
// by UiPalette.themeName, which Main binds from the light/dark flag); FSM-specific
// colours (states / edges / labels / grid) stay here. Keeping this `Theme`
// singleton as the app's single access point means the existing Theme.* references
// across the QML are unchanged.
//
// NEON is a dark-mode theme carried by the shared UiPalette (kept out of its
// `themeNames` so only this app offers it). Main adds "neon" to the picker list and
// binds UiPalette.themeName to it; UiPalette resolves the neon spec (cyan accent)
// and its tokens branch to the navy/cyan HUD palette — so the generic colours below
// are plain passthroughs. FSM-specific colours + the glow tokens stay here. Glow
// rendering (phases 2-4) reads the `glow*` tokens.
QtObject {
    readonly property bool dark: UiPalette.dark
    readonly property bool neon: UiPalette.neon

    // --- generic tokens (shared UI module; neon handled inside UiPalette) ---
    readonly property color windowBg:     UiPalette.windowBg
    readonly property color panelBg:      UiPalette.panelBg
    readonly property color panelBorder:  UiPalette.panelBorder
    readonly property color textPrimary:  UiPalette.textPrimary
    readonly property color textMuted:    UiPalette.textMuted
    readonly property color canvasBg:     UiPalette.canvasBg
    readonly property color button:       UiPalette.button
    readonly property color accent:       UiPalette.accent
    readonly property color accentText:   UiPalette.accentText   // readable text on an accent fill

    // --- FSM-specific colours (stay in the app) ---
    readonly property color nodeFill:     neon ? "#0e1b3a" : (dark ? "#1e293b" : "#dbeafe")
    readonly property color nodeBorder:   neon ? "#38bdf8" : (dark ? "#3b82f6" : "#2563eb")
    readonly property color nodeText:     neon ? "#e0f2fe" : (dark ? "#dbeafe" : "#1e3a8a")
    readonly property color edge:         neon ? "#38bdf8" : (dark ? "#94a3b8" : "#64748b")
    readonly property color labelBg:      neon ? "#e60e1f42" : (dark ? "#ee1e293b" : "#f2ffffff")  // #AARRGGBB: opaque chip so labels read over edges
    readonly property color labelBorder:  neon ? "#235b84" : (dark ? "#334155" : "#e2e8f0")
    readonly property color labelText:    neon ? "#7dd3fc" : (dark ? "#cbd5e1" : "#64748b")
    // Background-grid lines (minor every cell, major every 5), derived from the
    // panel border so they stay subtle in both themes (and go cyan under neon).
    readonly property color gridMinor:    Qt.rgba(panelBorder.r, panelBorder.g, panelBorder.b, 0.22)
    readonly property color gridMajor:    Qt.rgba(panelBorder.r, panelBorder.g, panelBorder.b, 0.45)

    // --- glow tokens (neon HUD look) ---
    // `glow` gates all the glow rendering added in later phases; `glowStrength` is
    // the halo opacity (0..1) and `glowWidth` the extra stroke width (px) of the
    // faux double-stroke halo behind edges/node rims. Zero-cost when not neon.
    readonly property bool glow:         neon
    readonly property real glowStrength: 0.35
    readonly property real glowWidth:    4
}
