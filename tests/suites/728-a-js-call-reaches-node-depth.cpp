// Phase 728, finding 728: the frame every ordinary JavaScript call level pays
// for is smaller than it was, so a script recurses deeper before the engine's
// stack guard stops it — and `super.m()` still answers exactly as it did.
//
// Row 67 measured the cost (`docs/tasks/705-a-js-call-level-costs-4-kb-of-
// native-stack.md`): 4,055 bytes of native stack per level, against Node
// v22.22.3's ~761. The biggest single frame was `eval_call` at 696 B, and its
// `super.m()` arm — which carries a `std::string` and three concatenations no
// ordinary call needs — is now `eval_super_member_callee`. `eval_call` is
// 536 B and `1 + f(n - 1)` reaches 1,915 levels where it reached 1,838.
//
// The depth assertion is deliberately loose: it holds the DIRECTION, not a
// number, because the frame size belongs to the compiler and the suite must
// not fail on a different -O level. Phase 705's measured baseline is 1,838.
TEST(a_js_call_reaches_the_depth_the_smaller_frame_allows) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    // ----------------------------------------------------------------
    // 1. The depth the smaller frame buys
    // ----------------------------------------------------------------
    js.eval("function d(n){ return n === 0 ? 0 : 1 + d(n - 1); }");
    const int ceiling = static_cast<int>(js.eval(R"JS(
        (function () {
            var lo = 1, hi = 1;
            while (true) {
                try { d(hi); lo = hi; hi = hi * 2; if (hi > 100000) break; }
                catch (e) { break; }
            }
            while (lo + 1 < hi) {
                var m = Math.floor((lo + hi) / 2);
                try { d(m); lo = m; } catch (e) { hi = m; }
            }
            return lo;
        })()
    )JS").to_number());

    // The old ceiling was 1,838 on this host and 1,914 after the change. Assert
    // the gain rather than a figure, but give the sanitizer build its room: an
    // AddressSanitizer frame is about eight times fatter (AGENTS.md, "What done
    // means" — a suite that measures gets room in the sanitizer build), so the
    // ceiling there is 471 and an 1,850 threshold would fail a correct engine.
#if defined(__SANITIZE_ADDRESS__)
    const int floor_levels = 400;
#else
    const int floor_levels = 1850;
#endif
    if (ceiling < floor_levels) std::cerr << "recursion ceiling now: " << ceiling << "\n";
    assert(ceiling >= floor_levels);

    // What a deeper recursion must still get right: the values. Scaled for the
    // same reason -- 400 is well inside the sanitizer build's ceiling.
    assert(js.eval("d(300)").to_number() == 300);
    assert(js.eval("d(200)").to_number() == 200);

    // ----------------------------------------------------------------
    // 2. `super.m()` through the extracted arm, answer for answer
    // ----------------------------------------------------------------
    const std::string super_answers = js.eval(R"JS(
        (function () {
            var out = [];
            class A { m() { return 'A.m'; } get p() { return 'getter'; } }
            class B extends A { m() { return 'B>' + super.m(); } }
            out.push(new B().m());
            class C extends A {
                m() { try { return super.nope.x; } catch (e) { return e.name + ': ' + e.message; } }
            }
            out.push(new C().m());
            class F extends A { m() { return super.p; } }
            out.push(new F().m());
            // A computed super member, and one on a `super` reached without
            // a call in front of it.
            class G extends A { m(k) { return super['m']() + k; } }
            out.push(new G().m('!'));
            class H extends A { m() { var f = super.m; return f.call(this); } }
            out.push(new H().m());
            return out.join('|');
        })()
    )JS").to_string();
    if (super_answers != "B>A.m|TypeError: Cannot read properties of undefined (reading 'x')|getter|A.m!|A.m") {
        std::cerr << "super answers: " << super_answers << "\n";
    }
    assert(super_answers == "B>A.m|TypeError: Cannot read properties of undefined (reading 'x')|getter|A.m!|A.m");

    // ----------------------------------------------------------------
    // 3. The other callee kinds still resolve through `eval_call`
    // ----------------------------------------------------------------
    // A member call, an index call, a plain identifier, a call on an
    // expression that is none of those, an optional call and a call whose
    // callee is not a function all come out where they came out before.
    const std::string callee_kinds = js.eval(R"JS(
        (function () {
            var out = [];
            var o = { m: function () { return 'member'; }, 0: function () { return 'index'; } };
            out.push(o.m());
            out.push(o[0]());
            function f() { return 'identifier'; }
            out.push(f());
            out.push((function () { return 'expression'; })());
            out.push((null)?.m?.() === undefined ? 'optional' : 'optional-ran');
            try { var n = 5; n(); } catch (e) { out.push(e.name); }
            return out.join('|');
        })()
    )JS").to_string();
    if (callee_kinds != "member|index|identifier|expression|optional|TypeError") {
        std::cerr << "callee kinds: " << callee_kinds << "\n";
    }
    assert(callee_kinds == "member|index|identifier|expression|optional|TypeError");
}
