// Phase 1138, finding 1138: the hand-over a suspendable frame makes with its
// resumer, held to the answers it must not change.
//
// A frame runs on a thread of its own, so that it has a native stack to park
// at a `yield`; every value is a hand-over from that thread to the one that
// resumed it and back. Since this phase both sides spin before they park, and
// only when the peer is on another core — so the states the handshake turns on
// (`waiting`, `finished`) are read without the mutex through `std::atomic`, and
// a wake can be skipped when the peer says it is spinning. What could go wrong
// is not a wrong number but a hand-over that never completes, or one that
// completes in an order the standard does not allow.
//
// The thirteen lines are Node v22.22.3's line for line, and the ten the
// browser can answer are Chromium 158's too: the same program printed them
// through `node`, through `tools/watch/chrome.sh` and through `build/litebird`,
// and the three outputs were identical before this suite was written. (The
// browser lane's door, `tools/selectors/select_ask.cjs`, answers synchronously,
// so the three promise lines are Node's alone.) They hold `next()` with values
// sent in, `for…of` over twenty thousand values, a `break` that must run the
// `finally`, `throw` into a suspension, `return()`, `yield*` three levels deep
// with a value handed back up, a hundred generators parked inside one another,
// two generators interleaved step by step, an exception raised after a resume,
// the object's tag, and two thousand hand-overs in one page.
TEST(a_generators_value_is_a_hand_over_that_does_not_sleep) {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"html(<!DOCTYPE html><html><body>
        <script>
        window.__r = { lines: [] };
        function L(s) { window.__r.lines.push(s); }
function* adder(n) { var acc = 0; for (var i = 0; i < n; i++) { var got = yield acc; acc += (got === undefined ? 1 : got); } return acc; }
var it = adder(5);
L('steps ' + JSON.stringify([it.next(), it.next(10), it.next(), it.next(3), it.next(), it.next()]));
// 2. for-of over a long generator: the sum, and where it ends
function* nat(n) { for (var i = 0; i < n; i++) yield i; }
var s = 0, last = -1;
for (var v of nat(20000)) { s += v; last = v; }
L('sum ' + s + ' last ' + last);
// 3. break out of a for-of: the finally runs, in order
var log = [];
function* guard() { try { log.push('a'); yield 1; log.push('b'); yield 2; log.push('c'); } finally { log.push('finally'); } }
for (var x of guard()) { log.push('got ' + x); break; }
L('close ' + log.join(','));
// 4. throw into a suspended generator
function* catcher() { try { yield 1; } catch (e) { yield 'caught ' + e; } return 'end'; }
var c2 = catcher(); c2.next(); L('throw ' + JSON.stringify(c2.throw('boom')) + ' ' + JSON.stringify(c2.next()));
// 5. return() at a suspension
function* ret() { yield 1; yield 2; }
var r = ret(); r.next(); L('return ' + JSON.stringify(r.return('R')) + ' ' + JSON.stringify(r.next()));
// 6. yield* through three levels, and a value handed back up
function* inner() { var got = yield 'i'; return 'inner:' + got; }
function* mid() { var v = yield* inner(); yield 'mid:' + v; return 'mid done'; }
function* outer() { var v = yield* mid(); yield 'outer:' + v; return 'done'; }
var o = outer(), seen = [], step;
while (!(step = o.next(seen.length)).done) seen.push(step.value);
L('delegate ' + seen.join('|') + ' => ' + step.value);
// 7. a generator parked inside a generator, a hundred deep
function* chain(n) { if (n === 0) { yield 0; return; } yield* chain(n - 1); yield n; }
var deep = [], dd = chain(100), st;
while (!(st = dd.next()).done) deep.push(st.value);
L('deep ' + deep.length + ' ' + deep[deep.length - 1]);
// 8. two generators interleaved step by step
function* one() { yield 'a1'; yield 'a2'; yield 'a3'; }
function* two() { yield 'b1'; yield 'b2'; yield 'b3'; }
var g1 = one(), g2 = two(), mix = [], m;
for (var k = 0; k < 3; k++) mix.push(g1.next().value, g2.next().value);
L('interleaved ' + mix.join(','));
// 9. async: an await chain, in order, with a microtask between
var order = [];
async function av() { for (var i = 0; i < 5; i++) { order.push('before ' + i); await null; order.push('after ' + i); } return 'av'; }
av().then(function (v) { order.push('then ' + v); L('async ' + order.join(',')); });
order.push('sync');
// 10. an async generator consumed by for-await, which is a different order
var ag = [];
async function* agen() { for (var i = 0; i < 4; i++) { ag.push('y' + i); yield i; } }
(async function () { var acc = 0; for await (var x of agen()) { acc += x; ag.push('g' + x); } L('agen ' + ag.join(',') + ' acc ' + acc); })();
// 11. a promise chain of 500 awaits, resolving to the right number
async function sum500() { var t = 0; for (var i = 0; i < 500; i++) t += await Promise.resolve(i); return t; }
sum500().then(function (t) { L('await500 ' + t); });
// 12. a generator that throws after resuming from a yield
function* thrower() { yield 1; throw new Error('bang'); }
var th = thrower(); th.next();
try { th.next(); } catch (e) { L('threw ' + e.message); }
// 13. the object tag and the prototypes
L('tags ' + Object.prototype.toString.call(nat(1)) + ' ' + (nat(1) instanceof Object) + ' ' + typeof nat(1)[Symbol.iterator]);
        </script>
        </body></html>)html");
    js.notify_document_loaded();
    // The three promise lines are reactions still on the queue when the page's
    // own script has run.
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(5));

    assert(js.eval("window.__r.lines.join('\\n')").to_string() ==
           "steps [{\"value\":0,\"done\":false},{\"value\":10,\"done\":false},{\"value\":11,\"done\":false},{\"value\":14,\"done\":false},{\"value\":15,\"done\":false},{\"value\":16,\"done\":true}]\nsum 199990000 last 19999\nclose a,got 1,finally\nthrow {\"value\":\"caught boom\",\"done\":false} {\"value\":\"end\",\"done\":true}\nreturn {\"value\":\"R\",\"done\":true} {\"done\":true}\ndelegate i|mid:inner:1|outer:mid done => done\ndeep 101 100\ninterleaved a1,b1,a2,b2,a3,b3\nthrew bang\ntags [object Generator] true function\nasync before 0,sync,after 0,before 1,after 1,before 2,after 2,before 3,after 3,before 4,after 4,then av\nagen y0,g0,y1,g1,y2,g2,y3,g3 acc 6\nawait500 124750");
}
