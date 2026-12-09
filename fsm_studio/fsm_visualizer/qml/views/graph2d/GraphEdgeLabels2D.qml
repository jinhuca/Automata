pragma ComponentBehavior: Bound

import QtQuick

// Transition symbol labels for the 2D view: one draggable, selectable pill per
// transition (follows the nodes via gv.rev; amber when its edge is firing).
// Dragging a label reshapes that arrow — a normal edge bends toward the cursor,
// a self-loop rotates/resizes around its node; double-click resets it. Extracted
// from GraphView2D.qml; `gv` is the view, `content` the zoom/pan layer used for
// drag coordinate mapping.
Repeater {
    id: labels
    property var gv
    property Item content

    model: labels.gv.shownTrans
    delegate: Rectangle {
        id: lblBox
        required property var modelData
        // One pill per merged edge: only the group representative shows it, and its
        // text joins every parallel symbol between the two states ("a, b").
        visible: labels.gv.showEdgeLabels && labels.gv.isPrimaryEdge(modelData)
        property point p: (labels.gv.rev, labels.gv.labelAdj, labels.gv.labelDisplayPos(modelData))
        property bool hot: labels.gv.groupHot(modelData)
        property bool selected: labels.gv.selectedKey === labels.gv.edgeKey(modelData)
        x: p.x - width / 2
        y: p.y - height / 2
        width: lbl.width + 14
        height: lbl.implicitHeight + 6
        radius: 4
        color: labels.gv.labelBg
        border.width: lblBox.selected ? 2 : 1
        border.color: lblBox.selected ? labels.gv.currentColor : (lblBox.hot ? labels.gv.currentColor : labels.gv.labelBorder)
        Text {
            id: lbl; anchors.centerIn: parent
            // Per-edge alias wins, else symbol alias, else raw symbol (display-only);
            // the full "from —symbol→ to" stays in the hover banner.
            text: (labels.gv.rev, labels.gv.transducerOverlay, labels.gv.transducerEdgeOut,
                   labels.gv.groupLabel(lblBox.modelData))
            width: Math.min(implicitWidth, 160)   // cap over-long (merged) labels; hover shows the full list
            elide: Text.ElideRight
            color: lblBox.hot ? Qt.darker(labels.gv.currentColor, 1.4)
                              : (labels.gv.rev, labels.gv.edgeLabelColorFor(labels.gv.edgeKey(lblBox.modelData)))
            font.bold: true; font.pixelSize: 12
        }
        HoverHandler {
            id: lblHover
            onHoveredChanged: {
                var info = lblBox.modelData.from + "  —" + labels.gv.groupSymbols(lblBox.modelData)
                        + "→  " + lblBox.modelData.to
                if (hovered) { labels.gv.hoverInfo = info; labels.gv.hoverEntry = ""; labels.gv.hoverExit = "" }
                else if (labels.gv.hoverInfo === info) labels.gv.hoverInfo = ""
            }
        }

        // Drag a transition's label to reshape that arrow — a normal edge bends
        // toward the cursor; a self-loop rotates around its node (and its size
        // follows the drag distance). Double-click resets the edge.
        MouseArea {
            anchors.fill: parent
            cursorShape: pressed ? Qt.ClosedHandCursor : Qt.SizeAllCursor
            readonly property bool self: lblBox.modelData.from === lblBox.modelData.to
            // Click selects this edge (reveals endpoint handles for non-self edges).
            onClicked: function(m) { labels.gv.selectedKey = labels.gv.edgeKey(lblBox.modelData); labels.gv.selectedState = ""; }
            onPositionChanged: function(m) {
                if (!pressed || labels.gv.locked) return;   // locked: no edge reshaping
                var gpt = mapToItem(labels.content, m.x, m.y);
                if (self) {
                    var c = labels.gv.posOf(lblBox.modelData.from);
                    var dx = gpt.x - c.x, dy = gpt.y - c.y;
                    var dist = Math.hypot(dx, dy);
                    labels.gv.edgeSelf[labels.gv.edgeKey(lblBox.modelData)] =
                            { a: Math.atan2(dy, dx), r: Math.max(24, Math.min(dist - labels.gv.nr, 140)) };
                } else {
                    var p = labels.gv.posOf(lblBox.modelData.from), q = labels.gv.posOf(lblBox.modelData.to);
                    var ex = q.x - p.x, ey = q.y - p.y, len = Math.hypot(ex, ey);
                    if (len < 1) len = 1;
                    var px = -ey / len, py = ex / len;          // unit perpendicular
                    var midx = (p.x + q.x) / 2, midy = (p.y + q.y) / 2;
                    var signed = (gpt.x - midx) * px + (gpt.y - midy) * py;
                    labels.gv.edgeBend[labels.gv.edgeKey(lblBox.modelData)] = signed * 2;  // label sits at bend/2
                }
                labels.gv.rev++;
            }
            onDoubleClicked: function(m) {
                if (labels.gv.locked) return;   // locked: no edge-shape reset
                if (self) delete labels.gv.edgeSelf[labels.gv.edgeKey(lblBox.modelData)];
                else delete labels.gv.edgeBend[labels.gv.edgeKey(lblBox.modelData)];
                labels.gv.rev++;
            }
        }
    }
}
