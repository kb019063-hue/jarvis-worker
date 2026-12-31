// Phase 1633, finding 1633: `Date.prototype.toTemporalInstant()` and the
// slice of Temporal it returns. The method performs
// RequireInternalSlot([[DateValue]]) (so a non-Date, and Date.prototype
// itself, is a TypeError — no thisTimeValue exception), turns the
// millisecond value into nanoseconds through NumberToBigInt (an invalid
// date is a RangeError there), and returns a Temporal.Instant branded
// with that BigInt. The eight test262 files under
// `built-ins/Date/prototype/toTemporalInstant/` failed with the method
// simply absent.
//
// Temporal here is the honest minimum the method needs, installed with
// the Date builtins (the per-realm installer list lives in a file other
// pull requests hold): the namespace object, the Instant constructor
// (BigInt argument, range-checked to the Date range in nanoseconds,
// ±8.64e21), its prototype with the `epochNanoseconds` accessor over
// an engine slot, and `@@toStringTag`. The rest of Temporal (durations,
// calendars, PlainDate and friends) does not exist yet and is not
// claimed to.
TEST(date_prototype_totemporalinstant_returns_a_temporal_instant) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><html><head></head><body></body></html>");
    js.notify_document_loaded();

    auto run = [&](const char* code) {
        return js.eval(code).is_truthy();
    };

    // Shape: a plain method — length 0, named, writable and configurable,
    // not enumerable, and not a constructor.
    assert(run(R"JS(
        (function () {
            try {
                var m = Date.prototype.toTemporalInstant;
                var desc = Object.getOwnPropertyDescriptor(Date.prototype, 'toTemporalInstant');
                var ctorRefused = false;
                try { new m(); } catch (e) { ctorRefused = e instanceof TypeError; }
                return typeof m === 'function' && m.length === 0 &&
                       m.name === 'toTemporalInstant' && desc.writable === true &&
                       desc.enumerable === false && desc.configurable === true &&
                       ctorRefused;
            } catch (e) { return false; }
        })()
    )JS"));

    // The returned Instant: branded, on Temporal.Instant.prototype, with
    // the epoch scaled from milliseconds to nanoseconds in BigInt —
    // including both ends of the Date range, past 2^53 steps.
    assert(run(R"JS(
        (function () {
            try {
                var epoch = new Date(0).toTemporalInstant();
                var after = new Date(123456789).toTemporalInstant();
                var before = new Date(-123456789).toTemporalInstant();
                var lo = new Date(-8.64e15).toTemporalInstant();
                var hi = new Date(8.64e15).toTemporalInstant();
                var desc = Object.getOwnPropertyDescriptor(Temporal.Instant.prototype, 'epochNanoseconds');
                return epoch.epochNanoseconds === 0n &&
                       after.epochNanoseconds === 123456789000000n &&
                       before.epochNanoseconds === -123456789000000n &&
                       lo.epochNanoseconds === -8640000000000000000000n &&
                       hi.epochNanoseconds === 8640000000000000000000n &&
                       epoch instanceof Temporal.Instant &&
                       Object.getPrototypeOf(epoch) === Temporal.Instant.prototype &&
                       typeof desc.get === 'function' &&
                       desc.get.name === 'get epochNanoseconds' &&
                       !('value' in desc) &&
                       Object.prototype.toString.call(epoch) === '[object Temporal.Instant]';
            } catch (e) { return false; }
        })()
    )JS"));

    // This-value errors: invalid date is a RangeError (NumberToBigInt);
    // anything without a [[DateValue]] — including Date.prototype itself —
    // and every non-object is a TypeError (RequireInternalSlot).
    assert(run(R"JS(
        (function () {
            function throws(ctor, fn) {
                try { fn(); return false; }
                catch (e) { return e instanceof ctor; }
            }
            var m = Date.prototype.toTemporalInstant;
            var args = (function () { return arguments; }());
            return throws(RangeError, function () { new Date(NaN).toTemporalInstant(); }) &&
                   throws(TypeError, function () { m.call({}); }) &&
                   throws(TypeError, function () { m.call([]); }) &&
                   throws(TypeError, function () { m.call(args); }) &&
                   throws(TypeError, function () { m.call(function () {}); }) &&
                   throws(TypeError, function () { m.call(Date.prototype); }) &&
                   throws(TypeError, function () { m.call(0); }) &&
                   throws(TypeError, function () { m.call(true); }) &&
                   throws(TypeError, function () { m.call(null); }) &&
                   throws(TypeError, function () { m.call(undefined); }) &&
                   throws(TypeError, function () { m.call(''); }) &&
                   throws(TypeError, function () { m.call(Symbol()); });
        })()
    )JS"));

    // Per realm: another realm's method returns that realm's
    // Temporal.Instant.prototype, even on this realm's Date — the
    // prototype is resolved from the callee's realm at call time, and
    // neither native captures it (finding 1633).
    assert(run(R"JS(
        (function () {
            try {
                var f = document.createElement('iframe');
                document.body.appendChild(f);
                var w = f.contentWindow;
                if (!w || w.Date === Date || !w.Temporal) return false;
                var viaOther = w.Date.prototype.toTemporalInstant.call(new Date(42));
                var ownOther = new w.Date(42).toTemporalInstant();
                var own = new Date(42).toTemporalInstant();
                return Object.getPrototypeOf(viaOther) === w.Temporal.Instant.prototype &&
                       Object.getPrototypeOf(ownOther) === w.Temporal.Instant.prototype &&
                       Object.getPrototypeOf(own) === Temporal.Instant.prototype &&
                       viaOther.epochNanoseconds === 42000000n &&
                       ownOther.epochNanoseconds === 42000000n;
            } catch (e) { return false; }
        })()
    )JS"));

    // The Instant constructor itself: BigInt in, range checked, `new`
    // required; the getter refuses unbranded receivers.
    assert(run(R"JS(
        (function () {
            function throws(ctor, fn) {
                try { fn(); return false; }
                catch (e) { return e instanceof ctor; }
            }
            var get = Object.getOwnPropertyDescriptor(Temporal.Instant.prototype, 'epochNanoseconds').get;
            var inst = Object.getOwnPropertyDescriptor(Temporal, 'Instant');
            return Object.getPrototypeOf(Temporal) === null &&
                   Object.prototype.toString.call(Temporal) === '[object Temporal]' &&
                   inst.writable === true && inst.enumerable === false && inst.configurable === true &&
                   new Temporal.Instant(5n).epochNanoseconds === 5n &&
                   new Temporal.Instant(-8640000000000000000000n).epochNanoseconds === -8640000000000000000000n &&
                   throws(TypeError, function () { Temporal.Instant(5n); }) &&
                   throws(TypeError, function () { new Temporal.Instant(5); }) &&
                   throws(TypeError, function () { new Temporal.Instant('5'); }) &&
                   throws(RangeError, function () { new Temporal.Instant(8640000000000000000001n); }) &&
                   throws(RangeError, function () { new Temporal.Instant(-8640000000000000000001n); }) &&
                   throws(TypeError, function () { get.call({}); }) &&
                   Temporal.Instant.prototype.constructor === Temporal.Instant;
        })()
    )JS"));
}
