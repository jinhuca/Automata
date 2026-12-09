pragma ComponentBehavior: Bound
import QtQuick

// The run token for the 2D PDA view: a small marker that animates along the last-
// fired edge on each step (dot / ring / comet / chevron styles). Only this overlay
// moves as gv.tokenT changes, so the edge layer needn't repaint per frame.
// Extracted from GraphView2D.qml; reads the view through `gv`.
Item {
    id: tokenItem
    property var gv

    visible: !!gv && gv.tokenOn
    z: 60
    width: 18 * gv.zoom * gv.tokenScale
    height: width
    x: (gv.tokenT, gv.panX + gv.tokenWorld().x * gv.zoom - width / 2)
    y: (gv.tokenT, gv.panY + gv.tokenWorld().y * gv.zoom - height / 2)

    // Comet trail: a larger soft halo behind the head.
    Rectangle {
        visible: tokenItem.gv.tokenStyle === "comet"
        anchors.centerIn: parent
        width: parent.width * 1.9; height: width; radius: width / 2
        color: tokenItem.gv.cToken; opacity: 0.25
    }
    // Dot / Ring / Comet-head: a circle (ring = outline only).
    Rectangle {
        visible: tokenItem.gv.tokenStyle !== "chevron"
        anchors.fill: parent
        radius: width / 2
        color: tokenItem.gv.tokenStyle === "ring" ? "transparent" : tokenItem.gv.cToken
        border.color: tokenItem.gv.tokenStyle === "ring" ? tokenItem.gv.cToken : "#ffffff"
        border.width: Math.max(1, (tokenItem.gv.tokenStyle === "ring" ? 3 : 2) * tokenItem.gv.zoom)
    }
    // Chevron: a triangle pointing along the direction of travel.
    Canvas {
        id: chev
        visible: tokenItem.gv.tokenStyle === "chevron"
        anchors.fill: parent
        rotation: (tokenItem.gv.tokenT, tokenItem.gv.tokenAngle())
        Connections { target: tokenItem.gv; function onTokenTChanged() { chev.requestPaint() } }
        onPaint: {
            var c = getContext("2d"); c.reset()
            c.fillStyle = tokenItem.gv.cToken
            c.strokeStyle = "#ffffff"; c.lineWidth = 1.5
            c.beginPath()
            c.moveTo(width, height / 2)
            c.lineTo(0, 2)
            c.lineTo(width * 0.4, height / 2)
            c.lineTo(0, height - 2)
            c.closePath(); c.fill(); c.stroke()
        }
    }
}
