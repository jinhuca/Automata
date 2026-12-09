pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FsmStudio
import UiKit

// Single integrated title bar for the frameless window: app icon + name, the
// version between dimmed separators, the document actions (save / load / clear /
// export / import), the theme picker + accent swatch, a help button, and the
// minimise / maximise / close buttons. The window owns the behaviour and wires
// it through the signals below. Styled to match the sibling Graph Algorithm
// Visualizer (both share the UiKit design system).
Rectangle {
    id: bar
    height: 42
    color: _defs.barBg

    // Theme-aware chrome colours: navy in dark mode, the shared panel colour in
    // light mode, so the bar tints with the theme alongside the UiKit controls.
    QtObject {
        id: _defs
        readonly property bool dark: Theme.dark
        readonly property bool neon: Theme.neon
        readonly property color barBg:          neon ? Theme.windowBg : (dark ? "#1e293b" : Theme.panelBg)
        readonly property color barBottom:      neon ? Theme.accent : (dark ? "transparent" : "#e2e8f0")
        readonly property color titleText:      dark ? "white"   : "#0f172a"
        readonly property color labelText:      dark ? "#e2e8f0" : "#1e293b"
        readonly property color versionText:    dark ? "#94a3b8" : "#64748b"
        readonly property color separatorColor: dark ? "#475569" : "#cbd5e1"
        readonly property color winBtnText:     dark ? "white"   : "#1e293b"
        readonly property color winBtnHover:    dark ? "#334155" : "#e2e8f0"
        readonly property int   iconSize:       24
    }

    property string title: ""
    property string appName: ""                  // app/page name shown bold on the left
    property string documentName: ""             // current file name, shown after Import (req)
    property bool documentModified: false         // adds a "*" unsaved-changes marker beside the file name
    property bool documentIsExample: false        // an unsaved Knowledge example (shows an "example" tag)
    property string version: ""                  // shown dimmed between separators
    property string page: "visualizer"           // which window: visualizer (main) | help
    property string themeName: ""                // current UI theme (UiPalette.themeNames)
    property var themeNames: []                  // available themes, for the picker
    property color accentColor: "transparent"    // effective accent, shown in the swatch
    property bool accentIsCustom: false          // true when a user override is active
    property bool maximized: false
    property bool exportIsDeterministic: true     // picks fsm::dfa vs fsm::nfa in the Export menu's C++ label

    signal moveRequested()
    signal maximizeToggled()
    signal minimizeRequested()
    signal closeRequested()
    signal themeSelected(string name)
    signal accentPickRequested()
    signal accentResetRequested()
    signal helpRequested()
    signal resizeRequested(int edges)   // top-border resize grip -> win.startSystemResize
    // Document actions (visualizer page) — moved here from the definition panel to
    // match graph_algo's title bar.
    signal newRequested()                 // open a new, blank document window
    signal saveRequested()
    signal saveAsRequested()
    signal loadRequested()
    signal closeFileRequested()           // close the current file and empty this window
    signal clearRequested()
    signal exportRequested(string fmt)   // "cpp" | "dot" | "jflap" | "tikz" | "handout" | "png" | "svg"
    signal importRequested(string fmt)   // "cpp" | "dot" | "jflap"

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
    // Hairline under the bar separating chrome from content; a glowing cyan edge
    // under neon (with a soft halo fading up into the bar).
    Rectangle {
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 1
        color: _defs.barBottom
        Rectangle {   // soft upward glow above the line (neon only)
            visible: _defs.neon
            anchors { left: parent.left; right: parent.right; bottom: parent.top }
            height: Theme.glowWidth
            gradient: Gradient {
                GradientStop { position: 0; color: "transparent" }
                GradientStop { position: 1; color: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, Theme.glowStrength) }
            }
        }
    }

    component WinBtn: ToolButton {
        implicitWidth: 46; implicitHeight: 38
        property color hoverColor: _defs.winBtnHover
        property color hoverTextColor: _defs.winBtnText
        contentItem: Text {
            text: parent.text
            color: parent.hovered ? parent.hoverTextColor : _defs.winBtnText
            font.pixelSize: 20
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle { color: parent.hovered ? parent.hoverColor : "transparent" }
    }
    component Sep: Rectangle {
        Layout.leftMargin: 6; Layout.rightMargin: 6
        Layout.alignment: Qt.AlignVCenter
        implicitWidth: 3; Layout.preferredHeight: 20
        color: _defs.separatorColor
    }
    // Filled pill button for the in-bar Home shortcut and document actions. Uses
    // the shared UiButton so it matches the sibling Graph Algorithm Studio's
    // title-bar buttons. Sized to its label (rather than a fixed width) so the
    // extra fsm actions all fit before the middle region has to clip.
    component ActionBtn: UiButton {
        Layout.alignment: Qt.AlignVCenter
        leftPadding: 14; rightPadding: 14
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 16
        spacing: 8

        // App icon (same logo as the .exe / taskbar icon), before the name.
        Image {
            source: "qrc:/qt/qml/FsmStudio/appicon.png"
            Layout.preferredWidth: _defs.iconSize
            Layout.preferredHeight: _defs.iconSize
            Layout.alignment: Qt.AlignVCenter
            sourceSize.width: _defs.iconSize * 2
            sourceSize.height: _defs.iconSize * 2
            fillMode: Image.PreserveAspectFit
            smooth: true; mipmap: true
        }
        // App / page name only (the current file moved to the far right, after the
        // document actions — see below).
        Label { text: bar.appName; color: _defs.titleText; font.pixelSize: 18; font.bold: true }

        // Flexible middle region (version + Home + document actions): takes the
        // slack when wide and clips from the right when the window narrows, so the
        // title and the theme / window controls are never pushed off (graph_algo).
        Item {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.fillHeight: true
            Layout.preferredWidth: midRow.implicitWidth
            clip: true
            RowLayout {
                id: midRow
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                spacing: 8

                // Version between dimmed vertical-bar separators (matches graph_algo).
                Sep { visible: bar.version.length > 0 }
                Label {
                    visible: bar.version.length > 0
                    text: bar.version
                    color: _defs.versionText
                    font.pixelSize: 15; font.bold: true
                    Layout.alignment: Qt.AlignVCenter
                }
                Sep { visible: bar.version.length > 0 }

                // Document actions (visualizer page only) — moved here from the
                // definition panel to match graph_algo's title bar.
                RowLayout {
                    visible: bar.page === "visualizer"
                    spacing: 8

                    ActionBtn {
                        text: "New"
                        onClicked: bar.newRequested()
                        ToolTip.visible: hovered; ToolTip.text: "Open a new, blank document in its own window  (Ctrl+N)"
                    }
                    ActionBtn {
                        text: "Open"
                        onClicked: bar.loadRequested()
                        ToolTip.visible: hovered; ToolTip.text: "Open a document — into this window when it's blank, otherwise a new one…  (Ctrl+O)"
                    }
                    ActionBtn {
                        text: "Close"
                        onClicked: bar.closeFileRequested()
                        ToolTip.visible: hovered; ToolTip.text: "Close the current file and empty this window (back to a blank document)"
                    }
                    ActionBtn {
                        text: "Save"
                        // An unsaved example is a read-only template — Save is disabled;
                        // use Save As to keep your own copy.
                        enabled: !bar.documentIsExample
                        onClicked: bar.saveRequested()
                        ToolTip.visible: hovered
                        ToolTip.text: bar.documentIsExample ? "Examples are read-only — use Save As"
                                                            : "Save the document  (Ctrl+S)"
                    }
                    ActionBtn {
                        text: "Save As"
                        onClicked: bar.saveAsRequested()
                        ToolTip.visible: hovered; ToolTip.text: "Save to a new file…"
                    }
                    ActionBtn {
                        text: "Clear"
                        onClicked: bar.clearRequested()
                        ToolTip.visible: hovered; ToolTip.text: "Clear the definition"
                    }
                    ActionBtn {
                        id: exportBtn
                        text: "Export ▾"
                        onClicked: exportMenu.open()
                        ToolTip.visible: hovered; ToolTip.text: "Export to another format"
                        Menu {
                            id: exportMenu
                            y: exportBtn.height          // open just below the button
                            // fsm::dfa for a deterministic machine, fsm::nfa otherwise —
                            // matching the class the C++ exporter actually emits.
                            MenuItem { text: "C++  (fsm::" + (bar.exportIsDeterministic ? "dfa" : "nfa") + ")…"; onTriggered: bar.exportRequested("cpp") }
                            MenuItem { text: "DOT  (Graphviz)…"; onTriggered: bar.exportRequested("dot") }
                            MenuItem { text: "JFLAP  (.jff)…";   onTriggered: bar.exportRequested("jflap") }
                            MenuItem { text: "TikZ  (LaTeX)…";   onTriggered: bar.exportRequested("tikz") }
                            MenuItem { text: "Handout  (PDF)…";  onTriggered: bar.exportRequested("handout") }
                            MenuItem { text: "PNG image…";       onTriggered: bar.exportRequested("png") }
                            MenuItem { text: "SVG image…";       onTriggered: bar.exportRequested("svg") }
                        }
                    }
                    ActionBtn {
                        id: importBtn
                        text: "Import ▾"
                        onClicked: importMenu.open()
                        ToolTip.visible: hovered; ToolTip.text: "Import from another format"
                        Menu {
                            id: importMenu
                            y: importBtn.height
                            MenuItem { text: "C++  (fsm::dfa)…"; onTriggered: bar.importRequested("cpp") }
                            MenuItem { text: "DOT  (Graphviz)…"; onTriggered: bar.importRequested("dot") }
                            MenuItem { text: "JFLAP  (.jff)…";   onTriggered: bar.importRequested("jflap") }
                        }
                    }
                }

                // Current file, moved here from the left (req): "—  <file> [*]".
                // The name is width-capped and elided so a long path can't push the
                // controls around; the "*" unsaved-changes marker sits outside.
                RowLayout {
                    visible: bar.page === "visualizer" && bar.documentName.length > 0
                    Layout.leftMargin: 10
                    Layout.alignment: Qt.AlignVCenter
                    spacing: 6
                    Label {
                        text: "—"
                        color: _defs.versionText
                        font.pixelSize: 18; font.bold: true
                        Layout.alignment: Qt.AlignVCenter
                    }
                    Label {
                        text: bar.documentName
                        color: _defs.titleText
                        font.pixelSize: 18; font.bold: true
                        elide: Text.ElideMiddle
                        Layout.maximumWidth: 260
                        Layout.alignment: Qt.AlignVCenter
                        ToolTip.visible: truncated && hoverArea.hovered
                        ToolTip.text: bar.documentName
                        HoverHandler { id: hoverArea }
                    }
                    Label {
                        visible: bar.documentModified
                        text: "*"                       // unsaved changes
                        color: _defs.titleText
                        font.pixelSize: 18; font.bold: true
                        Layout.alignment: Qt.AlignVCenter
                        ToolTip.visible: markHover.hovered
                        ToolTip.text: "Unsaved changes"
                        HoverHandler { id: markHover }
                    }
                    // Unsaved Knowledge example: an orange tag so it's clear this is a
                    // read-only template — Save is disabled; use Save As.
                    Rectangle {
                        visible: bar.documentIsExample
                        Layout.alignment: Qt.AlignVCenter
                        implicitHeight: 18
                        implicitWidth: exLabel.implicitWidth + 14
                        radius: 9
                        color: Qt.rgba(0.916, 0.345, 0.047, 0.12)   // #ea580c @ 12%
                        border.color: "#ea580c"; border.width: 1
                        Label {
                            id: exLabel
                            anchors.centerIn: parent
                            text: "example"
                            color: "#ea580c"
                            font.pixelSize: 11; font.bold: true
                        }
                    }
                }
            }
        }

        Item { Layout.preferredWidth: 8 }

        // Theme picker + accent swatch (matches graph_algo; scales to any number of
        // themes in UiPalette.themeNames). No "Theme" label — the bold value speaks
        // for itself.
        UiComboBox {
            id: themeBox
            Layout.preferredWidth: 110
            Layout.alignment: Qt.AlignVCenter
            model: bar.themeNames
            currentIndex: Math.max(0, bar.themeNames.indexOf(bar.themeName))
            font.capitalization: Font.Capitalize
            font.bold: true
            onActivated: bar.themeSelected(bar.themeNames[currentIndex])
            ToolTip.visible: hovered; ToolTip.text: "Application theme"
        }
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

        // Help: opens the FSM Knowledge reference in a modeless window (main window
        // only — the Help window itself doesn't show the button).
        ActionBtn {
            text: "Help"
            font.bold: true
            visible: bar.page === "visualizer"
            onClicked: bar.helpRequested()
            ToolTip.visible: hovered
            ToolTip.text: "Open the FSM Knowledge reference"
        }

        Item { Layout.preferredWidth: 8 }
        WinBtn { text: "—"; onClicked: bar.minimizeRequested() }
        WinBtn { text: bar.maximized ? "❐" : "☐"; onClicked: bar.maximizeToggled() }
        WinBtn { text: "✕"; hoverColor: "#e81123"; hoverTextColor: "white"; onClicked: bar.closeRequested() }
    }
}
