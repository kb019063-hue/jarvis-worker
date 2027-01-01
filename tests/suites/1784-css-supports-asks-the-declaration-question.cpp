// Phase 1784, finding 1784: `CSS.supports` asks the declaration question.
//
// Task 1752's wide door instrument
// (`tools/computed/1752-bad-url-token-wide-doors-probe.py`) measured twenty
// reads where jsdom 31.0.0 and Chromium 158 agree and this engine differs.
// Seven were at one door, `CSS.supports(P, W)`: the `@supports` **rule** door
// asks `css_holds_bad_url_token` in `CssParser::parse_declaration` (that is
// Phase 1752's fix) and lets the syntax recover an unclosed call at EOF, but
// the **function** door answers from `declaration_is_accepted`, the style
// layer's validator, which did neither:
//
//   written                                ours   both references
//   CSS.supports('mask-image','url(a(b))')  true   false
//   CSS.supports('background-image', ...)   true   false
//   CSS.supports('list-style-image', ...)   true   false
//   CSS.supports('mask-image','image-set(url(a.png) 1x') false  true
//   CSS.supports('mask-image','url(a')      false  true
//   CSS.supports('margin-top','var(--y')    false  true
//   CSS.supports('margin-top','calc(var(--y') false true
//
// CSS Syntax 3 §4.3.6 makes the first three a bad url token, and §5.4.1 gives
// no `<declaration-value>` to a declaration holding one; §4.3.7 consumes an
// unclosed `(` as a function token whose block EOF closes, and §4.3.6 does the
// same for an unterminated `url(`. The validator now asks the bad-url question
// and appends the `)` frames EOF supplies before asking the grammars, so the
// two doors answer from one declaration. A value whose `[`/`{`/quote does not
// close, or which has a closer that closes nothing, is still refused:
// `width: calc(1px + )` is false in both.
//
// Asking the bad-url question exposed a second half of the same door: the
// one-argument condition's `supports_clean_condition` turned a comment inside
// an unquoted url into a space, which made `url(a/*q*/b)` read as the bad
// `url(a b)` to any validator. It now copies an unquoted url token whole, as
// `strip_css_comments` does for the two-argument door, and so hands the
// validator the declaration the syntax made. Four of the 28 condition cases
// below differed from Chromium on `main` for that reason (suite 1204 pins one
// of them); with the phase all 28 agree. `supports_raw_balanced` is untouched:
// an unclosed call in a condition is still another door.
//
// The first 34 cases are all 25 shapes of the wide instrument's `supports`
// door (custom properties included, where `supports_declaration` answers
// before the validator) plus nine controls, and the second 28 are condition
// shapes around comments, escapes, booleans and bad urls. Every expected
// answer is a line of Chromium 158.0.0's own output, read on 31 December 2026
// through `tools/watch/chrome.sh` before the change was made; the same pages
// and scripts were run by `build/litebird --run-script` on `main` and on this
// phase's tree. Each script prints the index and text of every case whose
// answer differs, so a failure names its row. On `main` seven rows of the
// first differ and four of the second; here they answer `ok 34` and `ok 28`.
// The wide probe went from 20 to 13 DIFF BOTH reads with no new disagreement
// and no changed SPLIT: only these seven moved.
//
// `CSS.supports('color','red !important')` is false in Chromium and true here;
// that is the two-argument form's priority handling, not this row, and is not
// among the cases. The one-argument condition form with an unclosed call is
// likewise another door (`supports_raw_balanced` rejects it before the
// validator is reached), and is left open in the task file.
TEST(css_supports_asks_the_declaration_question) {
    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    const std::string script = R"JS((function () {
  var cases = [
    ['--x', 'url(a(b))', 'false'],
    ['--x', 'url(a b)', 'false'],
    ['--x', 'url(a b', 'false'],
    ['--x', 'url(a(b', 'false'],
    ['--x', 'url(a', 'true'],
    ['--x', 'url("a.png', 'true'],
    ['--x', 'url(a\\28 b)', 'true'],
    ['--x', 'url("a(b")', 'true'],
    ['--x', 'func(url(a(b)))', 'false'],
    ['--x', 'var(--nope, url(a(b)))', 'false'],
    ['--x', 'var(--y', 'true'],
    ['--x', 'calc(var(--y', 'true'],
    ['--x', '"a(b', 'true'],
    ['--x', 'rgb(1, 1', 'true'],
    ['--x', 'url(image-set(a))', 'false'],
    ['--x', 'url(data:x(y)z)', 'false'],
    ['--x', 'url( var(--y) )', 'false'],
    ['mask-image', 'url(a(b))', 'false'],
    ['mask-image', 'url(a', 'true'],
    ['mask-image', 'image-set(url(a.png) 1x', 'true'],
    ['background-image', 'url(a(b))', 'false'],
    ['list-style-image', 'url(a(b))', 'false'],
    ['color', 'rgb(1, 1', 'false'],
    ['margin-top', 'var(--y', 'true'],
    ['margin-top', 'calc(var(--y', 'true'],
    ['color', 'red', 'true'],
    ['display', 'grid', 'true'],
    ['width', 'calc(1px + )', 'false'],
    ['width', 'calc(1px + 2px', 'true'],
    ['width', 'url(20px)', 'false'],
    ['color', 'rgb(1, 1', 'false'],
    ['bogus', '1', 'false'],
    ['width', 'var(--y', 'true'],
    ['--x', '', 'false']
  ];
  var out = [];
  for (var i = 0; i < cases.length; i++) {
    var got = String(CSS.supports(cases[i][0], cases[i][1]));
    if (got !== cases[i][2]) out.push(i + ':' + cases[i][0] + ':' + cases[i][1] + '=' + got);
  }
  return out.join('\n') || 'ok ' + cases.length;
})()
)JS";

    const std::string got = page.js.eval(script).to_string();
    assert(got == "ok 34");

    const std::string conditions = R"JS((function () {
  var cases = [
    ['(display: var(--x, url(a/*q*/b)))', 'true'],
    ['(display: url(a/*q*/b))', 'false'],
    ['(color: url(a/*q*/b) var(--x))', 'true'],
    ['(display: var(--x, url(a(b))))', 'false'],
    ['(display: url(a(b)))', 'false'],
    ['(display: url(a\\28 b))', 'false'],
    ['(display: var(--x, url(a\\28 b)))', 'true'],
    ['(color: red) and /* [ */ (display: block)', 'true'],
    ['(display: url("a(b"))', 'false'],
    ['(display: url(/*x*/a))', 'false'],
    ['(display: url(a/*q*/b)) and (color: red)', 'false'],
    ['(display: url(a/*q*/b)) or (bogus: 1)', 'false'],
    ['not (display: url(a/*q*/b))', 'true'],
    ['(display: url(a b))', 'false'],
    ['(display: var(--x, url(a b)))', 'false'],
    ['(display: url( a ) var(--c))', 'true'],
    ['(display: url(a.png)', 'false'],
    ['(display: url(a\\6f ne))', 'false'],
    ['(display: url(a/*q*/b) !important)', 'false'],
    ['(display: \\75rl(a/*q*/b))', 'false'],
    ['(display: -url(a/*q*/b))', 'false'],
    ['(display: @url(a/*q*/b))', 'false'],
    ['(display: #url(a/*q*/b))', 'false'],
    ['(display: url(a/*(q*/b))', 'false'],
    ['(display: var(--x, url(a/*q*/b))) and (color: red)', 'true'],
    ['(display: block) and (color: url(a/*q*/b))', 'false'],
    ['selector(:is(div, span))', 'true'],
    ['(color: red) and (width: 1px)', 'true']
  ];
  var out = [];
  for (var i = 0; i < cases.length; i++) {
    var got = String(CSS.supports(cases[i][0]));
    if (got !== cases[i][1]) out.push(i + ':' + cases[i][0] + '=' + got);
  }
  return out.join('\n') || 'ok ' + cases.length;
})()
)JS";
    const std::string condition_got = page.js.eval(conditions).to_string();
    assert(condition_got == "ok 28");
}
