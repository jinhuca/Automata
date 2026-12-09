pragma ComponentBehavior: Bound
import QtQuick

// World-aligned background grid for the 2D PDA view. Drawn in viewport space but
// offset/scaled from the view's pan+zoom so the lines track diagram coordinates.
// A single lightweight Canvas repainted only on pan/zoom/toggle. Extracted from
// GraphView2D.qml; reads the view through `gv`.
Canvas {
    id: grid
    property var gv

    anchors.fill: parent
    visible: !!gv && gv.showGrid
    renderStrategy: Canvas.Immediate
    renderTarget: Canvas.Image
    // Grid tint comes from the view's gridColor (styleable), drawn at two alphas —
    // minor ~13%, major ~27% — so it reads on both the light and dark canvas.
    readonly property color cMinor: !!gv ? Qt.rgba(gv.gridColor.r, gv.gridColor.g, gv.gridColor.b, 0.13) : "#22334155"
    readonly property color cMajor: !!gv ? Qt.rgba(gv.gridColor.r, gv.gridColor.g, gv.gridColor.b, 0.27) : "#44334155"
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    Connections {
        target: grid.gv
        function onPanXChanged() { grid.requestPaint() }
        function onPanYChanged() { grid.requestPaint() }
        function onZoomChanged() { grid.requestPaint() }
        function onShowGridChanged() { grid.requestPaint() }
        function onGridColorChanged() { grid.requestPaint() }
        function onGridWidthChanged() { grid.requestPaint() }
    }
    onPaint: {
        var ctx = getContext("2d")
        ctx.reset()
        if (!gv.showGrid) return
        var z = gv.zoom, cell = gv.gridStep * z
        if (cell < 6) return                 // too dense to help
        var ox = gv.panX, oy = gv.panY       // screen pos of world origin (top-left transform)
        function first(o, s) { var f = o % s; return f > 0 ? f - s : f }
        function lines(step, col) {
            ctx.beginPath()
            ctx.lineWidth = gv.gridWidth
            ctx.strokeStyle = col
            for (var x = first(ox, step); x <= width; x += step) {
                var rx = Math.round(x) + 0.5
                ctx.moveTo(rx, 0); ctx.lineTo(rx, height)
            }
            for (var y = first(oy, step); y <= height; y += step) {
                var ry = Math.round(y) + 0.5
                ctx.moveTo(0, ry); ctx.lineTo(width, ry)
            }
            ctx.stroke()
        }
        lines(cell, grid.cMinor)              // minor every cell
        lines(cell * 5, grid.cMajor)          // major every 5 cells
    }
}
