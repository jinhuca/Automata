pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import TmStudio
import UiKit

// The app's dialogs (document save/load + C++ export preview), kept out of Main.
// The window drives them through the functions below and supplies itself + the
// view-model so handlers don't reach across files for ids.
Item {
    id: dlgs
    required property var win
    required property var vm
    property var graph: null    // the 2D GraphView, for SVG diagram export

    // Which generated text the code dialog is showing ("cpp" | "dot") and, for C++,
    // whether to use the generated enum-class identity types.
    property string codeKind: "cpp"
    property bool codeEnum: false

    function saveAs() { saveDlg.open() }
    function load() { loadDlg.open() }
    function exportCpp() {
        dlgs.codeKind = "cpp"
        codeArea.text = dlgs.vm.exportCpp(dlgs.codeEnum)
        codeDialog.open()
    }
    function exportDot() {
        dlgs.codeKind = "dot"
        codeArea.text = dlgs.vm.exportDot()
        codeDialog.open()
    }
    function importCpp() { importDlg.open() }
    function exportSvg() { saveSvgDlg.open() }

    FileDialog {
        id: saveDlg
        fileMode: FileDialog.SaveFile
        nameFilters: ["TM visualizer (*.json)"]
        defaultSuffix: "json"
        onAccepted: dlgs.win.saveDocument(selectedFile)
    }
    FileDialog {
        id: loadDlg
        fileMode: FileDialog.OpenFile
        nameFilters: ["TM visualizer (*.json)"]
        // Route through Main so the file opens in a new window (or reuses this one
        // when it's a blank, unsaved document) — MS Word-style.
        onAccepted: dlgs.win.openFromDialog(selectedFile)
    }
    FileDialog {
        id: saveCodeDlg
        fileMode: FileDialog.SaveFile
        nameFilters: dlgs.codeKind === "dot"
                     ? ["Graphviz DOT (*.dot)", "Text (*.txt)"]
                     : ["C++ header (*.h)", "C++ source (*.cpp)"]
        defaultSuffix: dlgs.codeKind === "dot" ? "dot" : "h"
        onAccepted: dlgs.vm.saveTextToFile(selectedFile, codeArea.text)
    }
    FileDialog {
        id: saveSvgDlg
        fileMode: FileDialog.SaveFile
        nameFilters: ["SVG image (*.svg)"]
        defaultSuffix: "svg"
        onAccepted: if (dlgs.graph) dlgs.vm.saveTextToFile(selectedFile, dlgs.graph.exportSvg())
    }
    // Import a TM C++ snippet (as emitted by Export C++): read the file, parse it
    // back into a form map, and apply it to the Build form.
    FileDialog {
        id: importDlg
        fileMode: FileDialog.OpenFile
        nameFilters: ["C++ (*.h *.cpp *.hpp *.cc)", "Text (*.txt)", "All files (*)"]
        onAccepted: {
            var text = dlgs.vm.readTextFromFile(selectedFile)
            dlgs.win.applyImported(dlgs.vm.importCpp(text))
        }
    }

    Dialog {
        id: codeDialog
        title: dlgs.codeKind === "dot" ? "Export Graphviz DOT" : "Export C++  —  rule table"
        modal: true
        width: Math.min(720, dlgs.win.width - 80)
        height: Math.min(560, dlgs.win.height - 80)
        x: (dlgs.win.width - width) / 2
        y: (dlgs.win.height - height) / 2
        contentItem: ColumnLayout {
            spacing: 8
            Frame {
                Layout.fillWidth: true; Layout.fillHeight: true
                background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 6 }
                ScrollView {
                    anchors.fill: parent
                    clip: true
                    TextArea {
                        id: codeArea
                        readOnly: true
                        selectByMouse: true
                        wrapMode: TextEdit.NoWrap
                        font.family: "Consolas"; font.pixelSize: 13
                        color: Theme.textPrimary
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                UiButton {
                    text: "Copy"
                    onClicked: if (dlgs.vm) dlgs.vm.copyToClipboard(codeArea.text)
                }
                UiButton { text: "Save…"; onClicked: saveCodeDlg.open() }
                // C++ only: regenerate with strongly-typed enum identities.
                CheckBox {
                    visible: dlgs.codeKind === "cpp"
                    text: "enum identity"
                    checked: dlgs.codeEnum
                    onToggled: { dlgs.codeEnum = checked; codeArea.text = dlgs.vm.exportCpp(dlgs.codeEnum) }
                }
                Item { Layout.fillWidth: true }
                UiButton { text: "Close"; onClicked: codeDialog.close() }
            }
        }
    }
}
