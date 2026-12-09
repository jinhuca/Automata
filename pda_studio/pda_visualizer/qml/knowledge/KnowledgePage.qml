pragma ComponentBehavior: Bound
import QtCore
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import PdaStudio
import UiKit

// PDA Knowledge workspace: a curated, read-only reference for pushdown automata.
// Master–detail — a category-grouped, searchable topic browser on the left; the
// selected topic's Markdown article on the right. Content lives in
// KnowledgeContent.qml. Mirrors fsm_visualizer's Knowledge page.
Item {
    id: page

    // Emitted by an Example topic's "Open in Studio" button; `def` is the topic's
    // ready-to-build definition (the eight Build-form fields). The window forwards
    // it to Main, which opens it in a fresh document window.
    signal openInVisualizerRequested(var def)

    KnowledgeContent { id: kb }

    // A small chevron pill that collapses / expands the topic browser (left panel)
    // so the article can take the full width. `pointLeft` draws the "collapse" look
    // (‹); otherwise the "expand" look (›). Styled from the active Theme tokens.
    component ToggleBtn: Rectangle {
        id: tb
        property bool pointLeft: true
        signal toggled()
        implicitWidth: 24; implicitHeight: 22
        radius: 6
        // Match the Studio control-pane toggle: transparent until hovered.
        color: tbArea.containsMouse ? Theme.button : "transparent"
        border.color: Theme.panelBorder
        border.width: 1
        Text {
            anchors.centerIn: parent
            text: tb.pointLeft ? "‹" : "›"
            color: Theme.textPrimary
            font.pixelSize: 20
            font.bold: true
        }
        MouseArea {
            id: tbArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: tb.toggled()
        }
        ToolTip.visible: tbArea.containsMouse
        ToolTip.delay: 400
        ToolTip.text: tb.pointLeft ? "Collapse topic list" : "Show topic list"
    }

    // The single place to restyle the article (brand fonts from UiKit; colours from
    // the active Theme so they follow the theme picker).
    QtObject {
        id: kbStyle
        property string bodyFontFamily:    Typography.cff   // CFF serif (body text)
        property string headingFontFamily: Typography.sst   // SST sans (title)
        property int    bodyFontSize:    14
        property int    titleFontSize:   24
        property int    summaryFontSize: 13
        property color bodyColor:    Theme.textPrimary
        property color titleColor:   Theme.textPrimary
        property color summaryColor: Theme.textMuted
    }

    property string query: ""
    property string currentId: ""
    property var current: page.topicById(page.currentId)
    readonly property var bodyBlocks: page.current ? page.bodySections(page.current.body) : []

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

    // Article bodies are authored as indented template literals; Markdown treats a
    // 4+ space indent as a code block, so strip the common lead indent first.
    function dedent(body) {
        var lines = body.split("\n");
        var base = -1;
        for (var i = 1; i < lines.length; i++) {
            if (!lines[i].trim().length) continue;
            var n = lines[i].match(/^ */)[0].length;
            if (base < 0 || n < base) base = n;
        }
        if (base > 0) {
            var re = new RegExp("^ {1," + base + "}");
            for (var k = 0; k < lines.length; k++) lines[k] = lines[k].replace(re, "");
        }
        return lines.join("\n");
    }

    function isListItem(line) { return /^\s*([-*+]|\d+[.)])\s/.test(line); }

    // Split a (dedented) body into render blocks: one per blank-line-separated unit,
    // with lists further split into one block per item (for inter-item spacing) and
    // "~~~" fences kept whole. Each block is { text, list }.
    function bodySections(body) {
        if (!body) return [];
        var lines = page.dedent(body).split("\n");
        var raw = [], cur = [], inFence = false;
        for (var i = 0; i < lines.length; i++) {
            var line = lines[i];
            if (line.trim() === "~~~") { inFence = !inFence; cur.push(line); continue; }
            if (!inFence && !line.trim().length) {
                if (cur.length) { raw.push(cur); cur = []; }
            } else {
                cur.push(line);
            }
        }
        if (cur.length) raw.push(cur);

        var blocks = [];
        for (var r = 0; r < raw.length; r++) {
            var blk = raw[r], lead = [], item = [], inList = false;
            for (var j = 0; j < blk.length; j++) {
                var ln = blk[j];
                if (page.isListItem(ln)) {
                    if (lead.length) { blocks.push({ text: lead.join("\n"), list: false }); lead = []; }
                    if (item.length) { blocks.push({ text: item.join("\n"), list: true }); item = []; }
                    inList = true;
                    item.push(ln);
                } else if (inList) {
                    item.push(ln);
                } else {
                    lead.push(ln);
                }
            }
            if (item.length) blocks.push({ text: item.join("\n"), list: true });
            if (lead.length) blocks.push({ text: lead.join("\n"), list: false });
        }
        return blocks;
    }

    Settings {
        id: settings
        category: "knowledgePda"
        property var splitState       // SplitView.saveState() blob (browser width)
        property string topicId       // last-selected topic
        property alias zoom: kZoomPane.zoom   // master/detail zoom level
        property bool browserCollapsed: false // topic browser hidden to maximise the article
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
                // Hidden (and its handle removed) when collapsed, so the article fills the width.
                visible: !settings.browserCollapsed
                background: Rectangle { color: Theme.panelBg; border.color: Theme.panelBorder; radius: 8 }

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 8

                    // Collapse control (‹) + search, on one header row.
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        ToggleBtn {
                            Layout.alignment: Qt.AlignVCenter
                            pointLeft: true
                            onToggled: settings.browserCollapsed = true
                        }
                        TextField {
                            id: searchField
                            Layout.fillWidth: true
                            placeholderText: "Search topics…"
                            text: page.query
                            color: Theme.textPrimary
                            selectByMouse: true
                            onTextChanged: page.query = text
                        }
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
                                                Label { text: row.modelData.glyph; color: Theme.textMuted; font.pixelSize: 14 }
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
                        readonly property int hMargin: 24
                        x: hMargin
                        width: parent.width - 2 * hMargin
                        spacing: 10

                        // Title + (for examples) deep-link into the Studio, on one line.
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10
                            // Expand control (›) — only shown while the topic browser is collapsed.
                            ToggleBtn {
                                Layout.alignment: Qt.AlignTop
                                visible: settings.browserCollapsed
                                pointLeft: false
                                onToggled: settings.browserCollapsed = false
                            }
                            TextEdit {
                                Layout.fillWidth: true
                                text: page.current ? (page.current.glyph + "   " + page.current.title) : ""
                                color: kbStyle.titleColor
                                font.family: kbStyle.headingFontFamily
                                font.pixelSize: kbStyle.titleFontSize; font.bold: true
                                wrapMode: TextEdit.WordWrap
                                readOnly: true
                                selectByMouse: true
                                selectByKeyboard: true
                                selectionColor: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.35)
                                selectedTextColor: Theme.textPrimary
                            }
                            // Example topics carry a ready-to-build definition: one click
                            // opens it in a fresh Studio document window.
                            UiButton {
                                Layout.alignment: Qt.AlignTop
                                visible: !!(page.current && page.current.def)
                                text: "Open in Studio  ▸"
                                highlighted: true
                                onClicked: if (page.current && page.current.def)
                                               page.openInVisualizerRequested(page.current.def)
                            }
                        }

                        TextEdit {
                            Layout.fillWidth: true
                            visible: !!page.current
                            text: page.current ? (page.current.category + "  ·  " + page.current.summary) : ""
                            color: kbStyle.summaryColor
                            font.family: kbStyle.bodyFontFamily
                            font.pixelSize: kbStyle.summaryFontSize
                            wrapMode: TextEdit.WordWrap
                            readOnly: true
                            selectByMouse: true
                            selectByKeyboard: true
                            selectionColor: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.35)
                            selectedTextColor: Theme.textPrimary
                        }

                        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: Theme.panelBorder }

                        // Markdown body, one read-only (selectable) TextEdit per block.
                        ColumnLayout {
                            Layout.fillWidth: true
                            visible: !!page.current
                            spacing: 0   // gaps come from each delegate's Layout.topMargin

                            Repeater {
                                model: page.bodyBlocks
                                delegate: TextEdit {
                                    required property var modelData
                                    required property int index
                                    Layout.fillWidth: true
                                    Layout.topMargin: index === 0 ? 0
                                        : (modelData.list && page.bodyBlocks[index - 1].list ? 8 : 16)
                                    text: modelData.text
                                    textFormat: TextEdit.MarkdownText
                                    wrapMode: TextEdit.WordWrap
                                    readOnly: true
                                    selectByMouse: true
                                    selectByKeyboard: true
                                    persistentSelection: true
                                    color: kbStyle.bodyColor
                                    selectionColor: Qt.rgba(Theme.accent.r, Theme.accent.g, Theme.accent.b, 0.35)
                                    selectedTextColor: Theme.textPrimary
                                    font.family: kbStyle.bodyFontFamily
                                    font.pixelSize: kbStyle.bodyFontSize
                                    onLinkActivated: (link) => Qt.openUrlExternally(link)
                                }
                            }
                        }

                        Item { Layout.fillHeight: true }
                    }
                }
            }
        }   // end SplitView
    }   // end ZoomPane
}
