pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PdaStudio
import UiKit

// Single integrated title bar for the frameless window: app title, the theme
// picker, and the minimise / maximise / close buttons. The window owns the
// behaviour and wires it through the signals below.
Rectangle {
    id: bar
    height: 42
    color: _defs.barBg

    // Theme-aware chrome: navy in dark mode, the shared panel colour in light mode,
    // a navy/cyan HUD under neon.
    QtObject {
        id: _defs
        readonly property bool dark: Theme.dark
        readonly property bool neon: Theme.neon
        readonly property color barBg:       neon ? Theme.windowBg : (dark ? "#1e293b" : Theme.panelBg)
        readonly property color barBottom:   neon ? Theme.accent : (dark ? "transparent" : "#e2e8f0")
        readonly property color titleText:   dark ? "white"   : "#0f172a"
        readonly property color versionText: dark ? "#94a3b8" : "#64748b"
        readonly property color labelText:   dark ? "#e2e8f0" : "#1e293b"
        readonly property color separatorColor: dark ? "#475569" : "#cbd5e1"
        readonly property color winBtnText:  dark ? "white"   : "#1e293b"
        readonly property color winBtnHover: dark ? "#334155" : "#e2e8f0"
        readonly property int   iconSize:    24
    }

    property string title: ""
    property string version: ""         // shown dimmed next to the title (e.g. "v1.0.0.0111")
    property string page: "home"        // active page — gates the document actions + help
    property string themeName: ""       // current UI theme
    property var themeNames: []         // available themes, for the picker
    property string documentName: ""    // current file name (blank = untitled)
    property bool documentModified: false
    property bool canExport: true       // gates the Export ▾ menu items
    property bool maximized: false
    property color accentColor: Theme.accent   // current accent, shown in the swatch
    property bool accentIsCustom: false        // true when an accent override is active

    signal moveRequested()
    signal maximizeToggled()
    signal minimizeRequested()
    signal closeRequested()
    signal themeSelected(string name)
    signal helpRequested()
    signal newRequested()               // document actions (visualizer page)
    signal openRequested()
    signal saveRequested()
    signal saveAsRequested()
    signal exportCppRequested()         // Export ▾ menu
    signal exportDotRequested()
    signal exportSvgRequested()
    signal importCppRequested()         // Import ▾ menu
    signal accentPickRequested()        // accent swatch: click = pick, right-click = reset
    signal accentResetRequested()
    signal resizeRequested(int edges)   // top-border resize grip -> win.startSystemResize

    // Bottom hairline — a subtle separator that goes cyan (accent) under neon.
    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 1
        color: _defs.barBottom
        visible: _defs.barBottom !== "transparent"
    }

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
    // Thin vertical divider (used to bracket the version number), matching fsm_studio.
    component Sep: Rectangle {
        Layout.leftMargin: 6; Layout.rightMargin: 6
        Layout.alignment: Qt.AlignVCenter
        implicitWidth: 3; Layout.preferredHeight: 20
        color: _defs.separatorColor
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        spacing: 8
        // App icon (same logo as the .exe / taskbar icon), before the name.
        Image {
            source: "qrc:/qt/qml/PdaStudio/appicon.png"
            Layout.preferredWidth: _defs.iconSize
            Layout.preferredHeight: _defs.iconSize
            Layout.alignment: Qt.AlignVCenter
            sourceSize.width: _defs.iconSize * 2
            sourceSize.height: _defs.iconSize * 2
            fillMode: Image.PreserveAspectFit
            smooth: true; mipmap: true
        }
        Label { text: bar.title; color: _defs.titleText; font.pixelSize: 18; font.bold: true }
        // Version between dimmed vertical-bar separators, in fsm_studio's bold style.
        Sep { visible: bar.version.length > 0 }
        Label {
            visible: bar.version.length > 0
            Layout.alignment: Qt.AlignVCenter
            text: bar.version
            color: _defs.versionText
            font.pixelSize: 15; font.bold: true
        }
        Sep { visible: bar.version.length > 0 }

        // Document actions (MS Word-style multi-document shell) — only on the
        // visualizer. Compact labelled buttons; keyboard shortcuts live on the window.
        component DocBtn: UiButton {
            implicitHeight: 28
            font.pixelSize: 12
            leftPadding: 10; rightPadding: 10
            Layout.alignment: Qt.AlignVCenter
        }
        DocBtn { visible: bar.page === "visualizer"; text: "New"; onClicked: bar.newRequested()
                 ToolTip.visible: hovered; ToolTip.text: "New PDA in a new window (Ctrl+N)" }
        DocBtn { visible: bar.page === "visualizer"; text: "Open…"; onClicked: bar.openRequested()
                 ToolTip.visible: hovered; ToolTip.text: "Open a .json PDA (Ctrl+O)" }
        DocBtn { visible: bar.page === "visualizer"; text: "Save"; onClicked: bar.saveRequested()
                 ToolTip.visible: hovered; ToolTip.text: "Save (Ctrl+S)" }
        DocBtn { visible: bar.page === "visualizer"; text: "Save As…"; onClicked: bar.saveAsRequested()
                 ToolTip.visible: hovered; ToolTip.text: "Save under a new name" }
        DocBtn {
            id: exportBtn
            visible: bar.page === "visualizer"
            text: "Export ▾"
            onClicked: exportMenu.open()
            ToolTip.visible: hovered; ToolTip.text: "Export the diagram / definition"
            Menu {
                id: exportMenu
                y: exportBtn.height
                MenuItem { text: "C++ …";  enabled: bar.canExport; onTriggered: bar.exportCppRequested() }
                MenuItem { text: "DOT …";  enabled: bar.canExport; onTriggered: bar.exportDotRequested() }
                MenuItem { text: "SVG …";  enabled: bar.canExport; onTriggered: bar.exportSvgRequested() }
            }
        }
        DocBtn {
            id: importBtn
            visible: bar.page === "visualizer"
            text: "Import ▾"
            onClicked: importMenu.open()
            ToolTip.visible: hovered; ToolTip.text: "Import a definition"
            Menu {
                id: importMenu
                y: importBtn.height
                MenuItem { text: "C++ …"; onTriggered: bar.importCppRequested() }
            }
        }
        // Current document name + a dot while there are unsaved changes.
        Label {
            visible: bar.page === "visualizer"
            Layout.alignment: Qt.AlignVCenter
            Layout.maximumWidth: 260
            elide: Text.ElideMiddle
            text: (bar.documentModified ? "● " : "")
                  + (bar.documentName.length ? bar.documentName : "Untitled")
            color: _defs.labelText
            font.pixelSize: 12
            font.italic: bar.documentName.length === 0
        }
        Item { Layout.fillWidth: true }
        // Theme picker — scales to any number of themes in UiPalette.themeNames plus
        // the app-only "neon". The bold capitalised value speaks for itself (no label).
        UiComboBox {
            id: themeBox
            Layout.preferredWidth: 110
            Layout.alignment: Qt.AlignVCenter
            model: bar.themeNames
            currentIndex: Math.max(0, bar.themeNames.indexOf(bar.themeName))
            font.capitalization: Font.Capitalize
            font.bold: true
            onActivated: bar.themeSelected(bar.themeNames[currentIndex])
            ToolTip.visible: hovered
            ToolTip.text: "Application theme"
        }
        // Accent swatch — click to pick a custom accent, right-click to reset to the
        // theme preset. A thicker/bright border marks an active override.
        Rectangle {
            id: accentSwatch
            Layout.preferredWidth: 22; Layout.preferredHeight: 22
            Layout.alignment: Qt.AlignVCenter
            radius: 4
            color: bar.accentColor
            border.width: bar.accentIsCustom ? 2 : 1
            border.color: bar.accentIsCustom
                          ? (_defs.dark ? "#ffffff" : "#1e293b")
                          : (_defs.dark ? "#ffffff55" : "#00000055")
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                cursorShape: Qt.PointingHandCursor
                onClicked: function (m) {
                    if (m.button === Qt.RightButton) bar.accentResetRequested()
                    else bar.accentPickRequested()
                }
                ToolTip.visible: containsMouse
                ToolTip.text: "Accent colour — click to pick, right-click to reset"
            }
        }
        // Help: opens the PDA Knowledge reference. A labelled bold pill matching
        // fsm_studio's title-bar Help button (main window only).
        DocBtn {
            text: "Help"
            font.bold: true
            visible: bar.page === "visualizer"
            onClicked: bar.helpRequested()
            ToolTip.visible: hovered
            ToolTip.text: "Open the PDA Knowledge reference"
        }
        Item { Layout.preferredWidth: 8 }
        WinBtn { text: "—"; onClicked: bar.minimizeRequested() }
        WinBtn { text: bar.maximized ? "❐" : "☐"; onClicked: bar.maximizeToggled() }
        WinBtn { text: "✕"; hoverColor: "#e81123"; onClicked: bar.closeRequested() }
    }
}
