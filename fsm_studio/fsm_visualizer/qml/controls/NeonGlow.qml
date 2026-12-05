pragma ComponentBehavior: Bound
import QtQuick
import FsmStudio

// Faux neon glow for chrome: concentric translucent rims hugging the INSIDE edge of
// a rounded panel, giving a soft lit-border look. Chosen over a MultiEffect blur so
// it stays clip-safe (never drawn outside the panel) and never touches the panel's
// interactive content — a blurred effect would need the source hidden, killing input.
// Renders nothing unless the neon theme is active, so other themes pay no cost.
// Usage: drop inside a panel's background Rectangle, `anchors.fill: parent`, and set
// `radius` to match the panel's corner radius.
Item {
    id: g
    property color glowColor: Theme.accent
    property real radius: 8
    property real strength: Theme.glowStrength
    property int rings: 2
    visible: Theme.glow

    Repeater {
        model: g.rings
        delegate: Rectangle {
            required property int index
            anchors.fill: parent
            anchors.margins: index                       // inset each ring by 0,1 px
            radius: Math.max(0, g.radius - index)
            color: "transparent"
            border.color: Qt.rgba(g.glowColor.r, g.glowColor.g, g.glowColor.b,
                                   g.strength * (1 - index * 0.35))
            border.width: 1
        }
    }
}
