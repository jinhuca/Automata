pragma ComponentBehavior: Bound

import QtQuick

// Edit handles for the 2D view, shown only while an edge / the initial stub is
// selected (and the scene isn't locked): endpoint anchor handles on the selected
// transition, and the initial-state stub direction handle. Extracted from
// GraphView2D.qml; `gv` is the view, `content` the zoom/pan layer (drag mapping),
// `edges` the GraphEdges2D instance (for the stub geometry).
Item {
    id: handles
    property var gv
    property Item content
    property var edges

    anchors.fill: parent

    // Endpoint drag handles for the selected (non-self) edge: drag either handle
    // around its node to move where the arrow attaches; double-click resets it.
    Repeater {
        model: handles.gv.shownTrans
        delegate: Item {
            id: hs
            required property var modelData
            anchors.fill: parent
            z: 20
            visible: handles.gv.selectedKey === handles.gv.edgeKey(modelData) && modelData.from !== modelData.to && !handles.gv.locked
            property var g: (handles.gv.rev, handles.gv.edgeGeom(modelData))

            component Handle: Rectangle {
                property bool fromEnd: true
                width: 15; height: 15; radius: 8
                color: "#ffffff"; border.color: handles.gv.currentColor; border.width: 2
                visible: hs.visible
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.CrossCursor
                    onPositionChanged: function(m) {
                        if (!pressed || handles.gv.locked) return;   // locked: no endpoint editing
                        var gp = mapToItem(handles.content, m.x, m.y);
                        var c = handles.gv.posOf(parent.fromEnd ? hs.modelData.from : hs.modelData.to);
                        var k = handles.gv.edgeKey(hs.modelData);
                        var o = handles.gv.edgeAnchor[k] || {};
                        var ang = Math.atan2(gp.y - c.y, gp.x - c.x);
                        if (parent.fromEnd) o.fa = ang; else o.ta = ang;
                        handles.gv.edgeAnchor[k] = o;
                        handles.gv.rev++;
                    }
                    onDoubleClicked: function(m) {
                        if (handles.gv.locked) return;
                        var k = handles.gv.edgeKey(hs.modelData);
                        var o = handles.gv.edgeAnchor[k] || {};
                        if (parent.fromEnd) delete o.fa; else delete o.ta;
                        handles.gv.edgeAnchor[k] = o;
                        handles.gv.rev++;
                    }
                }
            }
            Handle { fromEnd: true;  x: hs.g.sx - width / 2; y: hs.g.sy - height / 2 }
            Handle { fromEnd: false; x: hs.g.ex - width / 2; y: hs.g.ey - height / 2 }
        }
    }

    // Initial-state stub editing: click the green start arrow to select it, then
    // drag the handle to change its direction; double-click the handle resets to
    // automatic. The handle shows only while selected; tapping empty space (the
    // background TapHandler) deselects and hides it.
    Item {
        anchors.fill: parent
        z: 20
        visible: handles.edges.stubGeom !== null && !handles.gv.locked
        // Invisible hit area over the stub — selects it (shares selectedKey).
        MouseArea {
            width: 26; height: 26
            x: (handles.edges.stubGeom ? (handles.edges.stubGeom.sX + handles.edges.stubGeom.eX) / 2 : 0) - width / 2
            y: (handles.edges.stubGeom ? (handles.edges.stubGeom.sY + handles.edges.stubGeom.eY) / 2 : 0) - height / 2
            cursorShape: Qt.PointingHandCursor
            onClicked: { handles.gv.selectedKey = handles.gv.startKey; handles.gv.selectedState = "" }
        }
        // Direction handle — only while the stub is selected.
        Rectangle {
            visible: handles.gv.selectedKey === handles.gv.startKey
            width: 15; height: 15; radius: 8
            color: "#ffffff"; border.color: handles.gv.initialColor; border.width: 2
            x: (handles.edges.stubGeom ? handles.edges.stubGeom.sX : 0) - width / 2
            y: (handles.edges.stubGeom ? handles.edges.stubGeom.sY : 0) - height / 2
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.CrossCursor
                onPositionChanged: function(m) {
                    if (!pressed || handles.gv.locked) return;   // locked: no stub-direction editing
                    var gp = mapToItem(handles.content, m.x, m.y);
                    var nm = handles.gv.ctl.initialState;
                    var c = handles.gv.posOf(nm);
                    handles.gv.startAngle[nm] = Math.atan2(gp.y - c.y, gp.x - c.x);
                    handles.gv.rev++;
                }
                onDoubleClicked: function(m) {
                    delete handles.gv.startAngle[handles.gv.ctl.initialState];
                    handles.gv.rev++;
                }
            }
        }
    }
}
