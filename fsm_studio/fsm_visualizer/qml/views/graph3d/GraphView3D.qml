pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick3D
import QtQuick3D.Helpers
import "../../js/GraphCommon.js" as GraphCommon
import "../../js/Geometry3D.js" as Geometry3D

// 3D rendering of the automaton (DFA or NFA), a drop-in for the canvas region.
// States are role-coloured spheres arranged by the selected layout (Cuboid /
// Ring / Global-sphere / Force-directed / Custom), transitions are tube +
// cone-arrowhead edges, and names/symbols are billboarded labels that face the
// camera. Orbit to rotate, wheel to zoom, Fit to reframe; states and edge handles
// are draggable and recolourable, and Global/Cuboid layouts can show a translucent
// enclosure. Shares the model (ctl) and the run word with the 2D view.
Item {
    id: root
    property var ctl
    // Equivalence-class tint overlay from the Steps panel (state name -> colour).
    // Mirror of the 2D view's property so the panel can assign to either; 3D node
    // tinting is a follow-up, so this is accepted but not yet drawn.
    property var classColors: ({})
    property string runWord: ""          // word to Run; shared with the 2D view
    signal runWordEdited(string w)       // emitted when the 3D field is edited
    signal runWordClearRequested()       // Clear button -> window clears the word as one undo step
    property bool canvasFull: false      // mirrors the window full-screen state
    signal fullScreenToggleRequested()   // Full screen button -> Main toggles the window
    property bool canUndo: false         // document undo/redo availability (from Main)
    property bool canRedo: false
    signal undoRequested()
    signal redoRequested()
    property bool use3D: true             // mirrors the window 2D/3D state (toggle on the overlay)
    signal view3DToggleRequested()        // flip 2D/3D (overlay button; wired to win.use3D by Main)
    property string docName: ""           // document label shown in the info pane
    property string hoverInfo: ""         // hovered state / transition (shown in the banner)
    property bool locked: false           // scene lock: prevents accidental node dragging
    signal lockToggleRequested()          // Lock button -> Main flips win.editLocked
    readonly property int paneH: 40       // uniform overlay pane height (matches 2D)
    property bool overlaysVisible: true   // show/hide ALL on-canvas overlays
    readonly property int btnH: 28        // uniform overlay button height
    property bool showGrid3d: true       // floor grid on/off
    property bool showAxes3d: true       // X/Y/Z reference axes on/off
    // X/Y/Z axis styling: per-axis colour + a shared thickness multiplier, and the
    // floor-grid spacing (the InfiniteGrid only supports spacing, not colour/width).
    property color axisColorX: "#ef4444"
    property color axisColorY: "#22c55e"
    property color axisColorZ: "#3b82f6"
    property real axisWidth: 0.2
    property real gridInterval3d: 50
    property bool showEdgeLabels3d: true // transition (symbol) labels on/off (off = faster at scale)
    property bool showNodeLabels3d: true // state-name labels on/off
    property bool showLegend3d: false    // state-colour legend pane on the canvas
    // Range for the per-axis position sliders (symmetric about the origin); grows
    // with the layout so a selected state can be moved anywhere it sensibly sits.
    readonly property real posRange: Math.max(400, layoutR * 2)
    // Tighter range for the label-offset sliders (labels sit close to their anchor).
    readonly property real labelRange: 150

    // Colours — bound from Main to the app Theme and the shared 2D legend colours
    // (initial/accept/current/token), so 3D follows light/dark and the user's
    // recolouring. Defaults mirror the standalone dark look.
    property color colInitial: "#15803d"
    property color colAccept:  "#0ea5e9"
    property color colCurrent: "#f59e0b"
    property color colToken:   "#67e8f9"
    property color colNode:    "#3b82f6"
    property color colEdge:    "#94a3b8"
    property color colBg:      "#0b1220"   // scene background
    property color colLabel:   "#e2e8f0"   // node/edge/trace text
    property color colMuted:   "#94a3b8"   // hint / inactive text
    property color colPaneBg:  "#e6111827" // run-strip background
    property color colPaneBorder: "#334155"
    // Neon: enables HDR bloom on the scene (bound from Theme.glow by the window).
    property bool glow: false

    // --- style options (user-customizable; persisted in the view3d block) ---
    property real nodeScale: 1.0                 // sphere size multiplier (0.5..2)
    property real edgeScale: 1.0                 // line/arrowhead thickness multiplier (0.5..2)
    property real arrowScale3d: 1.0              // arrowhead length multiplier (0.3..2)
    // Curve tessellation: each segment of a curved edge / self-loop is its own Model,
    // so drop the sample count on large graphs to keep the geometry (and draw calls)
    // in check. Straight edges always use a single segment regardless.
    readonly property int edgeSegs: (ctl && ctl.transitions && ctl.transitions.length > 50) ? 12 : 28
    property string edge3dStyle: "straight"      // "straight" | "curved"
    property string layout3d: "cuboid"           // "cuboid" | "ring" | "sphere" | "force" | "custom"
    property var customLayout3d: ({})            // saved arrangement: name -> [x,y,z] (recalled by "Custom")
    property real enclosureAlpha: 0.18           // "Enclosure α": sphere shell / cuboid wireframe opacity
    // Radius of the globe shell = the farthest state from the origin, so the shell
    // hugs whatever sphere arrangement is live (freshly laid out or restored).
    readonly property real globeShellR: {
        posRev;  // recompute when positions change
        var r = 0, ns = states;
        for (var i = 0; i < ns.length; i++) r = Math.max(r, posOf(ns[i]).length());
        return r;
    }
    // Half-extents (+margin) of the live lattice, for the Cuboid wireframe box.
    readonly property vector3d boxHalf: {
        posRev;
        var hx = 0, hy = 0, hz = 0, ns = states;
        for (var i = 0; i < ns.length; i++) {
            var p = posOf(ns[i]);
            hx = Math.max(hx, Math.abs(p.x)); hy = Math.max(hy, Math.abs(p.y)); hz = Math.max(hz, Math.abs(p.z));
        }
        var m = nodeR + 6;
        return Qt.vector3d(hx + m, hy + m, hz + m);
    }
    property real curvature3d: 0.25              // bow amount (0..1) when curved
    property string tokenStyle3d: "dot"          // "dot" | "ring" | "comet" | "chevron"
    property real tokenScale3d: 1.0              // token size multiplier (0.5..2)
    property color nodeColorOverride: "transparent"   // a==0 => use the Theme-bound colNode
    readonly property color colNodeEff: nodeColorOverride.a > 0 ? nodeColorOverride : colNode
    property color edgeColorOverride: "transparent"   // a==0 => use the Theme-bound colEdge
    readonly property color colEdgeEff: edgeColorOverride.a > 0 ? edgeColorOverride : colEdge
    property int nodeLabelSize: 24                     // state-name label font size
    // Transition (symbol) label options.
    property int edgeLabelSize: 18                     // font size
    property real labelAlong: 0.5                      // position along the edge (0=source .. 1=target)
    property color edgeLabelColorOverride: "transparent"
    readonly property color colLabelEff: edgeLabelColorOverride.a > 0 ? edgeLabelColorOverride : colLabel
    property var stateColors: ({})               // per-state colour overrides: name -> color string
    property var stateSizes: ({})                // per-state size multiplier (0.5..2); mirrors the 2D view
    // Per-state size factor (1 = default); the effective sphere scale multiplies this by nodeScale.
    function nodeSizeFactor(name) { var s = stateSizes[name]; return (s !== undefined) ? s : 1; }
    property var stateLabelColors: ({})          // per-state label colour: name -> color string
    property var stateLabelOffsets: ({})         // per-state label offset: name -> vector3d (added to the default above-node spot)
    // Effective state-label colour/offset for the renderer (override else theme default / zero).
    function stateLabelColor(name) { var c = stateLabelColors[name]; return (c !== undefined) ? c : colLabel; }
    function stateLabelOffset(name) { var o = stateLabelOffsets[name]; return (o !== undefined) ? o : Qt.vector3d(0, 0, 0); }
    // Display aliases (UI-only). Canonical maps live on the 2D GraphView and are
    // bound in by the window, so both views share one source of truth; the 3D view
    // only reads them to label nodes/edges and the legend.
    property var stateAbbrev: ({})
    property var symbolAbbrev: ({})
    property var edgeAbbrev: ({})
    // Transducer output overlay (opt-in; mirrors the 2D view). "moore" labels a
    // state "name / out"; "mealy" labels an edge "symbol / out". Driven from the
    // view-model by the window, same source of truth as the 2D overlay.
    property string transducerOverlay: ""     // "" | "moore" | "mealy"
    property var transducerStateOut: ({})     // state name -> output
    property var transducerEdgeOut: ({})      // "from\u001fsymbol" -> output
    function stateLabel(name) {
        var a = stateAbbrev[name]; var base = (a && a.length) ? a : name;
        if (transducerOverlay === "moore") {
            var o = transducerStateOut[name];
            if (o && o.length) return base + " / " + o;
        }
        return base;
    }
    function symbolLabel(sym)  { var a = symbolAbbrev[sym]; return (a && a.length) ? a : sym; }
    // Per-edge alias wins, else the symbol's alias, else the raw symbol. With the
    // Mealy overlay on, the transition's output is appended as "symbol / out".
    function edgeLabel(t) {
        var a = edgeAbbrev[edgeKey(t)]; var base = (a && a.length) ? a : symbolLabel(t.symbol);
        if (transducerOverlay === "mealy") {
            var o = transducerEdgeOut[t.from + "\u001f" + t.symbol];
            if (o && o.length) return base + " / " + o;
        }
        return base;
    }
    // Transition legend rows: alias + decoded "from —symbol→ to".
    function edgeAbbrevList() { return GraphCommon.edgeAbbrevRows(edgeAbbrev); }
    function abbrevList(map) { return GraphCommon.abbrevRows(map); }
    property var graph2d                          // the 2D view (owns the canonical display aliases)
    signal colorEditRequested(string role)       // swatch double-clicked -> Main opens the colour dialog
    // Shared accents (initial/accept/current/token) live on the 2D view; ask Main
    // to apply them there so both views stay in sync.
    signal accentColorRequested(string role, color c)

    // Paint-bucket workflow, mirroring the 2D legend. `workingColor` is bound from
    // the 2D view (shared paint colour); single-clicking a swatch paints it onto
    // that role, double-clicking opens the picker (which updates the shared colour).
    property color workingColor: "#f59e0b"
    readonly property var colorDefaults3D: ({
                                                "initial": "#15803d", "accept": "#15803d", "current": "#f59e0b", "token": "#f59e0b",
                                                "node3d": "transparent", "edge3d": "transparent", "elabel": "transparent",
                                                "axisx3d": "#ef4444", "axisy3d": "#22c55e", "axisz3d": "#3b82f6"
                                            })
    // Apply a colour to one Colours-pane role (accents go up to the 2D view).
    function applyColor3D(role, c) {
        if (role === "node3d")       nodeColorOverride = c;
        else if (role === "edge3d")  edgeColorOverride = c;
        else if (role === "elabel")  edgeLabelColorOverride = c;
        else if (role === "axisx3d") axisColorX = c;
        else if (role === "axisy3d") axisColorY = c;
        else if (role === "axisz3d") axisColorZ = c;
        else                         accentColorRequested(role, c);   // initial/accept/current/token
    }
    function paintRole3D(role) { applyColor3D(role, workingColor); }   // single-click
    function resetColors3D() {
        for (var r in colorDefaults3D) applyColor3D(r, colorDefaults3D[r]);
        stateColors = ({});   // drop per-state overrides (coloured via the Selection control)
        edgeColors = ({});    // drop per-edge overrides
        posRev++;             // refresh the colour bindings
    }
    // Current colour shown by a role's swatch, used to seed the picker (symmetric
    // with the 2D view's colorForRole).
    function colorForRole3D(role) {
        return role === "initial" ? colInitial
                                  : role === "accept"  ? colAccept
                                                       : role === "current" ? colCurrent
                                                                            : role === "token"   ? colToken
                                                                                                 : role === "state"   ? selectedBaseColor()
                                                                                                                      : role === "edgesel" ? selectedEdgeBaseColor()
                                                                                                                                           : role === "statelabel" ? selectedStateLabelColor()
                                                                                                                                                                   : role === "edgelabel"  ? selectedEdgeLabelColor()
                                                                                                                                           : role === "elabel"  ? colLabelEff
                                                                                                                                                                : role === "edge3d"  ? colEdgeEff
                                                                                                                                                                                     : role === "axisx3d" ? axisColorX
                                                                                                                                                                                                          : role === "axisy3d" ? axisColorY
                                                                                                                                                                                                                               : role === "axisz3d" ? axisColorZ
                                                                                                                                                                                     :                      colNodeEff;
    }

    // Per-state colour: set/clear the override for the currently selected state.
    function applySelectedColor(c) {
        if (selected === "") return;
        var m = {}; for (var k in stateColors) m[k] = stateColors[k];
        m[selected] = "" + c; stateColors = m;
    }
    function clearSelectedColor() {
        if (selected === "" || stateColors[selected] === undefined) return;
        var m = {}; for (var k in stateColors) if (k !== selected) m[k] = stateColors[k];
        stateColors = m;
    }
    // Full reset for the selected state: clear its colour override AND its dragged
    // position (so it returns to the computed layout). Used by the Selection pane's
    // Reset button.
    function resetSelectedState3D() {
        if (selected === "") return;
        var mc = {}; for (var k in stateColors) if (k !== selected) mc[k] = stateColors[k];
        stateColors = mc;
        var ms = {}; for (var si in stateSizes) if (si !== selected) ms[si] = stateSizes[si];
        stateSizes = ms;
        var mp = {}; for (var j in posOverride) if (j !== selected) mp[j] = posOverride[j];
        posOverride = mp;
        posRev++;
    }
    // Starting colour for the dialog when recolouring the selected state.
    function selectedBaseColor() {
        return (selected !== "" && stateColors[selected] !== undefined) ? stateColors[selected] : colNodeEff;
    }

    // Per-state size for the currently selected state (mirrors the 2D Selection pane).
    function selectedStateSize() {
        return (selected !== "" && stateSizes[selected] !== undefined) ? stateSizes[selected] : 1;
    }
    function setSelectedStateSize(v) {
        if (selected === "") return;
        var m = {}; for (var k in stateSizes) m[k] = stateSizes[k];
        m[selected] = v; stateSizes = m; posRev++;
    }

    // --- selected state's LABEL: colour + 3D offset from its default above-node spot ---
    function selectedStateLabelColor() {
        return (selected !== "" && stateLabelColors[selected] !== undefined) ? stateLabelColors[selected] : colLabel;
    }
    function applySelectedStateLabelColor(c) {
        if (selected === "") return;
        var m = {}; for (var k in stateLabelColors) m[k] = stateLabelColors[k];
        m[selected] = "" + c; stateLabelColors = m; posRev++;
    }
    function selectedStateLabelOffset() {
        return selected !== "" ? stateLabelOffset(selected) : Qt.vector3d(0, 0, 0);
    }
    function setSelectedStateLabelAxis(axis, v) {
        if (selected === "") return;
        var cur = selectedStateLabelOffset();
        var np = Qt.vector3d(axis === "x" ? v : cur.x, axis === "y" ? v : cur.y, axis === "z" ? v : cur.z);
        var m = {}; for (var k in stateLabelOffsets) m[k] = stateLabelOffsets[k];
        m[selected] = np; stateLabelOffsets = m; posRev++;
    }
    function resetSelectedStateLabel() {
        if (selected === "") return;
        var mc = {}; for (var k in stateLabelColors) if (k !== selected) mc[k] = stateLabelColors[k];
        stateLabelColors = mc;
        var mo = {}; for (var j in stateLabelOffsets) if (j !== selected) mo[j] = stateLabelOffsets[j];
        stateLabelOffsets = mo; posRev++;
    }

    readonly property var states: ctl ? ctl.states : []
    readonly property int nodeR: 16                               // base sphere radius (compact default; Size slider scales it)
    readonly property real nr: nodeR * nodeScale                  // effective radius (size slider)
    readonly property real layoutR: 120 + 22 * Math.max(1, states.length)

    // Static local ring (XZ plane) for the "ring" token style; placed under the
    // token Node so it inherits the travel-direction rotation.
    readonly property var tokenRingSegs: {
        var r = 11, K = 12, p = [];
        for (var i = 0; i <= K; i++) { var a = 2 * Math.PI * i / K; p.push(Qt.vector3d(r * Math.cos(a), 0, r * Math.sin(a))); }
        var s = [];
        for (var j = 0; j < K; j++) { var p1 = p[j], p2 = p[j + 1], d = p2.minus(p1), L = Math.max(0.001, d.length()); s.push({ mid: p1.plus(p2).times(0.5), quat: quatFromYTo(d.times(1 / L)), len: L }); }
        return s;
    }

    // --- interaction state ---
    property var posOverride: ({})   // stateName -> vector3d; user-dragged (pinned) positions
    property int posRev: 0           // bump to re-evaluate posOf-based bindings
    property string selected: ""     // picked state (empty = none)
    property string dragName: ""     // state being dragged (empty = not dragging)

    // --- per-edge editing: select one edge, drag its tail / head / curve ---
    property string selectedEdge: ""  // edge key being edited (exclusive with `selected`)
    property string edgeDrag: ""      // "tail" | "head" | "curve" while a handle is dragged
    property var edgeTail: ({})        // key -> unit dir from the source centre
    property var edgeHead: ({})        // key -> unit dir from the target centre
    property var edgeCtrl: ({})        // key -> world control point
    property var edgeColors: ({})      // key -> per-edge colour override
    property var edgeLabelColors: ({})  // key -> per-edge label colour override
    property var edgeLabelOffsets: ({}) // key -> vector3d label offset (added to the default label spot)
    function edgeKey(t) { return GraphCommon.edgeKey(t); }

    // Transitions grouped by ordered (from → to) pair, so several symbols between
    // the same two states (and all self-loops on one state) render as ONE tube/ring
    // carrying a joined "a, b" label — mirroring the 2D view. `rep` is the edgeKey
    // of the first member in list order: the representative that actually draws (and
    // whose curve/anchor overrides the merged edge uses). Keyed on the live
    // transitions, so per-symbol override persistence (edgeKey) is untouched.
    readonly property var edgeGroups: {
        var g = ({}), tl = ctl ? ctl.transitions : [];
        for (var i = 0; i < tl.length; i++) {
            var t = tl[i], pk = t.from + "\u001f" + t.to, k = edgeKey(t);
            if (g[pk] === undefined) g[pk] = { rep: k, repT: t, keys: [], trans: [] };
            g[pk].keys.push(k);
            g[pk].trans.push(t);
        }
        return g;
    }
    function groupOf(t) { return edgeGroups[t.from + "\u001f" + t.to]; }
    // Does this transition draw its group's single tube/label? (the representative)
    function isPrimaryEdge(t) { var grp = groupOf(t); return !grp || grp.rep === edgeKey(t); }
    // The representative transition of t's group — whose path the token follows and
    // whose geometry the one merged tube uses. t itself when the pair is single.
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
    // Hot when ANY symbol of the group fired this step — the merged tube highlights
    // as a unit.
    function groupHot(t) {
        var grp = groupOf(t);
        if (!grp) return !!firedKeys[edgeKey(t)];
        for (var i = 0; i < grp.keys.length; i++) if (firedKeys[grp.keys[i]]) return true;
        return false;
    }

    // Effective per-edge label colour/offset for the renderer.
    function edgeLabelColorFor(key) { var c = edgeLabelColors[key]; return (c !== undefined) ? c : colLabelEff; }
    function edgeLabelOffset(key) { var o = edgeLabelOffsets[key]; return (o !== undefined) ? o : Qt.vector3d(0, 0, 0); }

    // Per-edge colour: set/clear the override for the currently selected edge.
    function applySelectedEdgeColor(c) {
        if (selectedEdge === "") return;
        var m = {}; for (var k in edgeColors) m[k] = edgeColors[k];
        m[selectedEdge] = "" + c; edgeColors = m;
    }
    function clearSelectedEdgeColor() {
        if (selectedEdge === "" || edgeColors[selectedEdge] === undefined) return;
        var m = {}; for (var k in edgeColors) if (k !== selectedEdge) m[k] = edgeColors[k];
        edgeColors = m;
    }
    function selectedEdgeBaseColor() {
        return (selectedEdge !== "" && edgeColors[selectedEdge] !== undefined) ? edgeColors[selectedEdge] : colEdgeEff;
    }

    // --- selected edge's LABEL: colour + 3D offset from its default spot ---
    function selectedEdgeLabelColor() {
        return (selectedEdge !== "" && edgeLabelColors[selectedEdge] !== undefined) ? edgeLabelColors[selectedEdge] : colLabelEff;
    }
    function applySelectedEdgeLabelColor(c) {
        if (selectedEdge === "") return;
        var m = {}; for (var k in edgeLabelColors) m[k] = edgeLabelColors[k];
        m[selectedEdge] = "" + c; edgeLabelColors = m; posRev++;
    }
    function selectedEdgeLabelOffset() {
        return selectedEdge !== "" ? edgeLabelOffset(selectedEdge) : Qt.vector3d(0, 0, 0);
    }
    function setSelectedEdgeLabelAxis(axis, v) {
        if (selectedEdge === "") return;
        var cur = selectedEdgeLabelOffset();
        var np = Qt.vector3d(axis === "x" ? v : cur.x, axis === "y" ? v : cur.y, axis === "z" ? v : cur.z);
        var m = {}; for (var k in edgeLabelOffsets) m[k] = edgeLabelOffsets[k];
        m[selectedEdge] = np; edgeLabelOffsets = m; posRev++;
    }
    function resetSelectedEdgeLabel() {
        if (selectedEdge === "") return;
        var mc = {}; for (var k in edgeLabelColors) if (k !== selectedEdge) mc[k] = edgeLabelColors[k];
        edgeLabelColors = mc;
        var mo = {}; for (var j in edgeLabelOffsets) if (j !== selectedEdge) mo[j] = edgeLabelOffsets[j];
        edgeLabelOffsets = mo; posRev++;
    }

    // --- 3D cuboid-grid layout ---
    // simPos holds the auto-computed positions; a user-dragged node (posOverride)
    // pins it and takes precedence (see posOf). computeLayout() arranges the states
    // on a near-cube 3D lattice (dimensions chosen as close to a cube as possible,
    // filling x, then y, then z), centred on the origin. fit() then frames it.
    property var simPos: ({})
    readonly property real cellStep: nodeR * 4.0     // spacing between grid cells (size-slider independent)
    // Grid dimensions (nx·ny·nz ≥ n), as cube-like as possible.
    function gridDims(n) {
        var nx = Math.ceil(Math.cbrt(n));
        var ny = Math.ceil(Math.sqrt(n / nx));
        var nz = Math.ceil(n / Math.max(1, nx * ny));
        return { nx: nx, ny: ny, nz: nz };
    }
    function seedPos(i, n) {   // i-th cell of the centred cuboid lattice
        var d = gridDims(n), step = cellStep;
        var ix = i % d.nx;
        var iy = Math.floor(i / d.nx) % d.ny;
        var iz = Math.floor(i / (d.nx * d.ny));
        return Qt.vector3d((ix - (d.nx - 1) / 2) * step,
                           (iy - (d.ny - 1) / 2) * step,
                           (iz - (d.nz - 1) / 2) * step);
    }
    function computeLayout() {
        var ns = states, n = ns.length;
        if (n === 0) { simPos = ({}); posRev++; return; }
        var p = {};
        for (var i = 0; i < n; i++) p[ns[i]] = seedPos(i, n);
        simPos = p; posRev++;
    }
    // States evenly on a ring in the XZ plane (the module's original default).
    function layoutRing3d() {
        var ns = states, n = ns.length;
        if (n === 0) { simPos = ({}); posRev++; return; }
        var R = Math.max(cellStep, cellStep * n / (2 * Math.PI));
        var p = {};
        for (var i = 0; i < n; i++) {
            var a = i * 2 * Math.PI / n;
            p[ns[i]] = Qt.vector3d(R * Math.cos(a), 0, R * Math.sin(a));
        }
        simPos = p; posRev++;
    }
    // Even distribution on a sphere (Fibonacci / golden-angle spiral).
    function layoutSphere3d() {
        var ns = states, n = ns.length;
        if (n === 0) { simPos = ({}); posRev++; return; }
        var R = Math.max(cellStep, cellStep * Math.sqrt(n) / 1.6);
        var ga = Math.PI * (3 - Math.sqrt(5)), p = {};
        for (var i = 0; i < n; i++) {
            var y = 1 - (i + 0.5) * 2 / n, rr = Math.sqrt(Math.max(0, 1 - y * y)), th = ga * i;
            p[ns[i]] = Qt.vector3d(R * Math.cos(th) * rr, R * y, R * Math.sin(th) * rr);
        }
        simPos = p; posRev++;
    }
    // Force-directed (Fruchterman–Reingold) in x/y/z, seeded from a sphere.
    function layoutForce3d() {
        var ns = states, n = ns.length;
        if (n === 0) { simPos = ({}); posRev++; return; }
        var px = [], py = [], pz = [], ga = Math.PI * (3 - Math.sqrt(5)), R0 = cellStep * Math.sqrt(n) / 1.6;
        for (var i = 0; i < n; i++) {
            var y = 1 - (i + 0.5) * 2 / n, rr = Math.sqrt(Math.max(0, 1 - y * y)), th = ga * i;
            px.push(R0 * Math.cos(th) * rr); py.push(R0 * y); pz.push(R0 * Math.sin(th) * rr);
        }
        var E = GraphCommon.uniqueEdgePairs(ns, ctl ? ctl.transitions : []);
        var k = cellStep * 1.3, iters = 250;
        for (var it = 0; it < iters; it++) {
            var dx = new Array(n).fill(0), dy = new Array(n).fill(0), dz = new Array(n).fill(0);
            for (var u = 0; u < n; u++)
                for (var v = u + 1; v < n; v++) {
                    var ex = px[u] - px[v], ey = py[u] - py[v], ez = pz[u] - pz[v];
                    var d = Math.max(0.01, Math.sqrt(ex * ex + ey * ey + ez * ez)), f = k * k / d;
                    dx[u] += ex / d * f; dy[u] += ey / d * f; dz[u] += ez / d * f;
                    dx[v] -= ex / d * f; dy[v] -= ey / d * f; dz[v] -= ez / d * f;
                }
            for (var e = 0; e < E.length; e++) {
                var a1 = E[e][0], b1 = E[e][1];
                var ax = px[a1] - px[b1], ay = py[a1] - py[b1], az = pz[a1] - pz[b1];
                var dd = Math.max(0.01, Math.sqrt(ax * ax + ay * ay + az * az)), fa = dd * dd / k;
                dx[a1] -= ax / dd * fa; dy[a1] -= ay / dd * fa; dz[a1] -= az / dd * fa;
                dx[b1] += ax / dd * fa; dy[b1] += ay / dd * fa; dz[b1] += az / dd * fa;
            }
            var temp = k * 2 * (1 - it / iters);
            for (var w = 0; w < n; w++) {
                var dl = Math.max(0.01, Math.sqrt(dx[w] * dx[w] + dy[w] * dy[w] + dz[w] * dz[w]));
                var cap = Math.min(dl, temp);
                px[w] += dx[w] / dl * cap; py[w] += dy[w] / dl * cap; pz[w] += dz[w] / dl * cap;
            }
        }
        var pp = {}; for (var m = 0; m < n; m++) pp[ns[m]] = Qt.vector3d(px[m], py[m], pz[m]);
        simPos = pp; posRev++;
    }

    // Apply (and remember) a named 3D layout, dropping manual placement, then frame.
    function applyLayout3d(kind) {
        layout3d = kind;
        posOverride = ({});
        edgeTail = ({}); edgeHead = ({}); edgeCtrl = ({});
        if (kind === "ring") layoutRing3d();
        else if (kind === "sphere") layoutSphere3d();
        else if (kind === "force") layoutForce3d();
        else if (kind === "custom") applyCustom3d();   // recall the saved arrangement
        else computeLayout();   // "cuboid"
        fit();
        posRev++;
        changed();
    }

    // Snapshot the current state positions as the "Custom" layout, and select it.
    function saveCustomLayout3d() {
        var m = ({}), ns = states;
        for (var i = 0; i < ns.length; i++) {
            var p = posOf(ns[i]);
            m[ns[i]] = [p.x, p.y, p.z];
        }
        customLayout3d = m;
        layout3d = "custom";
        changed();
    }
    // Restore the saved "Custom" positions (keeps current ones if nothing saved).
    function applyCustom3d() {
        var src = customLayout3d, ns = states, m = ({}), any = false;
        for (var i = 0; i < ns.length; i++) {
            var v = src[ns[i]];
            if (v) { m[ns[i]] = Qt.vector3d(v[0], v[1], v[2]); any = true; }
        }
        if (any) simPos = m;   // else freeze whatever is live so the user can drag
        posRev++;
    }

    // Full Re-layout: drop every manual placement — node pins AND per-edge
    // tail/head/curve overrides — so the whole diagram is laid out afresh via the
    // selected layout, then framed. Per-edge/‑state colours are kept.
    function relayoutAll() {
        applyLayout3d(layout3d);
    }

    // Position: user-dragged override, else the computed layout, else a seed.
    function posOf(name) {
        var o = posOverride[name];
        if (o !== undefined) return o;
        var s = simPos[name];
        if (s !== undefined) return s;
        var i = states.indexOf(name);
        return i < 0 ? Qt.vector3d(0, 0, 0) : seedPos(i, Math.max(1, states.length));
    }
    // Position of the selected state (for the X/Y/Z sliders); pins the state and
    // moves one axis when a slider is dragged.
    function selectedPos() { return selected !== "" ? posOf(selected) : Qt.vector3d(0, 0, 0); }
    function setSelectedAxis(axis, v) {
        if (selected === "") return;
        var p = posOf(selected);
        var np = Qt.vector3d(axis === "x" ? v : p.x, axis === "y" ? v : p.y, axis === "z" ? v : p.z);
        var m = {}; for (var k in posOverride) m[k] = posOverride[k];
        m[selected] = np; posOverride = m; posRev++;
    }
    // Curve control point of the selected edge (for the X/Y/Z sliders): the per-edge
    // override if set, else the current (curved bow / straight midpoint) point.
    function selectedEdgeCtrl() {
        var g = selectedEdgeABC();
        return g ? g.ctrl : Qt.vector3d(0, 0, 0);
    }
    function setSelectedEdgeAxis(axis, v) {
        if (selectedEdge === "") return;
        var cur = selectedEdgeCtrl();
        var np = Qt.vector3d(axis === "x" ? v : cur.x, axis === "y" ? v : cur.y, axis === "z" ? v : cur.z);
        var m = {}; for (var k in edgeCtrl) m[k] = edgeCtrl[k];
        m[selectedEdge] = np; edgeCtrl = m; posRev++;   // overriding the control point bends the edge
    }

    // Axis-aligning quaternions (math in Geometry3D.js). quatFromYTo aims the default
    // +Y axis of #Cylinder / #Cone onto `dn`; quatFromZTo aims +Z (the camera-facing
    // drag plane). Kept as wrappers because sibling components call them via root.*.
    function quatFromYTo(dn) { return Geometry3D.quatFromYTo(dn); }
    function quatFromZTo(dn) { return Geometry3D.quatFromZTo(dn); }

    // Does the reverse transition to->from also exist? (reciprocal pair).
    function reciprocalExists(fromName, toName) {
        var tr = ctl ? ctl.transitions : [];
        for (var i = 0; i < tr.length; i++)
            if (tr[i].from === toName && tr[i].to === fromName) return true;
        return false;
    }

    // Trimmed polyline (rim-to-rim) for an edge: 2 points when straight, a sampled
    // quadratic Bézier when curved (control point bowed perpendicular to the edge;
    // reciprocal pairs bow to opposite sides). null for self/degenerate.
    // Endpoints a,b (on the node rims, honouring per-edge tail/head overrides) and
    // the curve control point (per-edge override, else the global bow, else none).
    function edgeABC(fromName, toName, key) {
        var srcC = posOf(fromName), tgtC = posOf(toName);
        var d = tgtC.minus(srcC), L = d.length();
        if (L < 1) return null;
        var dn = d.times(1 / L);
        var tailDir = (key && edgeTail[key] !== undefined) ? edgeTail[key] : dn;
        var headDir = (key && edgeHead[key] !== undefined) ? edgeHead[key] : dn.times(-1);
        var a = srcC.plus(tailDir.times(nr));
        var b = tgtC.plus(headDir.times(nr));
        var ctrl = (key && edgeCtrl[key] !== undefined) ? edgeCtrl[key] : null;
        var straight = false;
        if (!ctrl) {
            var curved = (edge3dStyle === "curved" && curvature3d > 0.001);
            var recip = reciprocalExists(fromName, toName);
            // Perpendicular used to bow (curved) or offset (straight) the edge. For a
            // reciprocal pair, base it on a canonical name-ordered direction + sign so
            // the two edges go to OPPOSITE sides. (A direction-dependent perp flips with
            // the traversal and would cancel the sign, leaving them coincident — the
            // z-fighting "speckled tube".)
            var base = dn, sgn = 1;
            if (recip) { var lowFirst = fromName < toName; base = lowFirst ? dn : dn.times(-1); sgn = lowFirst ? 1 : -1; }
            var up = Qt.vector3d(0, 1, 0);
            var perp = base.crossProduct(up);
            if (perp.length() < 1e-3) perp = base.crossProduct(Qt.vector3d(1, 0, 0));
            perp = perp.normalized().times(sgn);

            var hasOverride = key && (edgeTail[key] !== undefined || edgeHead[key] !== undefined);
            if (curved) {
                ctrl = a.plus(b).times(0.5).plus(perp.times(curvature3d * L * 0.5));
            } else {
                straight = true;
                // Separate reciprocal straight edges into two parallel tubes.
                if (recip && !hasOverride) {
                    var off = perp.times(Math.max(8, nr * 0.4));
                    a = a.plus(off); b = b.plus(off);
                }
                ctrl = a.plus(b).times(0.5);
            }
        }
        return { a: a, b: b, ctrl: ctrl, straight: straight };
    }

    function edgePath(fromName, toName, key) {
        if (fromName === toName) return null;
        var g = edgeABC(fromName, toName, key);
        if (!g) return null;
        if (g.straight) return [g.a, g.b];
        var K = edgeSegs, pts = [];   // more samples -> smoother curved tube (fewer on big graphs)
        for (var i = 0; i <= K; i++) {
            var t = i / K, it = 1 - t;
            pts.push(g.a.times(it * it).plus(g.ctrl.times(2 * it * t)).plus(g.b.times(t * t)));
        }
        return pts;
    }

    // Endpoints/control of the currently selected edge (for the drag handles).
    // selectedEdge key = "from\u001fsymbol\u001fto".
    function selectedEdgeABC() {
        if (selectedEdge === "") return null;
        var k = selectedEdge.split("\u001f");
        if (k[0] === k[2]) {              // self-loop: a single control point (its apex),
            var lg = selectedLoopGeom();  // edited exactly like a regular edge's curve point
            return lg ? { a: null, b: null, ctrl: lg.apex, straight: false } : null;
        }
        return edgeABC(k[0], k[2], selectedEdge);
    }

    // The selected self-loop's control point (its apex), or null when the selection
    // isn't a self-loop. The apex is a full 3D point stored in edgeCtrl — the same map
    // regular edges use — so both edit through selectedEdgeCtrl / setSelectedEdgeAxis.
    function selectedLoopGeom() {
        if (selectedEdge === "") return null;
        var k = selectedEdge.split("\u001f");
        if (k[0] !== k[2]) return null;   // not a self-loop
        var trans = ctl ? ctl.transitions : [];
        var idx = -1;
        for (var i = 0; i < trans.length; i++)
            if (edgeKey(trans[i]) === selectedEdge) { idx = i; break; }
        if (idx < 0) return null;
        return { apex: selfLoopGeom(k[0], idx, selectedEdge).apex };
    }

    // Segment transforms + arrowhead + label for an edge (straight or curved).
    function edgeXform(fromName, toName, key) {
        var pts = edgePath(fromName, toName, key);
        if (!pts) return null;
        var segs = [];
        for (var i = 0; i < pts.length - 1; i++) {
            var p1 = pts[i], p2 = pts[i + 1], dd = p2.minus(p1), L = Math.max(0.001, dd.length());
            segs.push({ mid: p1.plus(p2).times(0.5), quat: quatFromYTo(dd.times(1 / L)), len: L });
        }
        var last = pts.length - 1;
        var ld = pts[last].minus(pts[last - 1]); ld = ld.times(1 / Math.max(0.001, ld.length()));
        var headLen = 18 * arrowScale3d;   // cone length (matches the arrowhead's height scale below)
        return {
            segs: segs,
            headPos: pts[last].minus(ld.times(headLen / 2)),
            headQuat: quatFromYTo(ld),
            path: pts
        };
    }

    // Sample a polyline for the travelling token (math in Geometry3D.js). samplePath
    // gives the point, sampleDir the unit travel direction, at parameter t in [0,1].
    // Kept as wrappers because sibling components call them via root.*.
    function samplePath(pts, t) { return Geometry3D.samplePath(pts, t); }
    function sampleDir(pts, t) { return Geometry3D.sampleDir(pts, t); }

    // Geometry for a self-loop (from === to). Mirrors the 2D view: a cubic-Bézier
    // loop that LEAVES the node surface, bulges out and RETURNS to a nearby point,
    // with the arrowhead at the return anchor pointing INTO the node along the
    // incoming tangent (a circle tangent to the sphere has no natural "into node"
    // direction — hence the earlier odd arrow). Successive self-loops on one state
    // fan out so they don't overlap.
    // Default apex (loop tip) when a self-loop has no manual override: rank-based so
    // multiple loops on one state splay apart, laid out in the X–Z ground plane.
    function defaultLoopApex(name, idx) {
        var c = posOf(name);
        var trans = ctl ? ctl.transitions : [];
        var rank = 0;
        for (var t = 0; t < idx && t < trans.length; t++)
            if (trans[t].from === name && trans[t].to === name) rank++;
        var ang = Math.PI / 2 + ((rank % 2 === 0 ? 1 : -1) * Math.ceil(rank / 2)) * (42 * Math.PI / 180);
        var out = Qt.vector3d(Math.cos(ang), 0, Math.sin(ang));
        return c.plus(out.times(nr + nr * 1.7));   // node surface + default reach
    }

    function selfLoopGeom(name, idx, key) {
        var c = posOf(name);
        // A self-loop is driven by a single 3D control point — its apex — stored in the
        // same edgeCtrl map regular edges use, so the two edit identically (cX/cY/cZ
        // sliders, the cyan curve handle, the curve drag). No override => the rank-based
        // default apex. The loop plane follows `out` (node→apex) and a perpendicular, so
        // raising the apex off the ground tilts the loop.
        var apex = (key && edgeCtrl[key] !== undefined) ? edgeCtrl[key] : defaultLoopApex(name, idx);
        var v = apex.minus(c), L = v.length();
        if (L < 1e-3) { v = Qt.vector3d(0, 0, 1); L = 1; }   // degenerate guard
        var out = v.times(1 / L);
        var reach = Math.max(nr * 0.6, L - nr);              // node surface → apex
        // `perp` spans the loop's width, perpendicular to `out` within the loop plane:
        // cross with world-up is horizontal for a level apex (loop flat on the ground)
        // and tilts smoothly as the apex is raised.
        var up = Qt.vector3d(0, 1, 0);
        var perp = out.crossProduct(up);
        if (perp.length() < 1e-3) perp = out.crossProduct(Qt.vector3d(1, 0, 0));
        perp = perp.normalized();
        // `half` kept proportional to `reach` so resizing scales width with height.
        var half = reach * (1.1 / 1.7), anchor = nr * 0.33;
        var b = c.plus(out.times(nr));                 // loop base on the node surface
        var s = b.minus(perp.times(anchor));           // start anchor (leaves the node)
        var e = b.plus(perp.times(anchor));            // end anchor (returns to the node)
        var c1 = b.plus(out.times(reach)).minus(perp.times(half));   // control 1
        var c2 = b.plus(out.times(reach)).plus(perp.times(half));    // control 2
        var K = edgeSegs, pts = [];
        for (var i = 0; i <= K; i++) {
            var u = i / K, iu = 1 - u;
            var w0 = iu * iu * iu, w1 = 3 * iu * iu * u, w2 = 3 * iu * u * u, w3 = u * u * u;
            pts.push(s.times(w0).plus(c1.times(w1)).plus(c2.times(w2)).plus(e.times(w3)));
        }
        var segs = [];
        for (var j = 0; j < K; j++) {
            var p1 = pts[j], p2 = pts[j + 1], d = p2.minus(p1), Lg = Math.max(0.001, d.length());
            segs.push({ mid: p1.plus(p2).times(0.5), quat: quatFromYTo(d.times(1 / Lg)), len: Lg });
        }
        var last = pts.length - 1;
        var td = pts[last].minus(pts[last - 1]), tl = Math.max(0.001, td.length());
        var dirIn = td.times(1 / tl);                  // incoming tangent at the return anchor
        var headH = 17 * arrowScale3d;
        return {
            segs: segs,
            headPos: pts[last].minus(dirIn.times(headH / 2)),   // tip reaches the anchor; points into the node
            headQuat: quatFromYTo(dirIn),
            labelPos: b.plus(out.times(reach + 16)),
            apex: apex    // the control point: handle position + selected-edge ctrl
        };
    }

    // Yaw (deg) that turns a label to face the camera around Y (keeps it upright).
    function faceYaw(wx, wz) {
        return Math.atan2(camera.scenePosition.x - wx, camera.scenePosition.z - wz) * 180 / Math.PI;
    }
    // Distance from the camera to a world point, and the matching label scale so a
    // label keeps a constant on-screen size (font size then reads the same whether
    // the label is near or far — otherwise near labels saturate and barely respond).
    readonly property real labelRef: 760
    function camDist(wp) { return camera.scenePosition.minus(wp).length(); }
    function labelScale(wp) { var s = camDist(wp) / labelRef; return Qt.vector3d(s, s, s); }

    // De-overlapped 3D label offsets — the parity of the 2D view's labelLayout().
    // Billboard labels keep a constant on-screen size, so two edges whose label points
    // land close together in the scene (classically an a↔b pair, or several edges into
    // one node) pile up. Compute each primary edge's label world-point and, for pairs
    // close in the ground plane at a similar height, stack them apart along world-Y.
    // Approximate — perspective means world distance ≠ screen distance — but it clears
    // the worst coincidences. Recomputed on any layout change via posRev.
    property var labelAdj3d: labelLayout3d()
    function labelLayout3d() {
        posRev; nodeScale; edge3dStyle; curvature3d;   // dependencies
        var res = ({});
        if (!ctl) return res;
        var trans = ctl.transitions, items = [];
        for (var k = 0; k < trans.length; k++) {
            var t = trans[k];
            if (!isPrimaryEdge(t)) continue;           // one label per merged edge
            var key = edgeKey(t), bp;
            if (t.from === t.to) {
                var lg = selfLoopGeom(t.from, k, key);
                if (!lg) continue;
                bp = lg.labelPos;
            } else {
                var ev = edgeXform(t.from, t.to, key);
                if (!ev) continue;
                bp = samplePath(ev.path, labelAlong).plus(Qt.vector3d(0, 12, 0));
            }
            items.push({ key: key, b0: bp, p: bp });
        }
        var thr = nr * 1.6, minGap = nr * 1.1;         // separation scales with node size
        for (var iter = 0; iter < 20; iter++) {
            var any = false;
            for (var i = 0; i < items.length; i++) {
                for (var j = i + 1; j < items.length; j++) {
                    var a = items[i].p, b = items[j].p;
                    var dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
                    if (Math.hypot(dx, dz) >= thr || Math.abs(dy) >= minGap) continue;   // clear
                    any = true;
                    var need = (minGap - Math.abs(dy)) / 2 + 0.3;
                    var sgn = dy >= 0 ? 1 : -1;        // push the lower one down, the upper up
                    items[i].p = Qt.vector3d(a.x, a.y - sgn * need, a.z);
                    items[j].p = Qt.vector3d(b.x, b.y + sgn * need, b.z);
                }
            }
            if (!any) break;
        }
        for (var m = 0; m < items.length; m++)
            res[items[m].key] = items[m].p.minus(items[m].b0);   // delta from the base point
        return res;
    }
    function labelAdjOffset(key) { var d = labelAdj3d[key]; return (d !== undefined) ? d : Qt.vector3d(0, 0, 0); }

    // --- movable 2D overlay panes (grip-drag + reset), like the 2D CanvasPanes ---
    property var panePos: ({})   // paneName -> {x,y}; empty => default (anchored) spot
    function paneX(name, def) { var p = panePos[name]; return (p && p.x !== undefined) ? p.x : def; }
    function paneY(name, def) { var p = panePos[name]; return (p && p.y !== undefined) ? p.y : def; }
    function resetPanes() { panePos = ({}); }
    // Drag handle shared by the overlay panes; moves `pane` and records its spot.
    property bool paneDragging: false   // true while a pane grip is held (disables orbit)
    property bool tapeHot: false        // true while the pointer is over the input tape (so a
                                        // horizontal drag scrolls the tape, not the camera)
    component PaneGrip: MouseArea {
        property Item pane
        property string name
        implicitWidth: 16; implicitHeight: 20
        cursorShape: Qt.SizeAllCursor
        // Hold the grab so the orbit controller's DragHandler can't steal the drag.
        preventStealing: true
        property real ox: 0; property real oy: 0
        onPressed: function (m) {
            root.paneDragging = true;
            var g = mapToItem(root, m.x, m.y); ox = g.x - pane.x; oy = g.y - pane.y;
        }
        onPositionChanged: function (m) {
            if (!pressed) return;
            var g = mapToItem(root, m.x, m.y);
            var nx = Math.max(0, Math.min(root.width - pane.width, g.x - ox));
            var ny = Math.max(0, Math.min(root.height - pane.height, g.y - oy));
            var pp = {}; for (var k in root.panePos) pp[k] = root.panePos[k];
            pp[name] = { x: nx, y: ny }; root.panePos = pp;
        }
        onReleased: root.paneDragging = false
        Text { anchors.centerIn: parent; text: "⠿"; color: root.colMuted; font.pixelSize: 13 }
    }

    // Frame the whole diagram so the layout (cuboid) FILLS the visible scene: pivot
    // the orbit at the node centroid and back the camera off just enough that the
    // node bounding BOX fits both the vertical and horizontal FOV. Framing the box
    // (not the loose bounding sphere) means the cuboid fills the view instead of
    // sitting small inside a sphere's worth of empty space.
    function fit() {
        var ns = states, n = ns.length;
        var center = Qt.vector3d(0, 0, 0);
        if (n > 0) {
            for (var i = 0; i < n; i++) center = center.plus(posOf(ns[i]));
            center = center.times(1 / n);
        }
        var hx = nr, hy = nr, hz = nr;                  // box half-extents (+ node radius)
        for (var j = 0; j < n; j++) {
            var p = posOf(ns[j]).minus(center);
            hx = Math.max(hx, Math.abs(p.x) + nr);
            hy = Math.max(hy, Math.abs(p.y) + nr);
            hz = Math.max(hz, Math.abs(p.z) + nr);
        }
        var aDeg = 22, a = aDeg * Math.PI / 180;        // look down 22deg
        var fov = (camera.fieldOfView > 0 ? camera.fieldOfView : 60) * Math.PI / 180;
        var tanV = Math.tan(fov / 2);
        var aspect = (view.width > 0 && view.height > 0) ? view.width / view.height : 1.6;
        var lblHead = 34;                               // headroom for the billboarded labels
        // On-screen half-extents under the downward tilt: X maps to horizontal; Y and
        // (foreshortened) Z map to vertical.
        var vHalf = hy * Math.cos(a) + hz * Math.sin(a) + lblHead;
        var hHalf = hx + lblHead * 0.4;
        var dist = Math.max(vHalf / tanV, hHalf / (tanV * aspect)) * 1.12;
        dist = Math.max(dist, 60);
        originNode.position = center;                   // orbit pivots at the diagram centre
        camera.position = Qt.vector3d(0, dist * Math.sin(a), dist * Math.cos(a));  // local to originNode
        camera.eulerRotation = Qt.vector3d(-aDeg, 0, 0);
    }
    // Zoom by dollying the camera toward / away from the orbit pivot (f<1 zooms in,
    // f>1 zooms out). Mirrors the wheel zoom; clamped so it can't cross the pivot.
    function zoomBy3D(f) {
        var p = camera.position, len = p.length();
        if (len < 1e-3) return;
        var nl = Math.max(40, Math.min(200000, len * f));
        camera.position = p.times(nl / len);
    }
    Component.onCompleted: {
        computeLayout(); fit();
        if (ctl) visualActive = ctl.activeStates;
    }
    onLayoutRChanged: fit()
    onCanvasFullChanged: fit()   // reframe when entering/leaving full screen

    // Emitted whenever persisted 3D state changes (node drags, pane moves, style,
    // colours, per-edge/per-state overrides). Main wires this to markModified() so
    // the close-confirm dialog knows the document diverged. Startup/restore noise is
    // filtered by markModified()'s _applying / _ready guard.
    signal changed()
    // Emitted when a drag edit is committed (mouse released), so Main can push an
    // undo snapshot immediately rather than waiting for the autosave debounce.
    signal committed()
    onPosOverrideChanged: changed()
    onPanePosChanged: changed()
    onNodeScaleChanged: changed()
    onEdgeScaleChanged: changed()
    onArrowScale3dChanged: changed()
    onShowAxes3dChanged: changed()
    onShowEdgeLabels3dChanged: changed()
    onShowNodeLabels3dChanged: changed()
    onEdge3dStyleChanged: changed()
    onCurvature3dChanged: changed()
    onTokenStyle3dChanged: changed()
    onTokenScale3dChanged: changed()
    onNodeLabelSizeChanged: changed()
    onEdgeLabelSizeChanged: changed()
    onLabelAlongChanged: changed()
    onNodeColorOverrideChanged: changed()
    onEdgeColorOverrideChanged: changed()
    onEdgeLabelColorOverrideChanged: changed()
    onShowGrid3dChanged: changed()
    // Axis colour/width and grid spacing are view preferences, not document data:
    // they bind straight into the scene, carry no changed(), and are left out of
    // export/importState3D so they never mark the document modified.
    onStateColorsChanged: changed()
    onStateSizesChanged: changed()
    onEdgeColorsChanged: changed()
    onStateLabelColorsChanged: changed()
    onStateLabelOffsetsChanged: changed()
    onEdgeLabelColorsChanged: changed()
    onEdgeLabelOffsetsChanged: changed()
    onEdgeTailChanged: changed()
    onEdgeHeadChanged: changed()
    onEdgeCtrlChanged: changed()
    // Re-layout when the machine changes (states/transitions).
    Connections {
        target: root.ctl
        enabled: root.ctl !== null
        function onDefinitionChanged() {
            if (root.layout3d === "ring") root.layoutRing3d();
            else if (root.layout3d === "sphere") root.layoutSphere3d();
            else if (root.layout3d === "force") root.layoutForce3d();
            else if (root.layout3d === "custom") root.applyCustom3d();
            else root.computeLayout();
            root.fit();
        }
    }

    // --- persistence: dragged node positions + camera, saved in the document ---
    // (importState3D runs after the definition rebuild in Main, so a restored
    // camera wins over the ring-change auto-fit.)
    function exportState3D() {
        var po = {};
        for (var k in posOverride) {
            var v = posOverride[k];
            po[k] = [v.x, v.y, v.z];
        }
        return {
            positions: po,
            camPos: [camera.position.x, camera.position.y, camera.position.z],
            camRot: [camera.eulerRotation.x, camera.eulerRotation.y, camera.eulerRotation.z],
            camOrigin: [originNode.position.x, originNode.position.y, originNode.position.z],
            nodeScale: nodeScale, edgeScale: edgeScale, arrowScale: arrowScale3d, edgeStyle: edge3dStyle, layout3d: layout3d, customLayout3d: customLayout3d, enclosureAlpha: enclosureAlpha, curvature: curvature3d,
            tokenStyle: tokenStyle3d, tokenScale: tokenScale3d,
            nodeColor: nodeColorOverride.a > 0 ? "" + nodeColorOverride : "",
            edgeColor: edgeColorOverride.a > 0 ? "" + edgeColorOverride : "",
            showGrid: showGrid3d, showAxes: showAxes3d, showEdgeLabels: showEdgeLabels3d,
            showNodeLabels: showNodeLabels3d,
            nodeLabelSize: nodeLabelSize, edgeLabelSize: edgeLabelSize, labelAlong: labelAlong,
            edgeLabelColor: edgeLabelColorOverride.a > 0 ? "" + edgeLabelColorOverride : "",
            stateColors: (function () { var m = {}; for (var k in stateColors) m[k] = stateColors[k]; return m; })(),
            stateSizes: (function () { var m = {}; for (var k in stateSizes) m[k] = stateSizes[k]; return m; })(),
            stateLabelColors: (function () { var m = {}; for (var k in stateLabelColors) m[k] = stateLabelColors[k]; return m; })(),
            stateLabelOffsets: (function () { var m = {}; for (var k in stateLabelOffsets) { var v = stateLabelOffsets[k]; m[k] = [v.x, v.y, v.z]; } return m; })(),
            edgeLabelColors: (function () { var m = {}; for (var k in edgeLabelColors) m[k] = edgeLabelColors[k]; return m; })(),
            edgeLabelOffsets: (function () { var m = {}; for (var k in edgeLabelOffsets) { var v = edgeLabelOffsets[k]; m[k] = [v.x, v.y, v.z]; } return m; })(),
            edgeTail: (function () { var m = {}; for (var k in edgeTail) { var v = edgeTail[k]; m[k] = [v.x, v.y, v.z]; } return m; })(),
            edgeHead: (function () { var m = {}; for (var k in edgeHead) { var v = edgeHead[k]; m[k] = [v.x, v.y, v.z]; } return m; })(),
            edgeCtrl: (function () { var m = {}; for (var k in edgeCtrl) { var v = edgeCtrl[k]; m[k] = [v.x, v.y, v.z]; } return m; })(),
            edgeColors: (function () { var m = {}; for (var k in edgeColors) m[k] = edgeColors[k]; return m; })(),
            panePos: (function () { var m = {}; for (var k in panePos) m[k] = { x: panePos[k].x, y: panePos[k].y }; return m; })()
        };
    }
    function importState3D(s) {
        if (!s) return;
        if (s.showGrid !== undefined) showGrid3d = s.showGrid;
        if (s.showAxes !== undefined) showAxes3d = s.showAxes;
        if (s.showEdgeLabels !== undefined) showEdgeLabels3d = s.showEdgeLabels;
        if (s.showNodeLabels !== undefined) showNodeLabels3d = s.showNodeLabels;
        if (s.nodeScale !== undefined) nodeScale = s.nodeScale;
        if (s.edgeScale !== undefined) edgeScale = s.edgeScale;
        if (s.arrowScale !== undefined) arrowScale3d = s.arrowScale;
        if (s.edgeStyle !== undefined) edge3dStyle = s.edgeStyle;
        if (s.layout3d !== undefined) layout3d = s.layout3d;
        if (s.customLayout3d !== undefined) customLayout3d = s.customLayout3d;
        if (s.enclosureAlpha !== undefined) enclosureAlpha = s.enclosureAlpha;
        else if (s.globeOpacity !== undefined) enclosureAlpha = s.globeOpacity;  // pre-rename docs
        if (s.curvature !== undefined) curvature3d = s.curvature;
        if (s.tokenStyle !== undefined) tokenStyle3d = s.tokenStyle;
        if (s.tokenScale !== undefined) tokenScale3d = s.tokenScale;
        if (s.nodeColor !== undefined) nodeColorOverride = s.nodeColor ? s.nodeColor : "transparent";
        if (s.edgeColor !== undefined) edgeColorOverride = s.edgeColor ? s.edgeColor : "transparent";
        if (s.nodeLabelSize !== undefined) nodeLabelSize = s.nodeLabelSize;
        if (s.edgeLabelSize !== undefined) edgeLabelSize = s.edgeLabelSize;
        if (s.labelAlong !== undefined) labelAlong = s.labelAlong;
        if (s.edgeLabelColor !== undefined) edgeLabelColorOverride = s.edgeLabelColor ? s.edgeLabelColor : "transparent";
        if (s.stateColors !== undefined) { var m = {}; for (var k in s.stateColors) m[k] = s.stateColors[k]; stateColors = m; }
        if (s.stateSizes !== undefined) { var ssz = {}; for (var k in s.stateSizes) ssz[k] = s.stateSizes[k]; stateSizes = ssz; }
        if (s.stateLabelColors !== undefined) { var slc = {}; for (var k in s.stateLabelColors) slc[k] = s.stateLabelColors[k]; stateLabelColors = slc; }
        if (s.stateLabelOffsets !== undefined) { var slo = {}; for (var k in s.stateLabelOffsets) { var a = s.stateLabelOffsets[k]; slo[k] = Qt.vector3d(a[0], a[1], a[2]); } stateLabelOffsets = slo; }
        if (s.edgeLabelColors !== undefined) { var elc = {}; for (var k in s.edgeLabelColors) elc[k] = s.edgeLabelColors[k]; edgeLabelColors = elc; }
        if (s.edgeLabelOffsets !== undefined) { var elo = {}; for (var k in s.edgeLabelOffsets) { var a = s.edgeLabelOffsets[k]; elo[k] = Qt.vector3d(a[0], a[1], a[2]); } edgeLabelOffsets = elo; }
        if (s.edgeTail !== undefined) { var et = {}; for (var k in s.edgeTail) { var a = s.edgeTail[k]; et[k] = Qt.vector3d(a[0], a[1], a[2]); } edgeTail = et; }
        if (s.edgeHead !== undefined) { var eh = {}; for (var k in s.edgeHead) { var a = s.edgeHead[k]; eh[k] = Qt.vector3d(a[0], a[1], a[2]); } edgeHead = eh; }
        if (s.edgeCtrl !== undefined) { var ec = {}; for (var k in s.edgeCtrl) { var a = s.edgeCtrl[k]; ec[k] = Qt.vector3d(a[0], a[1], a[2]); } edgeCtrl = ec; }
        if (s.edgeColors !== undefined) { var eco = {}; for (var k in s.edgeColors) eco[k] = s.edgeColors[k]; edgeColors = eco; }
        if (s.panePos !== undefined) { var pp = {}; for (var k in s.panePos) pp[k] = { x: s.panePos[k].x, y: s.panePos[k].y }; panePos = pp; }
        if (s.positions) {
            var m = {};
            for (var k in s.positions) {
                var a = s.positions[k];
                m[k] = Qt.vector3d(a[0], a[1], a[2]);
            }
            posOverride = m;
        }
        // Re-apply the SAVED layout so free (un-pinned) states match the restored
        // layout kind — the definitionChanged during load ran before layout3d was
        // imported, so it defaulted to cuboid. Restored pins still win in posOf;
        // the saved camera is restored just below, so no fit() here.
        if (layout3d === "ring") layoutRing3d();
        else if (layout3d === "sphere") layoutSphere3d();
        else if (layout3d === "force") layoutForce3d();
        else if (layout3d === "custom") applyCustom3d();
        else computeLayout();
        if (s.camOrigin) originNode.position = Qt.vector3d(s.camOrigin[0], s.camOrigin[1], s.camOrigin[2]);
        if (s.camPos && s.camRot) {
            camera.position = Qt.vector3d(s.camPos[0], s.camPos[1], s.camPos[2]);
            camera.eulerRotation = Qt.vector3d(s.camRot[0], s.camRot[1], s.camRot[2]);
        }
    }

    // --- run animation: a token glides the firing edge on each step ---
    property real tokenT: 0
    property var tokenPath: []        // polyline the token glides along (follows curved edges)
    // Visually-active set lags ctl.activeStates during a step so the highlight and
    // the Run-pane badge only update once the token has arrived (the animation has
    // completed), not when the step starts. Mirrors the 2D view. Accepting status is
    // derived from it (accepted ⇔ some active state ∈ F), so it lags the same way.
    property var visualActive: []
    function isActive(name) { return visualActive.indexOf(name) >= 0; }
    // Where the token sits when it is NOT mid-travel (at the start of a run before the
    // first step, between steps, or paused): on the current active state — the start
    // state at cursor 0 — rather than the scene origin, which is what samplePath([])
    // returns. Fixes the token flashing at the origin before the first hop.
    function tokenRestPos() {
        if (visualActive && visualActive.length > 0) return posOf(visualActive[0]);
        if (ctl && ctl.initialState) return posOf(ctl.initialState);
        return Qt.vector3d(0, 0, 0);
    }
    readonly property bool visualAccepted: {
        if (!ctl || !ctl.built) return false;
        for (var i = 0; i < visualActive.length; i++)
            if (ctl.acceptStates.indexOf(visualActive[i]) >= 0) return true;
        return false;
    }
    // The primary fired edge the token follows (first of possibly several).
    readonly property var hotEdge: (ctl && ctl.firedEdges && ctl.firedEdges.length)
                                   ? ctl.firedEdges[0] : null
    // Key-set of all edges that fired on the last step, for the amber glow.
    readonly property var firedKeys: {
        var s = {};
        if (ctl && ctl.firedEdges)
            for (var i = 0; i < ctl.firedEdges.length; i++) {
                var e = ctl.firedEdges[i];
                s[e.from + "\u001f" + e.symbol + "\u001f" + e.to] = true;
            }
        return s;
    }
    NumberAnimation {
        id: tokenAnim
        target: root; property: "tokenT"; from: 0; to: 1; easing.type: Easing.InOutQuad
        onFinished: if (root.ctl) root.visualActive = root.ctl.activeStates   // hand off on arrival
    }
    Connections {
        target: root.ctl
        enabled: root.ctl !== null
        function onStepped() {
            if (!root.hotEdge) return;   // nothing fired (ignored input)
            // Leave visualActive as the pre-step set so source states stay lit while
            // the token travels; onFinished hands off to the new active set.
            // Use the fired edge's key so the token follows the exact rendered path
            // (per-edge tail/head/curve overrides + the same bend), not a default.
            var he = root.repTransOf(root.hotEdge);   // merged edge draws one tube — ride the representative's path
            var key = root.edgeKey(he);
            root.tokenPath = root.edgePath(he.from, he.to, key)
                    || [root.posOf(he.from), root.posOf(he.to)];
            tokenAnim.duration = Math.max(150, Math.round((root.ctl.stepInterval || 700) * 0.85));
            tokenAnim.restart();
        }
        function onRunChanged() {
            // Outside a travelling step (build / reset / manual) track the set directly.
            if (!tokenAnim.running) root.visualActive = root.ctl.activeStates;
        }
    }

    View3D {
        id: view
        anchors.fill: parent
        environment: ExtendedSceneEnvironment {
            clearColor: root.colBg
            backgroundMode: SceneEnvironment.Color
            antialiasingMode: SceneEnvironment.MSAA
            antialiasingQuality: SceneEnvironment.High
            // Keep colours accurate (no filmic/linear shift) so non-neon 3D looks
            // exactly as before; bloom below is the only addition and is neon-gated.
            tonemapMode: SceneEnvironment.TonemapModeNone
            // Neon: HDR bloom on the bright unlit spheres/edges. The HDR minimum is
            // below 1 so the (non-HDR) bright cyan/amber materials still bloom; the
            // scaled HDR range pushes the brightest cores into a hot glow. Off for
            // every other theme, so they render identically to the old SceneEnvironment.
            glowEnabled: root.glow
            glowQualityHigh: true
            glowBloom: 0.5
            glowStrength: 0.9
            glowIntensity: 0.8
            glowHDRMinimumValue: 0.75
            glowHDRMaximumValue: 12.0
            glowHDRScale: 2.0
            glowLevel: ExtendedSceneEnvironment.One | ExtendedSceneEnvironment.Two | ExtendedSceneEnvironment.Three
            // Floor grid for spatial orientation (must live under the environment).
            InfiniteGrid { gridInterval: root.gridInterval3d; visible: root.showGrid3d }
        }

        Node {
            id: originNode
            PerspectiveCamera { id: camera; clipFar: 100000 }
        }

        DirectionalLight { eulerRotation.x: -40; eulerRotation.y: -25 }
        DirectionalLight { eulerRotation.x: 15; eulerRotation.y: 160; brightness: 0.5 }

        // Pickable ground at y=0: a node drag ray hits this to read the new XZ.
        // Fully transparent (Blend, alpha 0) so it is NOT drawn and writes no
        // depth — otherwise it would occlude the lower half of nodes near y=0 —
        // while geometry-based picking still hits it.
        Model {
            source: "#Rectangle"
            objectName: "ground"
            pickable: true
            eulerRotation.x: -90                 // lay the XY rectangle flat into XZ
            scale: Qt.vector3d(120, 120, 1)      // 100u rectangle -> 12000u plane
            materials: PrincipledMaterial {
                baseColor: Qt.rgba(0, 0, 0, 0)
                alphaMode: PrincipledMaterial.Blend
                lighting: PrincipledMaterial.NoLighting
            }
        }

        // Solid globe surface for the "Global (sphere)" layout, sized to the live
        // sphere radius. Only the FAR hemisphere is drawn (front-face culling, like
        // the cuboid), so raising "Enclosure α" gives a solid backdrop behind the
        // states instead of an opaque Earth globe that hides them.
        Model {
            source: "#Sphere"
            visible: root.layout3d === "sphere" && root.globeShellR > 1
            readonly property real sc: root.globeShellR / 50   // #Sphere mesh radius = 50
            scale: Qt.vector3d(sc, sc, sc)
            materials: PrincipledMaterial {
                baseColor: Qt.rgba(0.45, 0.6, 0.85, root.enclosureAlpha)
                alphaMode: PrincipledMaterial.Blend
                cullMode: Material.FrontFaceCulling
                roughness: 0.65
            }
        }

        // Translucent solid cuboid surface for the "Cuboid" layout — the box
        // analogue of the globe shell, sized to the outermost node spheres. Only
        // the FAR faces are drawn (front-face culling), so the surface sits behind
        // the lattice and never covers the states or their billboarded labels.
        Model {
            source: "#Cube"
            visible: root.layout3d === "cuboid" && root.boxHalf.x > 1
            scale: Qt.vector3d(2 * root.boxHalf.x / 100, 2 * root.boxHalf.y / 100, 2 * root.boxHalf.z / 100)
            materials: PrincipledMaterial {
                baseColor: Qt.rgba(0.45, 0.6, 0.85, root.enclosureAlpha)
                alphaMode: PrincipledMaterial.Blend
                cullMode: Material.FrontFaceCulling
                roughness: 0.65
            }
        }

        // X/Y/Z reference axes through the origin (red/green/blue), with tip cones
        // and billboarded labels. A spatial reference for dragging / slider edits.
        Node {
            visible: root.showAxes3d
            Repeater3D {
                model: [ { d: Qt.vector3d(1, 0, 0), c: root.axisColorX, t: "X" },
                    { d: Qt.vector3d(0, 1, 0), c: root.axisColorY, t: "Y" },
                    { d: Qt.vector3d(0, 0, 1), c: root.axisColorZ, t: "Z" } ]
                delegate: Node {
                    id: ax
                    required property var modelData
                    readonly property vector3d dir: modelData.d
                    Model {   // axis line (full length through the origin)
                        source: "#Cylinder"; rotation: root.quatFromYTo(ax.dir)
                        scale: Qt.vector3d(0.03 * root.axisWidth, 2 * root.posRange / 100, 0.03 * root.axisWidth)
                        materials: PrincipledMaterial { baseColor: ax.modelData.c; lighting: PrincipledMaterial.NoLighting }
                    }
                    Model {   // +end tip
                        source: "#Cone"; position: ax.dir.times(root.posRange); rotation: root.quatFromYTo(ax.dir)
                        scale: Qt.vector3d(0.09 * root.axisWidth, 0.14, 0.09 * root.axisWidth)
                        materials: PrincipledMaterial { baseColor: ax.modelData.c; lighting: PrincipledMaterial.NoLighting }
                    }
                    Node {    // axis label (billboarded, constant on-screen size)
                        id: axLbl
                        position: ax.dir.times(root.posRange + 24)
                        eulerRotation.y: root.faceYaw(axLbl.position.x, axLbl.position.z)
                        scale: root.labelScale(axLbl.position)
                        Text { text: ax.modelData.t; color: ax.modelData.c; font.pixelSize: 22; font.bold: true }
                    }
                }
            }
        }

        // --- edges (extracted into GraphEdges3D.qml) ---
        GraphEdges3D { root: root }

        // --- nodes (extracted into GraphNodes3D.qml) ---
        GraphNodes3D { root: root }

        // Run token: glides the firing edge during a run; shape = tokenStyle3d.
        Node {
            id: tokenNode
            visible: root.ctl && (root.ctl.running || tokenAnim.running)
            // Mid-travel: ride the fired edge's polyline. Otherwise rest on the current
            // active state (the start state at the beginning), never the scene origin.
            readonly property bool travelling: tokenAnim.running && root.tokenPath.length >= 2
            position: travelling ? root.samplePath(root.tokenPath, root.tokenT)   // ride the edge line
                                 : root.tokenRestPos()
            rotation: travelling ? root.quatFromYTo(root.sampleDir(root.tokenPath, root.tokenT))  // local +Y = travel dir
                                 : Qt.quaternion(1, 0, 0, 0)
            scale: Qt.vector3d(root.tokenScale3d, root.tokenScale3d, root.tokenScale3d)  // Token-size slider
            Model {   // dot
                visible: root.tokenStyle3d === "dot"
                source: "#Sphere"; scale: Qt.vector3d(0.3, 0.3, 0.3)
                materials: PrincipledMaterial { baseColor: root.colToken; lighting: PrincipledMaterial.NoLighting }
            }
            Model {   // chevron — cone pointing along travel (+Y)
                visible: root.tokenStyle3d === "chevron"
                source: "#Cone"; scale: Qt.vector3d(0.32, 0.5, 0.32)
                materials: PrincipledMaterial { baseColor: root.colToken; lighting: PrincipledMaterial.NoLighting }
            }
            Model {   // comet — sphere stretched along travel
                visible: root.tokenStyle3d === "comet"
                source: "#Sphere"; scale: Qt.vector3d(0.24, 0.6, 0.24)
                materials: PrincipledMaterial { baseColor: root.colToken; lighting: PrincipledMaterial.NoLighting }
            }
            Repeater3D {   // ring — encircles the path (local XZ, perpendicular to travel)
                model: root.tokenStyle3d === "ring" ? root.tokenRingSegs : []
                delegate: Model {
                    required property var modelData
                    source: "#Cylinder"
                    position: modelData.mid; rotation: modelData.quat
                    scale: Qt.vector3d(0.05, modelData.len / 100, 0.05)
                    materials: PrincipledMaterial { baseColor: root.colToken; lighting: PrincipledMaterial.NoLighting }
                }
            }
        }

        // Edge-edit handles + curve drag-plane (extracted into GraphEdgeHandles3D.qml).
        GraphEdgeHandles3D { root: root; camera: camera }
    }

    OrbitCameraController {
        anchors.fill: view
        origin: originNode
        camera: camera
        // Disabled while dragging a node, an edge handle, or an overlay pane so its
        // DragHandler can't grab the gesture and turn the drag into a scene orbit.
        enabled: root.dragName === "" && root.edgeDrag === "" && !root.paneDragging && !root.tapeHot
    }

    // Selection + node drag. Sits above the orbit controller: a press on a node
    // grabs (select, then drag on the ground plane); a press on empty space is
    // rejected so the orbit controller handles it (orbit); wheel still zooms.
    MouseArea {
        id: picker
        anchors.fill: view
        acceptedButtons: Qt.LeftButton
        hoverEnabled: true          // track the entity under the cursor for the hover banner
        onExited: root.hoverInfo = ""
        // Hold the grab once we've grabbed (a node press) — stop the orbit
        // controller's DragHandler from stealing it mid-gesture. Harmless on an
        // empty-space press since we don't accept/grab that one.
        preventStealing: true
        // Find the nearest hit whose objectName starts with `prefix` (or exactly
        // equals it). pickAll is used — not pick — because the infinite ground
        // plane would otherwise be the nearest hit for any node sitting below
        // y=0, hiding it from selection.
        function hitNamed(mx, my, prefix, exact) {
            var hits = view.pickAll(mx, my);
            for (var i = 0; i < hits.length; i++) {
                var on = hits[i].objectHit ? hits[i].objectHit.objectName : "";
                if (exact ? (on === prefix) : (on.indexOf(prefix) === 0))
                    return hits[i];
            }
            return null;
        }
        // Best interactive hit under the cursor, by PRIORITY rather than raw depth:
        // an edit handle, else a node sphere, else an edge. Nodes beat edges so a
        // sphere stays selectable even when a transition tube/arrowhead passes in
        // front of it (which otherwise swallowed the click, especially in a dense
        // cuboid layout). Each category takes its own nearest hit.
        function firstInteractive(mx, my) {
            var hits = view.pickAll(mx, my);
            var handle = "", node = "", edge = "";
            for (var i = 0; i < hits.length; i++) {
                var on = hits[i].objectHit ? hits[i].objectHit.objectName : "";
                if (handle === "" && (on === "etail" || on === "ehead" || on === "ecurve")) handle = on;
                else if (node === "" && on.indexOf("node:") === 0) node = on;
                else if (edge === "" && on.indexOf("edge:") === 0) edge = on;
            }
            return handle !== "" ? handle : (node !== "" ? node : edge);
        }
        onPressed: function (mouse) {
            var on = firstInteractive(mouse.x, mouse.y);
            if (!root.locked && (on === "etail" || on === "ehead" || on === "ecurve")) {
                root.edgeDrag = on === "etail" ? "tail" : on === "ehead" ? "head" : "curve";
                mouse.accepted = true;               // grab: drag the handle
            } else if (on.indexOf("node:") === 0) {
                root.selected = on.substring(5); root.selectedEdge = "";
                if (root.locked) {
                    mouse.accepted = false;          // locked: select only, no drag (a drag orbits)
                } else {
                    root.dragName = root.selected;
                    mouse.accepted = true;           // grab: drag the node
                }
            } else if (on.indexOf("edge:") === 0) {
                root.selectedEdge = on.substring(5); root.selected = "";
                mouse.accepted = false;              // select only; a drag then orbits
            } else {
                root.selected = ""; root.selectedEdge = "";
                mouse.accepted = false;              // let the orbit controller orbit
            }
        }
        onPositionChanged: function (mouse) {
            // Not pressed → a plain hover: show the entity under the cursor in the
            // banner (state name, or "from —symbol→ to" for a transition).
            if (!pressed) {
                var hv = firstInteractive(mouse.x, mouse.y)
                if (hv.indexOf("node:") === 0) {
                    root.hoverInfo = hv.substring(5)
                } else if (hv.indexOf("edge:") === 0) {
                    var ek = hv.substring(5).split("\u001f")
                    root.hoverInfo = ek[0] + "  —" + ek[1] + "→  " + ek[2]
                } else {
                    root.hoverInfo = ""
                }
                return
            }
            if (root.edgeDrag !== "") {
                var k = root.selectedEdge; if (k === "") return;
                var parts = k.split("\u001f"), fromN = parts[0], toN = parts[2];
                if (root.edgeDrag === "curve") {
                    // Curve control point — for a regular edge it bends the arc; for a
                    // self-loop it IS the loop apex (selfLoopGeom reads edgeCtrl). The
                    // camera-facing drag plane keeps it grabbable from any orbit angle.
                    var hc = hitNamed(mouse.x, mouse.y, "dragplane", true);
                    if (hc) { root.edgeCtrl[k] = hc.scenePosition; root.posRev++; root.changed(); }
                } else {
                    var nm = root.edgeDrag === "tail" ? fromN : toN;
                    var hn = hitNamed(mouse.x, mouse.y, "node:" + nm, true);
                    if (hn) {
                        var dir = hn.scenePosition.minus(root.posOf(nm));
                        var Ld = dir.length(); if (Ld < 1e-3) return;
                        dir = dir.times(1 / Ld);
                        if (root.edgeDrag === "tail") root.edgeTail[k] = dir;
                        else root.edgeHead[k] = dir;
                        root.posRev++; root.changed();
                    }
                }
                return;
            }
            if (root.dragName === "") return;
            var hit = hitNamed(mouse.x, mouse.y, "ground", true);
            if (hit) {
                var p = hit.scenePosition;
                // These drag writes mutate the override maps in place / reassign the
                // same object reference, so the on<Prop>Changed notifiers (which the
                // slider setters rely on, via a fresh-copy reassign) never fire. Emit
                // changed() explicitly so a drag marks the document modified — matching
                // 2D, where every drag move bumps rev and rev funnels into changed().
                var m = root.posOverride;
                m[root.dragName] = Qt.vector3d(p.x, 0, p.z);
                root.posOverride = m;
                root.posRev++; root.changed();
            }
        }
        onReleased: {
            var wasDrag = root.dragName !== "" || root.edgeDrag !== "";
            root.dragName = ""; root.edgeDrag = "";
            if (wasDrag) root.committed();   // snapshot the finished drag for undo
        }
    }

    // Pan: right-mouse drag slides the whole scene (moves the orbit pivot in the
    // camera's screen plane). Left-drag still orbits; the orbit controller only
    // grabs the left button, so the right button is free for panning here.
    MouseArea {
        id: panArea
        anchors.fill: view
        acceptedButtons: Qt.RightButton
        property real lastX: 0
        property real lastY: 0
        onPressed: function (mouse) { panArea.lastX = mouse.x; panArea.lastY = mouse.y; }
        onPositionChanged: function (mouse) {
            var dx = mouse.x - panArea.lastX, dy = mouse.y - panArea.lastY;
            panArea.lastX = mouse.x; panArea.lastY = mouse.y;
            var dist = camera.position.length();
            var fov = (camera.fieldOfView > 0 ? camera.fieldOfView : 60) * Math.PI / 180;
            var k = 2 * dist * Math.tan(fov / 2) / Math.max(1, view.height);   // world units per pixel at the pivot
            var mv = camera.right.times(-dx * k).plus(camera.up.times(dy * k));
            originNode.position = originNode.position.plus(mv);
        }
    }

    // On-canvas overlay controls (info · tools · style · selection · run · steps ·
    // trace · log), mirroring the 2D Overlay2D. All the visual + run/playback
    // controls live here now; `view` back-reference wires them to this 3D view.
    Overlay3D { view: root }

    // Fixed hover banner (mirrors the 2D view): viewport-anchored and centred on
    // the line below the top row of panes; shows the hovered state / transition.
    Rectangle {
        id: hoverBanner3d
        visible: root.hoverInfo.length > 0   // kept even when overlays are hidden
        z: 75                                   // above the overlay panes (z 60)
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 12 + root.paneH + 8  // the line below the top row of panes
        height: 30
        width: Math.min(root.width - 24, bannerText3d.implicitWidth + 28)
        radius: 6
        color: root.colPaneBg
        border.color: root.colPaneBorder
        Text {
            id: bannerText3d
            anchors.centerIn: parent
            width: Math.min(implicitWidth, root.width * 0.6)
            text: root.hoverInfo
            elide: Text.ElideRight
            color: root.colLabel
            font.pixelSize: 12; font.bold: true
        }
    }
}
