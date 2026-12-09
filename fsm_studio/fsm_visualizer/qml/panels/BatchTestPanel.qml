pragma ComponentBehavior: Bound
import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FsmStudio
import UiKit

// Docked content for the FSM Visualizer's "Test" tab: a batch word-tester. Enter
// one word per line (optionally prefixed "+ " to expect accept or "- " to expect
// reject); Run checks each against the built machine and shows a pass/fail
// column plus a summary. A quick way to validate a design against a spec. The
// input text is persisted across sessions.
Item {
    id: root
    property var ctl        // FsmViewModel
    property var results: []

    Settings { id: batchStore; category: "batchTests"; property string words }

    function run() {
        root.results = root.ctl ? root.ctl.runBatch(input.text) : []
    }
    // Summary counts for the header.
    readonly property int totalCount: root.results.length
    readonly property int checkedCount: {
        var n = 0
        for (var i = 0; i < root.results.length; i++) if (root.results[i].checked) n++
        return n
    }
    readonly property int failCount: {
        var n = 0
        for (var i = 0; i < root.results.length; i++)
            if (root.results[i].checked && !root.results[i].pass) n++
        return n
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10            // match the Build/Style/Log panes' content inset
        spacing: 8

        Label {
            Layout.fillWidth: true
            text: "One word per line (symbols separated by spaces). Prefix a line with "
                  + "“+ ” to expect accept or “- ” to expect reject; a bare line is just "
                  + "reported. A blank word is the empty word ε."
            wrapMode: Text.WordWrap
            color: Theme.textMuted
            font.pixelSize: 11
        }

        Frame {
            Layout.fillWidth: true
            Layout.preferredHeight: 150
            background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
            ScrollView {
                anchors.fill: parent
                clip: true
                TextArea {
                    id: input
                    text: batchStore.words
                    onTextChanged: batchStore.words = text
                    color: Theme.textPrimary
                    wrapMode: TextEdit.NoWrap
                    placeholderText: "+ a a b\n- a b a\nb b a"
                    font.family: "monospace"
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            UiButton { text: "Run"; highlighted: true; enabled: root.ctl && root.ctl.built; onClicked: root.run() }
            UiButton { text: "Clear"; onClicked: { input.text = ""; root.results = [] } }
            Item { Layout.fillWidth: true }
            Label {
                visible: root.totalCount > 0
                text: root.checkedCount > 0
                      ? (root.failCount === 0 ? (root.checkedCount + " passed") : (root.failCount + " failed / " + root.checkedCount + " checked"))
                      : (root.totalCount + " run")
                color: root.failCount > 0 ? "#ef4444" : "#16a34a"
                font.pixelSize: 12; font.bold: true
            }
        }

        // Results.
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: root.results
            spacing: 2
            // Reserve space for the vertical scrollbar so it sits beside the rows
            // instead of overlaying the accept/reject column on the right edge.
            ScrollBar.vertical: ScrollBar { id: resultsSb }
            delegate: Rectangle {
                id: rowItem
                required property var modelData
                width: (rowItem.ListView.view ? rowItem.ListView.view.width : 0)
                       - (resultsSb.visible ? resultsSb.width + 4 : 0)
                implicitHeight: 26
                radius: 4
                readonly property bool checked: rowItem.modelData.checked
                readonly property bool pass: rowItem.modelData.pass
                color: !checked ? "transparent"
                                : (pass ? Qt.rgba(0.08, 0.64, 0.29, 0.14) : Qt.rgba(0.94, 0.27, 0.27, 0.16))
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 6; anchors.rightMargin: 6
                    spacing: 8
                    // status glyph
                    Label {
                        text: rowItem.checked ? (rowItem.pass ? "✓" : "✗") : "·"
                        color: rowItem.checked ? (rowItem.pass ? "#16a34a" : "#ef4444") : Theme.textMuted
                        font.pixelSize: 14; font.bold: true
                        Layout.preferredWidth: 14
                    }
                    Label {
                        Layout.fillWidth: true
                        text: rowItem.modelData.word
                        color: Theme.textPrimary
                        font.family: "monospace"; font.pixelSize: 12
                        elide: Text.ElideRight
                    }
                    // actual result
                    Label {
                        text: rowItem.modelData.actual ? "accept" : "reject"
                        color: rowItem.modelData.actual ? "#16a34a" : "#ef4444"
                        font.pixelSize: 11
                    }
                    // expected (when checked and it differs it's the fail reason)
                    Label {
                        visible: rowItem.checked
                        text: "exp " + rowItem.modelData.expected
                        color: Theme.textMuted
                        font.pixelSize: 11
                    }
                }
            }
        }
    }
}
