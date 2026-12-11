pragma ComponentBehavior: Bound
import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import FsmStudio
import UiKit

// Docked content for the FSM Visualizer's "Test" tab: a batch word-tester. Enter
// one word per line (optionally prefixed "+ " to expect accept or "- " to expect
// reject); Run checks each against the built machine and shows a pass/fail column
// plus a summary. "Across all open machines" additionally runs the same word set
// against every other built document, giving an accept/reject matrix for side-by-
// side comparison, and the result table exports to CSV. Input persists per session.
Item {
    id: root
    property var ctl        // FsmViewModel (this document)
    property var win        // owning VisualizerWindow (to reach win.app.windows)

    // Result columns: cols[0] is this machine; the rest (when `allMachines`) are the
    // other built documents. Each entry is { name, rows:[runBatch rows] }; all share
    // the same word order (runBatch parses the same input identically per machine).
    property var cols: []
    property bool allMachines: false
    property int otherBuilt: 0   // # of other built documents (gates the checkbox)

    Settings { id: batchStore; category: "batchTests"; property string words }

    function refreshPeers() {
        var n = 0
        if (root.win && root.win.app && root.win.app.windows) {
            var ws = root.win.app.windows
            for (var i = 0; i < ws.length; i++) {
                var w = ws[i]
                if (w !== root.win && w.controller && w.controller.built) n++
            }
        }
        root.otherBuilt = n
    }

    // The machines to test against: this one first, then (optionally) the others.
    function machines() {
        var self = (root.win && root.win.displayName) ? (root.win.displayName() || "this") : "this"
        var out = [{ "name": self, "controller": root.ctl }]
        if (root.allMachines && root.win && root.win.app && root.win.app.windows) {
            var ws = root.win.app.windows
            for (var i = 0; i < ws.length; i++) {
                var w = ws[i]
                if (w === root.win) continue
                if (!w.controller || !w.controller.built) continue
                out.push({ "name": (w.displayName() || "Untitled"), "controller": w.controller })
            }
        }
        return out
    }

    function run() {
        root.refreshPeers()
        if (!root.ctl) { root.cols = []; return }
        var ms = root.machines()
        var cols = []
        for (var i = 0; i < ms.length; i++)
            cols.push({ "name": ms[i].name, "rows": ms[i].controller.runBatch(input.text) })
        root.cols = cols
    }

    // CSV of the current table: word, expected, then accept/reject per machine column.
    function csvEsc(v) {
        var s = "" + v
        return /[",\n]/.test(s) ? '"' + s.replace(/"/g, '""') + '"' : s
    }
    function buildCsv() {
        if (!root.cols.length) return ""
        var header = ["word", "expected"]
        for (var c = 0; c < root.cols.length; c++) header.push(root.cols[c].name)
        var lines = [header.map(root.csvEsc).join(",")]
        var n = root.cols[0].rows.length
        for (var i = 0; i < n; i++) {
            var r0 = root.cols[0].rows[i]
            var row = [r0.word, r0.expected || ""]
            for (var c2 = 0; c2 < root.cols.length; c2++)
                row.push(root.cols[c2].rows[i].actual ? "accept" : "reject")
            lines.push(row.map(root.csvEsc).join(","))
        }
        return lines.join("\n") + "\n"
    }

    Connections {
        target: root.win && root.win.app ? root.win.app : null
        function onWindowsChanged() { root.refreshPeers() }
    }
    Component.onCompleted: refreshPeers()

    // Summary counts come from this machine's column (cols[0]).
    readonly property var baseRows: root.cols.length ? root.cols[0].rows : []
    readonly property int totalCount: baseRows.length
    readonly property int checkedCount: {
        var n = 0
        for (var i = 0; i < baseRows.length; i++) if (baseRows[i].checked) n++
        return n
    }
    readonly property int failCount: {
        var n = 0
        for (var i = 0; i < baseRows.length; i++) if (baseRows[i].checked && !baseRows[i].pass) n++
        return n
    }

    FileDialog {
        id: csvDlg
        title: "Export batch results as CSV"
        fileMode: FileDialog.SaveFile
        nameFilters: ["CSV (*.csv)"]
        defaultSuffix: "csv"
        onAccepted: if (root.ctl) root.ctl.saveTextToFile(selectedFile, root.buildCsv())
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

        // Across-all-machines toggle (only when there are other built documents).
        CheckBox {
            id: allChk
            visible: root.otherBuilt > 0
            checked: root.allMachines
            onToggled: root.allMachines = checked
            text: "Across all open machines (" + root.otherBuilt + " other)"
            contentItem: Label {
                text: allChk.text; color: Theme.textPrimary; font.pixelSize: 11
                leftPadding: allChk.indicator.width + 6
                verticalAlignment: Text.AlignVCenter
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            UiButton { text: "Run"; highlighted: true; enabled: root.ctl && root.ctl.built; onClicked: root.run() }
            UiButton { text: "Clear"; onClicked: { input.text = ""; root.cols = [] } }
            UiButton {
                text: "CSV"
                enabled: root.totalCount > 0
                onClicked: csvDlg.open()
                ToolTip.visible: hovered; ToolTip.text: "Export the results table as CSV"
            }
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

        // Results. Single machine → compact accept/expected; multi → per-machine chips.
        ListView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: root.baseRows
            spacing: 2
            ScrollBar.vertical: ScrollBar { id: resultsSb }
            delegate: Rectangle {
                id: rowItem
                required property int index
                required property var modelData
                width: (rowItem.ListView.view ? rowItem.ListView.view.width : 0)
                       - (resultsSb.visible ? resultsSb.width + 4 : 0)
                implicitHeight: 26
                radius: 4
                readonly property bool checked: rowItem.modelData.checked
                readonly property bool pass: rowItem.modelData.pass
                readonly property bool multi: root.cols.length > 1
                color: !checked ? "transparent"
                                : (pass ? Qt.rgba(0.08, 0.64, 0.29, 0.14) : Qt.rgba(0.94, 0.27, 0.27, 0.16))
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 6; anchors.rightMargin: 6
                    spacing: 8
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
                    // Single machine: compact actual + expected.
                    Label {
                        visible: !rowItem.multi
                        text: rowItem.modelData.actual ? "accept" : "reject"
                        color: rowItem.modelData.actual ? "#16a34a" : "#ef4444"
                        font.pixelSize: 11
                    }
                    Label {
                        visible: !rowItem.multi && rowItem.checked
                        text: "exp " + rowItem.modelData.expected
                        color: Theme.textMuted
                        font.pixelSize: 11
                    }
                    // Multi machine: an accept/reject chip per machine column.
                    Row {
                        visible: rowItem.multi
                        spacing: 6
                        Repeater {
                            model: rowItem.multi ? root.cols : []
                            delegate: Rectangle {
                                id: chip
                                required property var modelData
                                readonly property bool acc: modelData.rows[rowItem.index]
                                                            && modelData.rows[rowItem.index].actual
                                implicitWidth: chipLbl.implicitWidth + 12
                                implicitHeight: 18
                                radius: 3
                                color: chip.acc ? Qt.rgba(0.08, 0.64, 0.29, 0.14) : Qt.rgba(0.94, 0.27, 0.27, 0.12)
                                border.color: chip.acc ? "#16a34a" : "#ef4444"; border.width: 1
                                Label {
                                    id: chipLbl
                                    anchors.centerIn: parent
                                    text: chip.modelData.name + ": " + (chip.acc ? "A" : "R")
                                    color: chip.acc ? "#16a34a" : "#ef4444"
                                    font.pixelSize: 10
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
