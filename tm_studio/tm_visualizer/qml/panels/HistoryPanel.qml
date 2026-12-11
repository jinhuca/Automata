pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TmStudio
import UiKit

// The History tab: the computation as a sequence of **instantaneous descriptions**
// (IDs) α q β — tape left of the head, the current state, then the tape from the
// head rightwards (its first symbol, under the head, is underlined). Consecutive
// IDs are separated by the turnstile ⊢. Clicking a row scrubs the run to that
// configuration; the current one is highlighted. `vm` is the TmViewModel.
ColumnLayout {
    id: panel
    property var vm
    property var win
    spacing: 6

    // Build the plain-text ID sequence for the Copy button: "α q β  ⊢  α q β  …".
    function idText() {
        if (!panel.vm) return ""
        var rows = panel.vm.history, out = []
        for (var i = 0; i < rows.length; i++) {
            var m = rows[i]
            out.push((("" + m.left)) + " " + m.state + " " + (("" + m.right)))
        }
        return out.join("  ⊢  ")
    }

    RowLayout {
        Layout.fillWidth: true
        Label { text: "Computation history"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 12 }
        Rectangle {
            visible: panel.vm && panel.vm.built
            radius: 4; color: Theme.panelBorder
            implicitWidth: badge.implicitWidth + 12; implicitHeight: badge.implicitHeight + 4
            Label {
                id: badge; anchors.centerIn: parent
                text: panel.vm ? (panel.vm.runCursor + " / " + panel.vm.runLen) : "0 / 0"
                color: Theme.textPrimary; font.pixelSize: 11
            }
        }
        Item { Layout.fillWidth: true }
        UiButton {
            text: "Copy"; implicitHeight: 26
            enabled: panel.vm && panel.vm.built
            onClicked: if (panel.vm) panel.vm.copyToClipboard(panel.idText())
        }
    }
    Label {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: "Each row is a configuration α q β: tape before the head · state · tape from the head (underlined)."
        color: Theme.textMuted; font.pixelSize: 11
    }
    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.panelBorder }

    Frame {
        Layout.fillWidth: true; Layout.fillHeight: true
        background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
        ListView {
            id: idList
            anchors.fill: parent
            clip: true
            model: panel.vm ? panel.vm.history : []
            spacing: 2
            currentIndex: panel.vm ? panel.vm.runCursor : 0
            onCountChanged: positionViewAtIndex(currentIndex, ListView.Contain)
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: Rectangle {
                id: row
                required property int index
                required property var modelData
                width: ListView.view.width
                height: idRow.implicitHeight + 8
                readonly property bool isCurrent: panel.vm && panel.vm.runCursor === row.index
                readonly property string status: "" + (modelData.status || "")
                color: isCurrent ? Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.14)
                                 : "transparent"
                radius: 4

                RowLayout {
                    id: idRow
                    anchors.left: parent.left; anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: 6; anchors.rightMargin: 6
                    spacing: 4

                    Label {   // step number
                        text: row.index === 0 ? "▷" : ("⊢")
                        color: Theme.textMuted; font.pixelSize: 13; font.family: "Consolas"
                    }
                    Label {   // tape left of the head
                        text: "" + row.modelData.left
                        color: Theme.textPrimary; font.pixelSize: 13; font.family: "Consolas"
                    }
                    Rectangle {   // state chip
                        implicitWidth: st.implicitWidth + 10; implicitHeight: st.implicitHeight + 4
                        radius: 4; color: "transparent"
                        border.color: row.isCurrent ? Theme.accent : Theme.panelBorder; border.width: 1
                        Label {
                            id: st; anchors.centerIn: parent
                            text: "" + row.modelData.state
                            color: Theme.accent; font.bold: true; font.pixelSize: 12; font.family: "Consolas"
                        }
                    }
                    Label {   // head symbol (underlined) — first char of the right part
                        text: ("" + row.modelData.right).charAt(0)
                        color: Theme.textPrimary; font.pixelSize: 13; font.bold: true
                        font.underline: true; font.family: "Consolas"
                    }
                    Label {   // the rest of the tape, right of the head
                        text: ("" + row.modelData.right).substring(1)
                        color: Theme.textPrimary; font.pixelSize: 13; font.family: "Consolas"
                    }
                    Item { Layout.fillWidth: true }
                    Label {   // halting tag
                        visible: row.status.length > 0
                        text: row.status === "accept" ? "✓ accept"
                            : row.status === "reject" ? "✗ reject"
                            : row.status === "stuck" ? "■ stuck"
                            : row.status === "limit" ? "… limit" : ""
                        color: row.status === "accept" ? Theme.acceptRing : "#ef4444"
                        font.pixelSize: 11; font.bold: true
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: if (panel.vm) panel.vm.seek(row.index)
                }
            }

            Label {
                anchors.centerIn: parent
                width: parent.width - 20
                visible: !panel.vm || panel.vm.history.length === 0
                text: "No run yet — type a word in the Log tab, then step or play."
                color: Theme.textMuted; font.pixelSize: 11
                wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter
            }
        }
    }
}
