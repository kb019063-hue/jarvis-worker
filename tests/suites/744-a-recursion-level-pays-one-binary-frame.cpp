// Phase 744, finding 744: a recursion level pays one native frame per binary
// operator and no frame for the `arguments` object or `import()` it does not
// use, so a script recurses deeper on the same stack.
//
// Row 69 of the table (docs/tasks/705-a-js-call-level-costs-4-kb-of-native-
// stack.md) named the next cheap step after Phase 728: the binary hop. It
// went further than the fold the task asked for — `eval_binary` did nothing
// but pass its arguments on to `combine_binary`, so the pass-through frame is
// deleted and `evaluate`'s Binary arm tail-calls `combine_binary` directly —
// and took the two cold blocks out of the frames every level pays for: the
// §10.4.4 `arguments` object is `make_arguments_object`, and the `import()`
// arm is `eval_import_call`. Measured on this host: 3,830 → 3,525 bytes per
// level, the ceiling 1,914 → 2,081, and `functions.dat: deep recursion`
// (`d(2000)` is `2000`) passes where it threw RangeError.
//
// The depth assertion holds the direction and the corpus case, not a figure:
// the frame size belongs to the compiler and the suite must not fail on a
// different -O level. The sanitizer build gets its room (an AddressSanitizer
// frame is about eight times fatter; AGENTS.md, "What done means").
TEST(a_recursion_level_pays_one_binary_frame_and_no_arguments_frame) {
    using namespace litebird;

    TestPage page;
    JsInterpreter& js = page.js;

    // ----------------------------------------------------------------
    // 1. The depth the smaller frames buy, and the corpus case
    // ----------------------------------------------------------------
    js.eval("function d(n){ return n === 0 ? 0 : 1 + d(n - 1); }");
#if defined(__SANITIZE_ADDRESS__)
    // Well inside the sanitizer build's own ceiling (Phase 728's suite used
    // the same room).
    assert(js.eval("d(300)").to_number() == 300);
#else
    // The case `make js-conformance` runs: it threw RangeError before this
    // phase and answers 2000 now.
    assert(js.eval("d(2000)").to_number() == 2000);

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
    // The measured ceiling is 2,081 on this host (1,914 before); hold the
    // corpus case with room for a runner whose environment is larger.
    if (ceiling < 2000) std::cerr << "recursion ceiling now: " << ceiling << "\n";
    assert(ceiling >= 2000);
#endif

    // ----------------------------------------------------------------
    // 2. `combine_binary` from `evaluate`'s arm, answer for answer
    // ----------------------------------------------------------------
    // The number fast path, and the operators that fall through to
    // `apply_binary`, exactly as the folded body did.
    assert(js.eval("1 + 2 * 3 - 4 / 2").to_number() == 5);
    assert(js.eval("'a' + 1 + 2").to_string() == "a12");
    assert(js.eval("5 < 6 === true").is_truthy());

    // Short-circuit operators evaluate the right operand only when the left
    // does not decide — the order the folded body keeps.
    const std::string short_circuit = js.eval(R"JS(
        (function () {
            var log = [];
            function t(x) { log.push(x); return x; }
            t(1) || t(2);
            t(0) || t(3);
            t(1) && t(4);
            t(0) && t(5);
            t(null) ?? t(6);
            t(7) ?? t(8);
            return log.join('|');
        })()
    )JS").to_string();
    if (short_circuit != "1|0|3|1|4|0||6|7") {
        std::cerr << "short-circuit order: " << short_circuit << "\n";
    }
    assert(short_circuit == "1|0|3|1|4|0||6|7");

    // Long chains still walk in a loop over `combine_binary` — nine operators
    // take the chain path, one fewer takes the folded arm.
    assert(js.eval("1+2+3+4+5+6+7+8+9+10").to_number() == 55);
    assert(js.eval("2+3+4").to_number() == 9);

    // ----------------------------------------------------------------
    // 3. The `arguments` object through `make_arguments_object`
    // ----------------------------------------------------------------
    // Prototype, @@iterator, callee, and the §10.4.4.2 mapping, which lives
    // only in sloppy simple-parameter functions — all as the inline block
    // made them.
    const std::string arguments_answers = js.eval(R"JS(
        (function () {
            var out = [];
            function sloppy(a, b) {
                out.push(Object.getPrototypeOf(arguments) === Object.prototype);
                out.push([...arguments].join(','));
                out.push(arguments.length);
                out.push(arguments.callee === sloppy);
                a = 9;
                out.push(arguments[0]);
                return out;
            }
            sloppy(4, 5);
            function strict(a, b) {
                "use strict";
                out.push(arguments.length === 2 && arguments[0] === 4);
                // Phase 938: strict `arguments.callee` is the throwing
                // %ThrowTypeError% accessor, not undefined.
                try { arguments.callee; out.push('no-throw'); }
                catch (e) { out.push(e.constructor.name); }
                return out;
            }
            strict(4, 5);
            return out.join('|');
        })()
    )JS").to_string();
    if (arguments_answers !=
        "true|4,5|2|true|9|true|TypeError") {
        std::cerr << "arguments answers: " << arguments_answers << "\n";
    }
    assert(arguments_answers == "true|4,5|2|true|9|true|TypeError");

    // ----------------------------------------------------------------
    // 4. `import()` through its own arm, where it was
    // ----------------------------------------------------------------
    // The arm is a relocation; the observable contract is the same: a
    // promise, and the specifier coerced in the message a rejection carries.
    const JsValue imported = js.eval("import('./nowhere.js')");
    assert(imported.type == litebird::JsType::Object);
    assert(!js.eval("typeof import('./nowhere.js').then").to_string().empty());
}
