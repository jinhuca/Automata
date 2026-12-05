pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PdaStudio
import UiKit

// Single integrated title bar for the frameless window: app title, the light/dark
// toggle, and the minimise / maximise / close buttons. The window owns the
// behaviour and wires it through the signals below.
Rectangle {
    id: bar
    height: 42
    color: _defs.barBg

    // Theme-aware chrome: navy in dark mode, the shared panel colour in light mode.
    QtObject {
        id: _defs
        readonly property bool dark: Theme.dark
        readonly property color barBg:       dark ? "#1e293b" : Theme.panelBg
        readonly property color titleText:   dark ? "white"   : "#0f172a"
        readonly property color labelText:   dark ? "#e2e8f0" : "#1e293b"
        readonly property color winBtnText:  dark ? "white"   : "#1e293b"
        readonly property color winBtnHover: dark ? "#334155" : "#e2e8f0"
    }

    property string title: ""
    property string page: "home"        // active page — gates the Home button + help
    property bool dark: false
    property bool maximized: false

    signal moveRequested()
    signal maximizeToggled()
    signal minimizeRequested()
    signal closeRequested()
    signal themeToggled(bool checked)
    signal helpRequested()
    signal homeRequested()              // Home button (hidden on the Home page)
    signal resizeRequested(int edges)   // top-border resize grip -> win.startSystemResize

    // Drag anywhere on the bar to move; double-click to maximise/restore.
    MouseArea {
        anchors.fill: parent
        onPressed: bar.moveRequested()
        onDoubleClicked: bar.maximizeToggled()
    }
    // Resize grip along the window's top border. The window is frameless and the
    // content-area resize handles don't reach the title bar's height, so grab the
    // top few pixels here to resize vertically. z above the controls so the very
    // top edge always resizes (the rest of the bar still drags the window).
    MouseArea {
        z: 10
        anchors { top: parent.top; left: parent.left; right: parent.right }
        height: 5
        cursorShape: Qt.SizeVerCursor
        onPressed: bar.resizeRequested(Qt.TopEdge)
    }

    component WinBtn: ToolButton {
        implicitWidth: 46; implicitHeight: 38
        property color hoverColor: _defs.winBtnHover
        contentItem: Text {
            text: parent.text; color: _defs.winBtnText; font.pixelSize: 13
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle { color: parent.hovered ? parent.hoverColor : "transparent" }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        spacing: 8
        Label { text: bar.title; color: _defs.titleText; font.pixelSize: 18; font.bold: true }
        // Back to the PDA Studio launcher; hidden while already on Home.
        UiButton {
            visible: bar.page !== "home"
            text: "Home"
            font.bold: true
            leftPadding: 14; rightPadding: 14
            Layout.alignment: Qt.AlignVCenter
            onClicked: bar.homeRequested()
            ToolTip.visible: hovered
            ToolTip.text: "Back to the PDA Studio home"
        }
        Item { Layout.fillWidth: true }
        Switch {
            id: themeSwitch
            checked: bar.dark
            onToggled: bar.themeToggled(checked)
            indicator: Rectangle {   // iOS-style pill: blue when on, light grey when off
                implicitWidth: 44; implicitHeight: 26; radius: height / 2
                x: themeSwitch.leftPadding
                y: themeSwitch.height / 2 - height / 2
                color: themeSwitch.checked ? "#0a84ff" : "#e5e7eb"
                border.color: themeSwitch.checked ? "#0a84ff" : "#d1d5db"
                border.width: 1
                Behavior on color { ColorAnimation { duration: 120 } }
                Rectangle {
                    width: 22; height: 22; radius: height / 2; color: "white"
                    anchors.verticalCenter: parent.verticalCenter
                    x: themeSwitch.checked ? parent.width - width - 2 : 2
                    border.color: "#00000022"; border.width: 1
                    Behavior on x { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
                }
            }
            contentItem: Text {
                text: bar.dark ? "Dark" : "Light"
                color: _defs.labelText; font.pixelSize: 13; font.bold: true
                leftPadding: themeSwitch.indicator.width + 10
                verticalAlignment: Text.AlignVCenter
            }
        }
        Item { Layout.preferredWidth: 4 }
        WinBtn {
            text: "?"
            visible: bar.page === "visualizer"
            onClicked: bar.helpRequested()
            ToolTip.visible: hovered
            ToolTip.text: "Help — how to use the visualizer"
        }
        Item { Layout.preferredWidth: 8 }
        WinBtn { text: "—"; onClicked: bar.minimizeRequested() }
        WinBtn { text: bar.maximized ? "❐" : "☐"; onClicked: bar.maximizeToggled() }
        WinBtn { text: "✕"; hoverColor: "#e81123"; onClicked: bar.closeRequested() }
    }
}
