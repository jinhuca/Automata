pragma ComponentBehavior: Bound

import QtQuick
import FsmStudio

// Draggable state nodes for the 2D view: per-state disc (role-coloured, pulses on
// (re)entry), selection ring, accepting inner ring, name label, hover banner,
// grid-snapped drag, and the UML-style entry/exit action block (draggable around
// the node). Extracted from GraphView2D.qml; `gv` is the view, `nodeModel` its
// state ListModel (read as the model and written on drag), `content` the zoom/pan
// layer used for drag coordinate mapping.
Repeater {
    id: nodes
    property var gv
    property var nodeModel
    property Item content

    model: nodes.nodeModel
    delegate: Item {
        id: nodeItem
        required property int index
        required property var model
        readonly property real r: nodes.gv.nodeRadius(nodeItem.model.name)   // per-state size
        x: nodeItem.model.x - r
        y: nodeItem.model.y - r
        width: r * 2
        height: r * 2
        z: 10

        // Expanding ring pulsed when this state is (re)entered during a run.
        Rectangle {
            id: pulse
            anchors.centerIn: parent
            width: nodeItem.r * 2; height: width; radius: width / 2
            color: "transparent"; border.color: nodes.gv.currentColor; border.width: 3
            opacity: 0
            z: -1
        }
        ParallelAnimation {
            id: pulseAnim
            property int dur: Math.max(120, Math.round(nodes.gv.stepMs * 0.6))
            NumberAnimation { target: pulse; property: "scale"; from: 1.0; to: 2.1; duration: pulseAnim.dur; easing.type: Easing.OutQuad }
            NumberAnimation { target: pulse; property: "opacity"; from: 0.85; to: 0.0; duration: pulseAnim.dur }
        }

        Rectangle {  // selection highlight ring (click a state to select it)
            visible: nodes.gv.selectedState === nodeItem.model.name
            anchors.centerIn: parent
            width: nodeItem.r * 2 + 14; height: width; radius: width / 2
            color: "transparent"; border.color: nodes.gv.currentColor; border.width: 2
        }
        Rectangle {  // neon glow halo behind the disc (faux bloom around the rim)
            visible: nodes.gv.glow
            anchors.centerIn: parent
            readonly property color haloColor: nodes.gv.isActive(nodeItem.model.name) ? nodes.gv.currentColor : nodes.gv.nodeBorder
            width: nodeItem.r * 2 + nodes.gv.glowWidth * 2
            height: width; radius: width / 2
            color: "transparent"
            border.color: Qt.rgba(haloColor.r, haloColor.g, haloColor.b, nodes.gv.glowStrength)
            border.width: nodes.gv.glowWidth
            z: -1
        }
        Rectangle {
            id: disc
            anchors.fill: parent
            radius: nodeItem.r
            property bool cur: nodes.gv.isActive(nodeItem.model.name)
            onCurChanged: if (cur) pulseAnim.restart()   // pulse when the token arrives
            // Active run state wins; otherwise a Steps-panel class tint, if any;
            // otherwise the normal role colour.
            readonly property var classTint: nodes.gv.classColors[nodeItem.model.name]
            color: disc.cur ? nodes.gv.currentColor
                            : (classTint !== undefined ? classTint
                                                       : nodes.gv.stateFill(nodeItem.model.name))
            border.color: disc.cur ? Qt.darker(nodes.gv.currentColor, 1.5) : nodes.gv.nodeBorder
            border.width: disc.cur ? 3 : 2
            // Inner concentric ring marks an accepting (final) state — the standard
            // automata-theory glyph. Drawn inside the disc (and before the label, so
            // the name paints on top) rather than as an outer ring, which would sit
            // in the same zone as the selection ring and neon halo.
            Rectangle {
                visible: nodes.gv.ctl.acceptStates.indexOf(nodeItem.model.name) >= 0
                anchors.centerIn: parent
                width: nodeItem.r * 2 - 8; height: width; radius: width / 2
                color: "transparent"
                border.color: disc.cur ? Qt.darker(nodes.gv.acceptColor, 1.4) : nodes.gv.acceptColor
                border.width: 2
            }
            Text {
                id: nodeLabel
                visible: nodes.gv.showNodeLabels
                // Per-state label offset (px) from the node centre; x right, y down.
                readonly property point loff: (nodes.gv.rev, nodes.gv.stateLabelOffset(nodeItem.model.name))
                anchors.centerIn: parent
                anchors.horizontalCenterOffset: loff.x
                anchors.verticalCenterOffset: loff.y
                width: nodeItem.r * 2 - 10            // keep long names inside the circle
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                // Show the alias if one is defined (display-only); the full name
                // stays in the hover banner. rev is a dependency so it re-evaluates.
                text: (nodes.gv.rev, nodes.gv.transducerOverlay, nodes.gv.transducerStateOut,
                       nodes.gv.stateLabel(nodeItem.model.name))
                font.bold: true; font.pixelSize: 13
                color: disc.cur ? "#1c1917" : nodes.gv.stateLabelColor(nodeItem.model.name)
            }
        }

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
            // Show the full state name (plus any entry/exit actions) in the
            // fixed hover banner (top of diagram).
            onContainsMouseChanged: {
                if (containsMouse) {
                    nodes.gv.hoverInfo = nodeItem.model.name
                    nodes.gv.hoverEntry = nodes.gv.entryMap[nodeItem.model.name] || ""
                    nodes.gv.hoverExit = nodes.gv.exitMap[nodeItem.model.name] || ""
                } else if (nodes.gv.hoverInfo === nodeItem.model.name) {
                    nodes.gv.hoverInfo = ""; nodes.gv.hoverEntry = ""; nodes.gv.hoverExit = ""
                }
            }
            property real offX: 0
            property real offY: 0
            onPressed: function(m) {
                nodes.gv.selectState(nodeItem.model.name);   // select the state (for size/colour editing)
                var g = mapToItem(nodes.content, m.x, m.y);
                offX = g.x - nodeItem.model.x;
                offY = g.y - nodeItem.model.y;
            }
            onPositionChanged: function(m) {
                if (!pressed || nodes.gv.locked) return;  // hover moves must not drag; locked = no repositioning
                var g = mapToItem(nodes.content, m.x, m.y);
                var nx = Math.round((g.x - offX) / nodes.gv.grid) * nodes.gv.grid;  // snap to grid
                var ny = Math.round((g.y - offY) / nodes.gv.grid) * nodes.gv.grid;
                nodes.nodeModel.setProperty(nodeItem.index, "x", nx);
                nodes.nodeModel.setProperty(nodeItem.index, "y", ny);
                nodes.nodeModel.setProperty(nodeItem.index, "pinned", true);
                nodes.gv.rev++;
            }
            onReleased: function(m) {
                if (!nodes.gv.locked) nodes.gv.committed();   // snapshot the finished drag for undo
            }
            onDoubleClicked: function(m) {  // reset this node to its ring slot
                if (nodes.gv.locked) return;
                nodes.nodeModel.setProperty(nodeItem.index, "pinned", false);
                nodes.gv.relayout();
                nodes.gv.committed();
            }
        }

        // UML-style entry/exit action labels. Default position is beneath the
        // node, but the block is draggable around the circle (angle persisted
        // per state); double-click resets to "below". The last-fired transition
        // tints the entry(to)/exit(from) line to cue the run.
        Item {
            id: actionBlock
            visible: nodes.gv.showActions && (actionBlock.entryTxt.length > 0 || actionBlock.exitTxt.length > 0)
            z: 9
            width: actionLayout.implicitWidth
            height: actionLayout.implicitHeight
            property string entryTxt: nodes.gv.entryMap[nodeItem.model.name] || ""
            property string exitTxt: nodes.gv.exitMap[nodeItem.model.name] || ""
            readonly property color entryColor: nodes.gv.isHotTo(nodeItem.model.name)
                                                ? nodes.gv.currentColor : nodes.gv.paneText
            readonly property color exitColor: nodes.gv.isHotFrom(nodeItem.model.name)
                                               ? nodes.gv.currentColor : nodes.gv.paneTextMuted
            // Angle around the node (default straight down = PI/2 in screen space).
            readonly property real ang: {
                nodes.gv.rev;  // re-evaluate when overrides change (drag/reset/import)
                var a = nodes.gv.actionAngle[nodeItem.model.name];
                return a === undefined ? Math.PI / 2 : a;
            }
            // Place the block so its nearest edge clears the circle along `ang`.
            readonly property point placed: {
                var cx = Math.cos(ang), cy = Math.sin(ang);
                var hw = width / 2, hh = height / 2;
                var tb = Math.min(Math.abs(cx) < 1e-4 ? 1e9 : hw / Math.abs(cx),
                                  Math.abs(cy) < 1e-4 ? 1e9 : hh / Math.abs(cy));
                var d = nodeItem.r + 4 + tb;  // node radius + gap + half-extent toward `ang`
                return Qt.point(nodeItem.r + cx * d - hw, nodeItem.r + cy * d - hh);
            }
            x: placed.x
            y: placed.y
            Column {
                id: actionLayout
                anchors.centerIn: parent
                spacing: 1
                Row {
                    visible: actionBlock.entryTxt.length > 0
                    anchors.left: parent.left
                    spacing: 3
                    ActionGlyph { isExit: false; color: actionBlock.entryColor
                        anchors.verticalCenter: parent.verticalCenter }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, nodes.gv.nr * 4)
                        elide: Text.ElideRight
                        text: actionBlock.entryTxt
                        font.pixelSize: 11
                        color: actionBlock.entryColor
                    }
                }
                Row {
                    visible: actionBlock.exitTxt.length > 0
                    anchors.left: parent.left
                    spacing: 3
                    ActionGlyph { isExit: true; color: actionBlock.exitColor
                        anchors.verticalCenter: parent.verticalCenter }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.min(implicitWidth, nodes.gv.nr * 4)
                        elide: Text.ElideRight
                        text: actionBlock.exitTxt
                        font.pixelSize: 11
                        color: actionBlock.exitColor
                    }
                }
            }
            // Drag the whole block around the node; double-click resets to below.
            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                onPositionChanged: function(m) {
                    if (!pressed) return;
                    var gp = mapToItem(nodes.content, m.x, m.y);
                    nodes.gv.actionAngle[nodeItem.model.name] =
                            Math.atan2(gp.y - nodeItem.model.y, gp.x - nodeItem.model.x);
                    nodes.gv.rev++;
                }
                onDoubleClicked: function(m) {
                    delete nodes.gv.actionAngle[nodeItem.model.name];
                    nodes.gv.rev++;
                }
            }
        }
    }
}
