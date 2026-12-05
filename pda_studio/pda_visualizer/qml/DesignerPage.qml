pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import PdaStudio
import UiKit

// Placeholder workspace for the forthcoming PDA Designer (a visual, drag-to-build
// editor for states, stack symbols and transitions). Styled to match the home page;
// the actual editor is not implemented yet.
Item {
    id: designer

    signal homeRequested()

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width - 80, 560)
        height: contentCol.implicitHeight + 64
        radius: 16
        color: Theme.panelBg
        border.color: Theme.panelBorder
        border.width: 1

        ColumnLayout {
            id: contentCol
            anchors.centerIn: parent
            width: parent.width - 64
            spacing: 16

            Image {
                Layout.alignment: Qt.AlignHCenter
                source: "qrc:/qt/qml/PdaStudio/icons/designer.svg"
                Layout.preferredWidth: 96
                Layout.preferredHeight: 96
                sourceSize.width: 96 * Screen.devicePixelRatio
                sourceSize.height: 96 * Screen.devicePixelRatio
                fillMode: Image.PreserveAspectFit
                smooth: true; mipmap: true
                opacity: 0.9
            }
            Label {
                Layout.alignment: Qt.AlignHCenter
                text: "PDA Designer"
                color: Theme.textPrimary
                font.pixelSize: 26; font.bold: true
            }
            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                radius: height / 2
                implicitWidth: comingLabel.implicitWidth + 24
                implicitHeight: comingLabel.implicitHeight + 10
                color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.15)
                border.color: Theme.accent
                border.width: 1
                Label {
                    id: comingLabel
                    anchors.centerIn: parent
                    text: "Coming soon"
                    color: Theme.accent
                    font.pixelSize: 12; font.bold: true
                }
            }
            Label {
                Layout.fillWidth: true
                text: "Visually sketch a pushdown automaton — drop states onto the canvas, "
                      + "draw transitions with their pop/push stack operations, and mark the "
                      + "initial and accepting states, all without writing a definition by hand.\n\n"
                      + "In the meantime, use the PDA Visualizer to build a machine from a text "
                      + "definition and run strings through it."
                color: Theme.textMuted
                font.pixelSize: 14
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
            UiButton {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 6
                text: "← Back to home"
                onClicked: designer.homeRequested()
            }
        }
    }
}
