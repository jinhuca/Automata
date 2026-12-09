pragma ComponentBehavior: Bound

import QtQuick
import QtQuick3D

// Edge layer for the 3D view: per-transition tube shaft (1 segment straight, N
// curved) + cone arrowhead, self-loop ring, and a billboarded symbol label.
// Extracted from GraphView3D.qml; `root` is the GraphView3D instance (so the
// moved bindings keep their `root.*` references unchanged).
Repeater3D {
    id: edges3d
    property var root

    model: root.ctl ? root.ctl.transitions : []
    delegate: Node {
        id: edge
        required property int index
        required property var modelData
        readonly property bool isSelf: modelData.from === modelData.to
        readonly property string key: root.edgeKey(modelData)
        readonly property bool sel: root.selectedEdge === edge.key
        // The transitions that fired on the last step (amber highlight) — a merged
        // edge lights when ANY of its symbols fired.
        readonly property bool hot: root.groupHot(modelData)
        readonly property color col: edge.hot ? root.colCurrent
                                              : (root.edgeColors[edge.key] !== undefined) ? root.edgeColors[edge.key]
                                                                                          : edge.sel ? root.colToken : root.colEdgeEff
        // Neon: emit in the edge's own hue so the thin tubes/arrows glow and bloom
        // against the dark scene. Zero (no emissive) in every other theme.
        readonly property vector3d glowEmis: root.glow ? Qt.vector3d(edge.col.r * 1.5, edge.col.g * 1.5, edge.col.b * 1.5)
                                                       : Qt.vector3d(0, 0, 0)
        readonly property var ev: (root.posRev, root.nodeScale, root.edge3dStyle, root.curvature3d,
                                   edge.isSelf ? null : root.edgeXform(modelData.from, modelData.to, edge.key))
        readonly property var loop: (root.posRev, root.nodeScale, edge.isSelf ? root.selfLoopGeom(modelData.from, index, edge.key) : null)
        // Only the group representative draws; parallel symbols between the same pair
        // of states (and all self-loops on one node) share this one tube/ring and
        // merge their symbols into the label.
        visible: (ev !== null || loop !== null) && root.isPrimaryEdge(modelData)
        Repeater3D {   // edge shaft: 1 segment when straight, N when curved.
            // Drive by segment COUNT (not the array) so moving a node only
            // updates the existing Models' transforms instead of destroying and
            // recreating them every frame — the latter froze the UI at scale.
            model: edge.ev ? edge.ev.segs.length : 0
            delegate: Model {
                required property int index
                readonly property var seg: edge.ev.segs[index]
                source: "#Cylinder"
                pickable: root.dragName === "" && root.edgeDrag === ""   // off during drags: cheaper picks
                objectName: "edge:" + edge.key
                position: seg.mid
                rotation: seg.quat
                scale: Qt.vector3d(0.045 * root.edgeScale, seg.len / 100, 0.045 * root.edgeScale)
                materials: PrincipledMaterial { baseColor: edge.col; roughness: 0.7; emissiveFactor: edge.glowEmis }
            }
        }
        Model {   // edge arrowhead
            source: "#Cone"
            visible: edge.ev !== null
            pickable: root.dragName === "" && root.edgeDrag === ""   // off during drags: cheaper picks
            objectName: "edge:" + edge.key
            position: edge.ev ? edge.ev.headPos : Qt.vector3d(0, 0, 0)
            rotation: edge.ev ? edge.ev.headQuat : Qt.quaternion(1, 0, 0, 0)
            scale: Qt.vector3d(0.10 * root.edgeScale, 0.18 * root.arrowScale3d, 0.10 * root.edgeScale)
            materials: PrincipledMaterial { baseColor: edge.col; roughness: 0.7; emissiveFactor: edge.glowEmis }
        }
        Repeater3D {   // self-loop ring — drive by count (see edge shaft note)
            model: edge.loop ? edge.loop.segs.length : 0
            delegate: Model {
                required property int index
                readonly property var seg: edge.loop.segs[index]
                source: "#Cylinder"
                pickable: root.dragName === "" && root.edgeDrag === ""   // off during drags: cheaper picks
                objectName: "edge:" + edge.key
                position: seg.mid
                rotation: seg.quat
                scale: Qt.vector3d(0.038 * root.edgeScale, seg.len / 100, 0.038 * root.edgeScale)
                materials: PrincipledMaterial { baseColor: edge.col; roughness: 0.7; emissiveFactor: edge.glowEmis }
            }
        }
        Model {   // self-loop arrowhead
            source: "#Cone"
            visible: edge.loop !== null
            pickable: root.dragName === "" && root.edgeDrag === ""   // off during drags: cheaper picks
            objectName: "edge:" + edge.key
            position: edge.loop ? edge.loop.headPos : Qt.vector3d(0, 0, 0)
            rotation: edge.loop ? edge.loop.headQuat : Qt.quaternion(1, 0, 0, 0)
            scale: Qt.vector3d(0.095 * root.edgeScale, 0.17 * root.arrowScale3d, 0.095 * root.edgeScale)
            materials: PrincipledMaterial { baseColor: edge.col; roughness: 0.7; emissiveFactor: edge.glowEmis }
        }
        Node {    // symbol label (billboarded) — straight or self-loop
            visible: root.showEdgeLabels3d
            readonly property vector3d off: (root.posRev, root.edgeLabelOffset(edge.key))
            // De-overlap nudge (root.labelAdj3d) separates labels that pile up; the
            // user's own edgeLabelOffset (off) is still added on top.
            readonly property vector3d lp: (root.labelAdj3d, (edge.ev ? root.samplePath(edge.ev.path, root.labelAlong).plus(Qt.vector3d(0, 12, 0))
                                                    : (edge.loop ? edge.loop.labelPos : Qt.vector3d(0, 0, 0))).plus(off).plus(root.labelAdjOffset(edge.key)))
            position: lp
            eulerRotation.y: root.faceYaw(lp.x, lp.z)
            scale: root.labelScale(lp)   // constant on-screen size (near == far)
            // Invisible pickable quad behind the pill, tagged with this edge's key, so
            // clicking the LABEL selects the edge for layout editing — matching the 2D
            // canvas (where the label pill is the click target). "#Rectangle" is a
            // 100×100 plane centred at the origin; scale it to the pill's footprint
            // (same local units as the embedded 2D item) and keep it a hair behind the
            // text so it never occludes it. Only rendered/picked while labels show.
            Model {
                source: "#Rectangle"
                objectName: "edge:" + edge.key
                pickable: root.dragName === "" && root.edgeDrag === ""
                position: Qt.vector3d(0, 0, -0.5)
                scale: Qt.vector3d((lbl3d.implicitWidth + 12) / 100, (lbl3d.implicitHeight + 6) / 100, 1)
                materials: PrincipledMaterial {
                    baseColor: "transparent"
                    alphaMode: PrincipledMaterial.Blend
                    lighting: PrincipledMaterial.NoLighting
                }
            }
            // Backing pill (like the 2D label) so a merged label ("a, b, c") stays
            // legible against the tubes and scene behind it. Centred on the label point.
            Rectangle {
                x: -width / 2; y: -height / 2
                width: lbl3d.implicitWidth + 12
                height: lbl3d.implicitHeight + 6
                radius: 4
                color: root.colPaneBg
                border.color: edge.sel || edge.hot ? edge.col : root.colPaneBorder
                border.width: 1
                Text {
                    id: lbl3d
                    anchors.centerIn: parent
                    text: (root.transducerOverlay, root.transducerEdgeOut, root.groupLabel(edge.modelData))
                    color: root.edgeLabelColorFor(edge.key)
                    font.pixelSize: root.edgeLabelSize; font.bold: true
                }
            }
        }
    }
}
