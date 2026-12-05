pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PdaStudio

// On-canvas overlay for the live run: the stack panel (top-right) and an input-tape
// strip (bottom) showing the remaining symbols and the acceptance status. `vm` is
// the view-model. Pointer events pass through everywhere except the panels.
Item {
    id: panes
    property var vm
    anchors.fill: parent

    // --- stack panel (top-right) ---
    Frame {
        id: stackPanel
        visible: panes.vm && panes.vm.built
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 12
        padding: 10
        background: Rectangle {
            color: Theme.panelBg
            border.color: Theme.panelBorder
            border.width: 1
            radius: 10
            opacity: 0.96
        }
        StackView {
            stack: panes.vm ? panes.vm.stack : []
        }
    }

    // --- input tape + status (bottom) ---
    Frame {
        id: tape
        visible: panes.vm && panes.vm.built
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: 12
        padding: 8
        background: Rectangle {
            color: Theme.panelBg
            border.color: Theme.panelBorder
            border.width: 1
            radius: 10
            opacity: 0.96
        }
        RowLayout {
            spacing: 10
            Label { text: "input:"; color: Theme.textMuted; font.pixelSize: 12 }
            Row {
                spacing: 3
                Repeater {
                    model: {
                        if (!panes.vm || !panes.vm.remainingInput) return []
                        return panes.vm.remainingInput.split("")
                    }
                    delegate: Rectangle {
                        required property int index
                        required property string modelData
                        width: 22; height: 26; radius: 4
                        color: index === 0 ? Theme.currentFill : Theme.stackCell
                        border.color: Theme.stackBorder; border.width: 1
                        Label {
                            anchors.centerIn: parent
                            text: parent.modelData
                            color: Theme.stackText
                            font.pixelSize: 14; font.family: "Consolas"
                        }
                    }
                }
            }
            Label {
                visible: panes.vm && panes.vm.remainingInput.length === 0
                text: "(consumed)"
                color: Theme.textMuted; font.pixelSize: 12
            }
            Rectangle { width: 1; height: 20; color: Theme.panelBorder }
            Label {
                text: panes.vm && panes.vm.accepted ? "ACCEPTED"
                      : (panes.vm && panes.vm.stuck ? "stuck" : "")
                color: panes.vm && panes.vm.accepted ? Theme.acceptRing : "#ef4444"
                font.pixelSize: 12; font.bold: true
            }
        }
    }
}
