pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Window
import FsmStudio
import UiKit

// All of the app's dialogs (colour pickers, document save/load, the code
// preview, and the import/export file pickers), kept out of Main.qml. The
// window drives them through the functions below and supplies itself, the
// controller and the graph so handlers don't reach across files for ids.
Item {
    id: dlgs
    required property var win
    required property var ctl
    required property var graph
    required property var graph3d

    // ---- colour pickers (one reusable dialog) ----
    property string _colorRole: ""
    function openColor(role, current) { dlgs._colorRole = role; colorDlg.selectedColor = current; colorDlg.open() }
    ColorDialog {
        id: colorDlg
        onAccepted: {
            var role = dlgs._colorRole
            if (["initial", "accept", "current", "token", "node2d", "edge2d", "label2d", "state2d", "grid2d"].indexOf(role) >= 0)
                dlgs.graph.applyColor(role, selectedColor)              // a 2D role (incl. shared accents + per-state)
            else if (["node3d", "edge3d", "elabel", "axisx3d", "axisy3d", "axisz3d"].indexOf(role) >= 0)
                dlgs.graph3d.applyColor3D(role, selectedColor)          // a 3D override role
            else if (role === "state")   dlgs.graph3d.applySelectedColor(selectedColor)
            else if (role === "edgesel") dlgs.graph3d.applySelectedEdgeColor(selectedColor)
            else if (role === "statelabel") dlgs.graph3d.applySelectedStateLabelColor(selectedColor)
            else if (role === "edgelabel")  dlgs.graph3d.applySelectedEdgeLabelColor(selectedColor)
            else if (role === "statelabel2d") dlgs.graph.applySelectedStateLabelColor(selectedColor)
            else if (role === "edgelabel2d")  dlgs.graph.applySelectedEdgeLabelColor(selectedColor)
            dlgs.graph.workingColor = selectedColor                     // shared paint colour (2D + 3D chips)
        }
    }

    // ---- document save / load (full JSON) ----
    // Save As: always prompt, prefilled with the current file (so it defaults to
    // the original name). Direct "Save" (no prompt) lives in the window.
    function saveAs() {
        // Prefill with the current file, or — for an unsaved Knowledge example — its
        // example file name, so saving it is just "pick a folder".
        if (dlgs.win.currentFile.length) saveDlg.selectedFile = dlgs.win.currentFile
        else if (dlgs.win.exampleName && dlgs.win.exampleName.length) saveDlg.selectedFile = dlgs.win.exampleName
        saveDlg.open()
    }
    function load() { loadDlg.open() }
    FileDialog {
        id: saveDlg
        fileMode: FileDialog.SaveFile
        nameFilters: ["FSM visualizer (*.json)"]
        defaultSuffix: "json"
        onAccepted: dlgs.win.saveDocument(selectedFile)
        onRejected: dlgs.win._cancelGuard()          // cancelled a Save-As during a guard: disarm
    }
    FileDialog {
        id: loadDlg
        fileMode: FileDialog.OpenFile
        nameFilters: ["FSM visualizer (*.json)"]
        // Open the chosen file in a new window (or reuse the current one when it's
        // blank) — MS Word-style multi-document open; see VisualizerWindow.openFromDialog.
        onAccepted: dlgs.win.openFromDialog(selectedFile)
    }

    // ---- export ----
    function exportCpp() {
        dlgs.win.rebuild()                              // reflect current form text (keeps run state)
        codeDialog.title = "Export C++  —  fsm::dfa"
        codeDialog.saveSuffix = "h"
        codeDialog.saveFilters = ["C++ header (*.h)", "C++ source (*.cpp)"]
        codeDialog.isCpp = true
        codeDialog.enumIdentity = false                 // default to the std::string form
        codeDialog.codeText = dlgs.ctl.exportCpp(false)
        codeDialog.present()
    }
    function exportDot() {
        dlgs.win.rebuild()
        codeDialog.title = "Export DOT  —  Graphviz"
        codeDialog.saveSuffix = "dot"
        codeDialog.saveFilters = ["Graphviz DOT (*.dot *.gv)"]
        codeDialog.isCpp = false                        // hide the identity toggle for DOT
        codeDialog.codeText = dlgs.ctl.exportDot()
        codeDialog.present()
    }
    function exportJflap() {
        dlgs.win.rebuild()
        codeDialog.title = "Export JFLAP  —  .jff"
        codeDialog.saveSuffix = "jff"
        codeDialog.saveFilters = ["JFLAP automaton (*.jff)"]
        codeDialog.isCpp = false                        // hide the identity toggle for JFLAP
        codeDialog.codeText = dlgs.ctl.exportJflap()
        codeDialog.present()
    }
    function exportTikz() {
        dlgs.win.rebuild()
        codeDialog.title = "Export TikZ  —  LaTeX"
        codeDialog.saveSuffix = "tex"
        codeDialog.saveFilters = ["LaTeX / TikZ (*.tex)"]
        codeDialog.isCpp = false                        // hide the identity toggle for TikZ
        codeDialog.codeText = dlgs.ctl.exportTikz()
        codeDialog.present()
    }
    function exportPng() { exportPngDlg.open() }
    function exportSvg() { exportSvgDlg.open() }
    function exportHandout() { exportHandoutDlg.open() }
    FileDialog {
        id: exportHandoutDlg
        fileMode: FileDialog.SaveFile
        nameFilters: ["PDF handout (*.pdf)"]
        defaultSuffix: "pdf"
        onAccepted: dlgs.win.exportHandout(selectedFile)
    }
    FileDialog {
        id: exportPngDlg
        fileMode: FileDialog.SaveFile
        nameFilters: ["PNG image (*.png)"]
        defaultSuffix: "png"
        onAccepted: dlgs.win.exportPng(selectedFile)
    }
    FileDialog {
        id: exportSvgDlg
        fileMode: FileDialog.SaveFile
        nameFilters: ["SVG image (*.svg)"]
        defaultSuffix: "svg"
        onAccepted: dlgs.ctl.saveTextToFile(selectedFile, dlgs.graph.exportSvg())
    }
    // Save whatever text the preview dialog holds (C++ or DOT); suffix/filters
    // follow codeDialog so one dialog serves both.
    FileDialog {
        id: saveTextDlg
        fileMode: FileDialog.SaveFile
        nameFilters: codeDialog.saveFilters
        defaultSuffix: codeDialog.saveSuffix
        onAccepted: dlgs.ctl.saveTextToFile(selectedFile, codeDialog.codeText)
    }

    // Read-only preview of generated code (C++ / DOT) with Copy + Save. A
    // top-level Window (not a Popup) so the native frame makes it movable and
    // resizable; one window serves both the C++ and DOT exports.
    Window {
        id: codeDialog
        property alias codeText: codeArea.text
        property string saveSuffix: "h"
        property var saveFilters: ["C++ header (*.h)", "C++ source (*.cpp)"]
        // C++ export only: which identity typing the preview currently shows.
        property bool isCpp: false
        property bool enumIdentity: false
        title: "Export"
        color: Theme.windowBg
        transientParent: dlgs.win
        modality: Qt.WindowModal
        width: 720
        height: 560
        minimumWidth: 420
        minimumHeight: 320

        // Centre over the main window on each open, then leave the user's move /
        // resize alone (no x/y binding that would fight dragging the window).
        function present() {
            x = dlgs.win.x + Math.round((dlgs.win.width - width) / 2)
            y = dlgs.win.y + Math.round((dlgs.win.height - height) / 2)
            visible = true
            raise()
            requestActivate()
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 8
            // Identity-type selector for the C++ export: std::string labels or a
            // generated enum class. Regenerates the preview on switch.
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                visible: codeDialog.isCpp
                Label {
                    text: "Identity type:"
                    color: Theme.textMuted
                    font.pixelSize: 13
                }
                UiToggleButton {
                    text: "std::string"
                    autoExclusive: true
                    checked: !codeDialog.enumIdentity
                    onClicked: {
                        codeDialog.enumIdentity = false
                        codeDialog.codeText = dlgs.ctl.exportCpp(false)
                    }
                }
                UiToggleButton {
                    text: "enum class"
                    autoExclusive: true
                    checked: codeDialog.enumIdentity
                    onClicked: {
                        codeDialog.enumIdentity = true
                        codeDialog.codeText = dlgs.ctl.exportCpp(true)
                    }
                }
                Item { Layout.fillWidth: true }
            }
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
                UiButton { text: "Save…"; onClicked: saveTextDlg.open() }
                Item { Layout.fillWidth: true }
                UiButton { text: "Close"; onClicked: codeDialog.close() }
            }
        }
    }

    // ---- import (C++ / DOT / JFLAP) ----
    function importCpp() { importCppDlg.open() }
    function importDot() { importDotDlg.open() }
    function importJflap() { importJflapDlg.open() }
    FileDialog {
        id: importCppDlg
        fileMode: FileDialog.OpenFile
        nameFilters: ["C++ (*.h *.cpp *.hpp *.cc)", "All files (*)"]
        onAccepted: dlgs.win.importDefFromUrl(selectedFile, "cpp")
    }
    FileDialog {
        id: importDotDlg
        fileMode: FileDialog.OpenFile
        nameFilters: ["Graphviz DOT (*.dot *.gv)", "All files (*)"]
        onAccepted: dlgs.win.importDefFromUrl(selectedFile, "dot")
    }
    FileDialog {
        id: importJflapDlg
        fileMode: FileDialog.OpenFile
        nameFilters: ["JFLAP automaton (*.jff)", "All files (*)"]
        onAccepted: dlgs.win.importDefFromUrl(selectedFile, "jflap")
    }
}
