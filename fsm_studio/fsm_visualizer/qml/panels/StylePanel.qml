pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FsmStudio
import UiKit

// Docked appearance controls for the FSM Visualizer's "Style" tab. Context-sensitive:
// the 2D set (bound to the GraphView `gv`) when the canvas is 2D, the 3D set (bound to
// the GraphView3D `gv3`) when 3D. These are the same controls that used to live in the
// on-canvas Style panes of Overlay2D / Overlay3D — only the location changed.
Item {
    id: root
    property var gv        // GraphView (2D)
    property var gv3       // GraphView3D
    property bool use3D: false

    component SectionLabel: Label { color: Theme.textMuted; font.pixelSize: 12; font.bold: true; Layout.topMargin: 4 }
    component RowLabel: Label { color: Theme.textMuted; font.pixelSize: 12 }

    // 2D colour swatch: single-click paints the working colour, double-click edits.
    component Swatch2: Column {
        id: sw
        property color swatch: "#000000"
        property bool ring: false
        property string label: ""
        property string role: ""
        property string tip: ""
        spacing: 2
        Timer { id: t; interval: 250; onTriggered: root.gv.paintRole(sw.role) }
        Rectangle {
            width: 20; height: 20; radius: sw.ring ? 10 : 4
            anchors.horizontalCenter: parent.horizontalCenter
            color: sw.ring ? "transparent" : sw.swatch
            border.color: sw.ring ? sw.swatch : Theme.panelBorder
            border.width: sw.ring ? 2 : 1
            MouseArea {
                id: ma; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor
                onClicked: t.restart()
                onDoubleClicked: { t.stop(); root.gv.colorEditRequested(sw.role) }
            }
            ToolTip.visible: sw.tip.length > 0 && ma.containsMouse; ToolTip.text: sw.tip; ToolTip.delay: 400
        }
        Label { text: sw.label; color: Theme.textMuted; font.pixelSize: 9; anchors.horizontalCenter: parent.horizontalCenter }
    }
    // 3D colour swatch.
    component Swatch3: Column {
        id: sw
        property color swatch: "#000000"
        property bool ring: false
        property string label: ""
        property string role: ""
        spacing: 2
        Timer { id: t; interval: 250; onTriggered: root.gv3.paintRole3D(sw.role) }
        Rectangle {
            width: 20; height: 20; radius: sw.ring ? 10 : 4
            anchors.horizontalCenter: parent.horizontalCenter
            color: sw.ring ? "transparent" : sw.swatch
            border.color: sw.ring ? sw.swatch : Theme.panelBorder
            border.width: sw.ring ? 2 : 1
            MouseArea {
                anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                onClicked: t.restart()
                onDoubleClicked: { t.stop(); root.gv3.colorEditRequested(sw.role) }
            }
        }
        Label { text: sw.label; color: Theme.textMuted; font.pixelSize: 9; anchors.horizontalCenter: parent.horizontalCenter }
    }
    // Labelled slider row (3D section).
    component SliderRow: RowLayout {
        property string label: ""
        property real from: 0; property real to: 1; property real value: 0
        property bool rounded: false
        signal moved(real v)
        Layout.fillWidth: true; spacing: 8
        Label { text: parent.label; color: Theme.textMuted; font.pixelSize: 12; Layout.preferredWidth: 64 }
        Slider {
            Layout.fillWidth: true; from: parent.from; to: parent.to; value: parent.value
            onMoved: parent.moved(parent.rounded ? Math.round(value) : value)
        }
    }

    ScrollView {
        anchors.fill: parent
        clip: true
        contentWidth: availableWidth
        // Reserve space for the vertical scrollbar so it sits beside the content
        // instead of overlaying the pane's right edge.
        ScrollBar.vertical.policy: ScrollBar.AsNeeded
        rightPadding: ScrollBar.vertical.visible ? ScrollBar.vertical.width + 4 : 0
        ColumnLayout {
            anchors.fill: parent
            // anchors.leftMargin: 10; anchors.rightMargin: 10
            anchors.margins: 10
            width: root.width
            spacing: 8

            // ======================= 2D appearance =======================
            ColumnLayout {
                visible: !root.use3D
                Layout.fillWidth: true
                spacing: 8

                SectionLabel { text: "Colours" }
                Flow {
                    Layout.fillWidth: true; spacing: 12;
                    Swatch2 { swatch: root.gv.initialColor; label: "init";   role: "initial"; tip: "Initial-state marker (entry arrow)" }
                    Swatch2 { ring: true; swatch: root.gv.acceptColor; label: "accept"; role: "accept"; tip: "Accepting-state ring" }
                    Swatch2 { swatch: root.gv.currentColor; label: "active"; role: "current"; tip: "Active state during a run" }
                    Swatch2 { swatch: root.gv.tokenColor; label: "token";    role: "token"; tip: "Run token" }
                    Swatch2 { swatch: root.gv.nodeFillEff; label: "state";   role: "node2d"; tip: "State fill colour" }
                    Swatch2 { swatch: root.gv.edgeColorEff; label: "edge";   role: "edge2d"; tip: "Transition line & arrowhead" }
                    Swatch2 { swatch: root.gv.labelTextEff; label: "label";  role: "label2d"; tip: "Transition label text" }
                }
                RowLayout {
                    Layout.fillWidth: true; spacing: 8
                    RowLabel { text: "paint:" }
                    Rectangle { width: 20; height: 20; radius: 4; color: root.gv.workingColor; border.color: Theme.textMuted; border.width: 1 }
                    Item { Layout.fillWidth: true }
                    UiButton { text: "Reset colours"; onClicked: root.gv.resetColors() }
                }
                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.panelBorder; Layout.topMargin: 4 }
                RowLayout {
                    Layout.fillWidth: true; spacing: 8
                    RowLabel { text: "Layout" }
                    UiComboBox {
                        Layout.fillWidth: true
                        readonly property var keys: ["custom", "grid", "circular", "force"]
                        model: ["Custom", "Grid", "Circular", "Force-directed"]
                        currentIndex: Math.max(0, keys.indexOf(root.gv.layout2d))
                        onActivated: root.gv.applyLayout2d(keys[currentIndex])
                        ToolTip.visible: hovered; ToolTip.text: "Arrange the states"
                    }
                    UiButton {
                        text: "Save"; onClicked: root.gv.saveCustomLayout2d()
                        ToolTip.visible: hovered; ToolTip.text: "Save the current arrangement as the Custom layout"
                    }
                }
                RowLayout {
                    Layout.fillWidth: true; spacing: 8
                    RowLabel { text: "State size" }
                    Slider { Layout.fillWidth: true; from: 0.2; to: 1.6; value: root.gv.allStateScale; onMoved: root.gv.allStateScale = value }
                    UiButton { text: "Reset"; onClicked: root.gv.resetAllStates()
                        ToolTip.visible: hovered; ToolTip.text: "Reset size + fill for every state" }
                }
                RowLayout {
                    Layout.fillWidth: true; spacing: 8
                    RowLabel { text: "Edges" }
                    UiComboBox {
                        Layout.preferredWidth: 110
                        model: ["Curved", "Straight"]
                        currentIndex: (root.gv.edgeStyle === "straight") ? 1 : 0
                        onActivated: root.gv.edgeStyle = (currentIndex === 0 ? "curved" : "straight")
                    }
                    Slider { Layout.fillWidth: true; from: 0; to: 60; value: root.gv.curvature
                        enabled: root.gv.edgeStyle === "curved"; onMoved: root.gv.curvature = value }
                }
                RowLayout {
                    Layout.fillWidth: true; spacing: 8
                    RowLabel { text: "Edge width" }
                    Slider { Layout.fillWidth: true; from: 0.1; to: 2.0; value: root.gv.edgeWidthScale
                        onMoved: root.gv.edgeWidthScale = value }
                    UiButton { text: "Reset"; onClicked: root.gv.edgeWidthScale = 1.0
                        ToolTip.visible: hovered; ToolTip.text: "Reset transition line thickness" }
                }
                RowLayout {
                    Layout.fillWidth: true; spacing: 8
                    RowLabel { text: "Token" }
                    UiComboBox {
                        Layout.preferredWidth: 110
                        model: ["Dot", "Ring", "Comet", "Chevron"]
                        currentIndex: ["dot", "ring", "comet", "chevron"].indexOf(root.gv.tokenStyle)
                        onActivated: root.gv.tokenStyle = ["dot", "ring", "comet", "chevron"][currentIndex]
                    }
                    Slider { Layout.fillWidth: true; from: 0.5; to: 2.0; value: root.gv.tokenScale; onMoved: root.gv.tokenScale = value }
                }
                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.panelBorder; Layout.topMargin: 4 }
                SectionLabel { text: "Grid" }
                RowLayout {
                    Layout.fillWidth: true; spacing: 12
                    Swatch2 { swatch: root.gv.gridColorEff; label: "grid"; role: "grid2d"; tip: "Background grid colour (click paints, double-click picks)" }
                    RowLabel { text: "Width" }
                    Slider { Layout.fillWidth: true; from: 0.25; to: 4.0; value: root.gv.gridWidth; onMoved: root.gv.gridWidth = value }
                    UiButton { text: "Reset"; onClicked: { root.gv.gridWidth = 1.0; root.gv.gridColorOverride = "transparent" }
                        ToolTip.visible: hovered; ToolTip.text: "Reset grid colour + width" }
                }
            }

            // ======================= 3D appearance =======================
            ColumnLayout {
                visible: root.use3D
                Layout.fillWidth: true
                spacing: 6

                RowLayout {
                    Layout.fillWidth: true; spacing: 8
                    Label { text: "Layout"; color: Theme.textMuted; font.pixelSize: 12; Layout.preferredWidth: 64 }
                    UiComboBox {
                        Layout.fillWidth: true
                        readonly property var keys: ["custom", "cuboid", "ring", "sphere", "force"]
                        model: ["Custom", "Cuboid", "Ring", "Global (sphere)", "Force-directed"]
                        currentIndex: Math.max(0, keys.indexOf(root.gv3.layout3d))
                        onActivated: root.gv3.applyLayout3d(keys[currentIndex])
                    }
                    UiButton {
                        text: "Save"; onClicked: root.gv3.saveCustomLayout3d()
                        ToolTip.visible: hovered; ToolTip.text: "Save the current arrangement as the Custom layout"
                    }
                }
                // Enclosure translucency — the sphere shell / cuboid wireframe box.
                SliderRow {
                    visible: root.gv3.layout3d === "sphere" || root.gv3.layout3d === "cuboid"
                    label: "Enclosure α"; from: 0.0; to: 0.6
                    value: root.gv3.enclosureAlpha; onMoved: (v) => root.gv3.enclosureAlpha = v
                }
                SliderRow { label: "Size"; from: 0.1; to: 1.6; value: root.gv3.nodeScale; onMoved: (v) => root.gv3.nodeScale = v }
                RowLayout {
                    Layout.fillWidth: true; spacing: 8
                    Label { text: "Edges"; color: Theme.textMuted; font.pixelSize: 12; Layout.preferredWidth: 64 }
                    UiComboBox {
                        Layout.fillWidth: true
                        model: ["Straight", "Curved"]
                        currentIndex: root.gv3.edge3dStyle === "curved" ? 1 : 0
                        onActivated: root.gv3.edge3dStyle = (currentIndex === 1 ? "curved" : "straight")
                    }
                }
                SliderRow { label: "Bend"; from: 0; to: 1; value: root.gv3.curvature3d; enabled: root.gv3.edge3dStyle === "curved"; onMoved: (v) => root.gv3.curvature3d = v }
                SliderRow { label: "Edge w"; from: 0.05; to: 1.6; value: root.gv3.edgeScale; onMoved: (v) => root.gv3.edgeScale = v }
                SliderRow { label: "Arrow"; from: 0.3; to: 2.0; value: root.gv3.arrowScale3d; onMoved: (v) => root.gv3.arrowScale3d = v }
                RowLayout {
                    Layout.fillWidth: true; spacing: 8
                    Label { text: "Token"; color: Theme.textMuted; font.pixelSize: 12; Layout.preferredWidth: 64 }
                    UiComboBox {
                        Layout.fillWidth: true
                        model: ["Dot", "Ring", "Comet", "Chevron"]
                        currentIndex: ["dot", "ring", "comet", "chevron"].indexOf(root.gv3.tokenStyle3d)
                        onActivated: root.gv3.tokenStyle3d = ["dot", "ring", "comet", "chevron"][currentIndex]
                    }
                }
                SliderRow { label: "Token sz"; from: 0.1; to: 2.0; value: root.gv3.tokenScale3d; onMoved: (v) => root.gv3.tokenScale3d = v }
                SliderRow { label: "State lbl"; from: 8; to: 40; rounded: true; value: root.gv3.nodeLabelSize; onMoved: (v) => root.gv3.nodeLabelSize = v }
                SliderRow { label: "Edge lbl"; from: 8; to: 36; rounded: true; value: root.gv3.edgeLabelSize; onMoved: (v) => root.gv3.edgeLabelSize = v }
                SliderRow { label: "Along"; from: 0.1; to: 0.9; value: root.gv3.labelAlong; onMoved: (v) => root.gv3.labelAlong = v }

                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.panelBorder; Layout.topMargin: 4 }
                SectionLabel { text: "Colours" }
                Flow {
                    Layout.fillWidth: true; spacing: 12
                    Swatch3 { swatch: root.gv3.colInitial; label: "init";  role: "initial" }
                    Swatch3 { ring: true; swatch: root.gv3.colAccept; label: "accept"; role: "accept" }
                    Swatch3 { swatch: root.gv3.colCurrent; label: "active"; role: "current" }
                    Swatch3 { swatch: root.gv3.colToken; label: "token";   role: "token" }
                    Swatch3 { swatch: root.gv3.colNodeEff; label: "state"; role: "node3d" }
                    Swatch3 { swatch: root.gv3.colEdgeEff; label: "edge";  role: "edge3d" }
                    Swatch3 { swatch: root.gv3.colLabelEff; label: "elabel"; role: "elabel" }
                }
                RowLayout {
                    Layout.fillWidth: true; spacing: 8
                    RowLabel { text: "paint:" }
                    Rectangle { width: 20; height: 20; radius: 4; color: root.gv3.workingColor; border.color: Theme.textMuted; border.width: 1 }
                    Item { Layout.fillWidth: true }
                    UiButton { text: "Reset colours"; onClicked: root.gv3.resetColors3D() }
                }
                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.panelBorder; Layout.topMargin: 4 }
                SectionLabel { text: "Grid & axes" }
                RowLayout {
                    Layout.fillWidth: true; spacing: 12
                    Swatch3 { swatch: root.gv3.axisColorX; label: "X axis"; role: "axisx3d" }
                    Swatch3 { swatch: root.gv3.axisColorY; label: "Y axis"; role: "axisy3d" }
                    Swatch3 { swatch: root.gv3.axisColorZ; label: "Z axis"; role: "axisz3d" }
                    Item { Layout.fillWidth: true }
                }
                SliderRow { label: "Axis w"; from: 0.01; to: 2.0; value: root.gv3.axisWidth; onMoved: (v) => root.gv3.axisWidth = v }
                SliderRow { label: "Grid gap"; from: 5; to: 300; rounded: true; value: root.gv3.gridInterval3d; onMoved: (v) => root.gv3.gridInterval3d = v }
            }
            Item { Layout.fillHeight: true }
        }
    }
}
