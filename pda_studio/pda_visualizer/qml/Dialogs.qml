pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import PdaStudio
import UiKit

// The app's dialogs (document save/load + C++ export preview), kept out of Main.
// The window drives them through the functions below and supplies itself + the
// view-model so handlers don't reach across files for ids.
Item {
    id: dlgs
    required property var win
    required property var vm

    function saveAs() { saveDlg.open() }
    function load() { loadDlg.open() }
    function exportCpp() {
        codeArea.text = dlgs.vm.exportCpp()
        codeDialog.open()
    }

    FileDialog {
        id: saveDlg
        fileMode: FileDialog.SaveFile
        nameFilters: ["PDA visualizer (*.json)"]
        defaultSuffix: "json"
        onAccepted: dlgs.win.saveDocument(selectedFile)
    }
    FileDialog {
        id: loadDlg
        fileMode: FileDialog.OpenFile
        nameFilters: ["PDA visualizer (*.json)"]
        onAccepted: dlgs.win.loadDocument(selectedFile)
    }
    FileDialog {
        id: saveCodeDlg
        fileMode: FileDialog.SaveFile
        nameFilters: ["C++ header (*.h)", "C++ source (*.cpp)"]
        defaultSuffix: "h"
        onAccepted: dlgs.vm.saveTextToFile(selectedFile, codeArea.text)
    }

    Dialog {
        id: codeDialog
        title: "Export C++  —  pda::npda"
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
                    onClicked: { codeArea.selectAll(); codeArea.copy(); codeArea.deselect() }
                }
                UiButton { text: "Save…"; onClicked: saveCodeDlg.open() }
                Item { Layout.fillWidth: true }
                UiButton { text: "Close"; onClicked: codeDialog.close() }
            }
        }
    }
}
