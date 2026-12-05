pragma ComponentBehavior: Bound

import QtQuick
import PdaStudio

// The PDA Designer workspace as an independent top-level window (placeholder page).
PdaStudioWindow {
    id: dwin
    pageId: "designer"
    title: "PDA Designer"
    width: 1000
    height: 700

    DesignerPage {
        anchors.fill: parent
        onHomeRequested: dwin.homeRequested()
    }
}
