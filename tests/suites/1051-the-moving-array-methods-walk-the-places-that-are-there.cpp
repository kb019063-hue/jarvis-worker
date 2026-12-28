// Phase 1051, finding 1051: the array methods that move places cost what the
// places that are there cost, not what `length` says. A receiver of
// `[1, , 3]` with `length` a million holds five places; `shift`, `unshift`,
// `splice`, `reverse`, `sort`, `copyWithin`, `fill` and `toSpliced` on it
// walked the million (1.5 s each at ten million). The answers below are Node
// v22.22.3's, case by case: the walk of the places, the lengths from 1 to 100
// where the standard's loop still runs, and the receivers that must keep the
// standard's loop whatever their length (an accessor or an index on the
// prototype, a frozen or sealed array, a read-only `length`, a
// non-configurable or non-writable place, a species constructor, a String
// object, a typed array, `arguments`, an array-like). The last ten lines are
// the ten-million cases, each of which must finish in half a second.
TEST(the_moving_array_methods_walk_the_places_that_are_there) {
    TestPage page;
    const std::string result = page.js.eval(R"JS(
        (function () {
            var out = [];
            // A receiver of a million places is 88 MB when it is dense; nothing here
            // keeps one, so the collector is asked for its garbage after each case.
            var collect = typeof gc === 'function' ? gc : function () {};
            var N = 1000000;
            var T = 10000000;
            var SLOW_MS = (typeof SLOW_MS_ARG !== 'undefined') ? SLOW_MS_ARG : 500;
            function show(a) {
                var keys = Object.keys(a);
                var parts = [];
                for (var i = 0; i < keys.length; i++) {
                    var k = keys[i];
                    if (k === 'length' || k === 'constructor') continue;
                    parts.push(k + ':' + String(a[k]));
                }
                return '[' + a.length + ' ' + parts.join(' ') + ']';
            }
            function run(name, fn) {
                var r;
                try { r = fn(); } catch (e) { r = 'THROW ' + e.name; }
                out.push(name + ' ' + r);
                collect();
            }
            // A place at 0, a hole at 1, a place at 2, one at 7, one at 90, one at
            // 60000 (inside the vector: a place that far is only a hole away from the
            // last one), and a length that names a million.
            function sparse(n) {
                var a = [1, , 3];
                a[7] = 'seven';
                a[90] = 'ninety';
                a[60000] = 'sixty';
                a.length = n;
                return a;
            }
            function few(r, at) {
                var parts = [r.length, Object.keys(r).length];
                for (var i = 0; i < at.length; i++) parts.push(String(r[at[i]]));
                return parts.join(',');
            }
            var TAIL = [0, 1, 2, 6, 89, 59999, N - 1];

            run('shift', function () { var a = sparse(N); var f = a.shift(); return f + ' ' + show(a); });
            run('shift-twice', function () { var a = sparse(N); a.shift(); a.shift(); return show(a); });
            run('unshift', function () { var a = sparse(N); var n = a.unshift('x', 'y'); return n + ' ' + show(a); });
            run('unshift-one', function () { var a = sparse(N); a.unshift('x'); return show(a); });
            run('splice-shrink', function () { var a = sparse(N); var r = a.splice(2, 6, 'A'); return show(r) + ' ' + show(a); });
            run('splice-grow', function () { var a = sparse(N); var r = a.splice(2, 1, 'A', 'B', 'C'); return show(r) + ' ' + show(a); });
            run('splice-same', function () { var a = sparse(N); var r = a.splice(2, 2, 'A', 'B'); return show(r) + ' ' + show(a); });
            run('splice-none', function () { var a = sparse(N); var r = a.splice(5, 0); return show(r) + ' ' + show(a); });
            run('splice-tail', function () { var a = sparse(N); var r = a.splice(6); return few(r, [0, 1, 5]) + ' ' + show(a); });
            run('splice-head', function () { var a = sparse(N); var r = a.splice(0, 3); return show(r) + ' ' + show(a); });
            run('splice-last', function () { var a = sparse(N); var r = a.splice(N - 2); return show(r) + ' ' + show(a); });
            run('reverse', function () { var a = sparse(N); a.reverse(); return show(a); });
            run('sort', function () { var a = sparse(N); a[4] = 0; a.sort(); return show(a); });
            run('sort-cmp', function () {
                var a = sparse(N);
                a[4] = 0;
                a[40000] = -1;
                a.sort(function (x, y) { return String(x) < String(y) ? -1 : String(x) > String(y) ? 1 : 0; });
                return show(a);
            });
            run('copyWithin-fwd', function () { var a = sparse(N); a.copyWithin(0, 5); return show(a); });
            run('copyWithin-back', function () { var a = sparse(N); a.copyWithin(5, 0, 20); return show(a); });
            run('copyWithin-self', function () { var a = sparse(N); a.copyWithin(2, 2, 30); return show(a); });
            run('copyWithin-neg', function () { var a = sparse(N); a.copyWithin(-3, -10); return show(a); });
            run('copyWithin-far', function () { var a = sparse(N); a.copyWithin(59990, 0, 20); return show(a); });
            run('toSpliced', function () { var a = sparse(N); var r = a.toSpliced(2, 6, 'A'); return few(r, [0, 1, 2, 6, 84, 59994, N - 6]) + ' ' + show(a); });
            run('toSpliced-most', function () { var a = sparse(N); var r = a.toSpliced(1, N - 2); return few(r, [0, 1]); });
            run('toReversed', function () { var a = sparse(N); var r = a.toReversed(); return few(r, TAIL); });
            run('toSorted', function () { var a = sparse(N); a[4] = 0; var r = a.toSorted(); return few(r, [0, 1, 2, 3, 4, 5, N - 1]); });
            run('with', function () { var a = sparse(N); var r = a.with(50, 'w'); return few(r, [0, 1, 2, 50, N - 1]); });
            run('fill-3', function () { var a = sparse(N); a.fill('f', 2, 9); return show(a); });
            run('fill-mid', function () { var a = sparse(N); a.fill('f', 50, 60); return show(a); });
            run('fill-tail', function () { var a = sparse(N); a.fill('f', N - 3); return show(a); });
            run('fill-none', function () { var a = sparse(N); a.fill('f', 60, 50); return show(a); });
            run('fill-all', function () {
                var a = [1, 2, 3];
                a.length = 100000;
                a.fill('f');
                return few(a, [0, 1, 2, 49999, 99999]);
            });
            run('fill-holes', function () { var a = [1, , 3]; a.length = 100; a.fill('f', 1, 5); return show(a); });

            // Short lengths: below the floor the standard's loop runs, above it the
            // walk of the places. Both must answer the same.
            function short(n) { var a = [1, , 3]; a[7] = 'seven'; a.length = n; return a; }
            var LENS = [1, 2, 3, 8, 15, 16, 17, 31, 32, 33, 63, 64, 65, 100];
            run('lengths', function () {
                var parts = [];
                for (var i = 0; i < LENS.length; i++) {
                    var n = LENS[i];
                    var a = short(n); var f = a.shift(); parts.push(f + ' ' + show(a));
                    a = short(n); a.unshift('x'); parts.push(show(a));
                    a = short(n); var r = a.splice(2, 1, 'A', 'B'); parts.push(show(r) + ' ' + show(a));
                    a = short(n); a.reverse(); parts.push(show(a));
                    a = short(n); a.sort(); parts.push(show(a));
                    a = short(n); a.copyWithin(0, 2, n); parts.push(show(a));
                    a = short(n); a.fill('f', 1, n - 1); parts.push(show(a));
                    a = short(n); parts.push(few(a.toReversed(), [0, 1, n - 2, n - 1]));
                    a = short(n); parts.push(few(a.toSpliced(1, 2, 'A'), [0, 1, 2, n - 1]));
                    a = short(n); parts.push(few(a.with(0, 'w'), [0, 1, n - 1]));
                    a = short(n); parts.push(few(a.toSorted(), [0, 1, n - 1]));
                }
                return parts.join('|');
            });

            // Receivers that must keep the standard's loop, whatever their length.
            run('accessor', function () {
                var a = short(100);
                var log = [];
                Object.defineProperty(a, '4', { get: function () { log.push('g4'); return 'G'; }, set: function (v) { log.push('s4=' + v); }, configurable: true, enumerable: true });
                Object.defineProperty(a, '95', { get: function () { log.push('g95'); return 'H'; }, configurable: true, enumerable: true });
                a.reverse();
                var first = show(a) + ' ' + log.join(',');
                var b = short(100);
                Object.defineProperty(b, '3', { get: function () { return 'G'; }, configurable: true, enumerable: true });
                var f = b.shift();
                return first + ' / ' + f + ' ' + show(b);
            });
            run('prototype-index', function () {
                Array.prototype[1] = 'p';
                var a = short(100);
                var f = a.shift();
                var b = short(100);
                b.reverse();
                delete Array.prototype[1];
                return f + ' ' + show(a) + ' / ' + show(b);
            });
            run('frozen', function () {
                var a = short(100); Object.freeze(a);
                var b = short(100); Object.freeze(b);
                var c = []; c.length = 100; Object.freeze(c);
                var names = [];
                try { a.shift(); names.push('no throw'); } catch (e) { names.push(e.name); }
                try { b.reverse(); names.push('no throw'); } catch (e) { names.push(e.name); }
                try { c.shift(); names.push('no throw'); } catch (e) { names.push(e.name); }
                return names.join(',');
            });
            run('sealed', function () {
                var a = short(100); Object.seal(a);
                var b = short(100); Object.seal(b);
                var names = [];
                try { a.splice(0, 2); names.push('no throw'); } catch (e) { names.push(e.name); }
                try { b.copyWithin(0, 1, 3); names.push('no throw'); } catch (e) { names.push(e.name); }
                return names.join(',') + ' ' + show(a) + ' ' + show(b);
            });
            run('read-only-length', function () {
                var a = short(100); Object.defineProperty(a, 'length', { writable: false });
                var b = short(100); Object.defineProperty(b, 'length', { writable: false });
                var names = [];
                try { a.shift(); names.push('no throw'); } catch (e) { names.push(e.name); }
                try { b.unshift('x'); names.push('no throw'); } catch (e) { names.push(e.name); }
                return names.join(',');
            });
            run('non-configurable', function () {
                var a = short(100);
                Object.defineProperty(a, '99', { value: 'x', configurable: false, writable: true, enumerable: true });
                var b = short(100);
                Object.defineProperty(b, '50', { value: 'x', configurable: false, writable: true, enumerable: true });
                var names = [];
                try { a.reverse(); names.push(show(a)); } catch (e) { names.push(e.name); }
                try { b.splice(0, 2); names.push(show(b)); } catch (e) { names.push(e.name); }
                return names.join(' / ');
            });
            run('non-writable', function () {
                var a = short(100);
                Object.defineProperty(a, '50', { value: 'x', configurable: true, writable: false, enumerable: true });
                var names = [];
                try { a.splice(0, 2); names.push(show(a)); } catch (e) { names.push(e.name); }
                return names.join(' / ');
            });
            run('species', function () {
                var a = short(100);
                function C(n) { var r = []; r.length = n; return r; }
                a.constructor = {};
                a.constructor[Symbol.species] = C;
                var r = a.splice(1, 2, 'A');
                var b = short(100);
                function D(n) { var r = []; r.length = n; return r; }
                D.prototype = Object.create(Array.prototype);
                D.prototype[0] = 'swallow';
                b.constructor = {};
                b.constructor[Symbol.species] = D;
                var s = b.splice(1, 2, 'A');
                return show(r) + ' ' + show(a) + ' / ' + show(s) + ' ' + show(b);
            });
            run('string-object', function () {
                var s = new String('abc');
                var names = [];
                try { Array.prototype.reverse.call(s); names.push('no throw'); } catch (e) { names.push(e.name); }
                try { Array.prototype.shift.call(s); names.push('no throw'); } catch (e) { names.push(e.name); }
                return names.join(',') + ' ' + s.length;
            });
            run('typed-array', function () {
                var a = new Uint8Array([1, 2, 3]);
                Array.prototype.reverse.call(a);
                var b = new Uint8Array([1, 2, 3]);
                var f = Array.prototype.shift.call(b);
                return Array.prototype.join.call(a, ',') + ' ' + f + ' ' + Array.prototype.join.call(b, ',');
            });
            run('arguments', function () {
                return (function () {
                    var f = Array.prototype.shift.call(arguments);
                    Array.prototype.unshift.call(arguments, 9);
                    return f + ' ' + arguments.length + ' ' + Array.prototype.join.call(arguments, ',');
                })(1, 2, 3);
            });
            run('array-like', function () {
                var o = { 0: 'a', 5: 'f', length: 100 };
                var f = Array.prototype.shift.call(o);
                var p = { 0: 'a', 5: 'f', length: 100 };
                Array.prototype.unshift.call(p, 'x', 'y');
                var q = { 0: 'a', 5: 'f', length: 100 };
                var r = Array.prototype.splice.call(q, 1, 3, 'A');
                var s = { 0: 'a', 5: 'f', length: 100 };
                Array.prototype.reverse.call(s);
                var t = { 0: 'a', 5: 'f', length: 100 };
                Array.prototype.sort.call(t);
                var u = { 0: 'a', 5: 'f', length: 100 };
                Array.prototype.copyWithin.call(u, 0, 4, 8);
                var v = { 0: 'a', 5: 'f', length: 100 };
                Array.prototype.fill.call(v, 'f', 4, 8);
                return [f + ' ' + show(o), show(p), show(r) + ' ' + show(q), show(s), show(t), show(u), show(v)].join(' / ');
            });
            run('comparator-writes', function () {
                var a = [3, 1, 2];
                a.length = 100;
                var once = false;
                a.sort(function (x, y) { if (!once) { once = true; a[90] = 'late'; } return x - y; });
                var b = [3, 1, 2];
                b.length = 100;
                once = false;
                b.sort(function (x, y) {
                    if (!once) { once = true; Object.defineProperty(b, '90', { get: function () { return 'acc'; }, configurable: true, enumerable: true }); }
                    return x - y;
                });
                return show(a) + ' / ' + show(b);
            });

            // Ten million places, five of them there: a walk of the length takes a
            // second and a half for each of these, and the walk of the places takes
            // none. (Node v22.22.3 is the slow one here: it walks the length too.)
            function timed(name, fn) {
                var a = sparse(T);
                var t = Date.now();
                var r;
                try { r = fn(a); } catch (e) { r = 'THROW ' + e.name; }
                var d = Date.now() - t;
                out.push(name + ' ' + (d > SLOW_MS ? 'SLOW' : 'ok') + ' ' + r);
                collect();
            }
            timed('ten-million-shift', function (a) { var f = a.shift(); return f + ' ' + show(a); });
            timed('ten-million-unshift', function (a) { a.unshift('x', 'y'); return show(a); });
            timed('ten-million-splice-shrink', function (a) { var r = a.splice(2, 6, 'A'); return show(r) + ' ' + show(a); });
            timed('ten-million-splice-grow', function (a) { var r = a.splice(2, 1, 'A', 'B', 'C'); return show(r) + ' ' + show(a); });
            timed('ten-million-splice-head', function (a) { var r = a.splice(0, 3); return show(r) + ' ' + show(a); });
            timed('ten-million-reverse', function (a) { a.reverse(); return show(a); });
            timed('ten-million-sort', function (a) { a.sort(); return show(a); });
            timed('ten-million-copyWithin', function (a) { a.copyWithin(0, 5); return show(a); });
            timed('ten-million-copyWithin-back', function (a) { a.copyWithin(5, 0, 20); return show(a); });
            timed('ten-million-toSpliced', function (a) { var r = a.toSpliced(1, T - 2); return few(r, [0, 1]); });
            return out.join('\n');
        })()
    )JS").to_string();
    assert(result == R"EXPECTED(shift 1 [999999 1:3 6:seven 89:ninety 59999:sixty]
shift-twice [999998 0:3 5:seven 88:ninety 59998:sixty]
unshift 1000002 [1000002 0:x 1:y 2:1 4:3 9:seven 92:ninety 60002:sixty]
unshift-one [1000001 0:x 1:1 3:3 8:seven 91:ninety 60001:sixty]
splice-shrink [6 0:3 5:seven] [999995 0:1 2:A 85:ninety 59995:sixty]
splice-grow [1 0:3] [1000002 0:1 2:A 3:B 4:C 9:seven 92:ninety 60002:sixty]
splice-same [2 0:3] [1000000 0:1 2:A 3:B 7:seven 90:ninety 60000:sixty]
splice-none [0 ] [1000000 0:1 2:3 7:seven 90:ninety 60000:sixty]
splice-tail 999994,3,undefined,seven,undefined [6 0:1 2:3]
splice-head [3 0:1 2:3] [999997 4:seven 87:ninety 59997:sixty]
splice-last [2 ] [999998 0:1 2:3 7:seven 90:ninety 60000:sixty]
reverse [1000000 939999:sixty 999909:ninety 999992:seven 999997:3 999999:1]
sort [1000000 0:0 1:1 2:3 3:ninety 4:seven 5:sixty]
sort-cmp [1000000 0:-1 1:0 2:1 3:3 4:ninety 5:seven 6:sixty]
copyWithin-fwd [1000000 2:seven 85:ninety 59995:sixty]
copyWithin-back [1000000 0:1 2:3 5:1 7:3 12:seven 90:ninety 60000:sixty]
copyWithin-self [1000000 0:1 2:3 7:seven 90:ninety 60000:sixty]
copyWithin-neg [1000000 0:1 2:3 7:seven 90:ninety 60000:sixty]
copyWithin-far [1000000 0:1 2:3 7:seven 90:ninety 59990:1 59992:3 59997:seven]
toSpliced 999995,999995,1,undefined,A,undefined,undefined,undefined,undefined [1000000 0:1 2:3 7:seven 90:ninety 60000:sixty]
toSpliced-most 2,2,1,undefined
toReversed 1000000,1000000,undefined,undefined,undefined,undefined,undefined,undefined,1
toSorted 1000000,1000000,0,1,3,ninety,seven,sixty,undefined
with 1000000,1000000,1,undefined,3,w,undefined
fill-3 [1000000 0:1 2:f 3:f 4:f 5:f 6:f 7:f 8:f 90:ninety 60000:sixty]
fill-mid [1000000 0:1 2:3 7:seven 50:f 51:f 52:f 53:f 54:f 55:f 56:f 57:f 58:f 59:f 90:ninety 60000:sixty]
fill-tail [1000000 0:1 2:3 7:seven 90:ninety 60000:sixty 999997:f 999998:f 999999:f]
fill-none [1000000 0:1 2:3 7:seven 90:ninety 60000:sixty]
fill-all 100000,100000,f,f,f,f,f
fill-holes [100 0:1 1:f 2:f 3:f 4:f]
lengths 1 [0 ]|[2 0:x 1:1]|[0 ] [3 0:1 1:A 2:B]|[1 0:1]|[1 0:1]|[1 0:1]|[1 0:1]|1,1,1,undefined,undefined,1|2,2,1,A,undefined,1|1,1,w,undefined,w|1,1,1,undefined,1|1 [1 ]|[3 0:x 1:1]|[0 ] [4 0:1 2:A 3:B]|[2 1:1]|[2 0:1]|[2 0:1]|[2 0:1]|2,2,undefined,1,undefined,1|2,2,1,A,undefined,A|2,2,w,undefined,undefined|2,2,1,undefined,undefined|1 [2 1:3]|[4 0:x 1:1 3:3]|[1 0:3] [4 0:1 2:A 3:B]|[3 0:3 2:1]|[3 0:1 1:3]|[3 0:3 2:3]|[3 0:1 1:f 2:3]|3,3,3,undefined,undefined,1|2,2,1,A,undefined,undefined|3,3,w,undefined,3|3,3,1,3,undefined|1 [7 1:3 6:seven]|[9 0:x 1:1 3:3 8:seven]|[1 0:3] [9 0:1 2:A 3:B 8:seven]|[8 0:seven 5:3 7:1]|[8 0:1 1:3 2:seven]|[8 0:3 5:seven 7:seven]|[8 0:1 1:f 2:f 3:f 4:f 5:f 6:f 7:seven]|8,8,seven,undefined,undefined,1|7,7,1,A,undefined,undefined|8,8,w,undefined,seven|8,8,1,3,undefined|1 [14 1:3 6:seven]|[16 0:x 1:1 3:3 8:seven]|[1 0:3] [16 0:1 2:A 3:B 8:seven]|[15 7:seven 12:3 14:1]|[15 0:1 1:3 2:seven]|[15 0:3 5:seven]|[15 0:1 1:f 2:f 3:f 4:f 5:f 6:f 7:f 8:f 9:f 10:f 11:f 12:f 13:f]|15,15,undefined,undefined,undefined,1|14,14,1,A,undefined,undefined|15,15,w,undefined,undefined|15,15,1,3,undefined|1 [15 1:3 6:seven]|[17 0:x 1:1 3:3 8:seven]|[1 0:3] [17 0:1 2:A 3:B 8:seven]|[16 8:seven 13:3 15:1]|[16 0:1 1:3 2:seven]|[16 0:3 5:seven]|[16 0:1 1:f 2:f 3:f 4:f 5:f 6:f 7:f 8:f 9:f 10:f 11:f 12:f 13:f 14:f]|16,16,undefined,undefined,undefined,1|15,15,1,A,undefined,undefined|16,16,w,undefined,undefined|16,16,1,3,undefined|1 [16 1:3 6:seven]|[18 0:x 1:1 3:3 8:seven]|[1 0:3] [18 0:1 2:A 3:B 8:seven]|[17 9:seven 14:3 16:1]|[17 0:1 1:3 2:seven]|[17 0:3 5:seven]|[17 0:1 1:f 2:f 3:f 4:f 5:f 6:f 7:f 8:f 9:f 10:f 11:f 12:f 13:f 14:f 15:f]|17,17,undefined,undefined,undefined,1|16,16,1,A,undefined,undefined|17,17,w,undefined,undefined|17,17,1,3,undefined|1 [30 1:3 6:seven]|[32 0:x 1:1 3:3 8:seven]|[1 0:3] [32 0:1 2:A 3:B 8:seven]|[31 23:seven 28:3 30:1]|[31 0:1 1:3 2:seven]|[31 0:3 5:seven]|[31 0:1 1:f 2:f 3:f 4:f 5:f 6:f 7:f 8:f 9:f 10:f 11:f 12:f 13:f 14:f 15:f 16:f 17:f 18:f 19:f 20:f 21:f 22:f 23:f 24:f 25:f 26:f 27:f 28:f 29:f]|31,31,undefined,undefined,undefined,1|30,30,1,A,undefined,undefined|31,31,w,undefined,undefined|31,31,1,3,undefined|1 [31 1:3 6:seven]|[33 0:x 1:1 3:3 8:seven]|[1 0:3] [33 0:1 2:A 3:B 8:seven]|[32 24:seven 29:3 31:1]|[32 0:1 1:3 2:seven]|[32 0:3 5:seven]|[32 0:1 1:f 2:f 3:f 4:f 5:f 6:f 7:f 8:f 9:f 10:f 11:f 12:f 13:f 14:f 15:f 16:f 17:f 18:f 19:f 20:f 21:f 22:f 23:f 24:f 25:f 26:f 27:f 28:f 29:f 30:f]|32,32,undefined,undefined,undefined,1|31,31,1,A,undefined,undefined|32,32,w,undefined,undefined|32,32,1,3,undefined|1 [32 1:3 6:seven]|[34 0:x 1:1 3:3 8:seven]|[1 0:3] [34 0:1 2:A 3:B 8:seven]|[33 25:seven 30:3 32:1]|[33 0:1 1:3 2:seven]|[33 0:3 5:seven]|[33 0:1 1:f 2:f 3:f 4:f 5:f 6:f 7:f 8:f 9:f 10:f 11:f 12:f 13:f 14:f 15:f 16:f 17:f 18:f 19:f 20:f 21:f 22:f 23:f 24:f 25:f 26:f 27:f 28:f 29:f 30:f 31:f]|33,33,undefined,undefined,undefined,1|32,32,1,A,undefined,undefined|33,33,w,undefined,undefined|33,33,1,3,undefined|1 [62 1:3 6:seven]|[64 0:x 1:1 3:3 8:seven]|[1 0:3] [64 0:1 2:A 3:B 8:seven]|[63 55:seven 60:3 62:1]|[63 0:1 1:3 2:seven]|[63 0:3 5:seven]|[63 0:1 1:f 2:f 3:f 4:f 5:f 6:f 7:f 8:f 9:f 10:f 11:f 12:f 13:f 14:f 15:f 16:f 17:f 18:f 19:f 20:f 21:f 22:f 23:f 24:f 25:f 26:f 27:f 28:f 29:f 30:f 31:f 32:f 33:f 34:f 35:f 36:f 37:f 38:f 39:f 40:f 41:f 42:f 43:f 44:f 45:f 46:f 47:f 48:f 49:f 50:f 51:f 52:f 53:f 54:f 55:f 56:f 57:f 58:f 59:f 60:f 61:f]|63,63,undefined,undefined,undefined,1|62,62,1,A,undefined,undefined|63,63,w,undefined,undefined|63,63,1,3,undefined|1 [63 1:3 6:seven]|[65 0:x 1:1 3:3 8:seven]|[1 0:3] [65 0:1 2:A 3:B 8:seven]|[64 56:seven 61:3 63:1]|[64 0:1 1:3 2:seven]|[64 0:3 5:seven]|[64 0:1 1:f 2:f 3:f 4:f 5:f 6:f 7:f 8:f 9:f 10:f 11:f 12:f 13:f 14:f 15:f 16:f 17:f 18:f 19:f 20:f 21:f 22:f 23:f 24:f 25:f 26:f 27:f 28:f 29:f 30:f 31:f 32:f 33:f 34:f 35:f 36:f 37:f 38:f 39:f 40:f 41:f 42:f 43:f 44:f 45:f 46:f 47:f 48:f 49:f 50:f 51:f 52:f 53:f 54:f 55:f 56:f 57:f 58:f 59:f 60:f 61:f 62:f]|64,64,undefined,undefined,undefined,1|63,63,1,A,undefined,undefined|64,64,w,undefined,undefined|64,64,1,3,undefined|1 [64 1:3 6:seven]|[66 0:x 1:1 3:3 8:seven]|[1 0:3] [66 0:1 2:A 3:B 8:seven]|[65 57:seven 62:3 64:1]|[65 0:1 1:3 2:seven]|[65 0:3 5:seven]|[65 0:1 1:f 2:f 3:f 4:f 5:f 6:f 7:f 8:f 9:f 10:f 11:f 12:f 13:f 14:f 15:f 16:f 17:f 18:f 19:f 20:f 21:f 22:f 23:f 24:f 25:f 26:f 27:f 28:f 29:f 30:f 31:f 32:f 33:f 34:f 35:f 36:f 37:f 38:f 39:f 40:f 41:f 42:f 43:f 44:f 45:f 46:f 47:f 48:f 49:f 50:f 51:f 52:f 53:f 54:f 55:f 56:f 57:f 58:f 59:f 60:f 61:f 62:f 63:f]|65,65,undefined,undefined,undefined,1|64,64,1,A,undefined,undefined|65,65,w,undefined,undefined|65,65,1,3,undefined|1 [99 1:3 6:seven]|[101 0:x 1:1 3:3 8:seven]|[1 0:3] [101 0:1 2:A 3:B 8:seven]|[100 92:seven 97:3 99:1]|[100 0:1 1:3 2:seven]|[100 0:3 5:seven]|[100 0:1 1:f 2:f 3:f 4:f 5:f 6:f 7:f 8:f 9:f 10:f 11:f 12:f 13:f 14:f 15:f 16:f 17:f 18:f 19:f 20:f 21:f 22:f 23:f 24:f 25:f 26:f 27:f 28:f 29:f 30:f 31:f 32:f 33:f 34:f 35:f 36:f 37:f 38:f 39:f 40:f 41:f 42:f 43:f 44:f 45:f 46:f 47:f 48:f 49:f 50:f 51:f 52:f 53:f 54:f 55:f 56:f 57:f 58:f 59:f 60:f 61:f 62:f 63:f 64:f 65:f 66:f 67:f 68:f 69:f 70:f 71:f 72:f 73:f 74:f 75:f 76:f 77:f 78:f 79:f 80:f 81:f 82:f 83:f 84:f 85:f 86:f 87:f 88:f 89:f 90:f 91:f 92:f 93:f 94:f 95:f 96:f 97:f 98:f]|100,100,undefined,undefined,undefined,1|99,99,1,A,undefined,undefined|100,100,w,undefined,undefined|100,100,1,3,undefined
accessor THROW TypeError
prototype-index 1 [99 0:p 1:3 6:seven] / [100 92:seven 97:3 98:p 99:1]
frozen TypeError,TypeError,TypeError
sealed TypeError,TypeError [100 0:3 2:3 7:seven] [100 0:1 2:3 7:seven]
read-only-length TypeError,TypeError
non-configurable [100 0:x 92:seven 97:3 99:1] / TypeError
non-writable [98 0:3 5:seven 48:x]
species [2 1:3] [99 0:1 1:A 6:seven] / [2 1:3] [99 0:1 1:A 6:seven]
string-object TypeError,TypeError 3
typed-array THROW TypeError
arguments 1 3 9,2,3
array-like a [99 4:f] / [102 0:x 1:y 2:a 7:f] / [3 ] [98 0:a 1:A 3:f] / [100 94:f 99:a] / [100 0:a 1:f] / [100 1:f 5:f] / [100 0:a 4:f 5:f 6:f 7:f]
comparator-writes [100 0:1 1:2 2:3] / [100 0:1 1:2 2:3]
ten-million-shift ok 1 [9999999 1:3 6:seven 89:ninety 59999:sixty]
ten-million-unshift ok [10000002 0:x 1:y 2:1 4:3 9:seven 92:ninety 60002:sixty]
ten-million-splice-shrink ok [6 0:3 5:seven] [9999995 0:1 2:A 85:ninety 59995:sixty]
ten-million-splice-grow ok [1 0:3] [10000002 0:1 2:A 3:B 4:C 9:seven 92:ninety 60002:sixty]
ten-million-splice-head ok [3 0:1 2:3] [9999997 4:seven 87:ninety 59997:sixty]
ten-million-reverse ok [10000000 9939999:sixty 9999909:ninety 9999992:seven 9999997:3 9999999:1]
ten-million-sort ok [10000000 0:1 1:3 2:ninety 3:seven 4:sixty]
ten-million-copyWithin ok [10000000 2:seven 85:ninety 59995:sixty]
ten-million-copyWithin-back ok [10000000 0:1 2:3 5:1 7:3 12:seven 90:ninety 60000:sixty]
ten-million-toSpliced ok 2,2,1,undefined)EXPECTED");
}
