pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import FsmStudio
import "../../js/GraphCommon.js" as GraphCommon
import "../../js/SvgExport.js" as SvgExport

// Draws the automaton (DFA or NFA) as a 2D node graph: states are circles,
// transitions are directed (slightly curved) arrows labelled with their symbol,
// self-loops are small loops above the node. The initial state gets an incoming
// marker, accepting states an inner concentric ring, the active state(s) are highlighted,
// and the transitions that fired most recently are drawn in amber (the trace).
//
// Node positions live in `nodeModel`. States are arranged by the selected layout
// (Custom / Grid / Circular / Force-directed); dragging a node pins it
// (snap-to-grid), double-click resets it, so the user can freely re-lay-out the
// diagram while edges and labels follow.
Item {
    id: gv
    clip: true                            // keep zoomed content inside the frame
    property var ctl
    readonly property int nr: 18          // node radius (desktop-compact default)
    readonly property int grid: 20        // drag snap-to-grid step
    property int rev: 0                   // bumped on any layout change (edge/label reactivity)

    // Caches to avoid per-frame allocation while the token animation repaints the
    // edge Canvas ~60fps. ctl.transitions converts to a new JS array on every
    // access (NOTIFY definitionChanged, so safe to cache); posOf() otherwise
    // rescanned nodeModel O(V) per call -> O(E*V) per paint.
    // Snapshotted once per definitionChanged (see refreshTransList): a binding to
    // the QVariantList `transitions` property re-invoked the C++ getter on every
    // access by every dependent binding, rebuilding the whole list each time —
    // seconds of freeze on a large machine. A plain property read by the many
    // dependents (shownTrans, edgeTotal, sceneBounds, labelLayout, …) avoids that.
    property var transList: []
    function refreshTransList() { transList = ctl ? ctl.transitionList() : []; }

    // Transitions grouped by ordered (from → to) pair, so several symbols between
    // the same two states render as ONE arrow carrying a joined "a, b" label — the
    // standard automata convention — instead of arrows drawn on top of each other.
    // `rep` is the edgeKey of the first member in transList order: the
    // representative that actually draws (and whose bend/anchor/colour overrides
    // the merged edge uses). `trans`/`keys` list every member. Keyed on the live
    // transitions, so per-symbol override persistence (edgeKey) is untouched.
    readonly property var edgeGroups: {
        var g = ({}), tl = transList;
        for (var i = 0; i < tl.length; i++) {
            var t = tl[i], pk = t.from + "\u001f" + t.to, k = edgeKey(t);
            if (g[pk] === undefined) g[pk] = { rep: k, repT: t, keys: [], trans: [] };
            g[pk].keys.push(k);
            g[pk].trans.push(t);
        }
        return g;
    }
    function groupOf(t) { return edgeGroups[t.from + "\u001f" + t.to]; }
    // Does this transition draw its group's single arrow/label? (the representative)
    function isPrimaryEdge(t) { var grp = groupOf(t); return !grp || grp.rep === edgeKey(t); }
    // The representative transition of t's group — whose geometry the one merged
    // arrow follows. t itself when the pair has a single transition.
    function repTransOf(t) { var grp = groupOf(t); return grp ? grp.repT : t; }
    // The merged on-canvas label: each member's display label (alias/symbol, plus
    // any Mealy output), de-duplicated and joined by ", ".
    function groupLabel(t) {
        var grp = groupOf(t);
        if (!grp) return edgeLabel(t);
        var seen = ({}), parts = [];
        for (var i = 0; i < grp.trans.length; i++) {
            var lab = edgeLabel(grp.trans[i]);
            if (seen[lab]) continue;
            seen[lab] = true; parts.push(lab);
        }
        return parts.join(", ");
    }
    // The raw symbol list for a group (for the hover banner), de-duplicated.
    function groupSymbols(t) {
        var grp = groupOf(t);
        if (!grp) return t.symbol;
        var seen = ({}), parts = [];
        for (var i = 0; i < grp.trans.length; i++) {
            var s = grp.trans[i].symbol;
            if (seen[s]) continue;
            seen[s] = true; parts.push(s);
        }
        return parts.join(", ");
    }
    // Hot when ANY symbol of the group fired this step — the merged arrow and its
    // label highlight as a unit.
    function groupHot(t) {
        var grp = groupOf(t);
        if (!grp) return isHot(t);
        for (var i = 0; i < grp.keys.length; i++) if (firedKeys[grp.keys[i]]) return true;
        return false;
    }
    // Per-state entry/exit action text, snapshotted into plain maps (same reason as
    // transList: reading a QVariantMap Q_PROPERTY from every node delegate storms
    // the getter). Refreshed on definitionChanged. { stateName: "action text" }.
    property var entryMap: ({})
    property var exitMap: ({})
    function refreshActionMaps() {
        entryMap = ctl ? ctl.entryActions : ({});
        exitMap = ctl ? ctl.exitActions : ({});
    }
    readonly property point offscreenPos: Qt.point(-1000, -1000)
    // name -> position map. A PLAIN property refreshed explicitly (refreshPosCache),
    // NOT a binding on nodeModel.count: as a binding it rebuilt O(V) on every one
    // of the V nodeModel.append() calls during a load, making a big machine load
    // O(V²) and freeze for many seconds. We rebuild it once per structural/position
    // change instead — on rev change (drag/relayout/import/style) and after a
    // rebuild — which is also when the edges that read it re-evaluate.
    property var posCache: ({})
    function refreshPosCache() {
        var m = ({});
        for (var i = 0; i < nodeModel.count; i++) {
            var e = nodeModel.get(i);
            m[e.name] = Qt.point(e.x, e.y);
        }
        posCache = m;
    }
    // Equivalence-class tint overlay driven by the Steps (derivation) panel:
    // state name -> colour. When a name is present, its node is filled with that
    // colour (unless it is the active run state). Empty object => normal role
    // colours. Replaced wholesale on each derivation step so the binding updates.
    property var classColors: ({})
    property string edgeStyle: "curved"   // "curved" | "straight"
    property string layout2d: "grid"      // "custom" | "grid" | "circular" | "force"
    property var customLayout2d: ({})     // saved arrangement: name -> {x, y} (recalled by "Custom")
    property int curvature: 26            // global bend amount for curved edges
    property var edgeBend: ({})            // per-edge override: edgeKey -> signed bend
    property var edgeSelf: ({})            // self-loop override: edgeKey -> { a: angle, r: size }
    property var startAngle: ({})          // initial-stub direction override: stateName -> angle (rad)
    property var actionAngle: ({})         // entry/exit label placement: stateName -> angle (rad) around the circle
    property real tokenT: 1                // 0..1 progress of the token along the firing edge
    property string tokenStyle: "dot"      // "dot" | "ring" | "comet" | "chevron"
    property real tokenScale: 1.0          // token size multiplier (0.5..2)
    property real edgeWidthScale: 1.0      // transition line thickness multiplier (0.5..3)

    // Neon glow (bound from Theme by the window; off for non-neon themes). `glow`
    // gates the faux double-stroke halo behind edges + node rims and the token's
    // Canvas shadow-blur; `glowStrength` is the halo opacity, `glowWidth` its extra px.
    property bool glow: false
    property real glowStrength: 0.35
    property real glowWidth: 7
    // Visually-active set of states (active-set / subset simulation): lags
    // ctl.activeStates during a step so the highlight stays on the source set
    // until the token reaches the destination. A DFA keeps this at size ≤ 1.
    property var visualActive: []
    function isActive(name) { return visualActive.indexOf(name) >= 0; }
    // Accepting status shown in the Run pane. Derived from visualActive (accepted
    // ⇔ some active state ∈ F), so it lags exactly like the highlight: the badge
    // only updates once the token has arrived, not when the step starts.
    readonly property bool visualAccepted: {
        if (!ctl || !ctl.built) return false;
        for (var i = 0; i < visualActive.length; i++)
            if (ctl.acceptStates.indexOf(visualActive[i]) >= 0) return true;
        return false;
    }
    // Edges that fired on the most recent step. A token travels along the primary
    // (first) edge; every fired edge glows (isHot) and its endpoints pulse.
    readonly property var hotEdge: (ctl && ctl.firedEdges && ctl.firedEdges.length)
                                   ? ctl.firedEdges[0] : null
    readonly property var firedKeys: {
        var s = {};
        if (ctl && ctl.firedEdges)
            for (var i = 0; i < ctl.firedEdges.length; i++) {
                var e = ctl.firedEdges[i];
                s[e.from + "\u001f" + e.symbol + "\u001f" + e.to] = true;
            }
        return s;
    }
    function isHotFrom(name) {
        if (!ctl || !ctl.firedEdges) return false;
        for (var i = 0; i < ctl.firedEdges.length; i++)
            if (ctl.firedEdges[i].from === name) return true;
        return false;
    }
    function isHotTo(name) {
        if (!ctl || !ctl.firedEdges) return false;
        for (var i = 0; i < ctl.firedEdges.length; i++)
            if (ctl.firedEdges[i].to === name) return true;
        return false;
    }
    // Token travel time tracks the run speed, always finishing before the next step.
    readonly property int stepMs: ctl ? ctl.stepInterval : 700

    // Progressive instantiation: creating hundreds of edge Shapes (and their
    // labels/handles) at once freezes the UI when a large machine is loaded, so
    // we ramp `renderCount` up in batches across event-loop ticks. Normally it is
    // effectively unlimited, so interactive edits appear at once. The edge/label/
    // handle Repeaters slice transList to renderCount; beginLoad()/populate()
    // (called around a build/load from Main.qml) drive the ramp.
    readonly property int unlimited: 1 << 30
    property int renderCount: unlimited
    readonly property int edgeTotal: transList.length
    readonly property bool rendering: renderCount < edgeTotal
    Timer {
        id: ramp
        interval: 16; repeat: false
        onTriggered: {
            gv.renderCount += 60;
            if (gv.renderCount < gv.edgeTotal) restart();
            else gv.renderCount = gv.unlimited;
        }
    }
    // Call BEFORE a (re)build/load so the definitionChanged that publishes the
    // new transitions doesn't instantiate every edge Shape in one synchronous go.
    function beginLoad() { ramp.stop(); renderCount = 0; }
    // Call AFTER a build/load: ramp in when large, else show everything at once.
    function populate() {
        if (edgeTotal > 120) { renderCount = 0; ramp.restart(); }
        else { ramp.stop(); renderCount = unlimited; }
    }
    // The transitions actually instantiated this frame (sliced during a ramp).
    readonly property var shownTrans: renderCount >= transList.length ? transList
                                                                      : transList.slice(0, renderCount)

    // Destroy and recreate the edge Shapes. Freshly-created CurveRenderer Shapes
    // — e.g. instantiated mid-load, before node positions are final, or while the
    // view is laid out at zero size — can stay blank until their geometry is next
    // invalidated (the "edges invisible until I resize a node / load a file"
    // symptom). Dropping renderCount to 0 and re-populating on the next frame
    // rebuilds them cleanly once positions are settled.
    function relink() {
        ramp.stop();
        renderCount = 0;
        Qt.callLater(populate);
    }

    // Edge Shapes use the CurveRenderer, which triangulates against the item's
    // size. If they are first built while the view is still 0x0 (the usual case
    // when a document is loaded at startup, before the window has laid out), they
    // come up blank and do NOT re-triangulate on a later resize, because their
    // path uses absolute content coordinates that don't change when the item grows
    // — the "edges invisible until I resize a node" bug. So rebuild them exactly
    // once, the first time the view actually has a usable size.
    property bool _sizedOnce: false
    function ensureSizedRelink() {
        if (!_sizedOnce && width > 0 && height > 0) {
            _sizedOnce = true;
            relink();
            Qt.callLater(fitView);
        }
    }

    // User-tunable accent colors.
    property color initialColor: "#15803d"
    property color acceptColor: "#15803d"
    property color currentColor: "#f59e0b"
    property color tokenColor: "#f59e0b"

    // Canonical defaults for every recolourable role, so a single "reset all"
    // restores a known baseline. The theme-driven roles (state / edge / label)
    // default to "no override" (transparent => follow the light/dark theme).
    readonly property var colorDefaults: ({
                                              "initial": "#15803d", "accept": "#15803d", "current": "#f59e0b", "token": "#f59e0b",
                                              "node2d": "transparent", "edge2d": "transparent", "label2d": "transparent",
                                              "grid2d": "transparent"
                                          })

    // Theme colors (driven by the app's light/dark theme).
    property color nodeFill: "#dbeafe"
    property color nodeBorder: "#2563eb"
    property color nodeText: "#1e3a8a"
    property color edgeColor: "#64748b"
    property color labelBg: "#ffffffee"
    property color labelBorder: "#e2e8f0"
    property color labelText: "#64748b"
    property color canvasBg: "transparent"   // diagram backdrop (also the PNG-export background)

    // User overrides for the theme-driven state-fill / edge / edge-label colours
    // (a==0 => follow the light/dark theme). Persisted with the view state, like
    // the accent colours above; mirrors the 3D view's node/edge/label overrides.
    property color nodeColorOverride: "transparent"
    readonly property color nodeFillEff: nodeColorOverride.a > 0 ? nodeColorOverride : nodeFill
    property color edgeColorOverride: "transparent"
    readonly property color edgeColorEff: edgeColorOverride.a > 0 ? edgeColorOverride : edgeColor
    property color labelColorOverride: "transparent"
    readonly property color labelTextEff: labelColorOverride.a > 0 ? labelColorOverride : labelText

    // Paint-bucket workflow: a single "working colour" is set from the picker
    // (double-click a swatch); single-clicking a swatch paints this colour onto
    // that role. Seeded to the active-state accent so it is useful immediately.
    property color workingColor: "#f59e0b"

    // Current colour shown by a role's swatch (effective colour for the
    // theme-driven roles), used to seed the picker.
    function colorForRole(role) {
        return role === "initial" ? initialColor
                                  : role === "accept"  ? acceptColor
                                                       : role === "current" ? currentColor
                                                                            : role === "token"   ? tokenColor
                                                                                                 : role === "node2d"  ? nodeFillEff
                                                                                                                      : role === "edge2d"  ? edgeColorEff
                                                                                                                                           : role === "state2d" ? selectedStateColor()   // the selected state's fill
                                                                                                                                                                : role === "statelabel2d" ? selectedStateLabelColor()
                                                                                                                                                                                          : role === "edgelabel2d"  ? selectedEdgeLabelColor()
                                                                                                                                                                                                                    : role === "grid2d" ? gridColorEff
                                                                                                                                                                :                      labelTextEff;
    }
    // Apply a colour to a role. The theme-driven roles store it as an override;
    // an invalid/transparent colour clears the override (back to the theme).
    function applyColor(role, c) {
        if (role === "initial")       initialColor = c;
        else if (role === "accept")   acceptColor = c;
        else if (role === "current")  currentColor = c;
        else if (role === "token")    tokenColor = c;
        else if (role === "node2d")   nodeColorOverride = c;
        else if (role === "edge2d")   edgeColorOverride = c;
        else if (role === "label2d")  labelColorOverride = c;
        else if (role === "grid2d")   gridColorOverride = c;
        else if (role === "state2d")  applySelectedStateColor(c);
    }
    // Single-click: paint the working colour onto a role.
    function paintRole(role) { applyColor(role, workingColor); }
    // Reset every role to its canonical default.
    function resetColors() {
        for (var role in colorDefaults) applyColor(role, colorDefaults[role]);
    }

    // Background grid: a world-aligned reference grid (cell = the drag snap step)
    // so the user can read positions and layout. Toggleable via the on-canvas
    // button; persisted with the view state.
    property bool showGrid: true
    property color gridMinor: "#22334155"
    property color gridMajor: "#44334155"
    // User overrides for the background grid: a single colour (a==0 => follow the
    // theme minor/major) and a line-width multiplier. Persisted with the view.
    property color gridColorOverride: "transparent"
    readonly property color gridColorEff: gridColorOverride.a > 0 ? gridColorOverride : gridMajor
    property real gridWidth: 1.0

    // Show the per-state entry/exit action labels beneath each node. Toggleable
    // on-canvas (next to the grid toggle); persisted with the view state.
    property bool showActions: true
    // Show the state-name labels inside each node. Toggleable on-canvas; persisted.
    property bool showNodeLabels: true
    // Show the transition (symbol) labels on each edge. Toggleable on-canvas; persisted.
    property bool showEdgeLabels: true
    // Show the state-colour legend pane on the canvas (toggled from the tools pane).
    property bool showLegend: false

    // ========================================================================
    // Draggable on-canvas control panes (same pattern as graph_algo). Each pane
    // has a grip and a persisted top-left position; realign() returns them all to
    // the default layout. Window-level values/actions come in as properties and
    // signals wired by Main.qml. The panes show in BOTH windowed and full-screen.
    // ========================================================================
    property bool canvasFull: false        // mirrors the window's full-screen state
    property bool locked: false            // scene lock: prevents accidental node/edge repositioning
    signal lockToggleRequested()           // Lock button -> Main flips win.editLocked
    property bool use3D: false             // mirrors the window's 2D/3D state (toggle lives on-canvas now)
    property string docName: ""            // document label shown in InfoPane
    property bool canUndo: false           // view-undo availability (from Main)
    property bool canRedo: false
    property string runWord: ""            // ControlPane input word (session-persisted via Main)
    signal runWordClearRequested()         // Clear button -> window clears the word as one undo step
    signal undoRequested()
    signal redoRequested()
    signal fullScreenToggleRequested()
    signal view3DToggleRequested()         // flip 2D/3D (overlay button; wired to win.use3D by Main)
    signal colorEditRequested(string role) // open colour dialog: initial/accept/current/token/node2d/edge2d/label2d

    readonly property int paneH: 40        // uniform pane height
    property bool overlaysVisible: true    // show/hide ALL on-canvas overlays
    readonly property int btnH: 28         // uniform button height
    property color paneBg: "#e6111827"     // bound from Main (Theme.panelBg, translucent)
    property color paneBorder: "#334155"   // bound from Main (Theme.panelBorder)
    property color paneText: "#e2e8f0"     // bound from Main (Theme.textPrimary)
    property color paneTextMuted: "#94a3b8"// bound from Main (Theme.textMuted)

    property bool panesVisible: true       // master show/hide for all control panes
    readonly property int paneTop: 8        // margin of the top row of panes
    // Keep Fit / Re-layout clear of the on-canvas elements. The control panes moved
    // to the side panel's "Control" tab, so the top only needs a little padding now
    // (just the small Full Screen button sits up there); the bottom still reserves
    // room for the always-present Run pane + trace.
    readonly property int fitTopInset: 16
    readonly property int fitBotInset: paneH + 24 + 8

    // Persisted pane top-left positions; UNSET (<= -1e6) means "use the default".
    readonly property real paneUnset: -1000000
    property real infoX: paneUnset;     property real infoY: paneUnset
    property real legendX: paneUnset;   property real legendY: paneUnset
    property real edgeEditX: paneUnset; property real edgeEditY: paneUnset
    property real layoutX: paneUnset;   property real layoutY: paneUnset
    property real zoomX: paneUnset;     property real zoomY: paneUnset
    property real ctrlX: paneUnset;     property real ctrlY: paneUnset
    property real animX: paneUnset;     property real animY: paneUnset   // Speed/Token pane
    function paneClamp(v, def, extent) {
        var p = (v <= -999999) ? def : v;
        return Math.max(0, Math.min(Math.max(0, extent), p));
    }
    // Reset every pane to its default position.
    function realign() {
        infoX = paneUnset; infoY = paneUnset;
        legendX = paneUnset; legendY = paneUnset;
        edgeEditX = paneUnset; edgeEditY = paneUnset;
        layoutX = paneUnset; layoutY = paneUnset;
        zoomX = paneUnset; zoomY = paneUnset;
        ctrlX = paneUnset; ctrlY = paneUnset;
        animX = paneUnset; animY = paneUnset;
    }

    // Opaque backdrop behind the diagram so a grabbed PNG has a real background
    // (and the canvas colour is explicit rather than the panel showing through).
    Rectangle { anchors.fill: parent; color: gv.canvasBg; z: -100 }

    // World-aligned background grid (extracted into GraphGrid2D.qml).
    GraphGrid2D { id: gridLayer; gv: gv }

    // Per-edge endpoint anchor override: edgeKey -> { fa: angle, ta: angle } (where
    // the arrow attaches on the from/to circle). Lets the user spread crowded
    // arrows. `selectedKey` is the edge whose drag handles are currently shown.
    property var edgeAnchor: ({})
    property string selectedKey: ""
    // Sentinel selectedKey value for the initial-state stub (never a real edge key,
    // which is "from\u001fsymbol\u001fto"), so its handle shares the edge selection.
    readonly property string startKey: "\u0001start"
    // The symbol of the currently-selected edge ("" when none / the start stub is
    // selected). Drives the on-canvas symbol-alias editor.
    readonly property string selectedEdgeSymbol: {
        if (selectedKey === "" || selectedKey === startKey) return "";
        var parts = selectedKey.split("\u001f");
        return parts.length === 3 ? parts[1] : "";
    }

    // Per-state overrides + selection (click a state circle to select it, then edit
    // its size / colour in the Control tab). Mutually exclusive with edge selection.
    property var stateColors: ({})       // name -> fill colour override
    property var stateSizes: ({})        // name -> size multiplier (0.5..2)
    property real allStateScale: 1.0     // global size multiplier applied to EVERY state
    property string selectedState: ""    // currently selected state ("" = none)
    // Effective node radius = base * global multiplier * this state's own multiplier.
    function nodeRadius(name) { var s = stateSizes[name]; return nr * allStateScale * (s !== undefined ? s : 1); }
    // Reset every state to the default look: clear the global fill + size and all the
    // per-state size/colour overrides (positions are left untouched).
    function resetAllStates() {
        allStateScale = 1;
        nodeColorOverride = "transparent";
        stateSizes = ({}); stateColors = ({});
        rev++; edges.requestPaint();
    }
    function stateFill(name) { return stateColors[name] !== undefined ? stateColors[name] : nodeFillEff; }
    function selectState(name) { selectedState = name; selectedKey = ""; }       // clears edge selection
    // Selected state's position (content coords), for the X/Y Selection-pane sliders
    // — parity with the 3D view's position sliders (2D also supports node dragging).
    function selectedStatePos() {
        if (selectedState !== "") {
            for (var i = 0; i < nodeModel.count; i++) {
                var e = nodeModel.get(i);
                if (e.name === selectedState) return Qt.point(e.x, e.y);
            }
        }
        return Qt.point(0, 0);
    }
    function setSelectedStatePosAxis(axis, v) {
        if (selectedState === "") return;
        for (var i = 0; i < nodeModel.count; i++) {
            if (nodeModel.get(i).name === selectedState) {
                nodeModel.setProperty(i, axis === "x" ? "x" : "y", Math.round(v));
                nodeModel.setProperty(i, "pinned", true);
                rev++;
                return;
            }
        }
    }
    function selectedStateSize() { return (selectedState !== "" && stateSizes[selectedState] !== undefined) ? stateSizes[selectedState] : 1; }
    function selectedStateColor() { return selectedState !== "" ? stateFill(selectedState) : nodeFillEff; }
    function setSelectedStateSize(v) {
        if (selectedState === "") return;
        var m = {}; for (var k in stateSizes) m[k] = stateSizes[k];
        m[selectedState] = v; stateSizes = m; rev++; edges.requestPaint();
    }
    function applySelectedStateColor(c) {
        if (selectedState === "") return;
        var m = {}; for (var k in stateColors) m[k] = stateColors[k];
        m[selectedState] = "" + c; stateColors = m; rev++;
    }
    // Reset the selected state fully — size, per-state fill colour, AND position
    // (unpin it so it returns to its auto-layout slot). The shared "state" fill in
    // the Colours row is global — cleared by "Reset colours".
    function resetSelectedState() {
        if (selectedState === "") return;
        var nm = selectedState;
        var ms = {}; for (var k in stateSizes)  if (k !== nm) ms[k] = stateSizes[k];   stateSizes  = ms;
        var mc = {}; for (var j in stateColors) if (j !== nm) mc[j] = stateColors[j];  stateColors = mc;
        for (var i = 0; i < nodeModel.count; i++) {
            if (nodeModel.get(i).name === nm) { nodeModel.setProperty(i, "pinned", false); break; }
        }
        relayout();              // send the unpinned node back to its ring slot
        rev++; edges.requestPaint();
        committed();             // make the reset a single undo step
    }

    // --- per-item LABEL colour + screen offset (state name labels, edge symbol labels) ---
    property var stateLabelColors: ({})   // name   -> label colour override
    property var stateLabelOffsets: ({})  // name   -> Qt.point(dx, dy) offset from the node centre (px)
    property var edgeLabelColors: ({})     // edgeKey -> label colour override
    property var edgeLabelOffsets: ({})    // edgeKey -> Qt.point(dx, dy) offset from the default label spot (px)
    // Effective colour/offset for the renderers (override else theme default / zero).
    function stateLabelColor(name) { var c = stateLabelColors[name]; return (c !== undefined) ? c : nodeText; }
    function stateLabelOffset(name) { var o = stateLabelOffsets[name]; return (o !== undefined) ? o : Qt.point(0, 0); }
    function edgeLabelColorFor(key) { var c = edgeLabelColors[key]; return (c !== undefined) ? c : labelTextEff; }
    function edgeLabelOffset(key) { var o = edgeLabelOffsets[key]; return (o !== undefined) ? o : Qt.point(0, 0); }

    // Selected state's label (edited from the Selection pane).
    function selectedStateLabelColor() { return (selectedState !== "" && stateLabelColors[selectedState] !== undefined) ? stateLabelColors[selectedState] : nodeText; }
    function applySelectedStateLabelColor(c) {
        if (selectedState === "") return;
        var m = {}; for (var k in stateLabelColors) m[k] = stateLabelColors[k];
        m[selectedState] = "" + c; stateLabelColors = m; rev++;
    }
    function selectedStateLabelOffset() { return selectedState !== "" ? stateLabelOffset(selectedState) : Qt.point(0, 0); }
    function setSelectedStateLabelAxis(axis, v) {
        if (selectedState === "") return;
        var cur = selectedStateLabelOffset();
        var np = Qt.point(axis === "x" ? v : cur.x, axis === "y" ? v : cur.y);
        var m = {}; for (var k in stateLabelOffsets) m[k] = stateLabelOffsets[k];
        m[selectedState] = np; stateLabelOffsets = m; rev++;
    }
    function resetSelectedStateLabel() {
        if (selectedState === "") return;
        var mc = {}; for (var k in stateLabelColors)  if (k !== selectedState) mc[k] = stateLabelColors[k];  stateLabelColors = mc;
        var mo = {}; for (var j in stateLabelOffsets) if (j !== selectedState) mo[j] = stateLabelOffsets[j]; stateLabelOffsets = mo;
        rev++;
    }

    // Selected edge's label (keyed by selectedKey — a real transition when the edge pane is open).
    function selectedEdgeLabelColor() { return (selectedKey !== "" && edgeLabelColors[selectedKey] !== undefined) ? edgeLabelColors[selectedKey] : labelTextEff; }
    function applySelectedEdgeLabelColor(c) {
        if (selectedKey === "") return;
        var m = {}; for (var k in edgeLabelColors) m[k] = edgeLabelColors[k];
        m[selectedKey] = "" + c; edgeLabelColors = m; rev++;
    }
    function selectedEdgeLabelOffset() { return selectedKey !== "" ? edgeLabelOffset(selectedKey) : Qt.point(0, 0); }
    function setSelectedEdgeLabelAxis(axis, v) {
        if (selectedKey === "") return;
        var cur = selectedEdgeLabelOffset();
        var np = Qt.point(axis === "x" ? v : cur.x, axis === "y" ? v : cur.y);
        var m = {}; for (var k in edgeLabelOffsets) m[k] = edgeLabelOffsets[k];
        m[selectedKey] = np; edgeLabelOffsets = m; rev++;
    }
    function resetSelectedEdgeLabel() {
        if (selectedKey === "") return;
        var mc = {}; for (var k in edgeLabelColors)  if (k !== selectedKey) mc[k] = edgeLabelColors[k];  edgeLabelColors = mc;
        var mo = {}; for (var j in edgeLabelOffsets) if (j !== selectedKey) mo[j] = edgeLabelOffsets[j]; edgeLabelOffsets = mo;
        rev++;
    }

    // ========================================================================
    // Display abbreviations (UI-only aliases). Full state names and edge symbols
    // can be given short aliases shown ON THE CANVAS ONLY; the automaton's
    // identity stays the full name/symbol everywhere (run, build, C++/DOT export).
    // Keyed by the canonical full name/symbol; persisted with the view state.
    // Uniqueness is enforced WITHIN each kind (states among states, symbols among
    // symbols), not globally. Mutate by reassigning + rev++ (like stateColors).
    // ========================================================================
    property var stateAbbrev: ({})    // full state name -> alias (non-empty)
    property var symbolAbbrev: ({})   // full symbol      -> alias (non-empty)
    property var edgeAbbrev: ({})     // edgeKey (from\u001fsymbol\u001fto) -> alias

    // Transducer output overlay (opt-in; driven from the view-model). When
    // `transducerOverlay` is "moore" the state label shows "name / out"; when
    // "mealy" the edge label shows "symbol / out". Empty => no overlay.
    property string transducerOverlay: ""     // "" | "moore" | "mealy"
    property var transducerStateOut: ({})     // state name -> output
    property var transducerEdgeOut: ({})      // "from\u001fsymbol" -> output

    // Display text: the alias if defined and non-empty, else the full identity.
    // With the Moore overlay on, a state also shows its output as "name / out".
    function stateLabel(name) {
        var a = stateAbbrev[name]; var base = (a && a.length) ? a : name;
        if (transducerOverlay === "moore") {
            var o = transducerStateOut[name];
            if (o && o.length) return base + " / " + o;
        }
        return base;
    }
    function symbolLabel(sym)  { var a = symbolAbbrev[sym]; return (a && a.length) ? a : sym; }
    // A transition's on-canvas label: its own per-edge alias wins, else the
    // symbol's alias, else the raw symbol (most specific first). With the Mealy
    // overlay on, it also shows the transition's output as "symbol / out".
    function edgeLabel(t) {
        var a = edgeAbbrev[edgeKey(t)]; var base = (a && a.length) ? a : symbolLabel(t.symbol);
        if (transducerOverlay === "mealy") {
            var o = transducerEdgeOut[t.from + "\u001f" + t.symbol];
            if (o && o.length) return base + " / " + o;
        }
        return base;
    }

    // Legend rows [{ abbrev, full }], sorted by alias. Read rev for reactivity.
    function _abbrevList(map) {
        gv.rev;
        return GraphCommon.abbrevRows(map);
    }
    function stateAbbrevList()  { return _abbrevList(stateAbbrev); }
    function symbolAbbrevList() { return _abbrevList(symbolAbbrev); }
    // Transition legend rows: alias + the decoded "from —symbol→ to" description.
    function edgeAbbrevList() {
        gv.rev;
        return GraphCommon.edgeAbbrevRows(edgeAbbrev);
    }

    // Set/clear an alias. A blank value, or one equal to the full identity, clears
    // it (falls back to the full name). The alias must be unique within its kind;
    // on a clash nothing changes and an error string is returned ("" = success).
    function _setAbbrev(map, key, abbrev) {
        var v = ("" + abbrev).trim();
        var copy = {}; for (var k in map) copy[k] = map[k];
        if (v === "" || v === key) {
            if (copy[key] === undefined) return { map: map, err: "" };   // nothing to clear
            delete copy[key];
            return { map: copy, err: "" };
        }
        for (var j in map)
            if (j !== key && map[j] === v) return { map: map, err: "duplicate abbreviation '" + v + "'" };
        copy[key] = v;
        return { map: copy, err: "" };
    }
    function setStateAbbrev(name, abbrev) {
        var r = _setAbbrev(stateAbbrev, name, abbrev);
        if (r.map !== stateAbbrev) { stateAbbrev = r.map; rev++; }
        return r.err;
    }
    function setSymbolAbbrev(sym, abbrev) {
        var r = _setAbbrev(symbolAbbrev, sym, abbrev);
        if (r.map !== symbolAbbrev) { symbolAbbrev = r.map; rev++; }
        return r.err;
    }
    function setEdgeAbbrev(key, abbrev) {
        var r = _setAbbrev(edgeAbbrev, key, abbrev);
        if (r.map !== edgeAbbrev) { edgeAbbrev = r.map; rev++; }
        return r.err;
    }

    // Serialize a map as "full = alias" lines (sorted) for the Build-form editor.
    function _abbrevText(map) {
        var keys = [];
        for (var k in map) if (map[k] && map[k].length) keys.push(k);
        keys.sort();
        var lines = [];
        for (var i = 0; i < keys.length; i++) lines.push(keys[i] + " = " + map[keys[i]]);
        return lines.join("\n");
    }
    function stateAbbrevText()  { gv.rev; return _abbrevText(stateAbbrev); }
    function symbolAbbrevText() { gv.rev; return _abbrevText(symbolAbbrev); }
    // Transitions use a decoded "from, symbol, to = alias" line (the edgeKey's
    // \u001f separators shown as commas, matching the Transitions form field).
    function edgeAbbrevText() {
        gv.rev;
        var keys = [];
        for (var k in edgeAbbrev) if (edgeAbbrev[k] && edgeAbbrev[k].length) keys.push(k);
        keys.sort();
        var lines = [];
        for (var i = 0; i < keys.length; i++) {
            var p = keys[i].split("\u001f");
            lines.push((p.length === 3 ? (p[0] + ", " + p[1] + ", " + p[2]) : keys[i]) + " = " + edgeAbbrev[keys[i]]);
        }
        return lines.join("\n");
    }

    // Replace ALL state (resp. symbol) aliases from "full = alias" lines — the text
    // area is the full projection, so this rebuilds the map so deletions take
    // effect. Unknown left-hand names (when a machine is built) and duplicate
    // aliases are skipped; returns a list of warning strings for the caller to log.
    function _applyAbbrevText(text, isSymbol) {
        var list = ctl ? (isSymbol ? ctl.symbols : ctl.states) : [];
        var checkValid = list.length > 0;   // don't wipe entries before a build
        var valid = {};
        for (var i = 0; i < list.length; i++) valid[list[i]] = true;
        var lines = ("" + text).split(/\r?\n/);
        var next = {}, used = {}, warns = [];
        for (var li = 0; li < lines.length; li++) {
            var ln = lines[li].trim();
            if (ln === "") continue;
            var eq = ln.indexOf("=");
            if (eq < 0) { warns.push("ignored (expected 'name = alias'): " + ln); continue; }
            var full = ln.substring(0, eq).trim();
            var ab = ln.substring(eq + 1).trim();
            if (full === "" || ab === "") continue;
            if (checkValid && !valid[full]) { warns.push("unknown " + (isSymbol ? "symbol" : "state") + ": " + full); continue; }
            if (ab === full) continue;                                   // alias == name: no-op
            if (used[ab]) { warns.push("duplicate abbreviation '" + ab + "' ignored"); continue; }
            used[ab] = true; next[full] = ab;
        }
        if (isSymbol) symbolAbbrev = next; else stateAbbrev = next;
        rev++;
        return warns;
    }
    function applyStateAbbrevText(text)  { return _applyAbbrevText(text, false); }
    function applySymbolAbbrevText(text) { return _applyAbbrevText(text, true); }

    // Replace ALL transition aliases from "from, symbol, to = alias" lines. Unknown
    // transitions (when built) and duplicate aliases are skipped; returns warnings.
    function applyEdgeAbbrevText(text) {
        var valid = {}, checkValid = false;
        if (ctl) {
            var tl = ctl.transitionList();
            checkValid = tl.length > 0;
            for (var i = 0; i < tl.length; i++) valid[edgeKey(tl[i])] = true;
        }
        var lines = ("" + text).split(/\r?\n/);
        var next = {}, used = {}, warns = [];
        for (var li = 0; li < lines.length; li++) {
            var ln = lines[li].trim();
            if (ln === "") continue;
            var eq = ln.lastIndexOf("=");   // alias has no '='; split on the last one
            if (eq < 0) { warns.push("ignored (expected 'from, symbol, to = alias'): " + ln); continue; }
            var parts = ln.substring(0, eq).split(",");
            var ab = ln.substring(eq + 1).trim();
            if (parts.length !== 3) { warns.push("ignored (need 'from, symbol, to'): " + ln); continue; }
            if (ab === "") continue;
            var key = parts[0].trim() + "\u001f" + parts[1].trim() + "\u001f" + parts[2].trim();
            if (checkValid && !valid[key]) { warns.push("unknown transition: " + ln.substring(0, eq).trim()); continue; }
            if (used[ab]) { warns.push("duplicate abbreviation '" + ab + "' ignored"); continue; }
            used[ab] = true; next[key] = ab;
        }
        edgeAbbrev = next; rev++;
        return warns;
    }

    // Drop every alias (e.g. when a brand-new machine is loaded from the library).
    function clearAbbrev() { stateAbbrev = ({}); symbolAbbrev = ({}); edgeAbbrev = ({}); rev++; }

    // Drop aliases whose state/symbol no longer exists (e.g. renamed/removed in the
    // form). Keyed by identity like stateColors, so stale keys are otherwise just
    // ignored; this keeps the alias text areas tidy. Only reassigns when something
    // was actually pruned, so a plain rebuild doesn't spuriously bump rev.
    function pruneAbbrev() {
        if (!ctl) return;
        function prune(map, valid) {
            var keep = {}, changed = false, set = {};
            for (var i = 0; i < valid.length; i++) set[valid[i]] = true;
            for (var k in map) { if (set[k]) keep[k] = map[k]; else changed = true; }
            return changed ? keep : null;
        }
        var ns = prune(stateAbbrev, ctl.states);
        var ss = prune(symbolAbbrev, ctl.symbols);
        var validEdges = [];
        var tl = ctl.transitionList();
        for (var e = 0; e < tl.length; e++) validEdges.push(edgeKey(tl[e]));
        var es = prune(edgeAbbrev, validEdges);
        if (ns) stateAbbrev = ns;
        if (ss) symbolAbbrev = ss;
        if (es) edgeAbbrev = es;
        if (ns || ss || es) rev++;
    }

    // Text shown in the fixed hover banner (top of the diagram): the full name of
    // the hovered state, or "from —symbol→ to" of the hovered transition. Empty
    // hides the banner. Using one fixed banner instead of per-element tooltips
    // keeps the info from covering the controls below the diagram.
    property string hoverInfo: ""
    property string hoverEntry: ""     // hovered state's entry action (shown with the entry icon)
    property string hoverExit: ""      // hovered state's exit action (shown with the exit icon)

    // Emitted whenever serializable view state changes (layout, overrides, style,
    // accent colors) so the app can session-autosave and flag "modified".
    signal changed()
    // Emitted when a drag edit is COMMITTED (mouse released) so the app can push an
    // undo snapshot immediately, instead of waiting for the autosave debounce.
    signal committed()

    // Canvas zoom + pan (content is scaled around its centre and translated).
    property real zoom: 1.0
    property real panX: 0
    property real panY: 0
    property real _panSX: 0   // transient drag anchors
    property real _panSY: 0
    property real _pan0X: 0
    property real _pan0Y: 0
    // "Fit mode" tracks whether the view is auto-fitted to the canvas. While true,
    // the diagram re-fits on resize; once the user zooms or pans it turns off, so a
    // window resize then preserves their chosen zoom/pan instead of snapping to fit.
    property bool fitMode: true
    function zoomBy(f) { zoom = Math.max(0.3, Math.min(3.0, zoom * f)); fitMode = false; }
    function zoomReset() { zoom = 1.0; panX = 0; panY = 0; }  // reset view (100%, centred)

    // Zoom/pan so the whole state diagram is centred and fits the canvas (not
    // necessarily 100%). Used by the reset button.
    function fitView() {
        fitMode = true;   // re-entering fit mode: track the canvas on resize again
        if (nodeModel.count === 0 || width <= 0 || height <= 0) { zoomReset(); return; }
        // Fit the full drawn geometry (nodes AND any dragged-out bends/self-loops),
        // not just the node positions, so the reset button frames everything.
        var b = sceneBounds();
        var bw = Math.max(1, b.width), bh = Math.max(1, b.height);
        var pad = 20;
        // Fit into the pane-free region (inset for the top/bottom control panes).
        var availW = Math.max(1, width - 2 * pad);
        var availH = Math.max(1, height - gv.fitTopInset - gv.fitBotInset - 2 * pad);
        // Floor low enough that even a tiny window can show the whole diagram.
        var z = Math.max(0.05, Math.min(3.0, Math.min(availW / bw, availH / bh)));
        var cx = width / 2, cy = gv.fitTopInset + pad + availH / 2;   // centre of the pane-free region
        var bx = b.x + b.width / 2, by = b.y + b.height / 2;
        zoom = z;
        panX = (cx - bx) * z;
        panY = (cy - height / 2) + (height / 2 - by) * z;
    }

    ListModel { id: nodeModel }           // roles: name, x, y, pinned

    // Animate a token travelling along the just-fired transition.
    NumberAnimation {
        id: tokenAnim
        target: gv; property: "tokenT"
        from: 0; to: 1
        duration: Math.max(120, Math.round(gv.stepMs * 0.75))
        easing.type: Easing.InOutQuad
        onFinished: gv.visualActive = gv.ctl ? gv.ctl.activeStates : []   // hand off on arrival
    }
    // The token is drawn on its own small overlay (tokenLayer) that only moves
    // as tokenT changes — so the big edge Canvas does NOT repaint every frame.

    function edgeKey(t) { return GraphCommon.edgeKey(t); }

    // Self-loop placement: angle `a` (direction it sticks out from the node) and
    // size `r`. Defaults to a loop above the node.
    function selfParams(t) {
        var o = edgeSelf[edgeKey(t)];
        return o !== undefined ? o : { a: -Math.PI / 2, r: 46 };
    }
    function selfGeom(center, a, r, baseR) {
        var br = (baseR !== undefined) ? baseR : nr;   // node radius (per-state)
        var dx = Math.cos(a), dy = Math.sin(a);     // outward direction
        var px = -Math.sin(a), py = Math.cos(a);    // perpendicular
        var bx = center.x + br * dx, by = center.y + br * dy;          // loop base on the circle
        return {
            sx: bx - px * 9,          sy: by - py * 9,                 // start anchor
            ex: bx + px * 9,          ey: by + py * 9,                 // end anchor
            csx: bx + dx * r - px * 34, csy: by + dy * r - py * 34,    // control 1
            cex: bx + dx * r + px * 34, cey: by + dy * r + py * 34,    // control 2
            lx: bx + dx * (r + 14),   ly: by + dy * (r + 14)          // label
        };
    }
    // The bend to use for a transition: a per-edge override if set, else the
    // global curvature (0 when the style is straight).
    function bendFor(t) {
        var k = edgeKey(t);
        if (edgeBend[k] !== undefined) return edgeBend[k];
        return edgeStyle === "straight" ? 0 : curvature;
    }

    function ringPos(i, n) {
        // Centre the ring in the pane-free region so auto-placed nodes don't land
        // under the top/bottom panes.
        var availH = height - gv.fitTopInset - gv.fitBotInset;
        var cx = width / 2, cy = gv.fitTopInset + availH / 2;
        if (n <= 1) return Qt.point(cx, cy);
        var R = Math.max(40, Math.min(width, availH) / 2 - 80);
        var a = -Math.PI / 2 + i * 2 * Math.PI / n;
        return Qt.point(cx + R * Math.cos(a), cy + R * Math.sin(a));
    }

    function relayout() {
        var n = nodeModel.count;
        var moved = false;
        for (var i = 0; i < n; i++) {
            if (!nodeModel.get(i).pinned) {
                var p = ringPos(i, n), e = nodeModel.get(i);
                if (e.x !== p.x || e.y !== p.y) {
                    nodeModel.setProperty(i, "x", p.x);
                    nodeModel.setProperty(i, "y", p.y);
                    moved = true;
                }
            }
        }
        if (moved) rev++;   // only a real move counts as a change (not a resize no-op)
    }

    // "Re-layout": arrange the states on a clean rectangular grid that fills the
    // pane-free canvas region (rows x cols chosen to match its aspect), then reset
    // zoom/pan so it maps 1:1 — the 2D analogue of the 3D cuboid re-layout.
    function layoutToRegion() {
        var n = nodeModel.count;
        if (n === 0 || width <= 0 || height <= 0) return;
        var L = 50, Rr = width - 50;                         // horizontal padding
        var T = gv.fitTopInset + 24, B = height - gv.fitBotInset - 24;  // clear the panes + padding
        var availW = Math.max(1, Rr - L), availH = Math.max(1, B - T);
        var cols = Math.max(1, Math.round(Math.sqrt(n * availW / availH)));
        var rows = Math.ceil(n / cols);
        var cw = availW / cols, ch = availH / rows;
        for (var i = 0; i < n; i++) {
            var c = i % cols, r = Math.floor(i / cols);
            var inRow = (r === rows - 1) ? (n - r * cols) : cols;   // center a partial last row
            var rowPad = (cols - inRow) * cw / 2;
            nodeModel.setProperty(i, "x", Math.round(L + rowPad + (c + 0.5) * cw));
            nodeModel.setProperty(i, "y", Math.round(T + (r + 0.5) * ch));
            nodeModel.setProperty(i, "pinned", true);
        }
        rev++;
        refreshPosCache();
        zoom = 1; panX = 0; panY = 0; fitMode = false;
    }

    // Place every state evenly on a ring centred in the pane-free region, and pin
    // them (generalises relayout(), which only moves unpinned nodes).
    function layoutCircular() {
        var n = nodeModel.count;
        if (n === 0 || width <= 0 || height <= 0) return;
        for (var i = 0; i < n; i++) {
            var p = ringPos(i, n);
            nodeModel.setProperty(i, "x", Math.round(p.x));
            nodeModel.setProperty(i, "y", Math.round(p.y));
            nodeModel.setProperty(i, "pinned", true);
        }
        rev++;
        refreshPosCache();
        zoom = 1; panX = 0; panY = 0; fitMode = false;
    }

    // Force-directed (Fruchterman–Reingold) placement: seed from a ring, then relax
    // with all-pairs repulsion + per-edge attraction and linear cooling. O(n²·iters);
    // fine at FSM sizes. Starts from a fixed seed so re-layout is repeatable.
    function layoutForce() {
        var n = nodeModel.count;
        if (n === 0 || width <= 0 || height <= 0) return;
        var L = 60, T = gv.fitTopInset + 30;
        var W = Math.max(80, width - 2 * L), H = Math.max(80, height - gv.fitBotInset - 30 - T);
        var cx = L + W / 2, cy = T + H / 2;
        var px = [], py = [];
        for (var i = 0; i < n; i++) {                 // seed on a ring (deterministic)
            var a = -Math.PI / 2 + i * 2 * Math.PI / n, R = Math.min(W, H) / 2.5;
            px.push(cx + R * Math.cos(a)); py.push(cy + R * Math.sin(a));
        }
        // Edges = unique transition from→to pairs (self-loops contribute nothing).
        var names = [];
        for (var s = 0; s < n; s++) names.push(nodeModel.get(s).name);
        var E = GraphCommon.uniqueEdgePairs(names, transList);
        var area = W * H, k = 0.9 * Math.sqrt(area / Math.max(1, n)), iters = 300;
        for (var it = 0; it < iters; it++) {
            var dx = new Array(n).fill(0), dy = new Array(n).fill(0);
            for (var u = 0; u < n; u++)               // repulsion (all pairs)
                for (var v = u + 1; v < n; v++) {
                    var ex = px[u] - px[v], ey = py[u] - py[v];
                    var d = Math.max(0.01, Math.hypot(ex, ey)), f = k * k / d;
                    var ux = ex / d * f, uy = ey / d * f;
                    dx[u] += ux; dy[u] += uy; dx[v] -= ux; dy[v] -= uy;
                }
            for (var e = 0; e < E.length; e++) {      // attraction (edges)
                var a1 = E[e][0], b1 = E[e][1];
                var ax = px[a1] - px[b1], ay = py[a1] - py[b1];
                var dd = Math.max(0.01, Math.hypot(ax, ay)), fa = dd * dd / k;
                var vx = ax / dd * fa, vy = ay / dd * fa;
                dx[a1] -= vx; dy[a1] -= vy; dx[b1] += vx; dy[b1] += vy;
            }
            var temp = Math.max(W, H) * 0.08 * (1 - it / iters);  // cooling
            for (var w = 0; w < n; w++) {
                var dl = Math.max(0.01, Math.hypot(dx[w], dy[w]));
                px[w] += dx[w] / dl * Math.min(dl, temp);
                py[w] += dy[w] / dl * Math.min(dl, temp);
                px[w] = Math.max(L, Math.min(L + W, px[w]));
                py[w] = Math.max(T, Math.min(T + H, py[w]));
            }
        }
        for (var m = 0; m < n; m++) {
            nodeModel.setProperty(m, "x", Math.round(px[m]));
            nodeModel.setProperty(m, "y", Math.round(py[m]));
            nodeModel.setProperty(m, "pinned", true);
        }
        rev++;
        refreshPosCache();
    }

    // Apply (and remember) a named layout, then frame it. "freestyle" leaves the
    // current hand-placed positions untouched.
    function applyLayout2d(kind) {
        layout2d = kind;
        if (kind === "grid") layoutToRegion();
        else if (kind === "circular") layoutCircular();
        else if (kind === "force") layoutForce();
        else if (kind === "custom") applyCustom2d();   // recall the saved arrangement
        Qt.callLater(fitView);
        changed();
    }

    // Snapshot the current node positions as the "Custom" layout, and select it.
    function saveCustomLayout2d() {
        var m = ({});
        for (var i = 0; i < nodeModel.count; i++) {
            var e = nodeModel.get(i);
            m[e.name] = { x: e.x, y: e.y };
        }
        customLayout2d = m;
        layout2d = "custom";
        changed();
    }
    // Restore the saved "Custom" positions (states without a saved entry stay put).
    function applyCustom2d() {
        var m = customLayout2d, any = false;
        for (var i = 0; i < nodeModel.count; i++) {
            var e = nodeModel.get(i), p = m[e.name];
            if (p) {
                nodeModel.setProperty(i, "x", p.x);
                nodeModel.setProperty(i, "y", p.y);
                nodeModel.setProperty(i, "pinned", true);
                any = true;
            }
        }
        if (any) { rev++; refreshPosCache(); }
    }

    function relayoutAll() {
        edgeBend = ({});    // drop per-edge curvature overrides
        edgeSelf = ({});    // and self-loop placement overrides
        edgeAnchor = ({});  // and endpoint-anchor overrides
        selectedKey = "";
        applyLayout2d(layout2d === "custom" ? "grid" : layout2d);  // rerun the chosen layout
        edges.requestPaint();
    }

    function rebuildNodes() {
        if (!ctl) return;
        var states = ctl.states;
        var prev = {};
        for (var i = 0; i < nodeModel.count; i++) {
            var e = nodeModel.get(i);
            prev[e.name] = { x: e.x, y: e.y, pinned: e.pinned };
        }
        nodeModel.clear();
        for (var j = 0; j < states.length; j++) {
            var nm = states[j];
            if (prev[nm] !== undefined)
                nodeModel.append({ name: nm, x: prev[nm].x, y: prev[nm].y, pinned: prev[nm].pinned });
            else
                nodeModel.append({ name: nm, x: 0, y: 0, pinned: false });
        }
        relayout();
        refreshPosCache();   // rebuild the position map once, after the bulk append
        edges.requestPaint();
    }

    // Serialize the view/layout state (node positions + per-edge overrides +
    // style + colors) for saving to file.
    function exportState() {
        var nodes = [];
        for (var i = 0; i < nodeModel.count; i++) {
            var e = nodeModel.get(i);
            nodes.push({ name: e.name, x: e.x, y: e.y, pinned: e.pinned });
        }
        return {
            nodes: nodes,
            edgeBend: edgeBend, edgeSelf: edgeSelf, edgeAnchor: edgeAnchor,
            startAngle: startAngle, actionAngle: actionAngle,
            stateAbbrev: stateAbbrev, symbolAbbrev: symbolAbbrev, edgeAbbrev: edgeAbbrev,
            stateColors: stateColors, stateSizes: stateSizes, allStateScale: allStateScale,
            edgeStyle: edgeStyle, layout2d: layout2d, customLayout2d: customLayout2d, curvature: curvature, edgeWidthScale: edgeWidthScale,
            tokenStyle: tokenStyle, tokenScale: tokenScale,
            showGrid: showGrid, showActions: showActions, showNodeLabels: showNodeLabels, showEdgeLabels: showEdgeLabels,
            initialColor: "" + initialColor, acceptColor: "" + acceptColor,
            currentColor: "" + currentColor, tokenColor: "" + tokenColor,
            nodeColor: nodeColorOverride.a > 0 ? "" + nodeColorOverride : "",
            edgeColorOv: edgeColorOverride.a > 0 ? "" + edgeColorOverride : "",
            labelColor: labelColorOverride.a > 0 ? "" + labelColorOverride : "",
            stateLabelColors: stateLabelColors,
            stateLabelOffsets: (function () { var m = {}; for (var k in stateLabelOffsets) { var p = stateLabelOffsets[k]; m[k] = [p.x, p.y]; } return m; })(),
            edgeLabelColors: edgeLabelColors,
            edgeLabelOffsets: (function () { var m = {}; for (var k in edgeLabelOffsets) { var p = edgeLabelOffsets[k]; m[k] = [p.x, p.y]; } return m; })()
        };
    }

    // Apply a previously-saved view/layout state. Call after the definition has
    // been (re)built so the nodes exist.
    function importState(s) {
        if (!s) return;
        if (s.edgeStyle !== undefined) edgeStyle = s.edgeStyle;
        if (s.layout2d !== undefined) layout2d = (s.layout2d === "freestyle" ? "custom" : s.layout2d);
        if (s.customLayout2d !== undefined) customLayout2d = s.customLayout2d;
        if (s.curvature !== undefined) curvature = s.curvature;
        if (s.edgeWidthScale !== undefined) edgeWidthScale = s.edgeWidthScale;
        if (s.tokenStyle !== undefined) tokenStyle = s.tokenStyle;
        if (s.tokenScale !== undefined) tokenScale = s.tokenScale;
        if (s.showGrid !== undefined) showGrid = s.showGrid;
        if (s.showActions !== undefined) showActions = s.showActions;
        if (s.showNodeLabels !== undefined) showNodeLabels = s.showNodeLabels;
        if (s.showEdgeLabels !== undefined) showEdgeLabels = s.showEdgeLabels;
        if (s.initialColor) initialColor = s.initialColor;
        if (s.acceptColor) acceptColor = s.acceptColor;
        if (s.currentColor) currentColor = s.currentColor;
        if (s.tokenColor) tokenColor = s.tokenColor;
        if (s.nodeColor !== undefined) nodeColorOverride = s.nodeColor ? s.nodeColor : "transparent";
        if (s.edgeColorOv !== undefined) edgeColorOverride = s.edgeColorOv ? s.edgeColorOv : "transparent";
        if (s.labelColor !== undefined) labelColorOverride = s.labelColor ? s.labelColor : "transparent";
        edgeBend = s.edgeBend || ({});
        edgeSelf = s.edgeSelf || ({});
        edgeAnchor = s.edgeAnchor || ({});
        startAngle = s.startAngle || ({});
        actionAngle = s.actionAngle || ({});
        stateAbbrev = s.stateAbbrev || ({});
        symbolAbbrev = s.symbolAbbrev || ({});
        edgeAbbrev = s.edgeAbbrev || ({});
        stateColors = s.stateColors || ({});
        stateSizes = s.stateSizes || ({});
        stateLabelColors = s.stateLabelColors || ({});
        edgeLabelColors = s.edgeLabelColors || ({});
        if (s.stateLabelOffsets !== undefined) { var slo = {}; for (var slk in s.stateLabelOffsets) { var sla = s.stateLabelOffsets[slk]; slo[slk] = Qt.point(sla[0], sla[1]); } stateLabelOffsets = slo; }
        else stateLabelOffsets = ({});
        if (s.edgeLabelOffsets !== undefined) { var elo = {}; for (var elk in s.edgeLabelOffsets) { var ela = s.edgeLabelOffsets[elk]; elo[elk] = Qt.point(ela[0], ela[1]); } edgeLabelOffsets = elo; }
        else edgeLabelOffsets = ({});
        if (s.allStateScale !== undefined) allStateScale = s.allStateScale;
        if (s.nodes) {
            for (var i = 0; i < s.nodes.length; i++) {
                var n = s.nodes[i];
                for (var j = 0; j < nodeModel.count; j++) {
                    if (nodeModel.get(j).name === n.name) {
                        nodeModel.setProperty(j, "x", n.x);
                        nodeModel.setProperty(j, "y", n.y);
                        nodeModel.setProperty(j, "pinned", n.pinned === undefined ? true : n.pinned);
                        break;
                    }
                }
            }
        }
        rev++;
        edges.requestPaint();
        // Node positions are now final. Recreate the edge Shapes (so CurveRenderer
        // builds their geometry cleanly instead of leaving them blank) and frame
        // the loaded diagram.
        relink();
        Qt.callLater(fitView);
    }

    // Tight bounding box (in content coords) of everything drawn: node discs,
    // edge control points (bends), self-loops and the initial stub — negative
    // coordinates included. The edge canvas is sized AND positioned to this box
    // (so a bend dragged far out, even above the top, is never clipped), and
    // fitView() fits to it (so the reset button frames the real diagram, bends
    // and all). Depends on rev so it recomputes when the layout or any edge
    // override changes. Falls back to the viewport when nothing is drawn.
    function sceneBounds() {
        gv.rev;  // dependency: recompute on layout / override change
        var minX = Infinity, minY = Infinity, maxX = -Infinity, maxY = -Infinity;
        function ext(x, y) {
            if (x < minX) minX = x;
            if (x > maxX) maxX = x;
            if (y < minY) minY = y;
            if (y > maxY) maxY = y;
        }
        if (gv.ctl) {
            var trans = gv.transList;
            for (var k = 0; k < trans.length; k++) {
                var t = trans[k];
                var p = posOf(t.from), q = posOf(t.to);
                if (p.x < -900 || q.x < -900) continue;
                if (t.from === t.to) {
                    var sp = selfParams(t), sg = selfGeom(p, sp.a, sp.r, nodeRadius(t.from));
                    ext(sg.sx, sg.sy); ext(sg.ex, sg.ey);
                    ext(sg.csx, sg.csy); ext(sg.cex, sg.cey); ext(sg.lx, sg.ly);
                } else {
                    var g = edgeGeom(t);
                    ext(g.sx, g.sy); ext(g.mx, g.my); ext(g.ex, g.ey);
                }
            }
            var ip = posOf(gv.ctl.initialState);
            if (ip.x > -900) ext(ip.x, ip.y);
        }
        for (var i = 0; i < nodeModel.count; i++) {
            var e = nodeModel.get(i), r = nr + 10;
            ext(e.x - r, e.y - r); ext(e.x + r, e.y + r);
        }
        if (minX === Infinity)  // nothing drawn yet — fall back to the viewport
            return Qt.rect(0, 0, Math.max(1, gv.width), Math.max(1, gv.height));
        var pad = 28;  // arrowheads, stroke width, stub overshoot — tight bounds (fitView uses this)
        return Qt.rect(minX - pad, minY - pad, (maxX - minX) + 2 * pad, (maxY - minY) + 2 * pad);
    }

    function posOf(name) {
        var p = posCache[name];
        return p !== undefined ? p : offscreenPos;
    }

    // Geometry of a non-self edge: trimmed endpoints on each circle (honouring any
    // per-endpoint anchor override), plus a quadratic control point bent off the
    // chord by bendFor(t).
    function edgeGeom(t) {
        var p = posOf(t.from), q = posOf(t.to);
        var ov = edgeAnchor[edgeKey(t)] || {};
        var dx = q.x - p.x, dy = q.y - p.y, len = Math.hypot(dx, dy);
        if (len < 1) len = 1;
        var ux = dx / len, uy = dy / len;
        var rs = nodeRadius(t.from), rt = nodeRadius(t.to);   // per-state radii (trim to each rim)
        var sx, sy, ex, ey;
        if (ov.fa !== undefined) { sx = p.x + rs * Math.cos(ov.fa); sy = p.y + rs * Math.sin(ov.fa); }
        else { sx = p.x + ux * rs; sy = p.y + uy * rs; }
        if (ov.ta !== undefined) { ex = q.x + rt * Math.cos(ov.ta); ey = q.y + rt * Math.sin(ov.ta); }
        else { ex = q.x - ux * rt; ey = q.y - uy * rt; }
        var edx = ex - sx, edy = ey - sy, el = Math.hypot(edx, edy); if (el < 1) el = 1;
        var px = -edy / el, py = edx / el;
        var bend = bendFor(t);
        var mx = (sx + ex) / 2 + px * bend, my = (sy + ey) / 2 + py * bend;
        return { sx: sx, sy: sy, ex: ex, ey: ey, mx: mx, my: my };
    }

    function labelPos(t) {
        if (t.from === t.to) {
            var p = posOf(t.from), sp = selfParams(t), sg = selfGeom(p, sp.a, sp.r, nodeRadius(t.from));
            return Qt.point(sg.lx, sg.ly);
        }
        var g = edgeGeom(t);
        return Qt.point(0.25 * g.sx + 0.5 * g.mx + 0.25 * g.ex,
                        0.25 * g.sy + 0.5 * g.my + 0.25 * g.ey);
    }

    // De-overlapped label positions: start from labelPos() and push overlapping
    // boxes apart so crowded labels (e.g. many edges into one node) stay legible.
    // User-dragged labels (edgeBend/edgeSelf override) are anchored and only push
    // others. Recomputed on every layout change via rev.
    property var labelAdj: labelLayout()
    function labelLayout() {
        gv.rev;  // dependency
        var res = ({});
        if (!ctl) return res;
        var trans = gv.transList, items = [];
        for (var k = 0; k < trans.length; k++) {
            var t = trans[k];
            if (!isPrimaryEdge(t)) continue;   // one de-overlapped label per merged edge
            var p = posOf(t.from), q = posOf(t.to);
            if (p.x < -900 || q.x < -900) continue;
            var key = edgeKey(t), lp = labelPos(t);
            var w = Math.min(("" + groupLabel(t)).length, 22) * 7 + 14;   // approx chip width (joined label, capped ~160px like the pill)
            items.push({ key: key, x: lp.x, y: lp.y, w: w, h: 18,
                           fixed: edgeBend[key] !== undefined || edgeSelf[key] !== undefined });
        }
        for (var iter = 0; iter < 24; iter++) {
            var any = false;
            for (var i = 0; i < items.length; i++) {
                for (var j = i + 1; j < items.length; j++) {
                    var a = items[i], b = items[j];
                    var dx = b.x - a.x, dy = b.y - a.y;
                    var ox = (a.w + b.w) / 2 + 4 - Math.abs(dx);   // overlap incl. 4px gap
                    var oy = (a.h + b.h) / 2 + 3 - Math.abs(dy);
                    if (ox <= 0 || oy <= 0) continue;              // not overlapping
                    any = true;
                    if (oy <= ox) {                                // separate along the smaller axis
                        var sy = (dy >= 0 ? 1 : -1) * (oy / 2 + 0.3);
                        if (a.fixed && b.fixed) continue;
                        if (!a.fixed && !b.fixed) { a.y -= sy; b.y += sy; }
                        else if (!a.fixed) a.y -= 2 * sy;
                        else if (!b.fixed) b.y += 2 * sy;
                    } else {
                        var sx = (dx >= 0 ? 1 : -1) * (ox / 2 + 0.3);
                        if (a.fixed && b.fixed) continue;
                        if (!a.fixed && !b.fixed) { a.x -= sx; b.x += sx; }
                        else if (!a.fixed) a.x -= 2 * sx;
                        else if (!b.fixed) b.x += 2 * sx;
                    }
                }
            }
            if (!any) break;
        }
        for (var m = 0; m < items.length; m++) res[items[m].key] = Qt.point(items[m].x, items[m].y);
        return res;
    }
    // Where a transition's label is actually drawn (de-overlapped, else base),
    // plus any per-edge label offset set from the Selection pane.
    function labelDisplayPos(t) {
        var k = edgeKey(t);
        var a = labelAdj[k];
        var base = a !== undefined ? a : labelPos(t);
        var o = edgeLabelOffsets[k];
        return o !== undefined ? Qt.point(base.x + o.x, base.y + o.y) : base;
    }

    function isHot(t) {
        return !!firedKeys[edgeKey(t)];
    }

    // Draw the moving token at (x,y) travelling in unit-ish direction (dx,dy),
    // in the selected style.
    function drawToken(ctx, x, y, dx, dy) {
        var l = Math.hypot(dx, dy); if (l < 0.001) l = 1;
        var ux = dx / l, uy = dy / l;
        var col = tokenColor;
        var s = tokenScale;                 // size multiplier (from the Token-size slider)
        // Neon: a real soft bloom around the token via the Canvas shadow (cheap —
        // one small item repainting). Reset after so nothing else inherits it.
        if (glow) { ctx.shadowColor = col; ctx.shadowBlur = 18 * Math.max(0.6, glowStrength * 2); }
        if (tokenStyle === "ring") {
            ctx.strokeStyle = col; ctx.lineWidth = 3 * s;
            ctx.beginPath(); ctx.arc(x, y, 7 * s, 0, 2 * Math.PI); ctx.stroke();
        } else if (tokenStyle === "chevron") {
            var px = -uy, py = ux, a = 9 * s, w = 7 * s;
            ctx.fillStyle = col;
            ctx.beginPath();
            ctx.moveTo(x + ux * a, y + uy * a);
            ctx.lineTo(x - ux * a + px * w, y - uy * a + py * w);
            ctx.lineTo(x - ux * a - px * w, y - uy * a - py * w);
            ctx.closePath(); ctx.fill();
        } else if (tokenStyle === "comet") {
            for (var i = 3; i >= 1; i--) {      // fading tail behind the head
                ctx.globalAlpha = 0.18 * i;
                ctx.fillStyle = col;
                ctx.beginPath(); ctx.arc(x - ux * 7 * s * i, y - uy * 7 * s * i, (5 - i) * s, 0, 2 * Math.PI); ctx.fill();
            }
            ctx.globalAlpha = 1;
            ctx.fillStyle = col;
            ctx.beginPath(); ctx.arc(x, y, 6 * s, 0, 2 * Math.PI); ctx.fill();
        } else {  // dot
            ctx.fillStyle = col;
            ctx.beginPath(); ctx.arc(x, y, 6 * s, 0, 2 * Math.PI); ctx.fill();
            ctx.strokeStyle = "#ffffff"; ctx.lineWidth = 2 * s;
            ctx.beginPath(); ctx.arc(x, y, 6 * s, 0, 2 * Math.PI); ctx.stroke();
        }
        if (glow) ctx.shadowBlur = 0;   // clear so the glow doesn't bleed into later draws
    }

    // Position + heading (degrees) of the travelling token on the hot edge at
    // the current tokenT, or null when nothing is firing. Drives the small
    // tokenLayer overlay so the big edge Canvas needn't repaint per frame.
    function tokenPos() {
        if (!ctl || tokenT >= 1 || !hotEdge) return null;
        var trans = transList, x, y, dx, dy;
        for (var k = 0; k < trans.length; k++) {
            var t = trans[k];
            if (t.from !== hotEdge.from || t.symbol !== hotEdge.symbol || t.to !== hotEdge.to) continue;
            t = repTransOf(t);   // merged edges draw one arrow — follow its (representative) geometry
            if (t.from === t.to) {
                var p = posOf(t.from), sp = selfParams(t), sg = selfGeom(p, sp.a, sp.r, nodeRadius(t.from));
                var ut = tokenT, uu = 1 - ut;
                var b0 = uu * uu * uu, b1 = 3 * uu * uu * ut, b2 = 3 * uu * ut * ut, b3 = ut * ut * ut;
                var e0 = 3 * uu * uu, e1 = 6 * uu * ut, e2 = 3 * ut * ut;
                x = b0 * sg.sx + b1 * sg.csx + b2 * sg.cex + b3 * sg.ex;
                y = b0 * sg.sy + b1 * sg.csy + b2 * sg.cey + b3 * sg.ey;
                dx = e0 * (sg.csx - sg.sx) + e1 * (sg.cex - sg.csx) + e2 * (sg.ex - sg.cex);
                dy = e0 * (sg.csy - sg.sy) + e1 * (sg.cey - sg.csy) + e2 * (sg.ey - sg.cey);
            } else {
                var g = edgeGeom(t), qt = tokenT, qu = 1 - qt;
                x = qu * qu * g.sx + 2 * qu * qt * g.mx + qt * qt * g.ex;
                y = qu * qu * g.sy + 2 * qu * qt * g.my + qt * qt * g.ey;
                dx = 2 * qu * (g.mx - g.sx) + 2 * qt * (g.ex - g.mx);
                dy = 2 * qu * (g.my - g.sy) + 2 * qt * (g.ey - g.my);
            }
            return { x: x, y: y, ang: Math.atan2(dy, dx) * 180 / Math.PI };
        }
        return null;
    }

    function arrowHead(ctx, ex, ey, dirx, diry) {
        var l = Math.hypot(dirx, diry); if (l < 0.001) return;
        dirx /= l; diry /= l;
        var ah = 11, aw = 6;
        var bx = ex - dirx * ah, by = ey - diry * ah;
        var nx = -diry, ny = dirx;
        ctx.beginPath();
        ctx.moveTo(ex, ey);
        ctx.lineTo(bx + nx * aw, by + ny * aw);
        ctx.lineTo(bx - nx * aw, by - ny * aw);
        ctx.closePath();
        ctx.fill();
    }

    // Build a standalone SVG of the diagram's current geometry (same edge/node
    // layout as on screen; static — no run-state highlight). Returns the SVG text.
    // The builder lives in SvgExport.js; it reads this view and its node model.
    function exportSvg() { return SvgExport.buildSvg(gv, nodeModel); }

    // Zoomable content layer: everything drawn/positioned in diagram coordinates
    // lives here, scaled by gv.zoom around the centre.
    Item {
        id: content
        width: gv.width; height: gv.height
        x: gv.panX
        y: gv.panY
        transform: Scale { origin.x: gv.width / 2; origin.y: gv.height / 2; xScale: gv.zoom; yScale: gv.zoom }

        // Drag empty space to pan; tap empty space to deselect the current edge.
        // Pointer handlers so node/label/handle MouseAreas keep priority on their areas.
        // Tapping empty space also pulls keyboard focus off any Build/Run-word text
        // box (onto the view), so the single-key transport shortcuts (Space / arrows
        // / Home) fire instead of typing into the field.
        TapHandler { onTapped: { gv.selectedKey = ""; gv.selectedState = ""; gv.forceActiveFocus() } }
        DragHandler {
            target: null
            // Never steal the grab from a MouseArea that already has it (node, label
            // or endpoint-handle drag). Only pan when the press landed on empty space.
            grabPermissions: PointerHandler.ApprovesTakeOverByHandlersOfSameType
                             | PointerHandler.ApprovesTakeOverByHandlersOfDifferentType
                             | PointerHandler.ApprovesTakeOverByItems
                             | PointerHandler.ApprovesCancellation
            onActiveChanged: {
                if (active) {
                    gv.fitMode = false;   // panning is a manual view change; stop auto-fit on resize
                    gv._panSX = centroid.scenePosition.x; gv._panSY = centroid.scenePosition.y;
                    gv._pan0X = gv.panX; gv._pan0Y = gv.panY;
                }
            }
            onCentroidChanged: {
                if (!active) return;
                gv.panX = gv._pan0X + (centroid.scenePosition.x - gv._panSX);
                gv.panY = gv._pan0Y + (centroid.scenePosition.y - gv._panSY);
            }
        }

        // Edge layer + initial-state stub (extracted into GraphEdges2D.qml). Kept id
        // `edges` so the many external `edges.requestPaint()` callers still resolve.
        GraphEdges2D { id: edges; gv: gv }

        // Moving run token (extracted into GraphToken2D.qml).
        GraphToken2D { id: tokenLayer; gv: gv }

        // Transition symbol labels (extracted into GraphEdgeLabels2D.qml).
        GraphEdgeLabels2D { gv: gv; content: content }

        // Draggable state nodes (extracted into GraphNodes2D.qml).
        GraphNodes2D { gv: gv; nodeModel: nodeModel; content: content }

        // Edge endpoint + initial-stub edit handles (extracted into GraphEdgeHandles2D.qml).
        GraphEdgeHandles2D { gv: gv; content: content; edges: edges }
    }  // end content

    // Fixed hover banner: viewport-anchored (does not scale/pan with the diagram)
    // at the top-centre, clear of the zoom controls and the run bar below. Shows
    // the hovered state / transition so the info never covers the controls.
    Rectangle {
        id: hoverBanner
        visible: gv.hoverInfo.length > 0   // kept even when overlays are hidden
        z: 75                                  // above the panes, so it's never hidden
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 12 + gv.paneH + 8   // the line below the top row of panes
        height: 30
        width: Math.min(gv.width - 24, bannerRow.implicitWidth + 28)
        radius: 6
        color: gv.labelBg
        border.color: gv.labelBorder
        Row {
            id: bannerRow
            anchors.centerIn: parent
            spacing: 8
            Text {
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, gv.width * 0.4)
                text: gv.hoverInfo
                elide: Text.ElideRight
                color: gv.labelText
                font.pixelSize: 12; font.bold: true
            }
            Row {  // entry action — same icon as on the diagram
                visible: gv.hoverEntry.length > 0
                anchors.verticalCenter: parent.verticalCenter
                spacing: 3
                ActionGlyph { isExit: false; color: gv.labelText; anchors.verticalCenter: parent.verticalCenter }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, gv.width * 0.3)
                    text: gv.hoverEntry
                    elide: Text.ElideRight
                    color: gv.labelText
                    font.pixelSize: 12; font.bold: true
                }
            }
            Row {  // exit action — same icon as on the diagram
                visible: gv.hoverExit.length > 0
                anchors.verticalCenter: parent.verticalCenter
                spacing: 3
                ActionGlyph { isExit: true; color: gv.labelText; anchors.verticalCenter: parent.verticalCenter }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(implicitWidth, gv.width * 0.3)
                    text: gv.hoverExit
                    elide: Text.ElideRight
                    color: gv.labelText
                    font.pixelSize: 12; font.bold: true
                }
            }
        }
    }

    // On-canvas overlay controls (info · tools · style · selection · run ·
    // steps · trace · log) — all the visual + run/playback controls, mirroring
    // graph_algo's canvas overlays. `gv` back-reference wires them to this view;
    // it fills the view and sits above the diagram (below the hover banner).
    Overlay2D { z: 60; gv: gv }

    // Ctrl + mouse wheel zooms the diagram.
    WheelHandler {
        acceptedModifiers: Qt.ControlModifier
        onWheel: function(e) { gv.zoomBy(e.angleDelta.y > 0 ? 1.1 : 1 / 1.1); }
    }

    Connections {
        target: gv.ctl
        function onDefinitionChanged() { gv.refreshTransList(); gv.refreshActionMaps(); gv.rebuildNodes(); gv.pruneAbbrev(); }
        function onRunChanged() {
            edges.requestPaint();
            // Outside a travelling step (reset/build/manual no-op) track the set directly.
            if (!tokenAnim.running) gv.visualActive = gv.ctl.activeStates;
        }
        function onStepped() {
            // Leave visualActive as the pre-step set so the source states stay lit
            // while the token travels; onFinished hands off to the new active set.
            tokenAnim.restart();
        }
    }
    // Re-fit the diagram to the canvas shortly after a resize so it never ends
    // up spilling past the panel border.
    Timer { id: refitTimer; interval: 150; onTriggered: gv.fitView() }
    // Re-centre unpinned nodes when the canvas resizes. This is an automatic
    // reflow, NOT a user edit, so suppress the changed() side effect (otherwise a
    // startup window/pane resize would flag the document "modified").
    property bool _reflow: false
    onWidthChanged: { _reflow = true; relayout(); _reflow = false; if (fitMode) refitTimer.restart(); ensureSizedRelink() }
    onHeightChanged: { _reflow = true; relayout(); _reflow = false; if (fitMode) refitTimer.restart(); ensureSizedRelink() }
    onFitModeChanged: if (!fitMode) refitTimer.stop()   // cancel a pending refit on manual zoom/pan
    onRevChanged: { refreshPosCache(); if (!_reflow) changed(); }   // layout / edge-override edits (not resize reflow)
    // When the view is (re)shown, rebuild the edge Shapes (CurveRenderer can leave
    // them blank if they were created while this view was hidden) and reframe.
    onVisibleChanged: if (visible) { relink(); Qt.callLater(fitView); }
    onEdgeStyleChanged: { rev++; edges.requestPaint(); }
    onCurvatureChanged: { rev++; edges.requestPaint(); }
    onEdgeWidthScaleChanged: changed()   // strokeWidth binds to it directly; just persist the edit
    onTokenStyleChanged: changed()
    onTokenScaleChanged: changed()
    onShowGridChanged: { gridLayer.requestPaint(); changed(); }
    // Grid colour/width are view preferences, not document data: repaint only — do
    // NOT mark the document modified, and they are left out of export/importState.
    onGridColorOverrideChanged: gridLayer.requestPaint()
    onGridWidthChanged: gridLayer.requestPaint()
    onShowNodeLabelsChanged: changed()
    onShowEdgeLabelsChanged: changed()
    onInitialColorChanged: { edges.requestPaint(); changed(); }
    onAcceptColorChanged: changed()
    onCurrentColorChanged: { edges.requestPaint(); changed(); }
    onTokenColorChanged: { edges.requestPaint(); changed(); }
    onEdgeColorChanged: edges.requestPaint()   // theme-driven, not part of the document
    onNodeColorOverrideChanged: { changed(); edges.requestPaint() }   // user overrides ARE part of the document
    onEdgeColorOverrideChanged: changed()
    onLabelColorOverrideChanged: changed()
    onAllStateScaleChanged: { rev++; edges.requestPaint() }           // global size: resize all states + re-trim edges
    Component.onCompleted: {
        refreshTransList(); rebuildNodes();
        if (ctl) visualActive = ctl.activeStates;
    }
}
