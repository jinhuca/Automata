pragma ComponentBehavior: Bound
import QtQuick
import QtQuick3D
import QtQuick3D.Helpers
import PdaStudio
import "Geometry3D.js" as G

// A focused 3D view of a PDA: states as spheres on a ring, transitions as
// tube + cone arrows with billboarded "input, pop → push" labels, the active state
// and last-fired edge highlighted. Orbit with the left mouse button, zoom with the
// wheel (QtQuick3D.Helpers.OrbitCameraController). The stack / input tape stay in
// the 2D HUD overlay (CanvasPanes) above both the 2D and 3D canvases.
//
// This is a deliberately self-contained, read-only visualiser — it shares the
// view-model with the 2D view but has its own ring layout. fsm_visualizer's
// larger 3D view adds in-scene node dragging, edge handles and an overlay style
// panel; those are a later parity step.
Item {
    id: root
    property var vm
    property color canvasBg: Theme.canvasBg

    property real nodeScale: 1.0                          // "State size" control
    readonly property real nr: 22 * nodeScale            // effective sphere radius (smaller default, matches fsm_studio)
    property var posMap: ({})                             // state name -> vector3d
    property int posRev: 0
    property real ringRadius: 180
    property var edges: []                                // [{ from, to, labels[], self }]

    // Styleable appearance (parallels GraphView2D; colour defaults follow Theme so
    // they track light/dark/neon until a picker override makes one static).
    property real edgeWidthScale: 1.0      // scales the shaft + arrowhead thickness
    property real labelScaleFactor: 1.0    // scales the billboard labels
    property string layout3d: "ring"       // "ring" | "sphere" | "grid"
    property bool showGround: true         // the faint ground reference plane
    property color cState:      Theme.nodeFill
    property color cCurrent:    Theme.currentFill
    property color cAccept:     Theme.acceptRing
    property color cInitial:    Theme.initialMark
    property color cEdge:       Theme.edge
    property color cEdgeActive: Theme.edgeActive
    property color cLabel:      Theme.labelText
    property color cStateText:  Theme.nodeText
    function colorForRole(role) {
        switch (role) {
        case "state":   return cState
        case "current": return cCurrent
        case "accept":  return cAccept
        case "initial": return cInitial
        case "edge":    return cEdge
        case "label":   return cLabel
        case "text":    return cStateText
        }
        return "#000000"
    }
    function setColorForRole(role, c) {
        switch (role) {
        case "state":   cState = c; break
        case "current": cCurrent = c; break
        case "accept":  cAccept = c; break
        case "initial": cInitial = c; break
        case "edge":    cEdge = c; break
        case "label":   cLabel = c; break
        case "text":    cStateText = c; break
        }
    }
    function resetColors() {
        cState      = Qt.binding(function () { return Theme.nodeFill })
        cCurrent    = Qt.binding(function () { return Theme.currentFill })
        cAccept     = Qt.binding(function () { return Theme.acceptRing })
        cInitial    = Qt.binding(function () { return Theme.initialMark })
        cEdge       = Qt.binding(function () { return Theme.edge })
        cEdgeActive = Qt.binding(function () { return Theme.edgeActive })
        cLabel      = Qt.binding(function () { return Theme.labelText })
        cStateText  = Qt.binding(function () { return Theme.nodeText })
    }

    function names() { return (vm && vm.states) ? vm.states : [] }
    function posOf(n) { var p = posMap[n]; return p ? p : Qt.vector3d(0, 0, 0) }
    function isActive(n) { return vm && vm.built && vm.current === n }
    function isFired(e) { return vm && vm.lastFrom === e.from && vm.lastTo === e.to }

    // Default layout = ring; layout() stays the name the view calls on rebuild.
    function layout() { applyLayout3d(layout3d) }
    function applyLayout3d(kind) {
        layout3d = kind
        if (kind === "sphere") layoutSphere()
        else if (kind === "grid") layoutGrid3D()
        else layoutRing()
    }
    // Circle in the XZ plane (y = 0), sized to the count.
    function layoutRing() {
        var ns = names()
        ringRadius = Math.max(120, ns.length * 55)
        var m = {}
        var total = Math.max(1, ns.length)
        for (var i = 0; i < ns.length; ++i) {
            var ang = (2 * Math.PI * i) / total
            m[ns[i]] = Qt.vector3d(ringRadius * Math.cos(ang), 0, ringRadius * Math.sin(ang))
        }
        posMap = m
        posRev++
    }
    // Fibonacci sphere — states spread evenly over a sphere surface.
    function layoutSphere() {
        var ns = names()
        var R = Math.max(140, ns.length * 38)
        ringRadius = R
        var m = {}, total = Math.max(1, ns.length)
        var off = 2 / total, inc = Math.PI * (3 - Math.sqrt(5))
        for (var i = 0; i < ns.length; ++i) {
            var y = i * off - 1 + off / 2
            var r = Math.sqrt(Math.max(0, 1 - y * y))
            var phi = i * inc
            m[ns[i]] = Qt.vector3d(R * Math.cos(phi) * r, R * y, R * Math.sin(phi) * r)
        }
        posMap = m
        posRev++
    }
    // Cuboid grid (states fill an n×n×n lattice centred on the origin).
    function layoutGrid3D() {
        var ns = names()
        var side = Math.max(1, Math.ceil(Math.cbrt(ns.length)))
        ringRadius = Math.max(140, side * 120)
        var gap = 130, m = {}, origin = (side - 1) * gap / 2
        for (var i = 0; i < ns.length; ++i) {
            var x = i % side
            var z = Math.floor(i / side) % side
            var yy = Math.floor(i / (side * side))
            m[ns[i]] = Qt.vector3d(x * gap - origin, yy * gap - origin, z * gap - origin)
        }
        posMap = m
        posRev++
    }
    // Group transitions by (from, to) so parallel rules share one arrow + label chip.
    function buildEdges() {
        var map = {}, order = []
        var list = vm ? vm.transitions : []
        for (var i = 0; i < list.length; ++i) {
            var t = list[i], key = t.from + "\u0000" + t.to
            if (!map[key]) { map[key] = { from: t.from, to: t.to, labels: [], self: t.from === t.to }; order.push(key) }
            map[key].labels.push(t.label)
        }
        edges = order.map(function (k) { return map[k] })
    }

    // Geometry of a straight edge from->to: shaft midpoint/length/orientation + the
    // arrowhead placement, all trimmed to the sphere surface. Null for self/invalid.
    function edgeGeom(from, to) {
        var a = posOf(from), b = posOf(to)
        var d = b.minus(a), len = d.length()
        if (len < 1e-3) return null
        var dir = d.times(1 / len)
        var start = a.plus(dir.times(nr))
        var end = b.minus(dir.times(nr + 20))
        return { mid: start.plus(end).times(0.5),
                 len: end.minus(start).length(),
                 quat: G.quatFromYTo(dir),
                 headPos: b.minus(dir.times(nr + 6)),
                 labelPos: start.plus(end).times(0.5).plus(Qt.vector3d(0, 26, 0)) }
    }

    // De-overlap edge labels that land on top of each other. The dominant case is a
    // reciprocal pair (a→b and b→a): both draw straight tubes along the *same* line, so
    // their joined-rule labels sit almost on the same point. Group edges by their
    // unordered {from,to} node pair (exactly what makes two straight edges collinear)
    // and stack same-group labels apart along world-Y. Self-loops are already merged
    // one-per-node, so they never collide and are skipped. Recomputes on layout /
    // edge-set / node-size change.
    readonly property var labelAdj3d: (posRev, edges, nodeScale, computeLabelAdj())
    function computeLabelAdj() {
        var n = edges.length, adj = []
        for (var i = 0; i < n; ++i) adj.push(Qt.vector3d(0, 0, 0))
        var buckets = {}
        for (var j = 0; j < n; ++j) {
            var e = edges[j]
            if (e.self) continue
            var key = (e.from < e.to) ? (e.from + "\u0000" + e.to) : (e.to + "\u0000" + e.from)
            if (!buckets[key]) buckets[key] = []
            buckets[key].push(j)
        }
        var gap = Math.max(52, nr * 1.9)       // vertical separation (labels can be multi-line)
        for (var k in buckets) {
            var idxs = buckets[k]
            if (idxs.length < 2) continue
            for (var m = 0; m < idxs.length; ++m)
                adj[idxs[m]] = Qt.vector3d(0, (m - (idxs.length - 1) / 2) * gap, 0)
        }
        return adj
    }
    function labelAdjOffset(i) {
        var a = labelAdj3d
        return (a && i >= 0 && i < a.length) ? a[i] : Qt.vector3d(0, 0, 0)
    }

    // Billboard helpers: yaw a label to face the camera; scale it so it stays roughly
    // constant on screen (grows with distance).
    function faceYaw(x, z) { return Math.atan2(cam.scenePosition.x - x, cam.scenePosition.z - z) * 180 / Math.PI }
    function labelScale(wp) {
        var dist = cam.scenePosition.minus(wp).length()
        var s = Math.max(0.5, Math.min(4.0, dist / 900)) * labelScaleFactor
        return Qt.vector3d(s, s, s)
    }

    function roleColor(n) {
        if (isActive(n)) return cCurrent
        if (vm && vm.acceptStates.indexOf(n) >= 0) return cAccept
        if (vm && vm.initialState === n) return cInitial
        return cState
    }

    Component.onCompleted: { layout(); buildEdges() }
    Connections {
        target: root.vm
        function onDefinitionChanged() { root.layout(); root.buildEdges() }
    }

    View3D {
        id: v3d
        anchors.fill: parent
        camera: cam
        environment: SceneEnvironment {
            clearColor: root.canvasBg
            backgroundMode: SceneEnvironment.Color
            antialiasingMode: SceneEnvironment.MSAA
            antialiasingQuality: SceneEnvironment.High
        }

        Node {
            id: camOrigin
            PerspectiveCamera {
                id: cam
                z: root.ringRadius * 2.4 + 200
                y: root.ringRadius * 0.9 + 120
                eulerRotation.x: -22
                clipFar: 20000
            }
        }

        DirectionalLight { eulerRotation.x: -35; eulerRotation.y: -40; brightness: 1.0 }
        DirectionalLight { eulerRotation.x: -140; eulerRotation.y: 40; brightness: 0.35 }

        // A faint ground plane for depth reference.
        Model {
            visible: root.showGround
            source: "#Rectangle"
            eulerRotation.x: -90
            scale: Qt.vector3d(root.ringRadius * 0.12, root.ringRadius * 0.12, 1)
            y: -root.nr - 4
            materials: PrincipledMaterial {
                baseColor: Qt.rgba(Theme.panelBorder.r, Theme.panelBorder.g, Theme.panelBorder.b, 0.12)
                lighting: PrincipledMaterial.NoLighting
                alphaMode: PrincipledMaterial.Blend
            }
        }

        // ---- states ----
        Repeater3D {
            model: root.names()
            delegate: Node {
                id: node
                required property string modelData
                position: (root.posRev, root.posOf(modelData))
                readonly property bool isCurrent: root.isActive(modelData)
                property real pulse: 1.0
                onIsCurrentChanged: if (isCurrent) pulseAnim.restart()
                SequentialAnimation {
                    id: pulseAnim
                    NumberAnimation { target: node; property: "pulse"; from: 1.0; to: 1.45; duration: 150; easing.type: Easing.OutQuad }
                    NumberAnimation { target: node; property: "pulse"; to: 1.0; duration: 240; easing.type: Easing.InQuad }
                }
                Model {
                    source: "#Sphere"
                    readonly property real s: 0.44 * root.nodeScale * node.pulse   // radius = 50·s = nr, kept in step with root.nr
                    scale: Qt.vector3d(s, s, s)
                    materials: PrincipledMaterial {
                        baseColor: root.roleColor(node.modelData)
                        emissiveFactor: node.isCurrent ? Qt.vector3d(0.35, 0.22, 0.0) : Qt.vector3d(0, 0, 0)
                        metalness: 0.1; roughness: 0.5
                    }
                }
                Node {   // billboard name label
                    readonly property vector3d wp: node.position.plus(Qt.vector3d(0, root.nr + 22, 0))
                    y: root.nr + 22
                    eulerRotation.y: root.faceYaw(node.position.x, node.position.z)
                    scale: root.labelScale(wp)
                    Text {
                        text: node.modelData
                        color: root.cStateText
                        font.pixelSize: 16; font.bold: true
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
                }
            }
        }

        // ---- transitions ----
        Repeater3D {
            model: root.edges
            delegate: Node {
                id: edge
                required property var modelData
                required property int index
                readonly property bool fired: root.isFired(modelData)
                readonly property color col: fired ? root.cEdgeActive : root.cEdge
                readonly property real ew: root.edgeWidthScale
                readonly property var g: (root.posRev, modelData.self ? null : root.edgeGeom(modelData.from, modelData.to))
                // Self-loop label anchor (above the node); straight-edge label from geom.
                readonly property vector3d selfLabel: root.posOf(modelData.from).plus(Qt.vector3d(0, root.nr + 44, 0))

                Model {   // shaft
                    visible: edge.g !== null
                    source: "#Cylinder"
                    position: edge.g ? edge.g.mid : Qt.vector3d(0, 0, 0)
                    rotation: edge.g ? edge.g.quat : Qt.quaternion(1, 0, 0, 0)
                    scale: Qt.vector3d(0.045 * edge.ew, edge.g ? edge.g.len / 100 : 0.01, 0.045 * edge.ew)
                    materials: PrincipledMaterial { baseColor: edge.col; roughness: 0.7 }
                }
                Model {   // arrowhead
                    visible: edge.g !== null
                    source: "#Cone"
                    position: edge.g ? edge.g.headPos : Qt.vector3d(0, 0, 0)
                    rotation: edge.g ? edge.g.quat : Qt.quaternion(1, 0, 0, 0)
                    scale: Qt.vector3d(0.10 * edge.ew, 0.2, 0.10 * edge.ew)
                    materials: PrincipledMaterial { baseColor: edge.col; roughness: 0.7 }
                }
                Model {   // self-loop marker (a small sphere above the node)
                    visible: edge.modelData.self
                    source: "#Sphere"
                    position: root.posOf(edge.modelData.from).plus(Qt.vector3d(0, root.nr + 18, 0))
                    scale: Qt.vector3d(0.11, 0.11, 0.11)
                    materials: PrincipledMaterial { baseColor: edge.col; roughness: 0.7 }
                }
                Node {   // billboard label (joined rule labels)
                    // De-overlap nudge (root.labelAdj3d) separates labels that pile up
                    // at a shared edge midpoint (e.g. a reciprocal a→b / b→a pair).
                    readonly property vector3d lp: (edge.g ? edge.g.labelPos : edge.selfLabel)
                                                   .plus(root.labelAdjOffset(edge.index))
                    position: lp
                    eulerRotation.y: root.faceYaw(lp.x, lp.z)
                    scale: root.labelScale(lp)
                    Text {
                        text: edge.modelData.labels.join("\n")
                        color: edge.fired ? root.cEdgeActive : root.cLabel
                        font.pixelSize: 13; font.family: "Consolas"
                        horizontalAlignment: Text.AlignHCenter
                        anchors.horizontalCenter: parent.horizontalCenter
                    }
                }
            }
        }
    }

    // Orbit the camera around the ring centre (LMB drag) + wheel zoom.
    OrbitCameraController {
        anchors.fill: v3d
        origin: camOrigin
        camera: cam
    }
}
