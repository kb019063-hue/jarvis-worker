function OUT(s) { console.log(s); }
// Allocate enough backing storage to arm automatic collection in the trial,
// while retaining cyclic and callback-held objects across the safe points.
var held = [], total = 0;
for (var round = 0; round < 48; round++) {
    var a = [];
    for (var i = 0; i < 8192; i++) a.push(i + round);
    var b = a.slice();
    var marker = {round: round};
    marker.self = marker;
    if (round % 12 === 0) held.push({a: a, b: b, marker: marker});
    total += b[0] + b[b.length - 1];
    if (round % 8 === 0) OUT('cycle ' + round + ' => ' + [b.length, b[0], b[8191], marker.self === marker].join(','));
}
OUT('sum => ' + total);
for (var j = 0; j < held.length; j++) {
    var h = held[j];
    OUT('held ' + j + ' => ' + [h.a[0], h.b[8191], h.marker.self.round, h.a.length].join(','));
}
var sparse = [1, , 3]; sparse.length = 12; sparse.push(9);
OUT('sparse => ' + [sparse.length, 1 in sparse, 2 in sparse, 11 in sparse, sparse[12]].join(','));
var x = [1, 2, 3]; x.unshift(8); x.splice(1, 1, 6, 7); x.reverse();
OUT('methods => ' + x.join(','));
OUT('end => reached');
