.pragma library

// Pure helpers shared by GraphView2D and GraphView3D. Stateless (`.pragma library`),
// so everything is passed in and returned out — no QML context is captured here.

// Canonical edge key: "from\u001fsymbol\u001fto" (unit-separator joined). The single
// source of truth for both views' edgeKey() wrappers and every keyed override map.
function edgeKey(t) { return t.from + "\u001f" + t.symbol + "\u001f" + t.to; }

// Legend rows [{ abbrev, full }] for a plain alias map (full -> alias), sorted by
// alias. Empty aliases are skipped. (2D _abbrevList / 3D abbrevList.)
function abbrevRows(map) {
    var out = [];
    for (var k in map) if (map[k] && map[k].length) out.push({ abbrev: map[k], full: k });
    out.sort(function (a, b) { return a.abbrev < b.abbrev ? -1 : (a.abbrev > b.abbrev ? 1 : 0); });
    return out;
}

// Transition legend rows: alias + the decoded "from —symbol→ to" description built
// from the edgeKey. (Both views' edgeAbbrevList.)
function edgeAbbrevRows(map) {
    var out = [];
    for (var k in map) {
        if (!(map[k] && map[k].length)) continue;
        var p = k.split("\u001f");
        out.push({ abbrev: map[k], full: (p.length === 3) ? (p[0] + " —" + p[1] + "→ " + p[2]) : k });
    }
    out.sort(function (a, b) { return a.abbrev < b.abbrev ? -1 : (a.abbrev > b.abbrev ? 1 : 0); });
    return out;
}

// Unique undirected edge index pairs [i, j] for a force-directed layout: maps each
// state name to its index, drops self-loops and unknown endpoints, and collapses a
// reciprocal pair (a->b and b->a) to one spring. `names` is the state-name array in
// index order; `transitions` is any array-like of { from, to }. (Both force layouts.)
function uniqueEdgePairs(names, transitions) {
    var idx = {};
    for (var s = 0; s < names.length; s++) idx[names[s]] = s;
    var E = [], seen = {};
    for (var t = 0; t < transitions.length; t++) {
        var fi = idx[transitions[t].from], ti = idx[transitions[t].to];
        if (fi === undefined || ti === undefined || fi === ti) continue;
        var key = Math.min(fi, ti) + "-" + Math.max(fi, ti);
        if (!seen[key]) { seen[key] = 1; E.push([fi, ti]); }
    }
    return E;
}
