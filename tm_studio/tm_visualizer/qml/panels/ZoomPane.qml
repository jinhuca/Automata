pragma ComponentBehavior: Bound

import QtQuick

// A zoomable viewport. Its content is laid out in a logical area of
// (width / zoom) × (height / zoom) and then scaled up by `zoom` to fill the pane,
// so fonts, spacing and controls all grow together while inner ScrollViews keep
// handling overflow. Ctrl + mouse-wheel zooms; the owning window wires keyboard
// shortcuts to zoomIn() / zoomOut() / resetZoom(). `zoom` is persisted by the owner
// (here, in the per-document session), so it survives across sessions.
Item {
    id: pane
    clip: true

    // 0.6×–2.5×, stepped multiplicatively so each notch / key press feels even.
    property real zoom: 1.0
    property real minZoom: 0.6
    property real maxZoom: 2.5
    property real step: 1.1

    // Child content goes here; it is sized and scaled by `holder` below.
    default property alias content: holder.data

    function _clamp(z) { return Math.max(pane.minZoom, Math.min(pane.maxZoom, z)) }
    function zoomIn()   { pane.zoom = pane._clamp(pane.zoom * pane.step); badge.flash() }
    function zoomOut()  { pane.zoom = pane._clamp(pane.zoom / pane.step); badge.flash() }
    function resetZoom() { pane.zoom = 1.0; badge.flash() }

    Item {
        id: holder
        width: pane.width / pane.zoom
        height: pane.height / pane.zoom
        transformOrigin: Item.TopLeft
        scale: pane.zoom
    }

    // Frontmost catcher: grabs Ctrl + wheel for zoom and lets every other wheel
    // (and all mouse / touch input) fall through to the content below, so the
    // Build form's own hover-scroll and the controls keep working unchanged.
    Item {
        anchors.fill: parent
        WheelHandler {
            acceptedModifiers: Qt.ControlModifier
            onWheel: function (ev) {
                if (ev.angleDelta.y > 0) pane.zoomIn()
                else if (ev.angleDelta.y < 0) pane.zoomOut()
            }
        }
    }

    // Transient "125 %" readout shown briefly after a zoom change.
    Rectangle {
        id: badge
        anchors { right: parent.right; top: parent.top; rightMargin: 10; topMargin: 10 }
        width: badgeLabel.implicitWidth + 16
        height: badgeLabel.implicitHeight + 10
        radius: 6
        color: Qt.rgba(0, 0, 0, 0.72)
        opacity: 0
        visible: opacity > 0
        z: 10
        function flash() { opacity = 1; hideTimer.restart() }
        Behavior on opacity { NumberAnimation { duration: 250 } }
        Text {
            id: badgeLabel
            anchors.centerIn: parent
            text: Math.round(pane.zoom * 100) + " %"
            color: "#ffffff"
            font.pixelSize: 12; font.bold: true
        }
        Timer { id: hideTimer; interval: 900; onTriggered: badge.opacity = 0 }
    }
}
