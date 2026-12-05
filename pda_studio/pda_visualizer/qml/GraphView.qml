pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import PdaStudio

// Focused 2D canvas for a PDA: states as circles, transitions as curved edges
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
    function layout() {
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
    function relayout() { userArranged = false; layout(); fit() }
    function zoomBy(f) { zoom = Math.max(0.3, Math.min(3, zoom * f)); edgeLayer.requestPaint() }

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
    Canvas {
        id: grid
        anchors.fill: parent
        visible: gv.showGrid
        renderStrategy: Canvas.Immediate
        renderTarget: Canvas.Image
        // Same fixed slate grid colours as fsm_visualizer — a mid-tone that reads on
        // both the light and dark canvas (minor ~13% alpha, major ~27%).
        readonly property color cMinor: "#22334155"
        readonly property color cMajor: "#44334155"
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        Connections {
            target: gv
            function onPanXChanged() { grid.requestPaint() }
            function onPanYChanged() { grid.requestPaint() }
            function onZoomChanged() { grid.requestPaint() }
        }
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            if (!gv.showGrid) return
            var z = gv.zoom, cell = gv.gridStep * z
            if (cell < 6) return                 // too dense to help
            var ox = gv.panX, oy = gv.panY       // screen pos of world origin (top-left transform)
            function first(o, s) { var f = o % s; return f > 0 ? f - s : f }
            function lines(step, col) {
                ctx.beginPath()
                ctx.lineWidth = 1
                ctx.strokeStyle = col
                for (var x = first(ox, step); x <= width; x += step) {
                    var rx = Math.round(x) + 0.5
                    ctx.moveTo(rx, 0); ctx.lineTo(rx, height)
                }
                for (var y = first(oy, step); y <= height; y += step) {
                    var ry = Math.round(y) + 0.5
                    ctx.moveTo(0, ry); ctx.lineTo(width, ry)
                }
                ctx.stroke()
            }
            lines(cell, grid.cMinor)              // minor every cell
            lines(cell * 5, grid.cMajor)          // major every 5 cells
        }
    }

    // --- edges (curves + arrowheads only) -----------------------------------
    Canvas {
        id: edgeLayer
        anchors.fill: parent
        renderStrategy: Canvas.Threaded

        function arrowHead(ctx, fx, fy, tx, ty, color) {
            var ang = Math.atan2(ty - fy, tx - fx)
            var h = 11
            ctx.fillStyle = color
            ctx.beginPath()
            ctx.moveTo(tx, ty)
            ctx.lineTo(tx - h * Math.cos(ang - 0.4), ty - h * Math.sin(ang - 0.4))
            ctx.lineTo(tx - h * Math.cos(ang + 0.4), ty - h * Math.sin(ang + 0.4))
            ctx.closePath()
            ctx.fill()
        }

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            ctx.save()
            ctx.translate(gv.panX, gv.panY)
            ctx.scale(gv.zoom, gv.zoom)

            // initial-state entry marker
            if (gv.vm && gv.vm.initialState && gv.positions[gv.vm.initialState]) {
                var ip = gv.positions[gv.vm.initialState]
                var R = gv.nodeRadius(gv.vm.initialState)
                ctx.strokeStyle = gv.cInitial
                ctx.lineWidth = 2.5
                ctx.beginPath()
                ctx.moveTo(ip.x - R - 28, ip.y)
                ctx.lineTo(ip.x - R - 2, ip.y)
                ctx.stroke()
                edgeLayer.arrowHead(ctx, ip.x - R - 28, ip.y, ip.x - R - 2, ip.y, gv.cInitial)
            }

            for (var i = 0; i < gv.edges.length; ++i) {
                var e = gv.edges[i]
                var g = gv.edgeGeom(e)
                if (!g) continue
                var active = gv.isActive(e)
                var color = active ? gv.cEdgeActive : gv.cEdge
                ctx.strokeStyle = color
                ctx.lineWidth = active ? 3 : 1.8

                if (g.self) {
                    ctx.beginPath()
                    ctx.moveTo(g.cx - 13, g.cy)
                    ctx.bezierCurveTo(g.cx - 42, g.cy - 54, g.cx + 42, g.cy - 54, g.cx + 13, g.cy)
                    ctx.stroke()
                    edgeLayer.arrowHead(ctx, g.cx + 34, g.cy - 30, g.cx + 13, g.cy, color)
                } else {
                    ctx.beginPath()
                    ctx.moveTo(g.sx, g.sy)
                    ctx.quadraticCurveTo(g.mx, g.my, g.ex, g.ey)
                    ctx.stroke()
                    edgeLayer.arrowHead(ctx, g.mx, g.my, g.ex, g.ey, color)
                }
            }
            ctx.restore()
        }
    }

    // --- background pan / zoom ----------------------------------------------
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton
        property real lastX: 0
        property real lastY: 0
        property bool panning: false
        onPressed: function (m) { lastX = m.x; lastY = m.y; panning = true; gv.selected = "" }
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

    // --- nodes --------------------------------------------------------------
    Repeater {
        model: gv.vm ? gv.vm.states : []
        delegate: Item {
            id: node
            required property string modelData
            property bool isCurrent: gv.vm && gv.vm.built && gv.vm.current === modelData
            property real r: (gv.sizesRev, gv.nodeRadius(modelData))
            width: 2 * r * gv.zoom
            height: 2 * r * gv.zoom
            x: (gv.positionsRev, gv.panX + gv.nodeX(modelData) * gv.zoom - r * gv.zoom)
            y: (gv.positionsRev, gv.panY + gv.nodeY(modelData) * gv.zoom - r * gv.zoom)
            transformOrigin: Item.Center

            // Pulse when this state becomes the current one.
            onIsCurrentChanged: if (isCurrent) pulseAnim.restart()
            SequentialAnimation {
                id: pulseAnim
                NumberAnimation { target: node; property: "scale"; from: 1.0; to: 1.16; duration: 110; easing.type: Easing.OutQuad }
                NumberAnimation { target: node; property: "scale"; to: 1.0; duration: 160; easing.type: Easing.InQuad }
            }

            Rectangle {
                anchors.fill: parent
                radius: width / 2
                color: (gv.fillsRev, node.isCurrent ? gv.cCurrent : gv.stateFillColor(node.modelData))
                border.color: gv.selected === node.modelData ? Theme.accent : gv.cStateBorder
                border.width: (gv.selected === node.modelData ? 3 : 2)
                Behavior on color { ColorAnimation { duration: 140 } }
            }
            Rectangle {
                visible: gv.isAccept(node.modelData)
                anchors.centerIn: parent
                width: parent.width - 9 * gv.zoom
                height: parent.height - 9 * gv.zoom
                radius: width / 2
                color: "transparent"
                border.color: gv.cAccept
                border.width: 2
            }
            Label {
                anchors.centerIn: parent
                text: node.modelData
                color: gv.cStateText
                font.pixelSize: 15 * gv.zoom
                font.bold: true
            }
            MouseArea {
                anchors.fill: parent
                drag.axis: Drag.XAndYAxis
                property bool moved: false
                onPressed: { gv.selected = node.modelData; moved = false }
                onReleased: if (moved) gv.viewChanged()
                onPositionChanged: function (m) {
                    if (!pressed) return
                    if (!moved) { gv.pushUndoRequested(); moved = true }   // snapshot once per drag
                    gv.userArranged = true
                    var p = gv.positions
                    p[node.modelData] = {
                        x: (node.x + m.x - gv.panX) / gv.zoom,
                        y: (node.y + m.y - gv.panY) / gv.zoom
                    }
                    gv.positions = p
                    gv.positionsRev++
                    edgeLayer.requestPaint()
                }
            }
        }
    }

    // --- edge labels (crisp QML chips, above nodes, clamped on-screen) -------
    Repeater {
        model: gv.edges
        delegate: Item {
            id: lbl
            required property var modelData
            property bool active: gv.isActive(modelData)
            width: chip.width
            height: chip.height
            z: 50
            x: (gv.positionsRev, Math.max(4, Math.min(gv.width - width - 4,
                   gv.panX + gv.labelWorld(modelData).x * gv.zoom - width / 2)))
            y: (gv.positionsRev, Math.max(4, Math.min(gv.height - height - 4,
                   gv.panY + gv.labelWorld(modelData).y * gv.zoom - height / 2)))

            Rectangle {
                id: chip
                width: labelCol.width + 12
                height: labelCol.height + 7
                radius: 5
                color: Theme.labelBg
                border.color: lbl.active ? gv.cEdgeActive : Theme.labelBorder
                border.width: lbl.active ? 2 : 1
                Column {
                    id: labelCol
                    anchors.centerIn: parent
                    spacing: 1
                    Repeater {
                        model: lbl.modelData.labels
                        delegate: Text {
                            required property string modelData
                            text: modelData
                            color: lbl.active ? gv.cEdgeActive : gv.cLabel
                            font.pixelSize: 12
                            font.family: "Consolas"
                        }
                    }
                }
            }
        }
    }

    // --- run token (animates along the firing edge) -------------------------
    Item {
        id: tokenItem
        visible: gv.tokenOn
        z: 60
        width: 18 * gv.zoom * gv.tokenScale
        height: width
        x: (gv.tokenT, gv.panX + gv.tokenWorld().x * gv.zoom - width / 2)
        y: (gv.tokenT, gv.panY + gv.tokenWorld().y * gv.zoom - height / 2)

        // Comet trail: a larger soft halo behind the head.
        Rectangle {
            visible: gv.tokenStyle === "comet"
            anchors.centerIn: parent
            width: parent.width * 1.9; height: width; radius: width / 2
            color: gv.cToken; opacity: 0.25
        }
        // Dot / Ring / Comet-head: a circle (ring = outline only).
        Rectangle {
            visible: gv.tokenStyle !== "chevron"
            anchors.fill: parent
            radius: width / 2
            color: gv.tokenStyle === "ring" ? "transparent" : gv.cToken
            border.color: gv.tokenStyle === "ring" ? gv.cToken : "#ffffff"
            border.width: Math.max(1, (gv.tokenStyle === "ring" ? 3 : 2) * gv.zoom)
        }
        // Chevron: a triangle pointing along the direction of travel.
        Canvas {
            id: chev
            visible: gv.tokenStyle === "chevron"
            anchors.fill: parent
            rotation: (gv.tokenT, gv.tokenAngle())
            Connections { target: gv; function onTokenTChanged() { chev.requestPaint() } }
            onPaint: {
                var c = getContext("2d"); c.reset()
                c.fillStyle = gv.cToken
                c.strokeStyle = "#ffffff"; c.lineWidth = 1.5
                c.beginPath()
                c.moveTo(width, height / 2)
                c.lineTo(0, 2)
                c.lineTo(width * 0.4, height / 2)
                c.lineTo(0, height - 2)
                c.closePath(); c.fill(); c.stroke()
            }
        }
    }
}
