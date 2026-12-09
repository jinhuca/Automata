pragma Singleton
import QtQuick
import UiKit

// App theme. GENERIC colours are delegated to the shared UiKit.UiPalette (driven
// by UiPalette.themeName, which Main binds from the theme picker); PDA-specific
// colours (states / edges / labels / grid / stack) stay here. Keeping this `Theme`
// singleton as the app's single access point means every Theme.* reference across
// the QML is unchanged if the token source moves.
//
// NEON is a dark-mode theme carried by the shared UiPalette (kept out of its
// `themeNames` so only this app offers it). Main adds "neon" to the picker list and
// binds UiPalette.themeName to it; UiPalette resolves the neon spec (cyan accent)
// and its tokens branch to the navy/cyan HUD palette — so the generic colours below
// are plain passthroughs. PDA-specific colours + the glow tokens stay here; glow
// rendering reads the `glow*` tokens.
QtObject {
    readonly property bool dark: UiPalette.dark
    readonly property bool neon: UiPalette.neon

    // --- generic tokens (shared UI module; neon handled inside UiPalette) ---
    readonly property color windowBg:    UiPalette.windowBg
    readonly property color panelBg:      UiPalette.panelBg
    readonly property color panelBorder:  UiPalette.panelBorder
    readonly property color textPrimary:  UiPalette.textPrimary
    readonly property color textMuted:    UiPalette.textMuted
    readonly property color canvasBg:     UiPalette.canvasBg
    readonly property color button:       UiPalette.button
    readonly property color accent:       UiPalette.accent
    readonly property color accentText:   UiPalette.accentText   // readable text on an accent fill

    // --- PDA-specific colours (stay in the app) ---
    readonly property color nodeFill:     neon ? "#0e1b3a" : (dark ? "#1e293b" : "#dbeafe")
    readonly property color nodeBorder:   neon ? "#38bdf8" : (dark ? "#3b82f6" : "#2563eb")
    readonly property color nodeText:     neon ? "#e0f2fe" : (dark ? "#dbeafe" : "#1e3a8a")
    readonly property color currentFill:  neon ? "#17456a" : (dark ? "#2563eb" : "#93c5fd")  // active state
    readonly property color acceptRing:   neon ? "#22d3ee" : (dark ? "#22c55e" : "#16a34a")  // accepting-state ring
    readonly property color initialMark:  neon ? "#38bdf8" : (dark ? "#f59e0b" : "#d97706")  // start-state arrow
    readonly property color edge:         neon ? "#38bdf8" : (dark ? "#94a3b8" : "#64748b")
    readonly property color edgeActive:   neon ? "#fbbf24" : (dark ? "#f59e0b" : "#d97706")  // last-fired edge
    readonly property color labelBg:      neon ? "#e60e1f42" : (dark ? "#ee1e293b" : "#f2ffffff")  // opaque chip
    readonly property color labelBorder:  neon ? "#235b84" : (dark ? "#334155" : "#e2e8f0")
    readonly property color labelText:    neon ? "#7dd3fc" : (dark ? "#cbd5e1" : "#475569")
    readonly property color gridMinor:    Qt.rgba(panelBorder.r, panelBorder.g, panelBorder.b, 0.22)
    readonly property color gridMajor:    Qt.rgba(panelBorder.r, panelBorder.g, panelBorder.b, 0.45)

    // Stack cells (top first in the view). The top cell is highlighted.
    readonly property color stackCell:    neon ? "#0e1b3a" : (dark ? "#334155" : "#e2e8f0")
    readonly property color stackCellTop: neon ? "#17456a" : (dark ? "#2563eb" : "#93c5fd")
    readonly property color stackText:    neon ? "#e0f2fe" : (dark ? "#e2e8f0" : "#0f172a")
    readonly property color stackBorder:  neon ? "#235b84" : (dark ? "#475569" : "#cbd5e1")

    // --- glow tokens (neon HUD look) ---
    // `glow` gates all glow rendering; `glowStrength` is the halo opacity (0..1) and
    // `glowWidth` the extra stroke width (px). Zero-cost when not neon.
    readonly property bool glow:         neon
    readonly property real glowStrength: 0.35
    readonly property real glowWidth:    4
}
