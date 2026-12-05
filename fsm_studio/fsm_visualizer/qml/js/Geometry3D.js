.pragma library

// Pure 3D math for GraphView3D: axis-aligning quaternions and polyline sampling for
// the travelling run token. Stateless (`.pragma library`); uses only the global `Qt`
// value-type constructors (Qt.vector3d / Qt.quaternion), so nothing QML is captured.

// Quaternion rotating +Y (the default axis of #Cylinder / #Cone) onto unit dir `dn`.
function quatFromYTo(dn) {
    var y = Qt.vector3d(0, 1, 0);
    var dot = Math.max(-1, Math.min(1, y.dotProduct(dn)));
    var axis = y.crossProduct(dn);
    if (axis.length() < 1e-6)
        return dot > 0 ? Qt.quaternion(1, 0, 0, 0) : Qt.quaternion(0, 1, 0, 0);
    axis = axis.normalized();
    var ang = Math.acos(dot), s = Math.sin(ang / 2);
    return Qt.quaternion(Math.cos(ang / 2), axis.x * s, axis.y * s, axis.z * s);
}

// Quaternion rotating +Z onto unit dir `dn` (used to aim the camera-facing drag plane).
function quatFromZTo(dn) {
    var z = Qt.vector3d(0, 0, 1);
    var dot = Math.max(-1, Math.min(1, z.dotProduct(dn)));
    var axis = z.crossProduct(dn);
    if (axis.length() < 1e-6) return dot > 0 ? Qt.quaternion(1, 0, 0, 0) : Qt.quaternion(0, 0, 1, 0);
    axis = axis.normalized();
    var ang = Math.acos(dot), s = Math.sin(ang / 2);
    return Qt.quaternion(Math.cos(ang / 2), axis.x * s, axis.y * s, axis.z * s);
}

// Position on a polyline `pts` at parameter t in [0,1] (uniform per-segment).
function samplePath(pts, t) {
    if (!pts || pts.length < 2) return Qt.vector3d(0, 0, 0);
    var f = Math.max(0, Math.min(1, t)) * (pts.length - 1);
    var i = Math.min(pts.length - 2, Math.floor(f)), frac = f - i;
    return pts[i].times(1 - frac).plus(pts[i + 1].times(frac));
}

// Unit travel direction on a polyline `pts` at parameter t in [0,1].
function sampleDir(pts, t) {
    if (!pts || pts.length < 2) return Qt.vector3d(1, 0, 0);
    var f = Math.max(0, Math.min(1, t)) * (pts.length - 1);
    var i = Math.min(pts.length - 2, Math.floor(f));
    var d = pts[i + 1].minus(pts[i]); return d.times(1 / Math.max(0.001, d.length()));
}
