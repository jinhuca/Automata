pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import TmStudio

// Draggable state nodes for the 2D TM view: one circle per state (active-state
// fill + pulse, accepting double-ring, selection outline), draggable to reposition
// and clickable to select. Extracted from GraphView2D.qml; reads/writes the view
// through `gv` (edge repaints go via gv.repaintEdges()). Root is a Repeater, so its
// delegates parent into the view at this declaration's z-order.
Repeater {
    id: nodes
    property var gv

    model: nodes.gv && nodes.gv.vm ? nodes.gv.vm.states : []
    delegate: Item {
        id: node
        required property string modelData
        property bool isCurrent: nodes.gv.vm && nodes.gv.vm.built && nodes.gv.vm.current === modelData
        property real r: (nodes.gv.sizesRev, nodes.gv.nodeRadius(modelData))
        width: 2 * r * nodes.gv.zoom
        height: 2 * r * nodes.gv.zoom
        x: (nodes.gv.positionsRev, nodes.gv.panX + nodes.gv.nodeX(modelData) * nodes.gv.zoom - r * nodes.gv.zoom)
        y: (nodes.gv.positionsRev, nodes.gv.panY + nodes.gv.nodeY(modelData) * nodes.gv.zoom - r * nodes.gv.zoom)
        transformOrigin: Item.Center

        // Expanding ring pulsed when this state becomes the current one (re-entry
        // cue). Matches fsm_studio: the disc holds steady while a halo ring expands
        // out and fades, instead of the whole node scale-bumping.
        onIsCurrentChanged: if (isCurrent) pulseAnim.restart()
        Rectangle {
            id: pulse
            anchors.centerIn: parent
            width: parent.width; height: parent.height; radius: width / 2
            color: "transparent"; border.color: nodes.gv.cCurrent; border.width: 3
            opacity: 0
            z: -1
        }
        ParallelAnimation {
            id: pulseAnim
            property int dur: Math.max(120, Math.round((nodes.gv.vm ? nodes.gv.vm.stepInterval : 400) * 0.6))
            NumberAnimation { target: pulse; property: "scale"; from: 1.0; to: 2.1; duration: pulseAnim.dur; easing.type: Easing.OutQuad }
            NumberAnimation { target: pulse; property: "opacity"; from: 0.85; to: 0.0; duration: pulseAnim.dur }
        }

        // Neon glow halo behind the disc (faux bloom around the rim; matches the
        // edge glow pda already draws). Brightens on the active state.
        Rectangle {
            visible: Theme.glow
            anchors.centerIn: parent
            readonly property color haloColor: node.isCurrent ? nodes.gv.cCurrent : nodes.gv.cStateBorder
            width: parent.width + Theme.glowWidth * 2
            height: width; radius: width / 2
            color: "transparent"
            border.color: Qt.rgba(haloColor.r, haloColor.g, haloColor.b, Theme.glowStrength)
            border.width: Theme.glowWidth
            z: -1
        }

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: (nodes.gv.fillsRev, node.isCurrent ? nodes.gv.cCurrent : nodes.gv.stateFillColor(node.modelData))
            border.color: nodes.gv.selected === node.modelData ? Theme.accent : nodes.gv.cStateBorder
            border.width: (nodes.gv.selected === node.modelData ? 3 : 2)
            Behavior on color { ColorAnimation { duration: 140 } }
        }
        Rectangle {
            visible: nodes.gv.isAccept(node.modelData)
            anchors.centerIn: parent
            width: parent.width - 9 * nodes.gv.zoom
            height: parent.height - 9 * nodes.gv.zoom
            radius: width / 2
            color: "transparent"
            border.color: nodes.gv.cAccept
            border.width: 2
        }
        // Rejecting halt state: a red inner ring (distinct from the accept ring by
        // colour) plus a faint red tint so it reads as "dead/reject" at a glance.
        Rectangle {
            visible: nodes.gv.isReject(node.modelData)
            anchors.fill: parent
            radius: width / 2
            color: Qt.rgba(0.94, 0.27, 0.27, 0.14)   // cReject tint
            border.color: nodes.gv.cReject
            border.width: 2
        }
        Label {
            anchors.centerIn: parent
            text: (nodes.gv.abbrevRev, nodes.gv.stateLabel(node.modelData))
            color: nodes.gv.cStateText
            font.pixelSize: 15 * nodes.gv.zoom
            font.bold: true
        }
        MouseArea {
            anchors.fill: parent
            drag.axis: Drag.XAndYAxis
            property bool moved: false
            onPressed: { nodes.gv.selected = node.modelData; moved = false }
            onReleased: if (moved) nodes.gv.viewChanged()
            onPositionChanged: function (m) {
                if (!pressed) return
                if (!moved) { nodes.gv.pushUndoRequested(); moved = true }   // snapshot once per drag
                nodes.gv.userArranged = true
                nodes.gv.layout2d = "custom"   // a manual drag makes the arrangement custom
                var p = nodes.gv.positions
                p[node.modelData] = {
                    x: (node.x + m.x - nodes.gv.panX) / nodes.gv.zoom,
                    y: (node.y + m.y - nodes.gv.panY) / nodes.gv.zoom
                }
                nodes.gv.positions = p
                nodes.gv.positionsRev++
                nodes.gv.repaintEdges()
            }
        }
    }
}
