pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import TmStudio
import UiKit

// The Batch tab: run many input words at once and classify each as accept /
// reject / loop. This makes the decide-vs-recognize distinction concrete — a word
// that neither accepts nor rejects within the step cap is reported as "loop"
// (halting undetermined). Enter one word per line; click a result to load it into
// the single-word run. `vm` is the TmViewModel; `win` owns the shared input word.
ColumnLayout {
    id: panel
    property var vm
    property var win
    spacing: 6

    property var results: []    // [{ word, status, steps, verdict }]
    property int nAccept: 0
    property int nReject: 0
    property int nLoop: 0

    function runAll() {
        if (!panel.vm || !panel.vm.built) return
        var lines = wordsArea.text.split("\n")
        var out = [], a = 0, r = 0, l = 0
        for (var i = 0; i < lines.length; i++) {
            var w = lines[i].trim()
            if (w.length === 0) continue
            var res = panel.vm.classify(w)
            out.push(res)
            if (res.verdict === "accept") a++
            else if (res.verdict === "loop") l++
            else r++
        }
        panel.results = out
        panel.nAccept = a; panel.nReject = r; panel.nLoop = l
    }

    // CSV of the results table: word, verdict (accept/reject/loop), step count, and
    // the transducer output (final tape). For spreadsheets / reports.
    function csvEsc(v) {
        var s = "" + v
        return /[",\n]/.test(s) ? '"' + s.replace(/"/g, '""') + '"' : s
    }
    function buildCsv() {
        var lines = ["word,verdict,steps,output"]
        for (var i = 0; i < panel.results.length; i++) {
            var r = panel.results[i]
            lines.push([r.word, r.verdict, r.steps, (r.output || "")].map(panel.csvEsc).join(","))
        }
        return lines.join("\n") + "\n"
    }

    FileDialog {
        id: csvDlg
        title: "Export batch results as CSV"
        fileMode: FileDialog.SaveFile
        nameFilters: ["CSV (*.csv)"]
        defaultSuffix: "csv"
        onAccepted: if (panel.vm) panel.vm.saveTextToFile(selectedFile, panel.buildCsv())
    }

    RowLayout {
        Layout.fillWidth: true
        Label { text: "Batch test"; color: Theme.textPrimary; font.bold: true; font.pixelSize: 12 }
        Item { Layout.fillWidth: true }
        UiButton {
            text: "Run all"; highlighted: true; implicitHeight: 26
            enabled: panel.vm && panel.vm.built
            onClicked: panel.runAll()
        }
        UiButton {
            text: "CSV"; implicitHeight: 26
            enabled: panel.results.length > 0
            onClicked: csvDlg.open()
            ToolTip.visible: hovered; ToolTip.text: "Export the results table as CSV"
        }
        UiButton {
            text: "Clear"; implicitHeight: 26
            onClicked: { wordsArea.text = ""; panel.results = []; panel.nAccept = panel.nReject = panel.nLoop = 0 }
        }
    }
    Label {
        Layout.fillWidth: true; wrapMode: Text.WordWrap
        text: "One word per line. Each is run to a halt or the step cap; “loop” means it didn’t halt in time."
        color: Theme.textMuted; font.pixelSize: 11
    }

    // ---- word list editor ----
    Frame {
        Layout.fillWidth: true; Layout.preferredHeight: 96
        background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
        ScrollView {
            anchors.fill: parent; clip: true
            TextArea {
                id: wordsArea
                enabled: panel.vm && panel.vm.built
                placeholderText: "0\n1\n0110\n000"
                wrapMode: TextEdit.NoWrap
                font.family: "Consolas"; font.pixelSize: 13
                color: Theme.textPrimary
            }
        }
    }

    // ---- summary counts ----
    RowLayout {
        Layout.fillWidth: true; spacing: 10
        visible: panel.results.length > 0
        Label { text: "✓ " + panel.nAccept + " accept"; color: Theme.acceptRing; font.pixelSize: 11; font.bold: true }
        Label { text: "✗ " + panel.nReject + " reject"; color: "#ef4444"; font.pixelSize: 11; font.bold: true }
        Label { text: "… " + panel.nLoop + " loop"; color: "#d9920a"; font.pixelSize: 11; font.bold: true }
        Item { Layout.fillWidth: true }
        Label { text: panel.results.length + " total"; color: Theme.textMuted; font.pixelSize: 11 }
    }
    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.panelBorder; visible: panel.results.length > 0 }

    // ---- results ----
    Frame {
        Layout.fillWidth: true; Layout.fillHeight: true
        background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
        ListView {
            id: resList
            anchors.fill: parent
            clip: true
            model: panel.results
            spacing: 2
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: Rectangle {
                id: row
                required property var modelData
                width: ListView.view.width
                height: rl.implicitHeight + 8
                color: "transparent"; radius: 4
                readonly property string verdict: "" + row.modelData.verdict
                readonly property color vColor: verdict === "accept" ? Theme.acceptRing
                                               : verdict === "loop" ? "#d9920a" : "#ef4444"

                RowLayout {
                    id: rl
                    anchors.left: parent.left; anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: 8; anchors.rightMargin: 8
                    spacing: 8
                    Rectangle {   // verdict chip
                        implicitWidth: vlab.implicitWidth + 12; implicitHeight: vlab.implicitHeight + 4
                        radius: 4; color: Qt.rgba(row.vColor.r, row.vColor.g, row.vColor.b, 0.16)
                        border.color: row.vColor; border.width: 1
                        Label {
                            id: vlab; anchors.centerIn: parent
                            text: row.verdict === "accept" ? "accept" : row.verdict === "loop" ? "loop" : "reject"
                            color: row.vColor; font.pixelSize: 11; font.bold: true
                        }
                    }
                    Label {
                        text: ("" + row.modelData.word).length ? ("" + row.modelData.word) : "ε"
                        color: Theme.textPrimary; font.pixelSize: 13; font.family: "Consolas"
                        elide: Text.ElideRight
                    }
                    Label {   // transducer output (final tape)
                        text: "⇒"
                        visible: ("" + (row.modelData.output || "")).length > 0
                        color: Theme.textMuted; font.pixelSize: 12
                    }
                    Label {
                        Layout.fillWidth: true
                        visible: ("" + (row.modelData.output || "")).length > 0
                        text: "" + (row.modelData.output || "")
                        color: Theme.accent; font.pixelSize: 13; font.family: "Consolas"
                        elide: Text.ElideRight
                    }
                    Item { Layout.fillWidth: true; visible: !(("" + (row.modelData.output || "")).length > 0) }
                    Label {
                        text: row.modelData.steps + " steps"
                        color: Theme.textMuted; font.pixelSize: 11
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    // Load this word into the single-word run (Log tab) for stepping.
                    onClicked: {
                        if (panel.win) panel.win.inputWord = "" + row.modelData.word
                        if (panel.vm) panel.vm.loadWord("" + row.modelData.word)
                    }
                    ToolTip.visible: containsMouse; ToolTip.text: "Load this word into the run"
                    hoverEnabled: true
                }
            }

            Label {
                anchors.centerIn: parent
                width: parent.width - 20
                visible: panel.results.length === 0
                text: "Enter words above and press Run all."
                color: Theme.textMuted; font.pixelSize: 11
                wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter
            }
        }
    }
}
