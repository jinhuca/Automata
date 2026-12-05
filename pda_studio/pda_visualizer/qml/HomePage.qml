pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import PdaStudio

// Umbrella / landing page for PDA Studio: a centred logo + heading and three entry
// cards (Designer, Visualizer, Knowledge) that open the matching workspace window.
// Mirrors the sibling FSM Studio home, styled through the shared Theme tokens.
Item {
    id: home

    signal designerRequested()
    signal visualizerRequested()
    signal knowledgeRequested()

    // One clickable workspace card: generated SVG icon, heading and a short blurb.
    component EntryCard: Rectangle {
        id: card
        property alias icon: cardIcon.source
        property string heading: ""
        property string blurb: ""
        signal activated()

        implicitWidth: 300
        implicitHeight: 230
        radius: 14
        color: cardArea.containsMouse ? Theme.button : Theme.panelBg
        border.width: cardArea.containsMouse ? 2 : 1
        border.color: cardArea.containsMouse ? Theme.accent : Theme.panelBorder
        Behavior on border.color { ColorAnimation { duration: 120 } }
        Behavior on color { ColorAnimation { duration: 120 } }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 24
            spacing: 14

            Image {
                id: cardIcon
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 72
                Layout.preferredHeight: 72
                sourceSize.width: 72 * Screen.devicePixelRatio
                sourceSize.height: 72 * Screen.devicePixelRatio
                fillMode: Image.PreserveAspectFit
                smooth: true; mipmap: true
            }
            Label {
                Layout.alignment: Qt.AlignHCenter
                text: card.heading
                color: Theme.textPrimary
                font.pixelSize: 20; font.bold: true
            }
            Label {
                Layout.fillWidth: true
                Layout.fillHeight: true
                text: card.blurb
                color: Theme.textMuted
                font.pixelSize: 13
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
        }

        MouseArea {
            id: cardArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: card.activated()
        }
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width - 80, 1040)
        spacing: 10

        Image {
            Layout.alignment: Qt.AlignHCenter
            source: "qrc:/qt/qml/PdaStudio/appicon.png"
            Layout.preferredWidth: 96
            Layout.preferredHeight: 96
            sourceSize.width: 96 * Screen.devicePixelRatio
            sourceSize.height: 96 * Screen.devicePixelRatio
            fillMode: Image.PreserveAspectFit
            smooth: true; mipmap: true
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            text: "Pushdown Automaton Studio"
            color: Theme.textPrimary
            font.pixelSize: 30; font.bold: true
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.bottomMargin: 18
            text: "Choose a workspace"
            color: Theme.textMuted
            font.pixelSize: 15
        }

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: 24

            EntryCard {
                icon: "qrc:/qt/qml/PdaStudio/icons/designer.svg"
                heading: "PDA Designer"
                blurb: "Lay out states, stack symbols and transitions on a canvas and build a PDA by hand."
                onActivated: home.designerRequested()
            }
            EntryCard {
                icon: "qrc:/qt/qml/PdaStudio/icons/visualizer.svg"
                heading: "PDA Visualizer"
                blurb: "Define a pushdown automaton, run a string step by step watching the stack, and export to C++."
                onActivated: home.visualizerRequested()
            }
            EntryCard {
                icon: "qrc:/qt/qml/PdaStudio/icons/knowledge.svg"
                heading: "PDA Knowledge"
                blurb: "Learn the theory behind pushdown automata: the 7-tuple, acceptance modes and more."
                onActivated: home.knowledgeRequested()
            }
        }
    }
}
