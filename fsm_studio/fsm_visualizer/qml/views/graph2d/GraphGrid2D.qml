pragma ComponentBehavior: Bound

import QtQuick

// World-aligned background grid for the 2D graph view. Drawn in viewport space
// but offset/scaled from the view's pan+zoom so the lines track diagram
// coordinates (cell = gv.grid, the drag snap step, so nodes snap onto grid
// lines). A single lightweight Canvas repainted only on pan/zoom/theme/toggle.
// Extracted from GraphView2D.qml; reads the view through `gv`.
Canvas {
    id: grid
    property var gv

    anchors.fill: parent
    z: -50
    visible: !!gv && gv.showGrid
    renderStrategy: Canvas.Immediate
    renderTarget: Canvas.Image
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    Connections {
        target: grid.gv
        function onPanXChanged() { grid.requestPaint(); }
        function onPanYChanged() { grid.requestPaint(); }
        function onZoomChanged() { grid.requestPaint(); }
        function onShowGridChanged() { grid.requestPaint(); }
        function onGridMinorChanged() { grid.requestPaint(); }
        function onGridMajorChanged() { grid.requestPaint(); }
        function onGridColorOverrideChanged() { grid.requestPaint(); }
        function onGridWidthChanged() { grid.requestPaint(); }
    }
    onPaint: {
        var ctx = getContext("2d");
        ctx.reset();
        if (!gv.showGrid) return;
        var z = gv.zoom, cell = gv.grid * z;      // gv.grid world px per cell
        if (cell < 6) return;                      // too dense to help
        var cx = width / 2, cy = height / 2;
        var ox = gv.panX + cx * (1 - z);           // screen x of diagram x = 0
        var oy = gv.panY + cy * (1 - z);
        function first(o, s) { var f = o % s; return f > 0 ? f - s : f; }
        function lines(step, col, w) {
            ctx.beginPath(); ctx.lineWidth = w; ctx.strokeStyle = col;
            for (var x = first(ox, step); x <= width; x += step) { var rx = Math.round(x) + 0.5; ctx.moveTo(rx, 0); ctx.lineTo(rx, height); }
            for (var y = first(oy, step); y <= height; y += step) { var ry = Math.round(y) + 0.5; ctx.moveTo(0, ry); ctx.lineTo(width, ry); }
            ctx.stroke();
        }
        // User colour override (a==0 => theme minor/major). The minor lines are the
        // same hue at reduced alpha so the two tiers stay distinct.
        var ov = gv.gridColorOverride, hasOv = ov.a > 0, w = gv.gridWidth;
        var minorCol = hasOv ? Qt.rgba(ov.r, ov.g, ov.b, Math.max(0.1, ov.a * 0.5)) : gv.gridMinor;
        var majorCol = hasOv ? ov : gv.gridMajor;
        lines(cell, minorCol, w);                  // minor every cell
        lines(cell * 5, majorCol, w);              // major every 5 cells (origin included)
    }
}
