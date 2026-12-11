pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import TmStudio

// The Turing-machine tape, drawn as a horizontal ribbon of square cells that
// SLIDES beneath a fixed head frame (▼) pinned at the centre. Bound to the
// view-model's `tape` cell list (each { sym, index, head }); as the head moves the
// ribbon's offset animates, so the tape appears to scroll under a stationary head —
// the canonical TM visualization. The head cell flashes briefly on each step.
Item {
    id: root
    property var cells: []          // [{ sym, index, head }]
    readonly property int cellW: 34
    readonly property int cellH: 38
    readonly property int gap: 4
    readonly property int pitch: cellW + gap
    implicitWidth: 300
    implicitHeight: header.height + marker.height + cellH + 8

    // Index of the head cell within `cells`.
    function headListIndex() {
        for (var i = 0; i < cells.length; ++i)
            if (cells[i] && cells[i].head) return i
        return 0
    }
    readonly property real windowCenter: width / 2
    // Target ribbon offset that puts the head cell's centre under windowCenter.
    readonly property real targetX: windowCenter - (headListIndex() * pitch + cellW / 2)

    // Flash the head frame whenever the tape updates (a step moved/wrote).
    onCellsChanged: flashAnim.restart()

    Label {
        id: header
        text: "Tape"
        color: Theme.textPrimary; font.pixelSize: 12; font.bold: true
    }

    // ▼ head marker, pinned at centre above the ribbon.
    Label {
        id: marker
        anchors.top: header.bottom
        x: root.windowCenter - width / 2
        text: "▼"
        color: Theme.accent; font.pixelSize: 13; font.bold: true
    }

    // The clipped viewport the ribbon scrolls within.
    Item {
        id: viewport
        anchors { left: parent.left; right: parent.right; top: marker.bottom; topMargin: 1 }
        height: root.cellH + 4
        clip: true

        // Fixed head frame at centre (ribbon slides behind it).
        Rectangle {
            id: headFrame
            x: root.windowCenter - width / 2
            anchors.verticalCenter: parent.verticalCenter
            width: root.cellW + 4; height: root.cellH + 4
            radius: 6
            color: "transparent"
            border.color: Theme.accent; border.width: 2
            z: 2
            // Brief accent wash on each step (fades out).
            Rectangle {
                id: flash
                anchors.fill: parent; anchors.margins: 2; radius: 4
                color: Theme.accent; opacity: 0
            }
            SequentialAnimation {
                id: flashAnim
                NumberAnimation { target: flash; property: "opacity"; from: 0.35; to: 0; duration: 260; easing.type: Easing.OutQuad }
            }
        }

        Row {
            id: ribbon
            anchors.verticalCenter: parent.verticalCenter
            spacing: root.gap
            x: root.targetX
            Behavior on x { NumberAnimation { duration: 170; easing.type: Easing.OutCubic } }

            Repeater {
                model: root.cells
                delegate: Rectangle {
                    id: cell
                    required property var modelData
                    width: root.cellW; height: root.cellH
                    radius: 5
                    color: modelData.head ? Theme.currentFill : Theme.stackCell
                    border.color: Theme.stackBorder; border.width: 1
                    Label {
                        anchors.centerIn: parent
                        text: cell.modelData.sym
                        color: Theme.stackText
                        font.pixelSize: 16
                        font.bold: cell.modelData.head
                        font.family: "Consolas"
                    }
                }
            }
        }

        Label {
            anchors.centerIn: parent
            visible: root.cells.length === 0
            text: "(no tape)"
            color: Theme.textMuted; font.pixelSize: 11
        }
    }
}
