pragma ComponentBehavior: Bound

import QtQuick
import QtQuick3D

// Edit handles for the 3D view, shown only for the selected edge: tail (green),
// head (red) and curve (cyan) grab spheres, plus a transparent camera-facing drag
// plane used while dragging the curve control point. Extracted from
// GraphView3D.qml; `root` is the GraphView3D instance (moved bindings keep their
// `root.*`), `camera` the scene camera (for the drag-plane orientation).
Node {
    id: handles3d
    property var root
    property var camera

    // Edge-edit handles — only for the selected edge. tail (green), head (red),
    // curve (cyan) grab spheres. Pickable to grab; the drag then picks past them.
    // A self-loop has no endpoints, so selectedEdgeABC() returns a=b=null for it and
    // the tail/head spheres hide — only the curve sphere (its apex) shows, giving a
    // loop and a regular edge the identical control-point handle + cX/cY/cZ sliders.
    Node {
        id: edgeHandles
        readonly property var g: (root.posRev, root.nodeScale, root.edge3dStyle, root.curvature3d,
                                  root.selectedEdge === "" ? null : root.selectedEdgeABC())
        visible: g !== null
        Model {
            source: "#Sphere"; objectName: "etail"; pickable: true
            visible: edgeHandles.g && edgeHandles.g.a !== null
            position: (edgeHandles.g && edgeHandles.g.a) ? edgeHandles.g.a : Qt.vector3d(0, 0, 0)
            scale: Qt.vector3d(0.17, 0.17, 0.17)
            materials: PrincipledMaterial { baseColor: "#22c55e"; lighting: PrincipledMaterial.NoLighting }
        }
        Model {
            source: "#Sphere"; objectName: "ehead"; pickable: true
            visible: edgeHandles.g && edgeHandles.g.b !== null
            position: (edgeHandles.g && edgeHandles.g.b) ? edgeHandles.g.b : Qt.vector3d(0, 0, 0)
            scale: Qt.vector3d(0.17, 0.17, 0.17)
            materials: PrincipledMaterial { baseColor: "#ef4444"; lighting: PrincipledMaterial.NoLighting }
        }
        Model {
            source: "#Sphere"; objectName: "ecurve"; pickable: true
            position: edgeHandles.g ? edgeHandles.g.ctrl : Qt.vector3d(0, 0, 0)
            scale: Qt.vector3d(0.17, 0.17, 0.17)
            materials: PrincipledMaterial { baseColor: "#67e8f9"; lighting: PrincipledMaterial.NoLighting }
        }
    }

    // Transparent camera-facing plane: while dragging the curve handle, the ray
    // hits this so the control point moves parallel to the screen.
    Model {
        id: curvePlane
        source: "#Rectangle"; objectName: "dragplane"
        visible: root.edgeDrag === "curve"
        pickable: root.edgeDrag === "curve"
        position: edgeHandles.g ? edgeHandles.g.ctrl : Qt.vector3d(0, 0, 0)
        rotation: root.quatFromZTo(handles3d.camera.scenePosition.minus(curvePlane.position).normalized())
        scale: Qt.vector3d(120, 120, 1)
        materials: PrincipledMaterial {
            baseColor: Qt.rgba(0, 0, 0, 0)
            alphaMode: PrincipledMaterial.Blend
            lighting: PrincipledMaterial.NoLighting
        }
    }
}
