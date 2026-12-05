pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

// Styled vertical divider for the on-canvas panes (a thin grey bar). Named
// ToolDivider — NOT "ToolSeparator" — so it doesn't shadow the built-in type.
// Matches the sibling Graph Algorithm Studio's overlay dividers.
ToolSeparator {
    id: divider
    contentItem: Rectangle {
        anchors.centerIn: parent
        anchors.verticalCenter: parent.verticalCenter
        implicitHeight: 20
        implicitWidth: 4
        anchors.topMargin: 18
        color: "#99888888"
    }
}
