pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TmStudio

// On-canvas HUD for the live run: the tape ribbon (bottom, with the head marker)
// and a compact state / status readout. `vm` is the view-model. Pointer events
// pass through everywhere except the panel.
Item {
    id: panes
    property var vm
    anchors.fill: parent

    // --- tape + status (bottom) ---
    Frame {
        id: tapePanel
        visible: panes.vm && panes.vm.built
        anchors.left: parent.left
        anchors.right: parent.right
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
            anchors.left: parent.left
            anchors.right: parent.right
            spacing: 12

            // Current state + halting status + the output (tape) read-off.
            ColumnLayout {
                spacing: 2
                Label {
                    text: panes.vm ? ("state  " + panes.vm.current) : ""
                    color: Theme.textPrimary; font.pixelSize: 13; font.bold: true
                    font.family: "Consolas"
                }
                Label {
                    text: {
                        if (!panes.vm) return ""
                        if (panes.vm.accepted) return "ACCEPTED"
                        if (panes.vm.rejected) return "REJECTED"
                        if (panes.vm.stuck) return "halted — no rule"
                        return "head: " + panes.vm.headSymbol
                    }
                    color: panes.vm && panes.vm.accepted ? Theme.acceptRing
                           : ((panes.vm && (panes.vm.rejected || panes.vm.stuck)) ? "#ef4444"
                              : Theme.textMuted)
                    font.pixelSize: 12; font.bold: true
                }
                // Transducer output: the whole tape (blanks trimmed) at the cursor.
                Label {
                    Layout.maximumWidth: 240
                    visible: panes.vm && panes.vm.built && panes.vm.outputString.length > 0
                    text: panes.vm ? ("⇒ " + panes.vm.outputString) : ""
                    color: Theme.accent; font.pixelSize: 12; font.family: "Consolas"
                    elide: Text.ElideRight
                    ToolTip.visible: hovered && truncated
                    ToolTip.text: panes.vm ? panes.vm.outputString : ""
                    HoverHandler { id: outHover }
                    // `hovered` for the ToolTip:
                    property bool hovered: outHover.hovered
                }
            }

            Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 44; color: Theme.panelBorder }

            // The tape ribbon fills the remaining width.
            TapeView {
                Layout.fillWidth: true
                cells: panes.vm ? panes.vm.tape : []
            }
        }
    }
}
