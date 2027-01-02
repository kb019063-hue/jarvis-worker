// Phase 1805, finding 1805: an unclosed `var(` at EOF is a declaration.
//
// Task 1752's wide door instrument
// (`tools/computed/1752-bad-url-token-wide-doors-probe.py`) measured 20 reads
// where jsdom 31.0.0 and Chromium 158 agree and this engine differs. Phase
// 1784 took the seven `CSS.supports()` reads and #1793 the eight `@keyframes`
// reads; the last five are the EOF family the task file names: "the place that
// knows the shape is #997's EOF recovery (`eof_length_math_property` and
// `unclosed_calc_source`), which covers `calc(` and the math functions and no
// call of any other name". They are `var-eof:cx`, `mt-var-eof:len`,
// `mt-var-eof:cx`, `mt-calc-eof:len` and `mt-calc-eof:cx`.
//
// CSS Syntax 3 §4.3.7 consumes a function token's block at EOF and closes it:
// `var(--y` is the token `var(--y)` to the grammar and to the substitution,
// and `calc(var(--y` is `calc(var(--y))`. The store keeps the text that was
// written, as Chromium 158's CSSOM does (`var(--y`, `calc(var(--y`), while
// jsdom 31.0.0 writes `var(--y)` and `calc(var(--y))` — the split the task
// file records. `close_eof_parens` and `eof_var_recovery` in
// `src/js/DomStyleBindings.cpp` append the `)` frames of a value that holds a
// `var(` to the grammar (`normalize_value` at a declaration's EOF) and to
// `substitute_vars`; `out` is still the authored text, and no reader of the
// store is changed. A bare unclosed `calc(` stays Phase 997's recovery, and
// an unclosed `rgb(`, a string, a bad url token, a `var()` with no name and
// a `var()` whose fallback holds a `;` are all still refused.
//
// The 37 cases below are the attribute, length, cssText, computed,
// `setProperty`, fallback, closed-`var()` and control shapes around those
// three EOF values. Every expected answer is a line of Chromium 158.0.0's own
// output, read on 1 January 2027 through `tools/watch/chrome.sh` before the
// change was made; the same page and script ran by `build/litebird
// --run-script` on `main` and on this phase's tree. The script prints the
// label and the answer of every case that differs, so a failure names its
// row. On `main` 14 rows differ; here it answers `ok 37`. The wide probe went
// from 13 to 8 DIFF BOTH reads with no new disagreement and the same 57
// splits: only those five moved. The row's own 346-read instrument went from
// 2 to 0, mending `case-0028 :: u1752:unclosed-mt:cx` and `:len`.
//
// Where jsdom and Chromium split, this suite holds Chromium's answer at the
// doors the engine follows it (`var-eof:attr`, the three `echo` rows and the
// `setProperty` rows). The one split whose other side this phase holds is
// `calc-eof:cx`: `--x: calc(var(--y` computes `calc(5px)` here and in jsdom,
// `calc(5px` in Chromium; it is deliberately not a case below.
TEST(an_unclosed_var_at_eof_is_a_declaration) {
    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    const std::string script = R"JS((function () {
  var out = [];
  function ck(label, got, expected) { if (String(got) !== expected) out.push(label + '=' + String(got)); }
  function el(style) { var d = document.createElement('div'); d.setAttribute('style', style); document.body.appendChild(d); return d; }
  function cx(e, p) { return getComputedStyle(e).getPropertyValue(p); }
  var a = el('--y:5px;--z:7px;--x:var(--y');
  ck('var-attr', a.style.getPropertyValue('--x'), 'var(--y');
  ck('var-len', a.style.length, '3');
  ck('var-cx', cx(a, '--x'), '5px');
  ck('var-echo', a.style.cssText, '--y: 5px; --z: 7px; --x: var(--y;');
  var b = el('--y:5px;--z:7px;margin-top:var(--y');
  ck('mt-attr', b.style.getPropertyValue('margin-top'), 'var(--y');
  ck('mt-len', b.style.length, '3');
  ck('mt-cx', cx(b, 'margin-top'), '5px');
  ck('mt-echo', b.style.cssText, '--y: 5px; --z: 7px; margin-top: var(--y;');
  var c = el('--y:5px;--z:7px;margin-top:calc(var(--y');
  ck('mtcalc-attr', c.style.getPropertyValue('margin-top'), 'calc(var(--y');
  ck('mtcalc-len', c.style.length, '3');
  ck('mtcalc-cx', cx(c, 'margin-top'), '5px');
  ck('mtcalc-echo', c.style.cssText, '--y: 5px; --z: 7px; margin-top: calc(var(--y;');
  var d = el('--y:5px;--x:calc(var(--y');
  ck('calceof-attr', d.style.getPropertyValue('--x'), 'calc(var(--y');
  var s = document.createElement('div'); document.body.appendChild(s);
  s.style.setProperty('margin-top', 'var(--y');
  ck('set-len', s.style.length, '1'); ck('set-attr', s.style.getPropertyValue('margin-top'), 'var(--y');
  var s2 = document.createElement('div'); document.body.appendChild(s2);
  s2.style.setProperty('margin-top', 'calc(var(--y');
  ck('set2-len', s2.style.length, '1'); ck('set2-attr', s2.style.getPropertyValue('margin-top'), 'calc(var(--y');
  var e = el('--y:5px;--x:var(--y)'); ck('closed-cx', cx(e, '--x'), '5px'); ck('closed-attr', e.style.getPropertyValue('--x'), 'var(--y)');
  var f = el('--y:5px;margin-top:var(--y)'); ck('closedmt-cx', cx(f, 'margin-top'), '5px'); ck('closedmt-len', f.style.length, '2');
  var g = el('--y:5px;margin-top:calc(var(--y))'); ck('closedcalc-cx', cx(g, 'margin-top'), '5px'); ck('closedcalc-len', g.style.length, '2');
  var h = el('--y:5px;margin-top:calc(var(--y) + 1px)'); ck('closedplus-cx', cx(h, 'margin-top'), '6px');
  var i = el('margin-top:var(--nope, 2px)'); ck('fallback-cx', cx(i, 'margin-top'), '2px');
  var j = el('--x:rgb(1, 1'); ck('rgb-attr', j.style.getPropertyValue('--x'), 'rgb(1, 1'); ck('rgb-cx', cx(j, '--x'), 'rgb(1, 1');
  var k = el('--y:5px;--x:var(--y, 2px'); ck('fbeof-attr', k.style.getPropertyValue('--x'), 'var(--y, 2px'); ck('fbeof-cx', cx(k, '--x'), '5px');
  var l = el('margin-top:calc(1px + 2px'); ck('calcmath-len', l.style.length, '1'); ck('calcmath-cx', cx(l, 'margin-top'), '3px');
  var m = el('--y:5px;--x:var(--y, 1px; 2px)'); ck('badfb-len', m.style.length, '1'); ck('badfb-cx', cx(m, '--x'), '');
  var n = el('--y:5px;--x:var()'); ck('emptyvar-len', n.style.length, '1');
  var o = el('--y:5px;--x:url(a(b))'); ck('badurl-len', o.style.length, '1');
  var p = el('--y:5px;--x:"var(--y'); ck('string-cx', cx(p, '--x'), '"var(--y');
  var q = el('--y:5px;margin-top:var(--y) var(--z)'); ck('twovar-cx', cx(q, 'margin-top'), '0px');
  return out.join('\n') || 'ok 37';
})()

)JS";
    const std::string got = page.js.eval(script).to_string();
    assert(got == "ok 37");
}
