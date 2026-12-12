// Phase 1086, finding 1086: `push`, `pop`, `shift` and `unshift` on an array
// whose `length` is an entry of its own property map beside an element vector
// of the same size — `[1]`, `a.length = 5`, `a[5] = 'y'` — leave the length
// they write, as the standard's path does: Set(O, "length", n) is the last
// step of all four. Until this phase the dense branch of the four changed the
// vector and never wrote `length`, so the entry stayed where it was: `push`
// answered 6 where Node answers 7, `pop` and `shift` left 6 where Node leaves
// 5, and `a.push('P'); a.pop()` answered 'y' and lost the place 5 (`main`
// fails 36 of these lines). The
// answers below are Node v22.22.3's, case by case: the four methods and
// pairs of them on the array of the row, with holes among the elements, the
// other routes to such an array (`fill`, `defineProperty`, `splice`, an
// empty array, a thousand places), the receivers that take the standard's
// path whatever the length is (a read-only length, a frozen or sealed array,
// an accessor, an index on the prototype, a far index, an array-like
// object), the methods that already kept the length, and arrays that never
// had such an entry, which are right today and must stay so.
TEST(push_pop_shift_and_unshift_leave_an_array_s_length_behind) {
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
            function st(a, upto) {
                var n = upto === undefined ? 8 : upto, parts = [];
                for (var i = 0; i < n; i++) parts.push(i + (i in a ? '=' + show(a[i]) : ' hole'));
                return a.length + ' ' + Object.keys(a).join(',') + ' ' + parts.join(' ');
            }
            function line(name, fn) {
                var out;
                try { out = fn(); } catch (e) { out = 'threw ' + (e && e.constructor ? e.constructor.name : '?'); }
                lines.push(name + ': ' + out);
                collect();
            }
            // The array of the row: a length that named places nothing was written to,
            // then a write at the index the length names.
            function mk() { var a = [1]; a.length = 5; a[5] = 'y'; return a; }
            line('before', function () { return st(mk()); });
            line('push', function () { var a = mk(); var n = a.push('P'); return n + ' ' + st(a); });
            line('pop', function () { var a = mk(); var r = a.pop(); return show(r) + ' ' + st(a); });
            line('shift', function () { var a = mk(); var r = a.shift(); return show(r) + ' ' + st(a); });
            line('unshift', function () { var a = mk(); var n = a.unshift('U'); return n + ' ' + st(a); });
            line('push.pop', function () { var a = mk(); a.push('P'); var r = a.pop(); return show(r) + ' ' + st(a); });
            line('push2', function () { var a = mk(); var n = a.push('P', 'Q'); return n + ' ' + st(a); });
            line('push0', function () { var a = mk(); var n = a.push(); return n + ' ' + st(a); });
            line('unshift2', function () { var a = mk(); var n = a.unshift('U', 'V'); return n + ' ' + st(a); });
            line('unshift0', function () { var a = mk(); var n = a.unshift(); return n + ' ' + st(a); });
            line('push.push', function () { var a = mk(); a.push('P'); a.push('Q'); return st(a); });
            line('push.shift', function () { var a = mk(); a.push('P'); var r = a.shift(); return show(r) + ' ' + st(a); });
            line('pop.push', function () { var a = mk(); a.pop(); a.push('P'); return st(a); });
            line('shift.unshift', function () { var a = mk(); a.shift(); a.unshift('U'); return st(a); });
            line('unshift.pop', function () { var a = mk(); a.unshift('U'); var r = a.pop(); return show(r) + ' ' + st(a); });
            line('push.length', function () { var a = mk(); a.push('P'); a.length = 7; return st(a); });
            line('push.splice', function () { var a = mk(); a.push('P'); a.splice(1, 1); return st(a); });
            // Holes among the elements.
            function mkh() { var a = [1]; a.length = 6; a[3] = 'x'; a[6] = 'y'; return a; }
            line('hole.before', function () { return st(mkh()); });
            line('hole.pop', function () { var a = mkh(); var r = a.pop(); return show(r) + ' ' + st(a); });
            line('hole.pop.pop', function () { var a = mkh(); a.pop(); var r = a.pop(); return show(r) + ' ' + st(a); });
            line('hole.shift', function () { var a = mkh(); var r = a.shift(); return show(r) + ' ' + st(a); });
            line('hole.shift.shift', function () { var a = mkh(); a.shift(); var r = a.shift(); return show(r) + ' ' + st(a); });
            line('hole.unshift', function () { var a = mkh(); var n = a.unshift('U'); return n + ' ' + st(a); });
            line('hole.push', function () { var a = mkh(); var n = a.push('P'); return n + ' ' + st(a); });
            line('hole.unshift.pop', function () { var a = mkh(); a.unshift('U', 'V'); var r = a.pop(); return show(r) + ' ' + st(a); });
            // Other ways to the same array.
            line('fill.push', function () { var a = [1]; a.length = 5; a.fill('F'); var n = a.push('P'); return n + ' ' + st(a); });
            line('fill.pop', function () { var a = [1]; a.length = 5; a.fill('F'); var r = a.pop(); return show(r) + ' ' + st(a); });
            line('fill.shift', function () { var a = [1]; a.length = 5; a.fill('F'); var r = a.shift(); return show(r) + ' ' + st(a); });
            line('fill.unshift', function () { var a = [1]; a.length = 5; a.fill('F'); var n = a.unshift('U'); return n + ' ' + st(a); });
            line('define.push', function () {
                var a = [1]; a.length = 5;
                Object.defineProperty(a, 5, { value: 'y', writable: true, enumerable: true, configurable: true });
                var n = a.push('P'); return n + ' ' + st(a);
            });
            line('define.pop', function () {
                var a = [1]; a.length = 5;
                Object.defineProperty(a, 5, { value: 'y', writable: true, enumerable: true, configurable: true });
                var r = a.pop(); return show(r) + ' ' + st(a);
            });
            line('define.length.push', function () {
                var a = [1];
                Object.defineProperty(a, 'length', { value: 5, writable: true, enumerable: false, configurable: false });
                a[5] = 'y'; var n = a.push('P'); return n + ' ' + st(a);
            });
            line('splice.push', function () { var a = [1]; a.length = 5; a.splice(5, 0, 'y'); var n = a.push('P'); return n + ' ' + st(a); });
            line('empty.push', function () { var a = []; a.length = 3; a[3] = 'y'; var n = a.push('P'); return n + ' ' + st(a); });
            line('empty.pop', function () { var a = []; a.length = 3; a[3] = 'y'; var r = a.pop(); return show(r) + ' ' + st(a); });
            line('empty.shift', function () { var a = []; a.length = 3; a[3] = 'y'; var r = a.shift(); return show(r) + ' ' + st(a); });
            line('empty.unshift', function () { var a = []; a.length = 3; a[3] = 'y'; var n = a.unshift('U'); return n + ' ' + st(a); });
            line('one.push', function () { var a = [1]; a.length = 1; a[1] = 'y'; var n = a.push('P'); return n + ' ' + st(a); });
            line('one.pop', function () { var a = [1]; a.length = 1; a[1] = 'y'; var r = a.pop(); return show(r) + ' ' + st(a); });
            line('one.shift', function () { var a = [1]; a.length = 1; a[1] = 'y'; var r = a.shift(); return show(r) + ' ' + st(a); });
            line('big.push', function () {
                var a = []; a.length = 1000;
                for (var i = 0; i < 1000; i++) a[i] = i;
                var n = a.push('P'); return n + ' ' + a.length + ' ' + a[1000] + ' ' + (1000 in a) + ' ' + Object.keys(a).length;
            });
            line('big.pop', function () {
                var a = []; a.length = 1000;
                for (var i = 0; i < 1000; i++) a[i] = i;
                var r = a.pop(); return show(r) + ' ' + a.length + ' ' + (999 in a) + ' ' + Object.keys(a).length;
            });
            line('big.shift', function () {
                var a = []; a.length = 1000;
                for (var i = 0; i < 1000; i++) a[i] = i;
                var r = a.shift(); return show(r) + ' ' + a.length + ' ' + a[0] + ' ' + (999 in a) + ' ' + Object.keys(a).length;
            });
            line('big.unshift', function () {
                var a = []; a.length = 1000;
                for (var i = 0; i < 1000; i++) a[i] = i;
                var n = a.unshift('U'); return n + ' ' + a.length + ' ' + a[0] + ' ' + a[1000] + ' ' + Object.keys(a).length;
            });
            // The methods that keep the length, on the same array.
            line('reverse', function () { var a = mk(); a.reverse(); return st(a); });
            line('sort', function () { var a = mk(); a.sort(); return st(a); });
            line('copyWithin', function () { var a = mk(); a.copyWithin(0, 1); return st(a); });
            line('fill', function () { var a = mk(); a.fill('F'); return st(a); });
            line('length.write', function () { var a = mk(); a.length = 6; return st(a); });
            line('length.same', function () { var a = mk(); a.length = a.length; return st(a); });
            line('descriptor', function () { var a = mk(); var d = Object.getOwnPropertyDescriptor(a, 'length'); return [d.value, d.writable, d.enumerable, d.configurable].join(','); });
            // The receivers that take the standard's path whatever the length is.
            line('readonly.push', function () {
                var a = mk(); Object.defineProperty(a, 'length', { writable: false });
                var n = a.push('P'); return n + ' ' + st(a);
            });
            line('readonly.pop', function () {
                var a = mk(); Object.defineProperty(a, 'length', { writable: false });
                var r = a.pop(); return show(r) + ' ' + st(a);
            });
            line('readonly.shift', function () {
                var a = mk(); Object.defineProperty(a, 'length', { writable: false });
                var r = a.shift(); return show(r) + ' ' + st(a);
            });
            line('readonly.unshift', function () {
                var a = mk(); Object.defineProperty(a, 'length', { writable: false });
                var n = a.unshift('U'); return n + ' ' + st(a);
            });
            line('frozen.push', function () { var a = mk(); Object.freeze(a); var n = a.push('P'); return n + ' ' + st(a); });
            line('frozen.pop', function () { var a = mk(); Object.freeze(a); var r = a.pop(); return show(r) + ' ' + st(a); });
            line('sealed.push', function () { var a = mk(); Object.seal(a); var n = a.push('P'); return n + ' ' + st(a); });
            line('sealed.pop', function () { var a = mk(); Object.seal(a); var r = a.pop(); return show(r) + ' ' + st(a); });
            line('accessor.push', function () {
                var a = mk(); Object.defineProperty(a, 2, { get: function () { return 'g'; }, configurable: true });
                var n = a.push('P'); return n + ' ' + st(a);
            });
            line('accessor.pop', function () {
                var a = mk(); Object.defineProperty(a, 5, { get: function () { return 'g'; }, configurable: true });
                var r = a.pop(); return show(r) + ' ' + st(a);
            });
            line('proto.push', function () {
                var a = mk(); Array.prototype[7] = 'p';
                try { var n = a.push('P'); return n + ' ' + st(a); } finally { delete Array.prototype[7]; }
            });
            line('proto.shift', function () {
                var a = mk(); Array.prototype[6] = 'p';
                try { var r = a.shift(); return show(r) + ' ' + st(a); } finally { delete Array.prototype[6]; }
            });
            line('far.push', function () { var a = mk(); a[70000] = 'far'; var n = a.push('P'); return n + ' ' + a.length + ' ' + a[70001] + ' ' + Object.keys(a).join(','); });
            line('far.pop', function () { var a = mk(); a[70000] = 'far'; var r = a.pop(); return show(r) + ' ' + a.length + ' ' + Object.keys(a).join(','); });
            line('named.push', function () { var a = mk(); a.foo = 1; var n = a.push('P'); return n + ' ' + st(a) + ' ' + a.foo; });
            line('object.push', function () { var o = { length: 5, 0: 1, 5: 'y' }; var n = Array.prototype.push.call(o, 'P'); return n + ' ' + o.length + ' ' + Object.keys(o).join(','); });
            line('object.pop', function () { var o = { length: 5, 0: 1, 5: 'y' }; var r = Array.prototype.pop.call(o); return show(r) + ' ' + o.length + ' ' + Object.keys(o).join(','); });
            line('arguments.push', function () {
                var a = (function () { return arguments; })(1);
                a.length = 5; a[5] = 'y';
                var n = Array.prototype.push.call(a, 'P'); return n + ' ' + a.length + ' ' + Object.keys(a).join(',');
            });
            line('subclass.push', function () {
                function A() {}
                A.prototype = Object.create(Array.prototype);
                var a = new A(); a[0] = 1; a.length = 5; a[5] = 'y';
                var n = a.push('P'); return n + ' ' + st(a);
            });
            // An array that never had such an entry.
            line('plain.push', function () { var a = [1, 2, 3]; var n = a.push('P'); return n + ' ' + st(a); });
            line('plain.pop', function () { var a = [1, 2, 3]; var r = a.pop(); return show(r) + ' ' + st(a); });
            line('plain.shift', function () { var a = [1, 2, 3]; var r = a.shift(); return show(r) + ' ' + st(a); });
            line('plain.unshift', function () { var a = [1, 2, 3]; var n = a.unshift('U'); return n + ' ' + st(a); });
            line('shrunk.push', function () { var a = [1, 2, 3, 4]; a.length = 2; a[2] = 'z'; var n = a.push('P'); return n + ' ' + st(a); });
            line('grown.push', function () { var a = [1, 2, 3]; a.length = 9; var n = a.push('P'); return n + ' ' + st(a); });
            return lines.join('\n');
        })())JS").to_string();
    assert(result == R"EXPECTED(before: 6 0,5 0=1 1 hole 2 hole 3 hole 4 hole 5="y" 6 hole 7 hole
push: 7 7 0,5,6 0=1 1 hole 2 hole 3 hole 4 hole 5="y" 6="P" 7 hole
pop: "y" 5 0 0=1 1 hole 2 hole 3 hole 4 hole 5 hole 6 hole 7 hole
shift: 1 5 4 0 hole 1 hole 2 hole 3 hole 4="y" 5 hole 6 hole 7 hole
unshift: 7 7 0,1,6 0="U" 1=1 2 hole 3 hole 4 hole 5 hole 6="y" 7 hole
push.pop: "P" 6 0,5 0=1 1 hole 2 hole 3 hole 4 hole 5="y" 6 hole 7 hole
push2: 8 8 0,5,6,7 0=1 1 hole 2 hole 3 hole 4 hole 5="y" 6="P" 7="Q"
push0: 6 6 0,5 0=1 1 hole 2 hole 3 hole 4 hole 5="y" 6 hole 7 hole
unshift2: 8 8 0,1,2,7 0="U" 1="V" 2=1 3 hole 4 hole 5 hole 6 hole 7="y"
unshift0: 6 6 0,5 0=1 1 hole 2 hole 3 hole 4 hole 5="y" 6 hole 7 hole
push.push: 8 0,5,6,7 0=1 1 hole 2 hole 3 hole 4 hole 5="y" 6="P" 7="Q"
push.shift: 1 6 4,5 0 hole 1 hole 2 hole 3 hole 4="y" 5="P" 6 hole 7 hole
pop.push: 6 0,5 0=1 1 hole 2 hole 3 hole 4 hole 5="P" 6 hole 7 hole
shift.unshift: 6 0,5 0="U" 1 hole 2 hole 3 hole 4 hole 5="y" 6 hole 7 hole
unshift.pop: "y" 6 0,1 0="U" 1=1 2 hole 3 hole 4 hole 5 hole 6 hole 7 hole
push.length: 7 0,5,6 0=1 1 hole 2 hole 3 hole 4 hole 5="y" 6="P" 7 hole
push.splice: 6 0,4,5 0=1 1 hole 2 hole 3 hole 4="y" 5="P" 6 hole 7 hole
hole.before: 7 0,3,6 0=1 1 hole 2 hole 3="x" 4 hole 5 hole 6="y" 7 hole
hole.pop: "y" 6 0,3 0=1 1 hole 2 hole 3="x" 4 hole 5 hole 6 hole 7 hole
hole.pop.pop: undefined 5 0,3 0=1 1 hole 2 hole 3="x" 4 hole 5 hole 6 hole 7 hole
hole.shift: 1 6 2,5 0 hole 1 hole 2="x" 3 hole 4 hole 5="y" 6 hole 7 hole
hole.shift.shift: undefined 5 1,4 0 hole 1="x" 2 hole 3 hole 4="y" 5 hole 6 hole 7 hole
hole.unshift: 8 8 0,1,4,7 0="U" 1=1 2 hole 3 hole 4="x" 5 hole 6 hole 7="y"
hole.push: 8 8 0,3,6,7 0=1 1 hole 2 hole 3="x" 4 hole 5 hole 6="y" 7="P"
hole.unshift.pop: "y" 8 0,1,2,5 0="U" 1="V" 2=1 3 hole 4 hole 5="x" 6 hole 7 hole
fill.push: 6 6 0,1,2,3,4,5 0="F" 1="F" 2="F" 3="F" 4="F" 5="P" 6 hole 7 hole
fill.pop: "F" 4 0,1,2,3 0="F" 1="F" 2="F" 3="F" 4 hole 5 hole 6 hole 7 hole
fill.shift: "F" 4 0,1,2,3 0="F" 1="F" 2="F" 3="F" 4 hole 5 hole 6 hole 7 hole
fill.unshift: 6 6 0,1,2,3,4,5 0="U" 1="F" 2="F" 3="F" 4="F" 5="F" 6 hole 7 hole
define.push: 7 7 0,5,6 0=1 1 hole 2 hole 3 hole 4 hole 5="y" 6="P" 7 hole
define.pop: "y" 5 0 0=1 1 hole 2 hole 3 hole 4 hole 5 hole 6 hole 7 hole
define.length.push: 7 7 0,5,6 0=1 1 hole 2 hole 3 hole 4 hole 5="y" 6="P" 7 hole
splice.push: 7 7 0,5,6 0=1 1 hole 2 hole 3 hole 4 hole 5="y" 6="P" 7 hole
empty.push: 5 5 3,4 0 hole 1 hole 2 hole 3="y" 4="P" 5 hole 6 hole 7 hole
empty.pop: "y" 3  0 hole 1 hole 2 hole 3 hole 4 hole 5 hole 6 hole 7 hole
empty.shift: undefined 3 2 0 hole 1 hole 2="y" 3 hole 4 hole 5 hole 6 hole 7 hole
empty.unshift: 5 5 0,4 0="U" 1 hole 2 hole 3 hole 4="y" 5 hole 6 hole 7 hole
one.push: 3 3 0,1,2 0=1 1="y" 2="P" 3 hole 4 hole 5 hole 6 hole 7 hole
one.pop: "y" 1 0 0=1 1 hole 2 hole 3 hole 4 hole 5 hole 6 hole 7 hole
one.shift: 1 1 0 0="y" 1 hole 2 hole 3 hole 4 hole 5 hole 6 hole 7 hole
big.push: 1001 1001 P true 1001
big.pop: 999 999 false 999
big.shift: 0 999 1 false 999
big.unshift: 1001 1001 U 999 1001
reverse: 6 0,5 0="y" 1 hole 2 hole 3 hole 4 hole 5=1 6 hole 7 hole
sort: 6 0,1 0=1 1="y" 2 hole 3 hole 4 hole 5 hole 6 hole 7 hole
copyWithin: 6 4,5 0 hole 1 hole 2 hole 3 hole 4="y" 5="y" 6 hole 7 hole
fill: 6 0,1,2,3,4,5 0="F" 1="F" 2="F" 3="F" 4="F" 5="F" 6 hole 7 hole
length.write: 6 0,5 0=1 1 hole 2 hole 3 hole 4 hole 5="y" 6 hole 7 hole
length.same: 6 0,5 0=1 1 hole 2 hole 3 hole 4 hole 5="y" 6 hole 7 hole
descriptor: 6,true,false,false
readonly.push: threw TypeError
readonly.pop: threw TypeError
readonly.shift: threw TypeError
readonly.unshift: threw TypeError
frozen.push: threw TypeError
frozen.pop: threw TypeError
sealed.push: threw TypeError
sealed.pop: threw TypeError
accessor.push: 7 7 0,5,6 0=1 1 hole 2="g" 3 hole 4 hole 5="y" 6="P" 7 hole
accessor.pop: "g" 5 0 0=1 1 hole 2 hole 3 hole 4 hole 5 hole 6 hole 7 hole
proto.push: 7 7 0,5,6 0=1 1 hole 2 hole 3 hole 4 hole 5="y" 6="P" 7="p"
proto.shift: 1 5 4 0 hole 1 hole 2 hole 3 hole 4="y" 5 hole 6="p" 7 hole
far.push: 70002 70002 P 0,5,70000,70001
far.pop: "far" 70000 0,5
named.push: 7 7 0,5,6,foo 0=1 1 hole 2 hole 3 hole 4 hole 5="y" 6="P" 7 hole 1
object.push: 6 6 0,5,length
object.pop: undefined 4 0,5,length
arguments.push: 6 6 0,5
subclass.push: 6 6 0,5,length 0=1 1 hole 2 hole 3 hole 4 hole 5="P" 6 hole 7 hole
plain.push: 4 4 0,1,2,3 0=1 1=2 2=3 3="P" 4 hole 5 hole 6 hole 7 hole
plain.pop: 3 2 0,1 0=1 1=2 2 hole 3 hole 4 hole 5 hole 6 hole 7 hole
plain.shift: 1 2 0,1 0=2 1=3 2 hole 3 hole 4 hole 5 hole 6 hole 7 hole
plain.unshift: 4 4 0,1,2,3 0="U" 1=1 2=2 3=3 4 hole 5 hole 6 hole 7 hole
shrunk.push: 4 4 0,1,2,3 0=1 1=2 2="z" 3="P" 4 hole 5 hole 6 hole 7 hole
grown.push: 10 10 0,1,2,9 0=1 1=2 2=3 3 hole 4 hole 5 hole 6 hole 7 hole)EXPECTED");
}
