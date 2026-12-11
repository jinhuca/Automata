pragma ComponentBehavior: Bound
import QtQuick
import TmStudio
import "../../js/SvgExport.js" as SvgExport

// Focused 2D canvas for a TM: states as circles, transitions as curved edges
// labelled "input , pop → push", with the active state and the last-fired edge
// highlighted. Pan by dragging the background, zoom with the wheel, drag a state
// to reposition it. The edge Canvas draws only the curves + arrowheads (crisp at
// any zoom); edge labels are QML chips layered above the nodes and clamped to the
// viewport so they never clip or hide behind a circle.
Rectangle {
    id: gv
    color: Theme.canvasBg
    clip: true

    property var vm
    property real nodeBaseR: 28
    property real stateScale: 1.0                        // "All states" size control
    readonly property real nodeR: nodeBaseR * stateScale  // base (global) node radius
    // Per-state size overrides (name -> factor); effective radius multiplies them in.
    property var stateSizes: ({})
    property int sizesRev: 0
    function nodeRadius(n) { var s = stateSizes[n]; return nodeR * (s !== undefined ? s : 1) }

    property var positions: ({})   // state name -> { x, y } in world coords
    property int positionsRev: 0   // bump to force position-dependent bindings
    property real zoom: 1
    property real panX: 0
    property real panY: 0
    property string selected: ""
    property var edges: []         // [{ from, to, labels[], self }]
    property bool showGrid: true
    readonly property int gridStep: 40   // world px per grid cell

    // Edge rendering controls.
    property string edgeStyle: "curved"   // "curved" | "straight"
    property real curvature: 34            // bend magnitude for curved edges
    property real edgeWidthScale: 1.0      // multiplies the edge stroke width

    // 2D layout algorithm + the saved "Custom" arrangement (name -> {x,y}).
    property string layout2d: "circular"   // "custom" | "grid" | "circular" | "force"
    property var customLayout2d: ({})

    // Display-only abbreviations (canvas aliases; the real names stay in the model).
    // Edited in the Build tab; applied to node labels (state) and edge labels (symbol).
    property var stateAbbrev: ({})         // state name  -> short alias
    property var symbolAbbrev: ({})        // input/stack symbol -> short alias
    property int abbrevRev: 0              // bump to re-evaluate alias-dependent labels
    function stateLabel(n) { var a = stateAbbrev[n]; return (a && ("" + a).length) ? a : n }
    // Replace whole-token symbols in a composed edge label with their aliases.
    function aliasLabel(txt) {
        var out = "" + txt, m = symbolAbbrev
        for (var k in m) {
            if (!m[k] || !("" + m[k]).length) continue
            var esc = k.replace(/[.*+?^${}()|[\]\\]/g, "\\$&")
            out = out.replace(new RegExp("(^|[\\s,→])" + esc + "(?=$|[\\s,→])", "g"),
                              function (_, pre) { return pre + m[k] })
        }
        return out
    }
    // "full = alias" lines -> map (blank alias drops the entry).
    function parseAbbrev(txt) {
        var m = {}, lines = ("" + txt).split("\n")
        for (var i = 0; i < lines.length; ++i) {
            var eq = lines[i].indexOf("=")
            if (eq < 0) continue
            var key = lines[i].substring(0, eq).trim()
            var val = lines[i].substring(eq + 1).trim()
            if (key.length && val.length) m[key] = val
        }
        return m
    }
    function abbrevToText(m) {
        var out = []
        for (var k in m) out.push(k + " = " + m[k])
        return out.join("\n")
    }
    function stateAbbrevText() { return abbrevToText(stateAbbrev) }
    function symbolAbbrevText() { return abbrevToText(symbolAbbrev) }
    function applyStateAbbrevText(txt) { stateAbbrev = parseAbbrev(txt); abbrevRev++; viewChanged() }
    function applySymbolAbbrevText(txt) {
        symbolAbbrev = parseAbbrev(txt); abbrevRev++; edgeLayer.requestPaint(); viewChanged()
    }

    // Grid appearance (colour + line width; on/off is `showGrid`).
    property color gridColor: "#334155"
    property real gridWidth: 1.0

    // Token rendering controls.
    property string tokenStyle: "dot"      // dot | ring | comet | chevron
    property real tokenScale: 1.0

    // Customizable role colours (default-bound to Theme so they follow light/dark;
    // a picker override makes one static until "Reset colours" rebinds it).
    property color cState:       Theme.nodeFill
    property color cStateBorder: Theme.nodeBorder
    property color cStateText:   Theme.nodeText
    property color cCurrent:     Theme.currentFill
    property color cAccept:      Theme.acceptRing
    property color cReject:      "#ef4444"   // rejecting halt states (red ring)
    property color cInitial:     Theme.initialMark
    property color cEdge:        Theme.edge
    property color cEdgeActive:  Theme.edgeActive
    property color cLabel:       Theme.labelText
    property color cToken:       Theme.edgeActive
    function colorForRole(role) {
        switch (role) {
        case "state":   return cState
        case "border":  return cStateBorder
        case "text":    return cStateText
        case "current": return cCurrent
        case "accept":  return cAccept
        case "initial": return cInitial
        case "edge":    return cEdge
        case "label":   return cLabel
        case "token":   return cToken
        case "grid":    return gridColor
        }
        return "#000000"
    }
    function setColorForRole(role, c) {
        switch (role) {
        case "state":   cState = c; break
        case "border":  cStateBorder = c; break
        case "text":    cStateText = c; break
        case "current": cCurrent = c; break
        case "accept":  cAccept = c; break
        case "initial": cInitial = c; break
        case "edge":    cEdge = c; break
        case "label":   cLabel = c; break
        case "token":   cToken = c; break
        case "grid":    gridColor = c; break
        }
        edgeLayer.requestPaint()
        viewChanged()
    }
    function resetColors() {
        cState       = Qt.binding(function () { return Theme.nodeFill })
        cStateBorder = Qt.binding(function () { return Theme.nodeBorder })
        cStateText   = Qt.binding(function () { return Theme.nodeText })
        cCurrent     = Qt.binding(function () { return Theme.currentFill })
        cAccept      = Qt.binding(function () { return Theme.acceptRing })
        cInitial     = Qt.binding(function () { return Theme.initialMark })
        cEdge        = Qt.binding(function () { return Theme.edge })
        cEdgeActive  = Qt.binding(function () { return Theme.edgeActive })
        cLabel       = Qt.binding(function () { return Theme.labelText })
        cToken       = Qt.binding(function () { return Theme.edgeActive })
        gridColor    = "#334155"
        viewChanged()
    }

    // Per-state overrides for the selected state (fill colour + size factor).
    property var stateFills: ({})
    property int fillsRev: 0
    function stateFillColor(n) { var f = stateFills[n]; return f ? f : cState }
    function selectedSize() { var s = stateSizes[selected]; return s !== undefined ? s : 1 }
    function setSelectedFill(cstr) {
        if (selected === "") return
        var m = stateFills; m[selected] = cstr; stateFills = m
        fillsRev++; edgeLayer.requestPaint(); viewChanged()
    }
    function setSelectedSize(f) {
        if (selected === "") return
        var m = stateSizes; m[selected] = f; stateSizes = m
        sizesRev++; edgeLayer.requestPaint(); viewChanged()
    }
    function resetSelectedState() {
        if (selected === "") return
        var fm = stateFills; delete fm[selected]; stateFills = fm; fillsRev++
        var sm = stateSizes; delete sm[selected]; stateSizes = sm; sizesRev++
        edgeLayer.requestPaint(); viewChanged()
    }

    // --- view-state serialization (JSON document + QSettings + undo) --------
    // viewChanged = a committed view change (persist it); pushUndoRequested =
    // "snapshot the whole document now" (Main owns the unified undo stack).
    signal viewChanged()
    signal pushUndoRequested()
    function exportState() {
        return {
            positions: positions, stateFills: stateFills, stateSizes: stateSizes,
            colors: { state: "" + cState, border: "" + cStateBorder, text: "" + cStateText,
                      current: "" + cCurrent, accept: "" + cAccept, initial: "" + cInitial,
                      edge: "" + cEdge, label: "" + cLabel, token: "" + cToken },
            stateScale: stateScale, edgeStyle: edgeStyle, curvature: curvature,
            edgeWidthScale: edgeWidthScale, gridColor: "" + gridColor, gridWidth: gridWidth,
            layout2d: layout2d, customLayout2d: customLayout2d,
            stateAbbrev: stateAbbrev, symbolAbbrev: symbolAbbrev,
            tokenStyle: tokenStyle, tokenScale: tokenScale, showGrid: showGrid
        }
    }
    function importState(s) {
        if (!s) return
        if (s.positions) { positions = s.positions; positionsRev++ }
        if (s.stateFills) { stateFills = s.stateFills; fillsRev++ }
        if (s.stateSizes) { stateSizes = s.stateSizes; sizesRev++ }
        if (s.colors) {
            var c = s.colors
            if (c.state) cState = c.state
            if (c.border) cStateBorder = c.border
            if (c.text) cStateText = c.text
            if (c.current) cCurrent = c.current
            if (c.accept) cAccept = c.accept
            if (c.initial) cInitial = c.initial
            if (c.edge) cEdge = c.edge
            if (c.label) cLabel = c.label
            if (c.token) cToken = c.token
        }
        if (s.stateScale !== undefined) stateScale = s.stateScale
        if (s.edgeStyle !== undefined) edgeStyle = s.edgeStyle
        if (s.curvature !== undefined) curvature = s.curvature
        if (s.edgeWidthScale !== undefined) edgeWidthScale = s.edgeWidthScale
        if (s.gridColor !== undefined) gridColor = s.gridColor
        if (s.gridWidth !== undefined) gridWidth = s.gridWidth
        if (s.layout2d !== undefined) layout2d = s.layout2d
        if (s.customLayout2d !== undefined) customLayout2d = s.customLayout2d
        if (s.stateAbbrev !== undefined) { stateAbbrev = s.stateAbbrev; abbrevRev++ }
        if (s.symbolAbbrev !== undefined) { symbolAbbrev = s.symbolAbbrev; abbrevRev++ }
        if (s.tokenStyle !== undefined) tokenStyle = s.tokenStyle
        if (s.tokenScale !== undefined) tokenScale = s.tokenScale
        if (s.showGrid !== undefined) showGrid = s.showGrid
        edgeLayer.requestPaint()
    }

    // Run token: a dot that animates along the last-fired edge on each step.
    property string tkFrom: ""
    property string tkTo: ""
    property real tokenT: 0
    property bool tokenOn: false
    // World point along the firing edge at parameter tokenT (quadratic for a normal
    // edge, cubic for a self-loop — matching how the edge is drawn).
    function tokenWorld(tt) {
        var g = edgeGeom({ from: tkFrom, to: tkTo, self: tkFrom === tkTo })
        if (!g) return { x: 0, y: 0 }
        var t = (tt === undefined) ? tokenT : tt, u = 1 - t
        if (g.self) {
            var p0x = g.cx - 13, p0y = g.cy, p1x = g.cx - 42, p1y = g.cy - 54
            var p2x = g.cx + 42, p2y = g.cy - 54, p3x = g.cx + 13, p3y = g.cy
            return { x: u*u*u*p0x + 3*u*u*t*p1x + 3*u*t*t*p2x + t*t*t*p3x,
                     y: u*u*u*p0y + 3*u*u*t*p1y + 3*u*t*t*p2y + t*t*t*p3y }
        }
        return { x: u*u*g.sx + 2*u*t*g.mx + t*t*g.ex,
                 y: u*u*g.sy + 2*u*t*g.my + t*t*g.ey }
    }
    // Travel direction (degrees) at the current tokenT, for the chevron style.
    function tokenAngle() {
        var a = tokenWorld(Math.max(0, tokenT - 0.03))
        var b = tokenWorld(Math.min(1, tokenT + 0.03))
        return Math.atan2(b.y - a.y, b.x - a.x) * 180 / Math.PI
    }
    function startToken() {
        if (!vm) return
        tkFrom = vm.lastFrom
        tkTo = vm.lastTo
        if (tkFrom === "" && tkTo === "") return
        tokenAnim.duration = Math.max(160, Math.min(650, vm.stepInterval * 0.8))
        tokenOn = true
        tokenT = 0
        tokenAnim.restart()
    }

    // --- helpers ------------------------------------------------------------
    function names() { return (vm && vm.states) ? vm.states : [] }
    function nodeX(n) { var p = positions[n]; return p ? p.x : 0 }
    function nodeY(n) { var p = positions[n]; return p ? p.y : 0 }
    function isAccept(n) { return vm && vm.acceptStates.indexOf(n) >= 0 }
    function isReject(n) { return vm && vm.rejectStates && vm.rejectStates.indexOf(n) >= 0 }
    function isActive(e) { return vm && vm.lastFrom === e.from && vm.lastTo === e.to }

    // Group transitions by (from,to) so parallel rules share one labelled edge.
    function buildEdges() {
        var map = {}
        var order = []
        var list = vm ? vm.transitions : []
        for (var i = 0; i < list.length; ++i) {
            var t = list[i]
            var key = t.from + "\u0000" + t.to
            if (!map[key]) { map[key] = { from: t.from, to: t.to, labels: [], self: t.from === t.to }; order.push(key) }
            map[key].labels.push(t.label)
        }
        edges = order.map(function (k) { return map[k] })
        edgeLayer.requestPaint()
    }

    // World geometry of an edge: endpoints trimmed to each circle + a bent control
    // point. Shared by the Canvas (drawing) and the label chips (positioning).
    function edgeGeom(e) {
        var a = positions[e.from], b = positions[e.to]
        if (!a || !b) return null
        var rF = nodeRadius(e.from), rT = nodeRadius(e.to)
        if (e.self) {
            var cx = a.x, cy = a.y - rF
            return { self: true, cx: cx, cy: cy }
        }
        var dx = b.x - a.x, dy = b.y - a.y
        var len = Math.hypot(dx, dy) || 1
        var ux = dx / len, uy = dy / len, nx = -uy, ny = ux
        var sx = a.x + ux * rF, sy = a.y + uy * rF
        var ex = b.x - ux * rT, ey = b.y - uy * rT
        var bend = (edgeStyle === "straight" ? 0 : curvature) * (e.from < e.to ? 1 : -1)
        var mx = (sx + ex) / 2 + nx * bend, my = (sy + ey) / 2 + ny * bend
        return { self: false, sx: sx, sy: sy, ex: ex, ey: ey, mx: mx, my: my }
    }

    function labelWorld(e) {
        var a = positions[e.from]
        if (!a) return { x: 0, y: 0 }
        if (e.self) return { x: a.x, y: a.y - nodeRadius(e.from) - 60 }
        var g = edgeGeom(e)
        return g ? { x: g.mx, y: g.my } : { x: 0, y: 0 }
    }

    // Lay nodes out on a circle in a FIXED virtual coordinate space (independent of
    // the widget size); fit() maps that space into the viewport. Decoupling layout
    // from the live width/height avoids all the size-timing races.
    readonly property real vcx: 400
    readonly property real vcy: 300
    // Default layout = circular; layout() stays the name the rest of the view calls.
    function layout() { layoutCircular() }
    function layoutCircular() {
        var ns = names()
        var pos = {}
        var radius = ns.length <= 1 ? 0 : 200
        var total = Math.max(1, ns.length)
        for (var i = 0; i < ns.length; ++i) {
            var ang = (2 * Math.PI * i) / total - Math.PI / 2
            pos[ns[i]] = { x: vcx + radius * Math.cos(ang), y: vcy + radius * Math.sin(ang) }
        }
        positions = pos
        positionsRev++
        edgeLayer.requestPaint()
    }
    // Square-ish grid in the virtual space, centred on (vcx, vcy).
    function layoutGrid() {
        var ns = names()
        var pos = {}
        var cols = Math.max(1, Math.ceil(Math.sqrt(ns.length)))
        var rows = Math.max(1, Math.ceil(ns.length / cols))
        var gap = 150
        var x0 = vcx - (cols - 1) * gap / 2
        var y0 = vcy - (rows - 1) * gap / 2
        for (var i = 0; i < ns.length; ++i)
            pos[ns[i]] = { x: x0 + (i % cols) * gap, y: y0 + Math.floor(i / cols) * gap }
        positions = pos
        positionsRev++
        edgeLayer.requestPaint()
    }
    // Deterministic Fruchterman–Reingold-style force layout, seeded from a circle so
    // the result is stable across runs. Repulsion between all states, attraction
    // along edges, with linear cooling.
    function layoutForce() {
        var ns = names()
        if (ns.length === 0) return
        layoutCircular()
        var pos = positions
        var edgesL = edges
        var k = 170
        for (var iter = 0; iter < 120; ++iter) {
            var disp = {}
            for (var a = 0; a < ns.length; ++a) disp[ns[a]] = { x: 0, y: 0 }
            for (var i = 0; i < ns.length; ++i) {
                for (var j = i + 1; j < ns.length; ++j) {
                    var pi = pos[ns[i]], pj = pos[ns[j]]
                    var dx = pi.x - pj.x, dy = pi.y - pj.y
                    var d = Math.max(1, Math.hypot(dx, dy))
                    var fr = (k * k) / d, ux = dx / d, uy = dy / d
                    disp[ns[i]].x += ux * fr; disp[ns[i]].y += uy * fr
                    disp[ns[j]].x -= ux * fr; disp[ns[j]].y -= uy * fr
                }
            }
            for (var e = 0; e < edgesL.length; ++e) {
                var ed = edgesL[e]
                if (ed.from === ed.to) continue
                var pf = pos[ed.from], pt = pos[ed.to]
                if (!pf || !pt) continue
                var ex = pf.x - pt.x, ey = pf.y - pt.y
                var ds = Math.max(1, Math.hypot(ex, ey))
                var fa = (ds * ds) / k, ex2 = ex / ds, ey2 = ey / ds
                disp[ed.from].x -= ex2 * fa; disp[ed.from].y -= ey2 * fa
                disp[ed.to].x += ex2 * fa; disp[ed.to].y += ey2 * fa
            }
            var temp = 42 * (1 - iter / 120)
            for (var n = 0; n < ns.length; ++n) {
                var dd = disp[ns[n]]
                var dl = Math.max(1, Math.hypot(dd.x, dd.y))
                var lim = Math.min(dl, temp)
                pos[ns[n]] = { x: pos[ns[n]].x + (dd.x / dl) * lim, y: pos[ns[n]].y + (dd.y / dl) * lim }
            }
        }
        positions = pos
        positionsRev++
        edgeLayer.requestPaint()
    }
    // Recall the saved Custom arrangement (falls back to circular if none saved).
    function recallCustomLayout() {
        var m = customLayout2d, any = false, pos = {}, ns = names()
        for (var i = 0; i < ns.length; ++i) {
            if (m[ns[i]]) { pos[ns[i]] = { x: m[ns[i]].x, y: m[ns[i]].y }; any = true }
            else pos[ns[i]] = positions[ns[i]] || { x: vcx, y: vcy }
        }
        if (!any) { layoutCircular(); return }
        positions = pos
        positionsRev++
        edgeLayer.requestPaint()
    }
    // Chooser entry point (StylePanel's Layout combobox).
    function applyLayout2d(kind) {
        layout2d = kind
        userArranged = (kind === "custom")
        if (kind === "grid") layoutGrid()
        else if (kind === "force") layoutForce()
        else if (kind === "custom") recallCustomLayout()
        else layoutCircular()
        fit()
    }
    // Snapshot the current arrangement as the Custom layout.
    function saveCustomLayout2d() {
        var m = {}, ns = names()
        for (var i = 0; i < ns.length; ++i) m[ns[i]] = { x: nodeX(ns[i]), y: nodeY(ns[i]) }
        customLayout2d = m
        layout2d = "custom"
        viewChanged()
    }
    function relayout() { userArranged = false; layoutCircular(); fit() }
    function zoomBy(f) { zoom = Math.max(0.3, Math.min(3, zoom * f)); edgeLayer.requestPaint() }
    // Repaint the edge layer from a child component (GraphNodes2D node-drag) that
    // can't see the `edgeLayer` id directly.
    function repaintEdges() { edgeLayer.requestPaint() }

    // Render the current 2D diagram to standalone SVG text (static layout, no run
    // highlight). The builder lives in SvgExport.js and reads this view + Theme.
    function exportSvg() { return SvgExport.buildSvg(gv, Theme) }

    // Zoom + pan so the node bounding box (with margin for the labels above) is
    // centred in the viewport. Uses the live width/height, so it is correct whenever
    // it runs — called after layout and on every resize.
    function fit() {
        if (width <= 0 || height <= 0) return
        var ns = names()
        var minX = 1e9, minY = 1e9, maxX = -1e9, maxY = -1e9
        for (var i = 0; i < ns.length; ++i) {
            var p = positions[ns[i]]
            if (!p) continue
            if (p.x < minX) minX = p.x
            if (p.x > maxX) maxX = p.x
            if (p.y < minY) minY = p.y
            if (p.y > maxY) maxY = p.y
        }
        if (minX > maxX) { zoom = 1; panX = 0; panY = 0; edgeLayer.requestPaint(); return }
        var padX = nodeR + 44, padTop = nodeR + 74, padBottom = nodeR + 32
        var bx = minX - padX, by = minY - padTop
        var bw = (maxX + padX) - bx, bh = (maxY + padBottom) - by
        var z = Math.max(0.3, Math.min(1.4, Math.min(width / Math.max(1, bw), height / Math.max(1, bh))))
        zoom = z
        panX = (width - bw * z) / 2 - bx * z
        panY = (height - bh * z) / 2 - by * z
        edgeLayer.requestPaint()
    }

    property bool userArranged: false   // true once the user drags a node

    Component.onCompleted: { layout(); buildEdges(); Qt.callLater(fit) }
    onWidthChanged: if (!userArranged) fit()
    onHeightChanged: if (!userArranged) fit()

    Connections {
        target: gv.vm
        function onDefinitionChanged() {
            gv.layout()
            gv.buildEdges()
            if (!gv.userArranged) gv.fit()
        }
        function onRunChanged() { edgeLayer.requestPaint() }
        function onStepped() { edgeLayer.requestPaint(); gv.startToken() }
    }

    NumberAnimation {
        id: tokenAnim
        target: gv
        property: "tokenT"
        from: 0; to: 1
        easing.type: Easing.InOutQuad
        onFinished: gv.tokenOn = false
    }

    // --- background grid (world-aligned, tracks pan/zoom) -------------------
    GraphGrid2D { gv: gv }

    // --- edges (curves + arrowheads only) -----------------------------------
    // Id kept as `edgeLayer` so the view's many edgeLayer.requestPaint() callers resolve.
    GraphEdges2D { id: edgeLayer; gv: gv }

    // --- background pan / zoom ----------------------------------------------
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton
        property real lastX: 0
        property real lastY: 0
        property bool panning: false
        // Pressing the canvas also pulls keyboard focus off any Build/Run-word text
        // box (onto the view), so the single-key transport shortcuts (Space / arrows
        // / Home) fire instead of typing into the field.
        onPressed: function (m) { lastX = m.x; lastY = m.y; panning = true; gv.selected = ""; gv.forceActiveFocus() }
        onReleased: panning = false
        onPositionChanged: function (m) {
            if (!panning) return
            gv.panX += m.x - lastX
            gv.panY += m.y - lastY
            lastX = m.x; lastY = m.y
            edgeLayer.requestPaint()
        }
        onWheel: function (w) { gv.zoomBy(w.angleDelta.y > 0 ? 1.1 : 1 / 1.1) }
    }

    // --- nodes (draggable state circles) ------------------------------------
    GraphNodes2D { gv: gv }

    // --- edge labels (crisp QML chips, above nodes, clamped on-screen) -------
    GraphEdgeLabels2D { gv: gv }

    // --- run token (animates along the firing edge) -------------------------
    GraphToken2D { gv: gv }
}
