pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Shapes

// Edge layer for the 2D view: retained QtQuick.Shapes geometry (GPU), not a large
// repainted Canvas image. Each edge is a cubic ShapePath + a filled arrowhead;
// they bind to node positions (gv.rev) and the hot transition, so they update
// reactively with no per-frame bitmap. Plus the initial-state stub arrow.
// `requestPaint` is a no-op kept so the existing callers stay valid. Extracted
// from GraphView2D.qml; reads the view through `gv`.
Item {
    id: edges
    property var gv

    anchors.fill: parent        // path coords are content coords
    function requestPaint() {}
    // Initial-state stub geometry, exposed so the view's stub-editing handles can
    // position themselves (null when there's no initial state / it's off-screen).
    readonly property var stubGeom: initialStub.s

    Repeater {
        model: edges.gv.shownTrans          // sliced during a load ramp (see renderCount)
        delegate: Shape {
            id: es
            required property var modelData
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            readonly property bool selfLoop: modelData.from === modelData.to
            readonly property bool hot: edges.gv.groupHot(modelData)
            readonly property color col: hot ? edges.gv.currentColor : edges.gv.edgeColorEff
            // Cubic control points in content coords (a quad edge is lifted to
            // an equivalent cubic). Recomputes on move / style / curvature.
            readonly property var c: {
                edges.gv.rev; edges.gv.edgeStyle; edges.gv.curvature;
                var pf = edges.gv.posOf(modelData.from), pt = edges.gv.posOf(modelData.to);
                if (pf.x < -900 || pt.x < -900) return null;
                if (selfLoop) {
                    var sp = edges.gv.selfParams(modelData), sg = edges.gv.selfGeom(pf, sp.a, sp.r, edges.gv.nodeRadius(modelData.from));
                    return { sx: sg.sx, sy: sg.sy, c1x: sg.csx, c1y: sg.csy,
                        c2x: sg.cex, c2y: sg.cey, ex: sg.ex, ey: sg.ey };
                }
                var g = edges.gv.edgeGeom(modelData);
                return { sx: g.sx, sy: g.sy,
                    c1x: g.sx + 2 / 3 * (g.mx - g.sx), c1y: g.sy + 2 / 3 * (g.my - g.sy),
                    c2x: g.ex + 2 / 3 * (g.mx - g.ex), c2y: g.ey + 2 / 3 * (g.my - g.ey),
                    ex: g.ex, ey: g.ey };
            }
            readonly property var ah: {        // arrowhead triangle along the end tangent
                if (!c) return null;
                var dx = c.ex - c.c2x, dy = c.ey - c.c2y, l = Math.hypot(dx, dy); if (l < 0.001) l = 1;
                dx /= l; dy /= l;
                var a = 11, w = 6, bx = c.ex - dx * a, by = c.ey - dy * a, nx = -dy, ny = dx;
                return { tx: c.ex, ty: c.ey, lx: bx + nx * w, ly: by + ny * w, rx: bx - nx * w, ry: by - ny * w };
            }
            // Only the group representative draws; parallel symbols between the same
            // pair of states share this one arrow (their symbols merge into the label).
            visible: c !== null && edges.gv.isPrimaryEdge(modelData)
            readonly property real coreW: (es.hot ? 2.6 : 1.5) * edges.gv.edgeWidthScale

            // Neon glow halo: a wider, translucent copy of the stroke behind the
            // bright core (faux bloom). Zero width when glow is off, so no cost.
            ShapePath {
                strokeColor: Qt.rgba(es.col.r, es.col.g, es.col.b, edges.gv.glowStrength)
                strokeWidth: edges.gv.glow ? es.coreW + edges.gv.glowWidth : 0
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

    // Initial-state stub arrow.
    Shape {
        id: initialStub
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        readonly property var s: {
            edges.gv.rev;
            if (!edges.gv.ctl) return null;
            var nm = edges.gv.ctl.initialState;
            var ip = edges.gv.posOf(nm);
            if (ip.x < -900) return null;
            var ox, oy;
            var ovr = edges.gv.startAngle[nm];
            if (ovr !== undefined) {
                // User-set direction: point the stub outward along the saved angle.
                ox = Math.cos(ovr); oy = Math.sin(ovr);
            } else {
                // Default: radially away from the canvas centre.
                ox = ip.x - edges.gv.width / 2; oy = ip.y - edges.gv.height / 2;
                var ol = Math.hypot(ox, oy);
                if (ol < 1) { ox = 0; oy = -1; ol = 1; }
                ox /= ol; oy /= ol;
            }
            var inr = edges.gv.nodeRadius(nm);   // per-state radius of the initial state
            var sX = ip.x + ox * (inr + 30), sY = ip.y + oy * (inr + 30);
            var eX = ip.x + ox * (inr + 3), eY = ip.y + oy * (inr + 3);
            var dx = eX - sX, dy = eY - sY, l = Math.hypot(dx, dy); if (l < 0.001) l = 1;
            dx /= l; dy /= l;
            var a = 11, w = 6, bx = eX - dx * a, by = eY - dy * a, nx = -dy, ny = dx;
            return { sX: sX, sY: sY, eX: eX, eY: eY, lx: bx + nx * w, ly: by + ny * w, rx: bx - nx * w, ry: by - ny * w };
        }
        visible: s !== null
        ShapePath {   // neon glow halo behind the stub (zero width when glow off)
            strokeColor: Qt.rgba(edges.gv.initialColor.r, edges.gv.initialColor.g, edges.gv.initialColor.b, edges.gv.glowStrength)
            strokeWidth: edges.gv.glow ? 2 + edges.gv.glowWidth : 0
            fillColor: "transparent"; capStyle: ShapePath.RoundCap
            startX: initialStub.s ? initialStub.s.sX : 0
            startY: initialStub.s ? initialStub.s.sY : 0
            PathLine { x: initialStub.s ? initialStub.s.eX : 0; y: initialStub.s ? initialStub.s.eY : 0 }
        }
        ShapePath {
            strokeColor: edges.gv.initialColor; strokeWidth: 2; fillColor: "transparent"; capStyle: ShapePath.RoundCap
            startX: initialStub.s ? initialStub.s.sX : 0
            startY: initialStub.s ? initialStub.s.sY : 0
            PathLine { x: initialStub.s ? initialStub.s.eX : 0; y: initialStub.s ? initialStub.s.eY : 0 }
        }
        ShapePath {
            strokeWidth: 0; fillColor: edges.gv.initialColor
            startX: initialStub.s ? initialStub.s.eX : 0
            startY: initialStub.s ? initialStub.s.eY : 0
            PathLine { x: initialStub.s ? initialStub.s.lx : 0; y: initialStub.s ? initialStub.s.ly : 0 }
            PathLine { x: initialStub.s ? initialStub.s.rx : 0; y: initialStub.s ? initialStub.s.ry : 0 }
            PathLine { x: initialStub.s ? initialStub.s.eX : 0; y: initialStub.s ? initialStub.s.eY : 0 }
        }
    }
}
