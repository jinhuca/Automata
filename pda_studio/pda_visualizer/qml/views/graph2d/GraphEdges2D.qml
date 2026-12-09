pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import PdaStudio

// Edge layer for the 2D PDA view: retained QtQuick.Shapes geometry (GPU) rather
// than a repainted Canvas. Each grouped transition is a cubic ShapePath + a filled
// arrowhead; the initial-state entry marker is a straight stub + arrowhead. All
// paths bind to the view (node positions, edge style/curvature, the firing edge),
// so they update reactively — `requestPaint()` is kept as a no-op so the view's
// existing callers stay valid. Under the neon theme each stroke gets a wider,
// translucent halo behind the bright core (faux bloom); zero width otherwise.
//
// Geometry is authored in WORLD coordinates (identical to the old Canvas); the
// `content` item applies the view's pan/zoom, so a world point w maps to screen
// panX/panY + zoom*w — matching every other 2D layer. Extracted from
// GraphView2D.qml; reads the view through `gv`, id kept as `edgeLayer`.
Item {
    id: edgeLayer
    property var gv

    anchors.fill: parent
    function requestPaint() {}   // no-op: the Shapes below bind to gv reactively

    // Build an arrowhead triangle (tip at tx,ty, pointing away from fx,fy). Matches
    // the old Canvas arrowHead: length 11, half-angle 0.4 rad.
    function arrowHead(fx, fy, tx, ty) {
        var ang = Math.atan2(ty - fy, tx - fx), h = 11;
        return { tx: tx, ty: ty,
                 lx: tx - h * Math.cos(ang - 0.4), ly: ty - h * Math.sin(ang - 0.4),
                 rx: tx - h * Math.cos(ang + 0.4), ry: ty - h * Math.sin(ang + 0.4) };
    }

    // Pan/zoom wrapper: children draw in world coords, this maps world -> screen.
    Item {
        id: content
        width: edgeLayer.width
        height: edgeLayer.height
        transformOrigin: Item.TopLeft
        x: edgeLayer.gv.panX
        y: edgeLayer.gv.panY
        scale: edgeLayer.gv.zoom

        // ---- transition edges (one grouped curve per (from,to)) ----
        Repeater {
            model: edgeLayer.gv.edges
            delegate: Shape {
                id: es
                required property var modelData
                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer

                readonly property bool active: edgeLayer.gv.vm
                    && edgeLayer.gv.vm.lastFrom === modelData.from
                    && edgeLayer.gv.vm.lastTo === modelData.to
                readonly property color col: active ? edgeLayer.gv.cEdgeActive : edgeLayer.gv.cEdge
                readonly property real coreW: (active ? 3 : 1.8) * edgeLayer.gv.edgeWidthScale

                // Unified cubic (+ arrowhead endpoints) in world coords. A normal
                // quadratic edge is lifted to the equivalent cubic. Reads the view's
                // reactive geometry inputs so it recomputes on move / style / size.
                readonly property var c: {
                    edgeLayer.gv.positionsRev; edgeLayer.gv.sizesRev;
                    edgeLayer.gv.edgeStyle; edgeLayer.gv.curvature;
                    var g = edgeLayer.gv.edgeGeom(modelData);
                    if (!g) return null;
                    if (g.self) {
                        // Canvas: M(cx-13,cy) C(cx-42,cy-54)(cx+42,cy-54)(cx+13,cy),
                        // arrow from (cx+34,cy-30) to (cx+13,cy).
                        return { sx: g.cx - 13, sy: g.cy, c1x: g.cx - 42, c1y: g.cy - 54,
                                 c2x: g.cx + 42, c2y: g.cy - 54, ex: g.cx + 13, ey: g.cy,
                                 afx: g.cx + 34, afy: g.cy - 30, atx: g.cx + 13, aty: g.cy };
                    }
                    return { sx: g.sx, sy: g.sy,
                             c1x: g.sx + 2 / 3 * (g.mx - g.sx), c1y: g.sy + 2 / 3 * (g.my - g.sy),
                             c2x: g.ex + 2 / 3 * (g.mx - g.ex), c2y: g.ey + 2 / 3 * (g.my - g.ey),
                             ex: g.ex, ey: g.ey, afx: g.mx, afy: g.my, atx: g.ex, aty: g.ey };
                }
                readonly property var ah: c ? edgeLayer.arrowHead(c.afx, c.afy, c.atx, c.aty) : null
                visible: c !== null

                // Neon glow halo (wider translucent copy behind the core; 0 when off).
                ShapePath {
                    strokeColor: Qt.rgba(es.col.r, es.col.g, es.col.b, Theme.glowStrength)
                    strokeWidth: Theme.glow ? es.coreW + Theme.glowWidth : 0
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    startX: es.c ? es.c.sx : 0
                    startY: es.c ? es.c.sy : 0
                    PathCubic {
                        x: es.c ? es.c.ex : 0; y: es.c ? es.c.ey : 0
                        control1X: es.c ? es.c.c1x : 0; control1Y: es.c ? es.c.c1y : 0
                        control2X: es.c ? es.c.c2x : 0; control2Y: es.c ? es.c.c2y : 0
                    }
                }
                // Bright core stroke.
                ShapePath {
                    strokeColor: es.col
                    strokeWidth: es.coreW
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    startX: es.c ? es.c.sx : 0
                    startY: es.c ? es.c.sy : 0
                    PathCubic {
                        x: es.c ? es.c.ex : 0; y: es.c ? es.c.ey : 0
                        control1X: es.c ? es.c.c1x : 0; control1Y: es.c ? es.c.c1y : 0
                        control2X: es.c ? es.c.c2x : 0; control2Y: es.c ? es.c.c2y : 0
                    }
                }
                // Filled arrowhead.
                ShapePath {
                    strokeWidth: 0
                    fillColor: es.col
                    startX: es.ah ? es.ah.tx : 0
                    startY: es.ah ? es.ah.ty : 0
                    PathLine { x: es.ah ? es.ah.lx : 0; y: es.ah ? es.ah.ly : 0 }
                    PathLine { x: es.ah ? es.ah.rx : 0; y: es.ah ? es.ah.ry : 0 }
                    PathLine { x: es.ah ? es.ah.tx : 0; y: es.ah ? es.ah.ty : 0 }
                }
            }
        }

        // ---- initial-state entry marker ----
        Shape {
            id: initialMark
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            // Canvas: line from (ip.x - R - 28, ip.y) to (ip.x - R - 2, ip.y) + arrow.
            readonly property var s: {
                edgeLayer.gv.positionsRev; edgeLayer.gv.sizesRev;
                var vm = edgeLayer.gv.vm;
                if (!vm || !vm.initialState || !edgeLayer.gv.positions[vm.initialState]) return null;
                var ip = edgeLayer.gv.positions[vm.initialState], R = edgeLayer.gv.nodeRadius(vm.initialState);
                var sX = ip.x - R - 28, eX = ip.x - R - 2;
                var a = edgeLayer.arrowHead(sX, ip.y, eX, ip.y);
                return { sX: sX, sY: ip.y, eX: eX, eY: ip.y, lx: a.lx, ly: a.ly, rx: a.rx, ry: a.ry };
            }
            visible: s !== null

            ShapePath {   // glow halo behind the stub (0 width when glow off)
                strokeColor: Qt.rgba(edgeLayer.gv.cInitial.r, edgeLayer.gv.cInitial.g,
                                     edgeLayer.gv.cInitial.b, Theme.glowStrength)
                strokeWidth: Theme.glow ? 2.5 + Theme.glowWidth : 0
                fillColor: "transparent"; capStyle: ShapePath.RoundCap
                startX: initialMark.s ? initialMark.s.sX : 0
                startY: initialMark.s ? initialMark.s.sY : 0
                PathLine { x: initialMark.s ? initialMark.s.eX : 0; y: initialMark.s ? initialMark.s.eY : 0 }
            }
            ShapePath {
                strokeColor: edgeLayer.gv.cInitial; strokeWidth: 2.5
                fillColor: "transparent"; capStyle: ShapePath.RoundCap
                startX: initialMark.s ? initialMark.s.sX : 0
                startY: initialMark.s ? initialMark.s.sY : 0
                PathLine { x: initialMark.s ? initialMark.s.eX : 0; y: initialMark.s ? initialMark.s.eY : 0 }
            }
            ShapePath {
                strokeWidth: 0; fillColor: edgeLayer.gv.cInitial
                startX: initialMark.s ? initialMark.s.eX : 0
                startY: initialMark.s ? initialMark.s.eY : 0
                PathLine { x: initialMark.s ? initialMark.s.lx : 0; y: initialMark.s ? initialMark.s.ly : 0 }
                PathLine { x: initialMark.s ? initialMark.s.rx : 0; y: initialMark.s ? initialMark.s.ry : 0 }
                PathLine { x: initialMark.s ? initialMark.s.eX : 0; y: initialMark.s ? initialMark.s.eY : 0 }
            }
        }
    }
}
