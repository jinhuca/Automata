pragma ComponentBehavior: Bound

import QtQuick

// The run token for the 2D view: a small overlay that only moves/rotates as
// gv.tokenT changes (so the big edge layer needn't repaint per frame). The token
// is drawn once pointing +x; this Item positions and rotates it. Extracted from
// GraphView2D.qml; reads the view through `gv`.
Item {
    id: tokenLayer
    property var gv

    readonly property var tp: gv ? gv.tokenPos() : null
    visible: tp !== null
    x: tp ? tp.x : 0
    y: tp ? tp.y : 0
    rotation: tp ? tp.ang : 0
    z: 5
    Canvas {
        id: tokenCanvas
        width: 100; height: 100                  // roomy enough for an up-scaled token
        anchors.centerIn: parent
        renderStrategy: Canvas.Immediate
        renderTarget: Canvas.Image
        // Drawn once (and on style/colour/size change) pointing +x; the parent
        // Item positions and rotates it — no per-frame repaint.
        onPaint: {
            var ctx = getContext("2d");
            ctx.reset();
            tokenLayer.gv.drawToken(ctx, 50, 50, 1, 0);   // constant shape; parent positions/rotates it
        }
        Connections {
            target: tokenLayer.gv
            function onTokenStyleChanged() { tokenCanvas.requestPaint(); }
            function onTokenColorChanged() { tokenCanvas.requestPaint(); }
            function onTokenScaleChanged() { tokenCanvas.requestPaint(); }
        }
        Component.onCompleted: requestPaint()
    }
}
