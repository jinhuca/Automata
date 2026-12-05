pragma ComponentBehavior: Bound

import QtQuick
import PdaStudio

// The PDA Knowledge workspace as an independent top-level window (placeholder page).
PdaStudioWindow {
    id: kwin
    pageId: "knowledge"
    title: "PDA Knowledge"
    width: 1000
    height: 720

    KnowledgePage {
        anchors.fill: parent
        onHomeRequested: kwin.homeRequested()
    }
}
