.pragma library

// Standalone SVG export for the 2D view. Pure string building: it reads the live
// geometry/colours through the passed-in GraphView2D (`gv`) and its node ListModel
// (`nodeModel`) — calling the same posOf / selfGeom / edgeGeom / label helpers the
// on-screen renderer uses — and returns the SVG document text. Static: no run-state
// highlight (same layout as on screen).
function buildSvg(gv, nodeModel) {
    function f(n) { return Math.round(n * 10) / 10; }
    function col(c) { return "rgb(" + Math.round(c.r * 255) + "," + Math.round(c.g * 255) + "," + Math.round(c.b * 255) + ")"; }
    function xml(t) { return ("" + t).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;"); }
    function arrow(ex, ey, dx, dy, c) {
        var l = Math.hypot(dx, dy); if (l < 0.001) return "";
        dx /= l; dy /= l;
        var ah = 11, aw = 6, bx = ex - dx * ah, by = ey - dy * ah, nx = -dy, ny = dx;
        return '<polygon points="' + f(ex) + ',' + f(ey) + ' ' + f(bx + nx * aw) + ',' + f(by + ny * aw)
                + ' ' + f(bx - nx * aw) + ',' + f(by - ny * aw) + '" fill="' + c + '"/>';
    }
    var b = gv.sceneBounds();
    var W = Math.max(1, Math.round(b.width)), H = Math.max(1, Math.round(b.height));
    var ec = col(gv.edgeColorEff);
    var out = [];
    out.push('<?xml version="1.0" encoding="UTF-8"?>');
    out.push('<svg xmlns="http://www.w3.org/2000/svg" width="' + W + '" height="' + H
             + '" viewBox="' + f(b.x) + ' ' + f(b.y) + ' ' + W + ' ' + H + '">');
    out.push('<rect x="' + f(b.x) + '" y="' + f(b.y) + '" width="' + W + '" height="' + H
             + '" fill="' + col(gv.canvasBg) + '"/>');
    if (gv.ctl) {
        var trans = gv.transList, k, t, p, q;
        for (k = 0; k < trans.length; k++) {
            t = trans[k];
            if (!gv.isPrimaryEdge(t)) continue;   // merged edges draw one arrow (the representative)
            p = gv.posOf(t.from); q = gv.posOf(t.to);
            if (p.x < -900 || q.x < -900) continue;
            if (t.from === t.to) {
                var sp = gv.selfParams(t), sg = gv.selfGeom(p, sp.a, sp.r, gv.nodeRadius(t.from));
                out.push('<path d="M ' + f(sg.sx) + ' ' + f(sg.sy) + ' C ' + f(sg.csx) + ' ' + f(sg.csy)
                         + ' ' + f(sg.cex) + ' ' + f(sg.cey) + ' ' + f(sg.ex) + ' ' + f(sg.ey)
                         + '" fill="none" stroke="' + ec + '" stroke-width="2"/>');
                out.push(arrow(sg.ex, sg.ey, sg.ex - sg.cex, sg.ey - sg.cey, ec));
            } else {
                var g = gv.edgeGeom(t);
                out.push('<path d="M ' + f(g.sx) + ' ' + f(g.sy) + ' Q ' + f(g.mx) + ' ' + f(g.my)
                         + ' ' + f(g.ex) + ' ' + f(g.ey) + '" fill="none" stroke="' + ec + '" stroke-width="2"/>');
                out.push(arrow(g.ex, g.ey, g.ex - g.mx, g.ey - g.my, ec));
            }
        }
        var ip = gv.posOf(gv.ctl.initialState);
        if (ip.x > -900) {
            var ox = ip.x - gv.width / 2, oy = ip.y - gv.height / 2, ol = Math.hypot(ox, oy);
            if (ol < 1) { ox = 0; oy = -1; ol = 1; }
            ox /= ol; oy /= ol;
            var isr = gv.nodeRadius(gv.ctl.initialState);
            var sX = ip.x + ox * (isr + 30), sY = ip.y + oy * (isr + 30);
            var eX = ip.x + ox * (isr + 3), eY = ip.y + oy * (isr + 3);
            var icol = col(gv.initialColor);
            out.push('<line x1="' + f(sX) + '" y1="' + f(sY) + '" x2="' + f(eX) + '" y2="' + f(eY)
                     + '" stroke="' + icol + '" stroke-width="2"/>');
            out.push(arrow(eX, eY, eX - sX, eY - sY, icol));
        }
    }
    var nb = col(gv.nodeBorder), ntc = col(gv.nodeText), ac = col(gv.acceptColor);
    for (var i = 0; i < nodeModel.count; i++) {
        var e = nodeModel.get(i);
        var rr = gv.nodeRadius(e.name), nf = col(gv.stateFill(e.name));   // per-state size + fill
        out.push('<circle cx="' + f(e.x) + '" cy="' + f(e.y) + '" r="' + rr + '" fill="' + nf
                 + '" stroke="' + nb + '" stroke-width="2"/>');
        if (gv.ctl && gv.ctl.acceptStates.indexOf(e.name) >= 0)   // inner concentric ring = accepting
            out.push('<circle cx="' + f(e.x) + '" cy="' + f(e.y) + '" r="' + (rr - 4)
                     + '" fill="none" stroke="' + ac + '" stroke-width="2"/>');
        out.push('<text x="' + f(e.x) + '" y="' + f(e.y) + '" fill="' + ntc
                 + '" font-family="sans-serif" font-size="12" font-weight="bold"'
                 + ' text-anchor="middle" dominant-baseline="central">' + xml(gv.stateLabel(e.name)) + '</text>');
    }
    if (gv.ctl) {
        var lbg = col(gv.labelBg), lbd = col(gv.labelBorder), ltx = col(gv.labelTextEff);
        var opa = gv.labelBg.a.toFixed(2);
        var tr2 = gv.ctl.transitions;
        for (var j = 0; j < tr2.length; j++) {
            var td = tr2[j];
            if (!gv.isPrimaryEdge(td)) continue;   // one joined label per merged edge
            var pf = gv.posOf(td.from), pt = gv.posOf(td.to);
            if (pf.x < -900 || pt.x < -900) continue;
            var sym = gv.groupLabel(td);
            var lp = gv.labelDisplayPos(td), lw = 10 + ("" + sym).length * 7, lh = 17;
            out.push('<rect x="' + f(lp.x - lw / 2) + '" y="' + f(lp.y - lh / 2) + '" width="' + lw
                     + '" height="' + lh + '" rx="3" fill="' + lbg + '" fill-opacity="' + opa
                     + '" stroke="' + lbd + '" stroke-width="1"/>');
            out.push('<text x="' + f(lp.x) + '" y="' + f(lp.y) + '" fill="' + ltx
                     + '" font-family="sans-serif" font-size="11" font-weight="bold"'
                     + ' text-anchor="middle" dominant-baseline="central">' + xml(sym) + '</text>');
        }
    }
    out.push('</svg>');
    return out.join("\n");
}
