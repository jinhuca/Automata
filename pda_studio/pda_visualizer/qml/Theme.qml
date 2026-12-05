pragma Singleton
import QtQuick
import UiKit

// App theme. GENERIC colours are delegated to the shared UiKit.UiPalette (driven
// by UiPalette.themeName, which Main binds from the light/dark flag); PDA-specific
// colours (states / edges / labels / grid / stack) stay here. Keeping this `Theme`
// singleton as the app's single access point means every Theme.* reference across
// the QML is unchanged if the token source moves.
QtObject {
    readonly property bool dark: UiPalette.dark

    // --- generic tokens (shared UI module) ---
    readonly property color windowBg:    UiPalette.windowBg
    readonly property color panelBg:      UiPalette.panelBg
    readonly property color panelBorder:  UiPalette.panelBorder
    readonly property color textPrimary:  UiPalette.textPrimary
    readonly property color textMuted:    UiPalette.textMuted
    readonly property color canvasBg:     UiPalette.canvasBg
    readonly property color button:       UiPalette.button
    readonly property color accent:       UiPalette.accent

    // --- PDA-specific colours (stay in the app) ---
    readonly property color nodeFill:     dark ? "#1e293b" : "#dbeafe"
    readonly property color nodeBorder:   dark ? "#3b82f6" : "#2563eb"
    readonly property color nodeText:     dark ? "#dbeafe" : "#1e3a8a"
    readonly property color currentFill:  dark ? "#2563eb" : "#93c5fd"  // active state
    readonly property color acceptRing:   dark ? "#22c55e" : "#16a34a"  // accepting-state ring
    readonly property color initialMark:  dark ? "#f59e0b" : "#d97706"  // start-state arrow
    readonly property color edge:         dark ? "#94a3b8" : "#64748b"
    readonly property color edgeActive:   dark ? "#f59e0b" : "#d97706"  // last-fired edge
    readonly property color labelBg:      dark ? "#ee1e293b" : "#f2ffffff"  // opaque chip
    readonly property color labelBorder:  dark ? "#334155" : "#e2e8f0"
    readonly property color labelText:    dark ? "#cbd5e1" : "#475569"
    readonly property color gridMinor:    Qt.rgba(panelBorder.r, panelBorder.g, panelBorder.b, 0.22)
    readonly property color gridMajor:    Qt.rgba(panelBorder.r, panelBorder.g, panelBorder.b, 0.45)

    // Stack cells (top first in the view). The top cell is highlighted.
    readonly property color stackCell:    dark ? "#334155" : "#e2e8f0"
    readonly property color stackCellTop: dark ? "#2563eb" : "#93c5fd"
    readonly property color stackText:    dark ? "#e2e8f0" : "#0f172a"
    readonly property color stackBorder:  dark ? "#475569" : "#cbd5e1"
}
