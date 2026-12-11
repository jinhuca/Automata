.pragma library

// Standalone SVG export for the 2D TM view. Pure string building: it reads the
// live geometry/colours through the passed-in GraphView2D (`gv`) — calling the same
// positions / nodeRadius / edgeGeom / labelWorld / edges helpers the on-screen
// renderer uses — and returns the SVG document text. `theme` supplies the canvas /
// label-chip colours (Theme is a QML singleton the JS can't import, so it is passed
// in). Static: no run-state highlight, same layout as on screen.
function buildSvg(gv, theme) {
    function f(n) { return Math.round(n * 10) / 10; }
    // Accept both a QML color object (.r/.g/.b in 0..1) and a hex string — per-state
    // fill overrides and imported/JSON colours arrive as strings like "#rrggbb" or
    // Qt's "#aarrggbb", so stateFillColor() can hand back either form.
    function col(c) {
        if (typeof c === "string") {
            var h = c.charAt(0) === "#" ? c.substring(1) : c;
            if (h.length === 3) h = h.charAt(0) + h.charAt(0) + h.charAt(1) + h.charAt(1) + h.charAt(2) + h.charAt(2);
            if (h.length === 8) h = h.substring(2);   // drop Qt's leading alpha (#AARRGGBB)
            if (h.length !== 6) return "#000000";
            return "rgb(" + parseInt(h.substring(0, 2), 16) + "," + parseInt(h.substring(2, 4), 16)
                 + "," + parseInt(h.substring(4, 6), 16) + ")";
        }
        return "rgb(" + Math.round(c.r * 255) + "," + Math.round(c.g * 255) + "," + Math.round(c.b * 255) + ")";
    }
    function xml(t) { return ("" + t).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;"); }

    // Arrowhead triangle at (tx,ty), pointing away from (fx,fy). Matches
    // GraphEdges2D.arrowHead (h = 11, half-angle 0.4 rad).
    function arrow(fx, fy, tx, ty, c) {
        var ang = Math.atan2(ty - fy, tx - fx), h = 11;
        var ax = tx - h * Math.cos(ang - 0.4), ay = ty - h * Math.sin(ang - 0.4);
        var bx = tx - h * Math.cos(ang + 0.4), by = ty - h * Math.sin(ang + 0.4);
        return '<polygon points="' + f(tx) + ',' + f(ty) + ' ' + f(ax) + ',' + f(ay)
             + ' ' + f(bx) + ',' + f(by) + '" fill="' + c + '"/>';
    }

    // Estimate a label chip's box (Consolas 12: ~7 px/char, ~14 px/line + padding).
    function chipSize(lines) {
        var maxLen = 0;
        for (var i = 0; i < lines.length; i++) maxLen = Math.max(maxLen, ("" + lines[i]).length);
        return { w: maxLen * 7 + 12, h: Math.max(1, lines.length) * 14 + 7 };
    }

    var names = gv.names();
    var hasInit = gv.vm && gv.vm.initialState && gv.positions[gv.vm.initialState];

    // ---- scene bounds (world coords), expanded over everything we draw ----
    var minX = 1e9, minY = 1e9, maxX = -1e9, maxY = -1e9, i, p, r, e, lw;
    function expand(x, y) { if (x < minX) minX = x; if (x > maxX) maxX = x;
                            if (y < minY) minY = y; if (y > maxY) maxY = y; }
    for (i = 0; i < names.length; i++) {
        p = gv.positions[names[i]]; if (!p) continue;
        r = gv.nodeRadius(names[i]);
        expand(p.x - r, p.y - r); expand(p.x + r, p.y + r);
        expand(p.x, p.y - r - 54);                 // self-loop apex clearance
    }
    if (hasInit) {
        var ipp = gv.positions[gv.vm.initialState], ir = gv.nodeRadius(gv.vm.initialState);
        expand(ipp.x - ir - 28, ipp.y);            // initial entry marker tail
    }
    var edges = gv.edges;
    for (i = 0; i < edges.length; i++) {
        var lp = gv.labelWorld(edges[i]), cs = chipSize(edges[i].labels);
        expand(lp.x - cs.w / 2, lp.y - cs.h / 2); expand(lp.x + cs.w / 2, lp.y + cs.h / 2);
    }
    if (minX > maxX) { minX = 0; minY = 0; maxX = 1; maxY = 1; }   // empty machine
    var pad = 16;
    minX -= pad; minY -= pad; maxX += pad; maxY += pad;
    var W = Math.max(1, Math.round(maxX - minX)), H = Math.max(1, Math.round(maxY - minY));

    var ec = col(gv.cEdge), nb = col(gv.cStateBorder), ntc = col(gv.cStateText);
    var ac = col(gv.cAccept), ic = col(gv.cInitial), lc = col(gv.cLabel);
    var lbg = col(theme.labelBg), lbd = col(theme.labelBorder);
    var lbgA = (theme.labelBg.a !== undefined ? theme.labelBg.a : 1).toFixed(2);

    var out = [];
    out.push('<?xml version="1.0" encoding="UTF-8"?>');
    out.push('<svg xmlns="http://www.w3.org/2000/svg" width="' + W + '" height="' + H
             + '" viewBox="' + f(minX) + ' ' + f(minY) + ' ' + W + ' ' + H + '">');
    out.push('<rect x="' + f(minX) + '" y="' + f(minY) + '" width="' + W + '" height="' + H
             + '" fill="' + col(theme.canvasBg) + '"/>');

    // ---- edges + initial marker ----
    if (hasInit) {
        var ip = gv.positions[gv.vm.initialState], R = gv.nodeRadius(gv.vm.initialState);
        var tailX = ip.x - R - 28, tipX = ip.x - R - 2;
        out.push('<line x1="' + f(tailX) + '" y1="' + f(ip.y) + '" x2="' + f(tipX) + '" y2="' + f(ip.y)
                 + '" stroke="' + ic + '" stroke-width="2.5"/>');
        out.push(arrow(tailX, ip.y, tipX, ip.y, ic));
    }
    for (i = 0; i < edges.length; i++) {
        e = edges[i];
        var g = gv.edgeGeom(e); if (!g) continue;
        if (g.self) {
            out.push('<path d="M ' + f(g.cx - 13) + ' ' + f(g.cy) + ' C ' + f(g.cx - 42) + ' ' + f(g.cy - 54)
                     + ' ' + f(g.cx + 42) + ' ' + f(g.cy - 54) + ' ' + f(g.cx + 13) + ' ' + f(g.cy)
                     + '" fill="none" stroke="' + ec + '" stroke-width="1.8"/>');
            out.push(arrow(g.cx + 34, g.cy - 30, g.cx + 13, g.cy, ec));
        } else {
            out.push('<path d="M ' + f(g.sx) + ' ' + f(g.sy) + ' Q ' + f(g.mx) + ' ' + f(g.my)
                     + ' ' + f(g.ex) + ' ' + f(g.ey) + '" fill="none" stroke="' + ec + '" stroke-width="1.8"/>');
            out.push(arrow(g.mx, g.my, g.ex, g.ey, ec));
        }
    }

    // ---- nodes (accept ring, fill, border, label) ----
    for (i = 0; i < names.length; i++) {
        var nm = names[i]; p = gv.positions[nm]; if (!p) continue;
        r = gv.nodeRadius(nm);
        if (gv.isAccept(nm))
            out.push('<circle cx="' + f(p.x) + '" cy="' + f(p.y) + '" r="' + f(r - 4.5)
                     + '" fill="none" stroke="' + ac + '" stroke-width="2"/>');
        out.push('<circle cx="' + f(p.x) + '" cy="' + f(p.y) + '" r="' + f(r) + '" fill="'
                 + col(gv.stateFillColor(nm)) + '" stroke="' + nb + '" stroke-width="2"/>');
        // Rejecting halt state: red tint + red ring (matches the on-canvas node).
        if (gv.isReject(nm))
            out.push('<circle cx="' + f(p.x) + '" cy="' + f(p.y) + '" r="' + f(r)
                     + '" fill="#ef4444" fill-opacity="0.14" stroke="' + col(gv.cReject)
                     + '" stroke-width="2"/>');
        out.push('<text x="' + f(p.x) + '" y="' + f(p.y) + '" fill="' + ntc
                 + '" font-family="sans-serif" font-size="15" font-weight="bold"'
                 + ' text-anchor="middle" dominant-baseline="central">' + xml(nm) + '</text>');
    }

    // ---- edge label chips (one line per grouped rule) ----
    for (i = 0; i < edges.length; i++) {
        e = edges[i];
        var wp = gv.labelWorld(e), sz = chipSize(e.labels);
        out.push('<rect x="' + f(wp.x - sz.w / 2) + '" y="' + f(wp.y - sz.h / 2) + '" width="' + f(sz.w)
                 + '" height="' + f(sz.h) + '" rx="5" fill="' + lbg + '" fill-opacity="' + lbgA
                 + '" stroke="' + lbd + '" stroke-width="1"/>');
        var ls = e.labels, n = ls.length, topY = wp.y - (n - 1) * 7;   // 14 px line pitch, centred
        for (var j = 0; j < n; j++) {
            out.push('<text x="' + f(wp.x) + '" y="' + f(topY + j * 14) + '" fill="' + lc
                     + '" font-family="monospace" font-size="12"'
                     + ' text-anchor="middle" dominant-baseline="central">' + xml(ls[j]) + '</text>');
        }
    }

    out.push('</svg>');
    return out.join("\n");
}
