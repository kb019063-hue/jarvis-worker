// Phase 1078, finding 1078: an array's far place — an index written more than
// 65,536 past the end of its element vector, which the engine keeps in the
// property map — is read by every reader that asks `js_array_get`: `for…of`,
// spread, `Array.from`, the array iterators, `JSON.stringify`, `pop`, `shift`,
// `unshift`, `splice`, `reverse`, `sort`, `copyWithin` and the methods that
// copy. Until this phase `js_array_holes_read_undefined` took an index to be
// in an array's own map only when an accessor was on the object, so each of
// those answered `undefined` for the far place (`main` fails 43 of these
// lines). The answers below are Node v22.22.3's, case by case: the readers,
// the methods that move places, a hole among the elements beside a far place,
// two far places, a place in the dense gap, the place deleted or cut off by
// `length`, a far place with attributes of its own, an index on the prototype
// as well, and an array-like object, which has nothing to do with any of it.
TEST(an_arrays_far_place_is_read_by_every_reader) {
    TestPage page;
    const std::string result = page.js.eval(R"JS(
        (function () {
            var lines = [];
            var collect = typeof gc === 'function' ? gc : function () {};
            function show(v) {
                if (v === undefined) return 'undefined';
                if (typeof v === 'string') return JSON.stringify(v);
                if (Array.isArray(v)) return '[' + v.map(show).join(',') + ']';
                return String(v);
            }
            function line(name, fn) {
                var out;
                try { out = fn(); } catch (e) { out = 'threw ' + (e && e.constructor ? e.constructor.name : '?'); }
                lines.push(name + ': ' + out);
                collect();
            }
            function far(length) {
                var a = [1, 2, 3];
                a[70000] = 'far';
                a.length = length === undefined ? 200000 : length;
                return a;
            }
            function countFar(a) {
                var n = 0;
                for (var v of a) if (v === 'far') n++;
                return n;
            }

            line('read', function () { return show(far()[70000]); });
            line('in', function () { return 70000 in far(); });
            line('keys', function () { return show(Object.keys(far())); });
            line('descriptor', function () { var d = Object.getOwnPropertyDescriptor(far(), '70000'); return d ? [d.value, d.writable, d.enumerable, d.configurable].join(',') : 'none'; });
            line('at', function () { return show(far().at(70000)); });

            line('shift.69999', function () { var a = far(); var r = a.shift(); return show(r) + ' ' + show(a[69999]) + ' ' + show(a[70000]) + ' ' + a.length; });
            line('shift.count', function () { var a = far(); a.shift(); return countFar(a); });
            line('shift.keys', function () { var a = far(); a.shift(); return show(Object.keys(a)); });
            line('pop.70000', function () { var a = far(70001); var r = a.pop(); return show(r) + ' ' + a.length + ' ' + show(a[70000]); });
            line('pop.keys', function () { var a = far(70001); a.pop(); return show(Object.keys(a)); });
            line('pop.short', function () { var a = far(70002); var r = a.pop(); return show(r) + ' ' + a.length + ' ' + show(a[70000]) + ' ' + show(a[70001]); });
            line('reverse.129999', function () { var a = far(); a.reverse(); return show(a[129999]) + ' ' + show(a[70000]) + ' ' + show(a[0]) + ' ' + show(a[199997]); });
            line('reverse.count', function () { var a = far(); a.reverse(); return countFar(a); });
            line('reverse.json', function () { var a = far(); a.reverse(); return JSON.stringify(a).length; });
            line('unshift.70001', function () { var a = far(); a.unshift(0); return show(a[70001]) + ' ' + show(a[70000]) + ' ' + a.length; });
            line('unshift.count', function () { var a = far(); a.unshift(0); return countFar(a); });
            line('splice1.69999', function () { var a = far(); var r = a.splice(1); return show(r.length) + ' ' + show(a[69999]) + ' ' + show(a[0]) + ' ' + a.length; });
            line('splice1.count', function () { var a = far(); a.splice(1); return countFar(a); });
            line('splice2.69999', function () { var a = far(); var r = a.splice(0, 2); return show(r) + ' ' + show(a[69998]) + ' ' + show(a[69999]) + ' ' + a.length; });
            line('splice3.69998', function () { var a = far(); a.splice(1, 1); return show(a[69999]) + ' ' + show(a[70000]) + ' ' + a.length; });
            line('splice4.70001', function () { var a = far(); a.splice(1, 0, 'x', 'y'); return show(a[70001]) + ' ' + show(a[70002]) + ' ' + a.length; });
            line('splice5.70001', function () { var a = far(); a.splice(1, 2, 'x'); return show(a[69999]) + ' ' + show(a[70000]) + ' ' + a.length; });
            line('splice6.dropfar', function () { var a = far(); var r = a.splice(69999, 2); return show(r) + ' ' + show(a[69999]) + ' ' + show(a[70000]) + ' ' + a.length; });
            line('splice7.count', function () { var a = far(); a.splice(1, 1, 'x'); return countFar(a); });
            line('sort', function () { var a = far(); a.sort(); return show(a[0]) + ' ' + show(a[1]) + ' ' + show(a[2]) + ' ' + show(a[70000]) + ' ' + show(a[199999]) + ' ' + a.length; });
            line('sort.count', function () { var a = far(); a.sort(); return countFar(a); });
            line('sort.json', function () { var a = far(); a.sort(); return JSON.stringify(a).length; });
            line('copyWithin', function () { var a = far(); a.copyWithin(0, 70000, 70001); return show(a[0]) + ' ' + show(a[70000]) + ' ' + a.length; });
            line('copyWithin2', function () { var a = far(); a.copyWithin(70000, 0, 3); return show(a[70000]) + ' ' + show(a[70001]) + ' ' + show(a[70002]) + ' ' + show(a[70003]); });
            line('fill', function () { var a = far(); a.fill('x', 69999, 70002); return show(a[69999]) + ' ' + show(a[70000]) + ' ' + show(a[70001]); });
            line('fill2', function () { var a = far(); a.fill('x'); return show(a[70000]) + ' ' + show(a[0]) + ' ' + a.length; });

            line('forof', function () { return countFar(far()); });
            line('forof.short', function () { return countFar(far(70001)); });
            line('spread', function () { var b = [...far(70001)]; return show(b[70000]) + ' ' + b.length; });
            line('spread.count', function () { return countFar([...far(70001)]); });
            line('Array.from', function () { var b = Array.from(far(70001)); return show(b[70000]) + ' ' + b.length; });
            line('Array.of', function () { return 'skip'; });
            line('json.length', function () { return JSON.stringify(far()).length; });
            line('json.has', function () { return JSON.stringify(far()).indexOf('"far"') >= 0; });
            line('json.short', function () { var s = JSON.stringify(far(70001)); return s.length + ' ' + (s.indexOf('"far"') >= 0); });
            line('json.replacer', function () { var n = 0; JSON.stringify(far(70001), function (k, v) { if (v === 'far') n++; return v; }); return n; });
            line('json.indent', function () { return JSON.stringify(far(70001), null, 1).indexOf('"far"') >= 0; });
            line('values', function () { var n = 0; for (var v of far(70001).values()) if (v === 'far') n++; return n; });
            line('keys', function () { var n = 0; for (var k of far(70001).keys()) if (k === 70000) n++; return n; });
            line('entries', function () { var n = 0; for (var e of far(70001).entries()) if (e[0] === 70000 && e[1] === 'far') n++; return n; });
            line('iterator', function () { var it = far(70001)[Symbol.iterator](); var n = 0, last = -1; for (var r = it.next(); !r.done; r = it.next()) { if (r.value === 'far') n++; last++; } return n + ' ' + last; });

            line('slice', function () { return show(far().slice(69999, 70002)); });
            line('slice.count', function () { var b = far().slice(); return countFar(b); });
            line('toReversed', function () { var b = far().toReversed(); return show(b[129999]) + ' ' + show(b[70000]) + ' ' + b.length; });
            line('toReversed.count', function () { return countFar(far().toReversed()); });
            line('toSorted', function () { var b = far().toSorted(); return show(b[0]) + ' ' + show(b[1]) + ' ' + show(b[2]) + ' ' + show(b[70000]) + ' ' + show(b[199999]) + ' ' + b.length; });
            line('toSorted.count', function () { return countFar(far().toSorted()); });
            line('toSpliced', function () { var b = far().toSpliced(0, 1); return show(b[69999]) + ' ' + b.length; });
            line('toSpliced.count', function () { return countFar(far().toSpliced(0, 1)); });
            line('with', function () { var b = far().with(70000, 'x'); return show(b[70000]) + ' ' + show(b[129999]) + ' ' + b.length; });
            line('with.count', function () { return countFar(far().with(70000, 'x')); });
            line('concat', function () { var b = far(70001).concat(); return show(b[70000]) + ' ' + b.length; });
            line('flat', function () { var b = far(70001).flat(); return show(b[70000]) + ' ' + b.length; });
            line('map', function () { return show(far(70001).map(function (v) { return v; })[70000]); });
            line('filter', function () { return show(far(70001).filter(function (v) { return v === 'far'; })); });
            line('forEach', function () { var n = 0; far(70001).forEach(function (v) { if (v === 'far') n++; }); return n; });
            line('find', function () { return show(far(70001).find(function (v) { return v === 'far'; })); });
            line('findIndex', function () { return far(70001).findIndex(function (v) { return v === 'far'; }); });
            line('findLast', function () { return show(far(70001).findLast(function (v) { return v === 'far'; })); });
            line('reduce', function () { return far(70001).reduce(function (n, v) { return n + (v === 'far' ? 1 : 0); }, 0); });
            line('reduceRight', function () { return far(70001).reduceRight(function (n, v) { return n + (v === 'far' ? 1 : 0); }, 0); });
            line('some', function () { return far(70001).some(function (v) { return v === 'far'; }); });
            line('every', function () { return far(70001).every(function (v) { return v !== 'far'; }); });
            line('indexOf', function () { return far(70001).indexOf('far'); });
            line('lastIndexOf', function () { return far(70001).lastIndexOf('far'); });
            line('includes', function () { return far(70001).includes('far'); });
            line('join', function () { return far(70001).join(',').length; });
            line('toString', function () { return far(70001).toString().length; });
            line('forin', function () { var n = 0; for (var k in far(70001)) if (k === '70000') n++; return n; });
            line('flatMap', function () { return show(far(70001).flatMap(function (v) { return v; })[70000]); });

            // A hole among the elements and a far place.
            line('hole.read', function () { var a = [1, , 3]; a[70000] = 'far'; a.length = 70001; return show(a[1]) + ' ' + (1 in a) + ' ' + show(a[70000]); });
            line('hole.forof', function () { var a = [1, , 3]; a[70000] = 'far'; a.length = 70001; var n = 0, u = 0; for (var v of a) { if (v === 'far') n++; if (v === undefined) u++; } return n + ' ' + u; });
            line('hole.shift', function () { var a = [1, , 3]; a[70000] = 'far'; a.length = 70001; a.shift(); return show(a[0]) + ' ' + (0 in a) + ' ' + show(a[69999]) + ' ' + (1 in a); });
            line('hole.pop', function () { var a = [1, , 3]; a[70000] = 'far'; a.length = 70001; var r = a.pop(); return show(r) + ' ' + show(a[1]) + ' ' + (1 in a) + ' ' + a.length; });
            line('hole.reverse', function () { var a = [1, , 3]; a[70000] = 'far'; a.length = 70001; a.reverse(); return show(a[0]) + ' ' + (0 in a) + ' ' + show(a[1]) + ' ' + show(a[2]) + ' ' + (2 in a) + ' ' + show(a[70000]); });
            line('hole.spread', function () { var a = [1, , 3]; a[70000] = 'far'; a.length = 70001; var b = [...a]; return b.length + ' ' + (1 in b) + ' ' + show(b[0]) + ' ' + show(b[1]) + ' ' + show(b[2]) + ' ' + show(b[70000]); });
            line('hole.json', function () { var a = [1, , 3]; a[70000] = 'far'; a.length = 70001; var s = JSON.stringify(a); return s.length + ' ' + s.slice(0, 12) + ' ' + s.slice(-12); });
            line('hole.splice', function () { var a = [1, , 3]; a[70000] = 'far'; a.length = 70001; var r = a.splice(0, 2); return show(r) + ' ' + (1 in r) + ' ' + show(a[0]) + ' ' + (0 in a) + ' ' + show(a[69998]); });

            // Two far places, and a place in the dense gap.
            line('two.shift', function () { var a = [1, 2, 3]; a[70000] = 'f1'; a[80000] = 'f2'; a.length = 100000; a.shift(); return show(a[69999]) + ' ' + show(a[79999]) + ' ' + show(a[80000]) + ' ' + a.length; });
            line('two.reverse', function () { var a = [1, 2, 3]; a[70000] = 'f1'; a[80000] = 'f2'; a.length = 100000; a.reverse(); return show(a[19999]) + ' ' + show(a[29999]) + ' ' + show(a[70000]) + ' ' + show(a[80000]); });
            line('gap.read', function () { var a = [1, 2, 3]; a[100] = 'near'; return show(a[100]) + ' ' + show(a[50]) + ' ' + (50 in a) + ' ' + a.length; });
            line('gap.shift', function () { var a = [1, 2, 3]; a[100] = 'near'; a.shift(); return show(a[99]) + ' ' + show(a[100]) + ' ' + a.length; });
            line('gap.forof', function () { var a = [1, 2, 3]; a[100] = 'near'; var n = 0, u = 0; for (var v of a) { if (v === 'near') n++; if (v === undefined) u++; } return n + ' ' + u; });
            line('gap.far.shift', function () { var a = [1, 2, 3]; a[100] = 'near'; a[70000] = 'far'; a.length = 80000; a.shift(); return show(a[99]) + ' ' + show(a[69999]) + ' ' + (100 in a) + ' ' + a.length; });

            // The place goes away again.
            line('delete.read', function () { var a = far(); delete a[70000]; return show(a[70000]) + ' ' + (70000 in a) + ' ' + a.length; });
            line('delete.forof', function () { var a = far(); delete a[70000]; return countFar(a); });
            line('delete.shift', function () { var a = far(); delete a[70000]; a.shift(); return show(a[69999]) + ' ' + a.length + ' ' + show(a[0]); });
            line('shrink.read', function () { var a = far(); a.length = 100; return show(a[70000]) + ' ' + (70000 in a) + ' ' + a.length; });
            line('shrink.forof', function () { var a = far(); a.length = 100; return countFar(a); });
            line('delete.json', function () { var a = far(); delete a[70000]; return JSON.stringify(a).length; });

            // A far place with attributes of its own.
            line('readonly.shift', function () { 'use strict'; var a = [1, 2, 3]; Object.defineProperty(a, 70000, { value: 'far', writable: false, enumerable: true, configurable: true }); a.length = 200000; a.shift(); return show(a[69999]) + ' ' + show(a[70000]) + ' ' + a.length; });
            line('readonly.read', function () { var a = [1, 2, 3]; Object.defineProperty(a, 70000, { value: 'far', writable: false, enumerable: true, configurable: true }); return show(a[70000]); });
            line('readonly.forof', function () { var a = [1, 2, 3]; Object.defineProperty(a, 70000, { value: 'far', writable: false, enumerable: true, configurable: true }); a.length = 70001; return countFar(a); });
            line('nonenum.forof', function () { var a = [1, 2, 3]; Object.defineProperty(a, 70000, { value: 'far', enumerable: false }); a.length = 70001; return countFar(a) + ' ' + JSON.stringify(a).length; });
            line('accessor.forof', function () { var a = [1, 2, 3]; Object.defineProperty(a, 70000, { get: function () { return 'far'; }, enumerable: true, configurable: true }); a.length = 70001; return countFar(a); });
            line('define.shift', function () { var a = [1, 2, 3]; Object.defineProperty(a, 70000, { value: 'far', enumerable: true, configurable: true, writable: true }); a.length = 200000; a.shift(); return show(a[69999]) + ' ' + a.length; });

            // The chain holds an index as well.
            line('proto.read', function () { Array.prototype[5] = 'p'; var a = [1, 2, 3]; a[70000] = 'far'; a.length = 70001; var r = show(a[5]) + ' ' + show(a[70000]); delete Array.prototype[5]; return r; });
            line('proto.forof', function () { Array.prototype[5] = 'p'; var a = [1, 2, 3]; a[70000] = 'far'; a.length = 70001; var n = 0, p = 0; for (var v of a) { if (v === 'far') n++; if (v === 'p') p++; } delete Array.prototype[5]; return n + ' ' + p; });
            line('proto.shift', function () { Array.prototype[5] = 'p'; var a = [1, 2, 3]; a[70000] = 'far'; a.length = 70001; a.shift(); var r = show(a[4]) + ' ' + show(a[69999]); delete Array.prototype[5]; return r; });

            // An object that is not an array is untouched by all of this.
            line('object.far', function () { var o = { 0: 1, 70000: 'far', length: 70001 }; return show(Array.prototype.slice.call(o, 69999, 70001)) + ' ' + show(Array.prototype.pop.call(o)) + ' ' + o.length; });
            return lines.join('\n');
        })()
    )JS").to_string();
    assert(result == R"EXPECTED(read: "far"
in: true
keys: ["0","1","2","70000"]
descriptor: far,true,true,true
at: "far"
shift.69999: 1 "far" undefined 199999
shift.count: 1
shift.keys: ["0","1","69999"]
pop.70000: "far" 70000 undefined
pop.keys: ["0","1","2"]
pop.short: undefined 70001 "far" undefined
reverse.129999: "far" undefined undefined 3
reverse.count: 1
reverse.json: 999993
unshift.70001: "far" undefined 200001
unshift.count: 1
splice1.69999: 199999 undefined 1 1
splice1.count: 0
splice2.69999: [1,2] "far" undefined 199998
splice3.69998: "far" undefined 199999
splice4.70001: undefined "far" 200002
splice5.70001: "far" undefined 199999
splice6.dropfar: [,"far"] undefined undefined 199998
splice7.count: 1
sort: 1 2 3 undefined undefined 200000
sort.count: 1
sort.json: 999993
copyWithin: "far" "far" 200000
copyWithin2: 1 2 3 undefined
fill: "x" "x" "x"
fill2: "x" "x" 200000
forof: 1
forof.short: 1
spread: "far" 70001
spread.count: 1
Array.from: "far" 70001
Array.of: skip
json.length: 999993
json.has: true
json.short: 349998 true
json.replacer: 1
json.indent: true
values: 1
keys: 1
entries: 1
iterator: 1 70000
slice: [,"far",]
slice.count: 1
toReversed: "far" undefined 200000
toReversed.count: 1
toSorted: 1 2 3 undefined undefined 200000
toSorted.count: 1
toSpliced: "far" 199999
toSpliced.count: 1
with: "x" undefined 200000
with.count: 0
concat: "far" 70001
flat: undefined 4
map: "far"
filter: ["far"]
forEach: 1
find: "far"
findIndex: 70000
findLast: "far"
reduce: 1
reduceRight: 1
some: true
every: false
indexOf: 70000
lastIndexOf: 70000
includes: true
join: 70006
toString: 70006
forin: 1
flatMap: undefined
hole.read: undefined false "far"
hole.forof: 1 69998
hole.shift: undefined false "far" true
hole.pop: "far" undefined false 70000
hole.reverse: "far" true undefined undefined false 1
hole.spread: 70001 true 1 undefined 3 "far"
hole.json: 350001 [1,null,3,nu ,null,"far"]
hole.splice: [1,] false 3 true "far"
two.shift: "f1" "f2" undefined 99999
two.reverse: "f2" "f1" undefined undefined
gap.read: "near" undefined false 101
gap.shift: "near" undefined 100
gap.forof: 1 97
gap.far.shift: "near" "far" false 79999
delete.read: undefined false 200000
delete.forof: 0
delete.shift: undefined 199999 2
shrink.read: undefined false 100
shrink.forof: 0
delete.json: 999992
readonly.shift: "far" undefined 199999
readonly.read: "far"
readonly.forof: 1
nonenum.forof: 1 349998
accessor.forof: 1
define.shift: "far" 199999
proto.read: "p" "far"
proto.forof: 1 1
proto.shift: "p" "far"
object.far: [,"far"] "far" 70000)EXPECTED");
}
