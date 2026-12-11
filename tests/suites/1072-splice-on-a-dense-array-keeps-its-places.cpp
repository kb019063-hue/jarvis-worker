// Phase 1072, finding 1072: `splice` on a dense array keeps its places.
//
// The dense path of `splice` — the branch taken when the receiver's element
// vector is its whole length — moved its holes from the wrong place and never
// wrote the receiver's `length` back. The holes at and after `start + dropped`
// are the ones that shift, by the places inserted minus the places dropped; the
// holes of the removed places are dropped. And the receiver's length is written
// as `length - dropped + inserted`, the same write the standard's form makes.
// The answers below are Node v22.22.3's. With the hole shift taken from `start`
// instead of `start + dropped`, the first three lines answer differently (an
// inserted item is shadowed by a hole that moved onto it, or a hole that moved
// down is cleared); without the length write, the last two do (a length that is
// its own entry keeps the old one, so a later `push` writes over a place
// `splice` made).
TEST(splice_on_a_dense_array_keeps_its_places) {
    TestPage page;
    const std::string result = page.js.eval(R"JS(
        (function () {
            var out = [];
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
            }
            // A hole below the vector, growing: the removed place's hole must not
            // land on an inserted item and hide it.
            run('grow', function () {
                var a = [1, , 3];
                a.splice(1, 1, 'A', 'B');
                return show(a);
            });
            // A hole below the vector, shrinking: the hole that moves down from
            // above the removed range must stay a hole, not be cleared with the
            // removed place's.
            run('shrink-hole', function () {
                var b = [1, , 3, , 5];
                b.splice(2, 1);
                return show(b) + ' 2in=' + (2 in b);
            });
            // Several holes, a large drop.
            run('drop-three', function () {
                var c = [1, , 3, , 5];
                c.splice(1, 3);
                return show(c);
            });
            // A length that is its own entry, growing past it.
            run('length-grow', function () {
                var d = [1, 2, 3];
                d.length = 40; d[39] = 'last';
                d.splice(39, 1, 'A', 'B');
                return 'len=' + d.length + ' 41in=' + (41 in d);
            });
            // A length that is its own entry, shrinking.
            run('length-shrink', function () {
                var e = [1, 2, 3];
                e.length = 40; e[39] = 'last';
                e.splice(38, 2);
                return 'len=' + e.length;
            });
            // Controls: a dense array with no hole at all, and one whose hole
            // is outside the removed range (it must not move).
            run('dense-no-hole', function () {
                var a = [1, 2, 3, 4, 5];
                var r = a.splice(1, 2, 'X', 'Y');
                return show(a) + ' removed=' + show(r);
            });
            run('hole-outside-range', function () {
                var a = [1, , 3, 4, 5];
                a.splice(3, 1, 'X');
                return show(a);
            });
            // A hole the removed range starts above, dropped from the head: the
            // hole shifts down to where the removed place was.
            run('head-hole', function () {
                var a = [1, , 3, 4];
                a.splice(0, 1);
                return show(a) + ' 0in=' + (0 in a);
            });
            // A hole the inserted places go around: it stays where it is.
            run('grow-around-hole', function () {
                var b = [1, , 4];
                b.splice(1, 0, 'X');
                return show(b);
            });
            return out.join('\n');
        })()
    )JS").to_string();
    assert(result == R"EXPECTED(grow [4 0:1 1:A 2:B 3:3]
shrink-hole [4 0:1 3:5] 2in=false
drop-three [2 0:1 1:5]
length-grow len=41 41in=false
length-shrink len=38
dense-no-hole [5 0:1 1:X 2:Y 3:4 4:5] removed=[2 0:2 1:3]
hole-outside-range [5 0:1 2:3 3:X 4:5]
head-hole [3 1:3 2:4] 0in=false
grow-around-hole [4 0:1 1:X 3:4])EXPECTED");
}
