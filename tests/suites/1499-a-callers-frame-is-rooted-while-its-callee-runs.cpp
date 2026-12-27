// Phase 1499, finding 1499: the active scope stack is what roots a running
// call chain. Every environment a function entered and has not left is listed
// on the thread's stack (one push per simple call since the two-phase call
// machinery, plus the conditional ones for `arguments`/`super`/default
// frames), and the collector marks them all; nothing else reaches a caller's
// frame while its callee runs — the caller's `shared_ptr` locals live on C++
// frames the collector does not scan, and a frame env's parent is its
// *closure*, never its caller. The rows this pins:
// a caller's frame survives a GC triggered inside its callee; every frame of
// a deep and of a recursive chain does; a closure made by the caller keeps
// working after the callee collected; a native builtin mid-call (a comparator
// under `sort`) holds the chain too; frames that have returned pin nothing;
// and a suspended generator's parked chain survives between resumptions.
TEST(a_callers_frame_is_rooted_while_its_callee_runs) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        var failures = [];
        function check(name, actual, expected) {
            var ok = actual === expected;
            if (!ok) failures.push(name + ': got ' + String(actual) + ', want ' + String(expected));
        }

        // 1. A caller's frame survives a GC its callee triggers. Every local
        //    and parameter of the caller must still answer after the
        //    collection, and a closure built over them keeps working.
        function heavy() {
            var junk = [];
            for (var i = 0; i < 200; i++) junk.push({ pad: [i, i, i] });
            gc();
            return junk.length;
        }
        function caller() {
            var tag = { name: 'caller-tag', pad: [1, 2, 3] };
            var param = 41;
            function readTag() { return tag.name + ':' + (param + 1); }
            var during = heavy();
            return during + ':' + tag.name + ':' + param + ':' + readTag();
        }
        check('caller frame survives callee gc', caller(), '200:caller-tag:41:caller-tag:42');
        check('caller frame survives callee gc again', caller(), '200:caller-tag:41:caller-tag:42');

        // 2. Every frame of a deep chain is rooted while the deepest callee
        //    collects. Each frame records what its own environment answered
        //    *after* the collection, so a collected frame cannot fake it.
        var answers = [];
        function level(n) {
            var mine = { depth: n, pad: [n, n, n] };
            if (n === 0) {
                gc();
                answers.push('bottom:' + mine.depth);
            } else {
                level(n - 1);
                answers.push('up:' + mine.depth + ':' + mine.pad[2]);
            }
        }
        level(10);
        check('deep chain all rooted', answers.length, 11);
        check('bottom survived', answers[0], 'bottom:0');
        check('frame above survived', answers[1], 'up:1:1');
        check('top frame survived', answers[10], 'up:10:10');

        // 3. Recursion holds every level: 300 frames, each with its own
        //    tagged binding, each written after the mid-recursion collection.
        var seen = 0;
        function recurse(n) {
            var mine = { n: n };
            if (n > 0) { recurse(n - 1); }
            if (n === 150) gc();
            if (mine.n === n) seen++;
            return seen;
        }
        recurse(300);
        check('every recursive level survived', seen, 301);

        // 4. A native builtin mid-call holds the chain too: a comparator
        //    under `sort` collects while the caller is on the stack.
        function sortCaller() {
            var keeper = { word: 'kept' };
            var arr = [3, 1, 2];
            arr.sort(function (a, b) { if (a === 3) gc(); return a - b; });
            return keeper.word + ':' + arr.join(',');
        }
        check('native mid-call keeps the chain', sortCaller(), 'kept:1,2,3');
        check('native mid-call keeps the chain again', sortCaller(), 'kept:1,2,3');

        // 5. A frame that has returned pins nothing: one object per call is
        //    the only garbage, and the alive count returns to its baseline.
        function churnOnce() { var dead = { payload: [1, 2, 3, 4] }; return dead.payload[0]; }
        churnOnce();
        var baseline = gc().alive_cells;
        for (var i = 0; i < 100; i++) churnOnce();
        var after = gc().alive_cells;
        check('returned frames pin nothing', after <= baseline, true);

        // 6. A suspended generator's parked chain survives between
        //    resumptions, collection or no collection.
        function* gen() {
            var held = { mark: 'gen-held' };
            yield 1;
            gc();
            yield held.mark;
            held.mark = 'gen-updated';
            yield held.mark;
        }
        var g = gen();
        check('generator first step', g.next().value, 1);
        check('generator holds across gc', g.next().value, 'gen-held');
        check('generator writes after gc', g.next().value, 'gen-updated');

        // 7. A caller's frame is still rooted when the callee captured a
        //    piece of it and outlives the call itself.
        function maker() {
            var secret = { code: 7 };
            heavy();
            return function () { return secret.code; };
        }
        var reader = maker();
        check('closure over gc-visited frame', reader(), 7);
        check('closure over gc-visited frame again', reader(), 7);

        // 8. An unreachable suspended generator leaves nothing behind: its
        //    parked worker thread holds the scopes' references, and the
        //    generator's own trace charges them to the generator cell — so
        //    when nothing names the generator, its whole chain dies with it.
        //    (The +1 the control shows is each gc()'s own result object,
        //    allocated after the collection that freed the previous one.)
        function* leaver() {
            var held = { mark: [1, 2, 3], pad: { deep: [4, 5, 6] } };
            yield 1;
            gc();
            yield held.mark[0];
        }
        churnOnce();
        var base = gc().alive_cells;
        for (var k = 0; k < 4; k++) gc();
        var control = gc().alive_cells - base;
        {
            var dropped = leaver();
            dropped.next();
        }
        dropped = null;
        for (var k = 0; k < 4; k++) gc();
        var withGen = gc().alive_cells - base;
        check('a dropped generator leaves nothing', withGen, control);
    )JS");

    assert(js.eval("failures.join('; ')").to_string().empty());
}
