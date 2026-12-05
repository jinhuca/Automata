pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import PdaStudio

// The PDA stack, drawn top-first (index 0 is the top of stack). Bound to the
// view-model's `stack` string list; cells animate in/out as symbols are pushed
// and popped. The bottom cell is the initial stack symbol Z₀. The component
// self-sizes (implicitHeight tracks its content) so a containing Frame wraps it.
Item {
    id: root
    property var stack: []        // top-first list of stack symbols
    readonly property int cellW: 76
    implicitWidth: 104
    implicitHeight: col.implicitHeight

    Column {
        id: col
        width: root.width
        spacing: 6

        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: "Stack"
            color: Theme.textPrimary
            font.pixelSize: 12
            font.bold: true
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: "▲ top"
            color: Theme.textMuted
            font.pixelSize: 10
        }

        ListView {
            id: list
            width: root.width
            height: Math.max(38, contentHeight)
            interactive: false
            model: root.stack
            spacing: 4
            delegate: Item {
                id: row
                required property int index
                required property string modelData
                width: list.width
                height: 34
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: root.cellW
                    height: 32
                    radius: 6
                    color: row.index === 0 ? Theme.stackCellTop : Theme.stackCell
                    border.color: Theme.stackBorder
                    border.width: 1
                    Label {
                        anchors.centerIn: parent
                        text: row.modelData
                        color: Theme.stackText
                        font.pixelSize: 15
                        font.bold: row.index === 0
                        font.family: "Consolas"
                    }
                }
            }
            add: Transition {
                NumberAnimation { properties: "opacity"; from: 0; to: 1; duration: 160 }
                NumberAnimation { properties: "scale"; from: 0.6; to: 1; duration: 160; easing.type: Easing.OutBack }
            }
            remove: Transition { NumberAnimation { properties: "opacity"; to: 0; duration: 120 } }
            displaced: Transition { NumberAnimation { properties: "x,y"; duration: 160; easing.type: Easing.OutCubic } }
        }

        Label {
            visible: root.stack.length === 0
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: "(empty)"
            color: Theme.textMuted
            font.pixelSize: 11
        }

        Rectangle { width: root.width; height: 2; color: Theme.panelBorder }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: "▼ bottom (Z₀)"
            color: Theme.textMuted
            font.pixelSize: 10
        }
    }
}
