pragma ComponentBehavior: Bound

import QtQuick
import QtQuick3D

// State nodes for the 3D view: role-coloured sphere (pulses on (re)entry, emissive
// when active/selected) + a billboarded name label. Extracted from GraphView3D.qml;
// `root` is the GraphView3D instance (so the moved bindings keep their `root.*`
// references unchanged).
Repeater3D {
    id: nodes3d
    property var root

    model: root.states
    delegate: Node {
        id: node
        required property int index
        required property string modelData
        position: (root.posRev, root.posOf(modelData))
        readonly property bool isCurrent: root.isActive(modelData)
        readonly property bool isSelected: root.selected === modelData
        property real pulse: 1.0
        onIsCurrentChanged: if (isCurrent) pulseAnim.restart()
        SequentialAnimation {
            id: pulseAnim
            NumberAnimation { target: node; property: "pulse"; from: 1.0; to: 1.5; duration: 160; easing.type: Easing.OutQuad }
            NumberAnimation { target: node; property: "pulse"; to: 1.0; duration: 240; easing.type: Easing.InQuad }
        }
        Model {
            id: sphere
            source: "#Sphere"
            // During a node drag, make ALL spheres non-pickable so the only
            // pickable thing under the cursor is the ground plane — the drag
            // ray hits it directly and the per-move pick stays cheap at scale.
            // (Edge-handle drags keep spheres pickable: they read attach points.)
            pickable: root.dragName === ""
            objectName: "node:" + node.modelData
            // Per-state size multiplier (posRev dependency so it re-evaluates on edit).
            readonly property real szf: (root.posRev, root.nodeSizeFactor(node.modelData))
            scale: Qt.vector3d(0.6 * root.nodeScale * szf * node.pulse,
                               0.6 * root.nodeScale * szf * node.pulse,
                               0.6 * root.nodeScale * szf * node.pulse)
            // Effective role colour of this sphere, kept as a property so the neon
            // glow can emit in the node's own hue.
            readonly property color bc: node.isCurrent ? root.colCurrent
                                          : (root.stateColors[node.modelData] !== undefined) ? root.stateColors[node.modelData]
                                                                                             : (root.ctl && root.ctl.initialState === node.modelData) ? root.colInitial
                                                                                                                                                      : (root.ctl && root.ctl.acceptStates.indexOf(node.modelData) >= 0) ? root.colAccept
                                                                                                                                                                                                                         : root.colNodeEff
            materials: PrincipledMaterial {
                baseColor: sphere.bc
                // Neon: emit in the sphere's own hue so its bright core crosses the
                // scene's HDR glow threshold and blooms (active/selected brighter).
                // Other themes keep only the subtle active/selected emissive.
                readonly property real gk: (node.isCurrent || node.isSelected) ? 2.4 : 1.55
                emissiveFactor: root.glow
                                ? Qt.vector3d(sphere.bc.r * gk, sphere.bc.g * gk, sphere.bc.b * gk)
                                : node.isSelected ? Qt.vector3d(0.10, 0.40, 0.55)
                                                  : node.isCurrent ? Qt.vector3d(0.45, 0.28, 0.0)
                                                                   : Qt.vector3d(0, 0, 0)
                metalness: 0.1; roughness: 0.5
            }
        }
        Model {   // neon halo: a larger translucent emissive shell that blooms into
            // a soft aura around the node. Neon-only; never pickable.
            visible: root.glow
            source: "#Sphere"
            pickable: false
            readonly property real hs: 0.9 * root.nodeScale * sphere.szf * node.pulse
            scale: Qt.vector3d(hs, hs, hs)
            opacity: node.isCurrent || node.isSelected ? 0.38 : 0.26
            materials: PrincipledMaterial {
                lighting: PrincipledMaterial.NoLighting
                baseColor: sphere.bc
                emissiveFactor: Qt.vector3d(sphere.bc.r * 2.6, sphere.bc.g * 2.6, sphere.bc.b * 2.6)
                alphaMode: PrincipledMaterial.Blend
            }
        }
        Node {   // name label (billboarded, constant on-screen size)
            visible: root.showNodeLabels3d
            readonly property vector3d off: (root.posRev, root.stateLabelOffset(node.modelData))
            readonly property vector3d wp: node.position.plus(Qt.vector3d(off.x, root.nr + 26 + off.y, off.z))
            x: off.x; y: root.nr + 26 + off.y; z: off.z
            eulerRotation.y: root.faceYaw(node.position.x, node.position.z)
            scale: root.labelScale(wp)
            Text { text: (root.transducerOverlay, root.transducerStateOut, root.stateLabel(node.modelData)); color: root.stateLabelColor(node.modelData); font.pixelSize: root.nodeLabelSize; font.bold: true }
        }
    }
}
