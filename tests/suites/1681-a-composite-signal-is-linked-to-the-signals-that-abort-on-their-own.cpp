// Phase 1681, finding 1681: `AbortSignal.any()` links a composite to the
// signals that abort on their own, never to another composite, and `signal_abort`
// marks the whole dependent closure before any of them fires its `abort` event —
// the origin first, then its dependents in the order they were made.
//
// The 24 lines below are Chromium 158's, line for line: the same script printed
// them through `tools/watch/chrome.sh` and through `build/litebird`, and the two
// outputs were identical before this suite was written. They are the five-signal
// order WPT's `Abort events for AbortSignal.any() signals fire in the right order`
// asks for (`01234`, where the engine answered `41230`), a chain of composites, the
// reason a composite gives back (the origin's own object), an already aborted
// member, `any([])`, the marks a listener sees, a second abort, two composites in
// one list, and `sequence<AbortSignal>`'s own sentences.

TEST(a_composite_signal_is_linked_to_the_signals_that_abort_on_their_own) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load(R"HTML(<!DOCTYPE html><html><body><p>x</p></body></html>)HTML");
    page.js.eval("window.__r = { lines: [] };");
    page.js.eval(R"JS(
function OUT(s) { window.__r.lines.push(s); }
function attempt(f) { try { f(); return 'no throw'; } catch (e) { return e.name + ': ' + e.message; } }
(function () {
  var c = new AbortController(), s = [];
  s.push(c.signal);
  s.push(AbortSignal.any([c.signal]));
  s.push(AbortSignal.any([c.signal]));
  s.push(AbortSignal.any([s[0]]));
  s.push(AbortSignal.any([s[1]]));
  var r = '';
  for (var i = 0; i < s.length; i++) (function (i) { s[i].addEventListener('abort', function () { r += i; }); })(i);
  c.abort();
  OUT('order of five => ' + r);
})();
(function () {
  var c = new AbortController();
  var one = AbortSignal.any([c.signal]);
  var two = AbortSignal.any([one]);
  var r = '';
  c.signal.addEventListener('abort', function () { r += 'a'; });
  one.addEventListener('abort', function () { r += 'b'; });
  two.addEventListener('abort', function () { r += 'c'; });
  c.abort();
  OUT('order of a chain => ' + r);
})();
(function () {
  var c = new AbortController();
  var comp = AbortSignal.any([c.signal]);
  c.abort();
  OUT('reason is the origin -> ' + (comp.reason === c.signal.reason) + ' ' + comp.reason.name);
  OUT('throwIfAborted -> ' + attempt(function () { comp.throwIfAborted(); }));
})();
(function () {
  var c = new AbortController(), comp = AbortSignal.any([c.signal]);
  c.abort('mine');
  OUT('a string reason -> ' + comp.reason);
})();
(function () {
  var c = new AbortController();
  c.abort('early');
  var comp = AbortSignal.any([c.signal]);
  OUT('a member already aborted -> ' + comp.aborted + ' ' + comp.reason + ' ' + (comp.reason === c.signal.reason));
  var fired = false;
  comp.addEventListener('abort', function () { fired = true; });
  OUT('its listener never fires -> ' + !fired);
})();
(function () {
  var comp = AbortSignal.any([]);
  OUT('any of nothing -> ' + comp.aborted + ' ' + comp.reason);
})();
(function () {
  var c = new AbortController();
  var s1 = AbortSignal.any([c.signal]);
  var s2 = AbortSignal.any([c.signal]);
  var seen = '';
  c.signal.addEventListener('abort', function () {
    seen += 's1=' + s1.aborted + ' s2=' + s2.aborted;
    var late = AbortSignal.any([s2]);
    seen += ' late=' + late.aborted;
  });
  c.abort();
  OUT('marked before events fire -> ' + seen);
})();
(function () {
  var c = new AbortController(), comp = AbortSignal.any([c.signal]), n = 0;
  comp.addEventListener('abort', function () { n++; });
  c.abort(); c.abort();
  OUT('abort twice -> ' + n);
})();
(function () {
  var a = new AbortController(), b = new AbortController();
  var comp = AbortSignal.any([AbortSignal.any([a.signal]), AbortSignal.any([b.signal])]);
  var r = '';
  b.signal.addEventListener('abort', function () { r += 'b'; });
  comp.addEventListener('abort', function () { r += 'c'; });
  b.abort();
  OUT('two composites -> ' + r + ' ' + (comp.reason === b.signal.reason));
})();
(function () {
  OUT('any([1]) -> ' + attempt(function () { AbortSignal.any([1]); }));
  OUT('any([a signal, 7]) -> ' + attempt(function () { AbortSignal.any([new AbortController().signal, 7]); }));
  OUT('any(undefined) -> ' + attempt(function () { AbortSignal.any(undefined); }));
  OUT('any(null) -> ' + attempt(function () { AbortSignal.any(null); }));
  OUT('any(5) -> ' + attempt(function () { AbortSignal.any(5); }));
  OUT('any("ab") -> ' + attempt(function () { AbortSignal.any("ab"); }));
  OUT('any(true) -> ' + attempt(function () { AbortSignal.any(true); }));
  OUT('any(Symbol()) -> ' + attempt(function () { AbortSignal.any(Symbol("s")); }));
  OUT('any({}) -> ' + attempt(function () { AbortSignal.any({}); }));
  OUT('any() -> ' + attempt(function () { AbortSignal.any(); }));
  OUT('any(a Set) -> ' + (function () { var x = AbortSignal.any(new Set([new AbortController().signal])); return (x instanceof AbortSignal) + ' ' + x.aborted; })());
  OUT('any(a generator) -> ' + (function () { var x = AbortSignal.any((function* () { yield new AbortController().signal; })()); return (x instanceof AbortSignal) + ' ' + x.aborted; })());
  OUT('any(an iterator that throws) -> ' + attempt(function () {
    AbortSignal.any({ [Symbol.iterator]: function () { return { next: function () { throw new Error('boom'); } }; } });
  }));
})();
)JS");
    const std::string expected =
        "order of five => 01234\n"
        "order of a chain => abc\n"
        "reason is the origin -> true AbortError\n"
        "throwIfAborted -> AbortError: signal is aborted without reason\n"
        "a string reason -> mine\n"
        "a member already aborted -> true early true\n"
        "its listener never fires -> true\n"
        "any of nothing -> false undefined\n"
        "marked before events fire -> s1=true s2=true late=true\n"
        "abort twice -> 1\n"
        "two composites -> bc true\n"
        "any([1]) -> TypeError: Failed to execute 'any' on 'AbortSignal': Failed to convert value to 'AbortSignal'.\n"
        "any([a signal, 7]) -> TypeError: Failed to execute 'any' on 'AbortSignal': Failed to convert value to 'AbortSignal'.\n"
        "any(undefined) -> TypeError: Failed to execute 'any' on 'AbortSignal': The provided value cannot be converted to a sequence.\n"
        "any(null) -> TypeError: Failed to execute 'any' on 'AbortSignal': The provided value cannot be converted to a sequence.\n"
        "any(5) -> TypeError: Failed to execute 'any' on 'AbortSignal': The provided value cannot be converted to a sequence.\n"
        "any(\"ab\") -> TypeError: Failed to execute 'any' on 'AbortSignal': The provided value cannot be converted to a sequence.\n"
        "any(true) -> TypeError: Failed to execute 'any' on 'AbortSignal': The provided value cannot be converted to a sequence.\n"
        "any(Symbol()) -> TypeError: Failed to execute 'any' on 'AbortSignal': The provided value cannot be converted to a sequence.\n"
        "any({}) -> TypeError: Failed to execute 'any' on 'AbortSignal': The object must have a callable @@iterator property.\n"
        "any() -> TypeError: Failed to execute 'any' on 'AbortSignal': 1 argument required, but only 0 present.\n"
        "any(a Set) -> true false\n"
        "any(a generator) -> true false\n"
        "any(an iterator that throws) -> Error: boom";
    assert(page.js.eval("window.__r.lines.join(String.fromCharCode(10))").to_string() == expected);
}
