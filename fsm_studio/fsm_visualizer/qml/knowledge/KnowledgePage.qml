pragma ComponentBehavior: Bound
import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import FsmStudio
import UiKit

// FSM Knowledge workspace: a curated, read-only reference for finite automata.
// Master–detail — a category-grouped, searchable topic browser on the left; the
// selected topic's Markdown article on the right. Example topics can be loaded
// straight into the Visualizer. Content lives in KnowledgeContent.qml. Mirrors
// the sibling Graph Algorithm Studio's Knowledge page.
Item {
    id: page

    // Emitted by an Example topic's "Open in Visualizer" button; the window loads
    // the definition into the form and switches to the Visualizer.
    signal openInVisualizerRequested(var def)

    KnowledgeContent { id: kb }

    property string query: ""
    property string currentId: ""
    property var current: page.topicById(page.currentId)

    function topicById(id) {
        for (var i = 0; i < kb.topics.length; i++)
            if (kb.topics[i].id === id) return kb.topics[i];
        return null;
    }
    // Topics filtered by the search text, grouped by category (first-seen order).
    function computeGroups(q) {
        var ql = (q || "").toLowerCase();
        var order = [], map = ({});
        for (var i = 0; i < kb.topics.length; i++) {
            var t = kb.topics[i];
            if (ql.length && t.title.toLowerCase().indexOf(ql) < 0
                    && t.summary.toLowerCase().indexOf(ql) < 0) continue;
            if (!map[t.category]) { map[t.category] = []; order.push(t.category); }
            map[t.category].push(t);
        }
        return order.map(function (c) { return { name: c, items: map[c] }; });
    }
    property var groups: page.computeGroups(page.query)

    // Split an article body into blocks at each "## " heading, so each section can
    // render in its own TextEdit with a blank line of layout spacing between them
    // (Markdown itself collapses blank lines, and padding the text would pollute
    // copied content). The lead paragraph before the first heading is block 0.
    function bodySections(body) {
        if (!body) return [];
        return body.split(/\n(?=## )/);
    }

    Settings {
        id: settings
        category: "knowledgeFsm"
        property var splitState       // SplitView.saveState() blob (browser width)
        property string topicId       // last-selected topic
        property alias zoom: kZoomPane.zoom   // master/detail zoom level
    }

    // Zoom the master/detail content from the keyboard, mirroring the Ctrl+wheel
    // zoom handled inside ZoomPane.
    Shortcut { sequences: ["Ctrl++", "Ctrl+="]; onActivated: kZoomPane.zoomIn() }
    Shortcut { sequence: "Ctrl+-"; onActivated: kZoomPane.zoomOut() }
    Shortcut { sequence: "Ctrl+0"; onActivated: kZoomPane.resetZoom() }
    Component.onCompleted: {
        var t = (settings.topicId && page.topicById(settings.topicId)) ? settings.topicId
                                                                       : (kb.topics.length ? kb.topics[0].id : "");
        page.currentId = t;
    }
    Component.onDestruction: settings.topicId = page.currentId

    // Zoomable master/detail: Ctrl+wheel (or Ctrl +/-/0) scales the topic browser
    // and the article together — fonts, spacing and controls.
    ZoomPane {
        id: kZoomPane
        anchors.fill: parent

        SplitView {
            id: kSplit
            anchors.fill: parent
            anchors.margins: 14
            orientation: Qt.Horizontal

            Component.onCompleted: if (settings.splitState) restoreState(settings.splitState)
            Component.onDestruction: settings.splitState = saveState()

            handle: Rectangle {
                id: kHandle
                implicitWidth: 14; implicitHeight: 14
                color: "transparent"
                readonly property bool active: SplitHandle.hovered || SplitHandle.pressed
                readonly property bool held: SplitHandle.pressed
                Rectangle {
                    anchors.centerIn: parent
                    width: 2; height: 30; radius: 1
                    color: kHandle.held ? Theme.accent : (kHandle.active ? Theme.panelBorder : "transparent")
                }
            }

            // ---------------- topic browser ----------------
            Frame {
                SplitView.preferredWidth: 280
                SplitView.minimumWidth: 220
                background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 8 }

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 8

                    TextField {
                        id: searchField
                        Layout.fillWidth: true
                        placeholderText: "Search topics…"
                        text: page.query
                        color: Theme.textPrimary
                        selectByMouse: true
                        onTextChanged: page.query = text
                    }

                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        contentWidth: availableWidth

                        ColumnLayout {
                            width: parent.width
                            spacing: 2

                            Repeater {
                                model: page.groups
                                delegate: ColumnLayout {
                                    id: grp
                                    required property var modelData
                                    Layout.fillWidth: true
                                    spacing: 2

                                    Label {
                                        text: grp.modelData.name.toUpperCase()
                                        color: Theme.textMuted
                                        font.pixelSize: 11; font.bold: true
                                        Layout.topMargin: 8; Layout.leftMargin: 4
                                    }
                                    Repeater {
                                        model: grp.modelData.items
                                        delegate: Rectangle {
                                            id: row
                                            required property var modelData
                                            Layout.fillWidth: true
                                            implicitHeight: 34
                                            radius: 6
                                            readonly property bool sel: page.currentId === row.modelData.id
                                            color: row.sel ? Theme.button
                                                           : (rowArea.containsMouse ? Qt.rgba(Theme.textPrimary.r, Theme.textPrimary.g, Theme.textPrimary.b, 0.06)
                                                                                    : "transparent")
                                            RowLayout {
                                                anchors.fill: parent
                                                anchors.leftMargin: 6; anchors.rightMargin: 6
                                                spacing: 6
                                                Label { text: row.modelData.glyph; font.family: "Segoe UI Emoji"; font.pixelSize: 14 }
                                                Label {
                                                    Layout.fillWidth: true
                                                    text: row.modelData.title
                                                    color: Theme.textPrimary
                                                    font.pixelSize: 13
                                                    elide: Text.ElideRight
                                                }
                                            }
                                            MouseArea {
                                                id: rowArea
                                                anchors.fill: parent
                                                hoverEnabled: true
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: page.currentId = row.modelData.id
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // ---------------- article ----------------
            Frame {
                SplitView.fillWidth: true
                SplitView.minimumWidth: 360
                background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 8 }

                ScrollView {
                    anchors.fill: parent
                    clip: true
                    contentWidth: availableWidth

                    ColumnLayout {
                        width: parent.width
                        spacing: 10

                        // Title + (for examples) deep-link into the Visualizer.
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            TextEdit {
                                Layout.fillWidth: true
                                text: page.current ? (page.current.glyph + "   " + page.current.title) : ""
                                color: Theme.textPrimary
                                font.pixelSize: 24; font.bold: true
                                wrapMode: TextEdit.WordWrap
                                readOnly: true
                                selectByMouse: true
                                selectByKeyboard: true
                                selectionColor: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.35)
                                selectedTextColor: Theme.textPrimary
                            }
                            UiButton {
                                visible: !!(page.current && page.current.def)
                                text: "Open in Studio"
                                highlighted: true
                                onClicked: if (page.current && page.current.def) page.openInVisualizerRequested(page.current.def)
                            }
                        }

                        // category · summary
                        TextEdit {
                            Layout.fillWidth: true
                            visible: !!page.current
                            text: page.current ? (page.current.category + "  ·  " + page.current.summary) : ""
                            color: Theme.textMuted
                            font.pixelSize: 13
                            wrapMode: TextEdit.WordWrap
                            readOnly: true
                            selectByMouse: true
                            selectByKeyboard: true
                            selectionColor: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.35)
                            selectedTextColor: Theme.textPrimary
                        }

                        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.panelBorder }

                        // Markdown article body, split into one block per "## " section so
                        // the ColumnLayout spacing leaves a blank line between sections. Each
                        // block is a read-only TextEdit (not a plain Text) so the rendered
                        // content can be selected and copied (Ctrl+C).
                        ColumnLayout {
                            Layout.fillWidth: true
                            visible: !!page.current
                            spacing: 16   // the inter-section gap

                            Repeater {
                                model: page.current ? page.bodySections(page.current.body) : []
                                delegate: TextEdit {
                                    required property string modelData
                                    Layout.fillWidth: true
                                    text: modelData
                                    textFormat: TextEdit.MarkdownText
                                    wrapMode: TextEdit.WordWrap
                                    readOnly: true
                                    selectByMouse: true
                                    selectByKeyboard: true
                                    persistentSelection: true
                                    color: Theme.textPrimary
                                    selectionColor: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.35)
                                    selectedTextColor: Theme.textPrimary
                                    font.pixelSize: 14
                                    onLinkActivated: (link) => Qt.openUrlExternally(link)
                                }
                            }
                        }

                        Item { Layout.fillHeight: true }   // push content to the top
                    }
                }
            }
        }   // end SplitView
    }   // end ZoomPane
}
