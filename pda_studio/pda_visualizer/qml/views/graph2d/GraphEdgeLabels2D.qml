pragma ComponentBehavior: Bound
import QtQuick
import PdaStudio

// Transition labels for the 2D PDA view: one crisp QML chip per grouped edge,
// showing each rule's "input, pop → push" line. Chips layer above the nodes and
// are clamped to the viewport so they never clip or hide behind a circle; the
// firing edge's chip is highlighted. Extracted from GraphView2D.qml; reads the
// view through `gv`. Root is a Repeater, so its delegates parent into the view at
// this declaration's z-order.
Repeater {
    id: labels
    property var gv

    model: labels.gv ? labels.gv.edges : []
    delegate: Item {
        id: lbl
        required property var modelData
        property bool active: labels.gv.isActive(modelData)
        width: chip.width
        height: chip.height
        z: 50
        x: (labels.gv.positionsRev, Math.max(4, Math.min(labels.gv.width - width - 4,
               labels.gv.panX + labels.gv.labelWorld(modelData).x * labels.gv.zoom - width / 2)))
        y: (labels.gv.positionsRev, Math.max(4, Math.min(labels.gv.height - height - 4,
               labels.gv.panY + labels.gv.labelWorld(modelData).y * labels.gv.zoom - height / 2)))

        Rectangle {
            id: chip
            width: labelCol.width + 12
            height: labelCol.height + 7
            radius: 5
            color: Theme.labelBg
            border.color: lbl.active ? labels.gv.cEdgeActive : Theme.labelBorder
            border.width: lbl.active ? 2 : 1
            Column {
                id: labelCol
                anchors.centerIn: parent
                spacing: 1
                Repeater {
                    model: lbl.modelData.labels
                    delegate: Text {
                        required property string modelData
                        text: (labels.gv.abbrevRev, labels.gv.aliasLabel(modelData))
                        color: lbl.active ? labels.gv.cEdgeActive : labels.gv.cLabel
                        font.pixelSize: 12
                        font.family: "Consolas"
                    }
                }
            }
        }
    }
}
