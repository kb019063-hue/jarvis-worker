// Phase 1478, finding 1478: the validity flags of a `number` or `range`
// control are judged in Decimal, as Chromium's StepRange judges them, and
// the number grammar accepts a point with no fraction digits after it
// where digits came before. Phase 1436 replaced the sentences and computed
// the stepped neighbours in Decimal but left `validity()` in double, with
// the flag families recorded there: literals `39.e0`, `1.e-5`, `4.E+198`
// and `1e-324` the parser rejected (or, for `1e-324`, read as the double 0),
// and step quotients the double had already lost. Each case below was red
// on the before-binary at exactly the flag or value named; the controls
// (0.3 by 0.1, a `range` snapping to its step, a `date` underflow) answer
// the same on both.
TEST(form_validity_flags_are_judged_in_decimal) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    js.eval(R"JS(
        var failures = [];
        function check(label, fn) {
            try {
                if (fn() !== true) failures.push(label);
            } catch (e) {
                failures.push(label + ': threw ' + (e && e.message));
            }
        }
        function control(setup) {
            var el = document.createElement('input');
            setup(el);
            return el;
        }

        // The literals Phase 1436 measured Chromium accepting.
        check('39.e0 is a value: 39, and a whole number of unit steps', () => {
            var el = control(e => { e.type = 'number'; e.value = '39.e0'; });
            return el.value === '39.e0' && el.valueAsNumber === 39 && el.validity.valid;
        });
        check('1.e-5 is a value, and not a whole number of unit steps', () => {
            var el = control(e => { e.type = 'number'; e.value = '1.e-5'; });
            return el.value === '1.e-5' && el.valueAsNumber === 0.00001 && el.validity.stepMismatch;
        });
        check('39.e0 by a step of 7 mismatches', () => {
            var el = control(e => { e.type = 'number'; e.value = '39.e0'; e.step = '7'; });
            return el.validity.stepMismatch && !el.validity.valid;
        });
        check('4.E+198 over a maximum of 1e198', () => {
            var el = control(e => { e.type = 'number'; e.value = '4.E+198'; e.max = '1e198'; });
            return el.value === '4.E+198' && el.validity.rangeOverflow && !el.validity.valid;
        });
        check('a minimum written 39.e0 still bounds', () => {
            var el = control(e => { e.type = 'number'; e.min = '39.e0'; e.value = '38'; });
            return el.validity.rangeUnderflow && !el.validity.valid;
        });

        // The quotient a double cannot see: 1e-324 over a step of 1e-323 is
        // a tenth of a step in Decimal and zero over zero in double.
        check('1e-324 by a step of 1e-323 mismatches', () => {
            var el = control(e => { e.type = 'number'; e.value = '1e-324'; e.step = '1e-323'; });
            return el.value === '1e-324' && el.validity.stepMismatch && !el.validity.valid;
        });

        // Controls: the same answers the double path gave.
        check('0.3 by 0.1 is three steps', () => {
            var el = control(e => { e.type = 'number'; e.value = '0.3'; e.step = '0.1'; });
            return el.validity.valid;
        });
        check('1.05 by 0.07 is fifteen steps', () => {
            var el = control(e => { e.type = 'number'; e.value = '1.05'; e.step = '0.07'; });
            return el.validity.valid;
        });
        check('step=any never mismatches', () => {
            var el = control(e => { e.type = 'number'; e.value = '5'; e.step = 'any'; });
            return el.validity.valid;
        });
        check('a range snaps to its step and is valid', () => {
            var el = control(e => { e.type = 'range'; e.min = '0'; e.max = '100'; e.step = '30'; e.value = '44'; });
            return el.value === '30' && el.validity.valid;
        });
        check('a date underflow is still judged (the double path)', () => {
            var el = control(e => { e.type = 'date'; e.min = '2020-06-01'; e.value = '2020-01-01'; });
            return el.validity.rangeUnderflow && !el.validity.valid;
        });
        check('a bare point is still no number', () => {
            var el = control(e => { e.type = 'number'; e.value = '.'; });
            return el.value === '' && el.validity.valid;
        });
    )JS");
    const std::string failed = js.eval("failures.join('\\n')").to_string();
    if (!failed.empty()) std::cerr << "1478 failures:\n" << failed << "\n";
    assert(failed.empty());
}
