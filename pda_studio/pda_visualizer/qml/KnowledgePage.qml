pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import PdaStudio
import UiKit

// Placeholder reference workspace for the forthcoming PDA Knowledge pages (theory
// of pushdown automata). Styled to match the home page; the real content is not
// written yet.
Item {
    id: knowledge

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
                source: "qrc:/qt/qml/PdaStudio/icons/knowledge.svg"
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
                text: "PDA Knowledge"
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
                text: "A guided reference on pushdown automata: the formal 7-tuple, how the "
                      + "stack gives PDAs their power, acceptance by final state vs empty stack, "
                      + "and the link to context-free grammars.\n\n"
                      + "In the meantime, use the PDA Visualizer's built-in sample machines to "
                      + "explore how a PDA runs."
                color: Theme.textMuted
                font.pixelSize: 14
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
            UiButton {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 6
                text: "← Back to home"
                onClicked: knowledge.homeRequested()
            }
        }
    }
}
