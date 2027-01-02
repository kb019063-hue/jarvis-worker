// Phase 1793, finding 1793: a `@keyframes` frame keeps the delimiters its declarations
// were written with.
//
// `parse_keyframe_blocks` counted a frame's `{`, `(` and `[` to find where the frame ends and
// then threw each one away, so `parse_declarations` read a text that was never the sheet's:
// `--x: url(a b)` came back `urlab`, `--x: {a; top: 7px}` came back `a` as two declarations,
// and `url("a(b")` looked like a string whose frame never closed — the frame after it went
// with it. CSS Syntax 3 §4.3.1 hands a `{`, a `(` and a `[` to whoever reads the tokens,
// §4.3.4 keeps them as text inside a string, and §4.3.3 makes a comment no delimiter at all.
// What those tokens then mean is the same question every other declaration list answers, which
// Phase 1752 settled at the attribute, the sheet and `setProperty`: a `<bad-url-token>`
// (§4.3.6, with §4.3.7's remnants) ends the declaration that holds it (§5.4.1), and a
// declaration left unterminated runs to the end of the input.
//
// Every expectation below is the answer jsdom 31.0.0 and Chromium 158.0.8127.0 agree on:
// `tools/computed/1793-keyframe-frame-delimiters-probe.py` asks 22 shapes at 18 doors — 396
// graded reads — and found 92 of them where both references agree and this engine differed
// (main `2ad04f9`); 0 are left after this row, with the same 75 the references split on. The
// row's other half is the same text read back at the door a page wrote it:
// `StyleState::store` re-parsed a rule's block at the sheet's level, where a `;` ends a
// declaration, so `setProperty('--x', '{a; top: 7px}')` left `{a` behind and the rule
// serialised `{a; }`. §5.4.2 counts the nest wherever a declaration list is consumed, and the
// block a page wrote is read as a block now.
//
// What stays a split, held to Chromium's answer and recorded: a `@keyframes` rule serialises
// its frames one per line, indented, where jsdom 31.0.0 writes the same rules unindented. That
// is the rule's own `cssText`, not this row's question; the frame block a swallowed frame
// leaves — `0% { }`, which all three agree on — is asserted below instead.

TEST(a_keyframes_frame_keeps_the_delimiters_it_was_written_with) {
    using namespace litebird;

    TestPage page;
    page.load("<!doctype html><html><head></head><body></body></html>");
    JsInterpreter& js = page.js;

    {
        // One `@keyframes` per shape, each frame written `<prop>:<value>; color: red` with a
        // second frame after it: a value that runs past its own end takes the colour and the
        // frame after it with it, which is how the reads below are graded. The whole answer is
        // one text, and it is the text this engine, jsdom 31.0.0 and Chromium 158.0.8127.0 give
        // alike.
        const std::string got = js.eval(R"JS(
(function () {
  function sheet(name, prop, value) {
    var s = document.createElement('style');
    s.textContent = '@keyframes k' + name + ' { 0% { ' + prop + ':' + value +
                    '; color: red } 50% { top: 3px } }';
    document.head.appendChild(s);
    return s.sheet.cssRules[0];
  }
  function probe(name, prop, value) {
    var q = sheet(name, prop, value), f = q.cssRules[0];
    return name +
      ' get=' + (f ? f.style.getPropertyValue(prop) : 'NOFRAME') +
      ' len=' + (f ? String(f.style.length) : '-') +
      ' text=' + (f ? f.style.cssText : '-') +
      ' frames=' + String(q.cssRules.length) +
      ' next=' + (q.cssRules[1] ? q.cssRules[1].style.top : 'NOFRAME') +
      ' color=' + (f ? f.style.getPropertyValue('color') : '-');
  }
  var shapes = [
    ['open', '--x', 'url(a'],
    ['paren', '--x', 'url(a(b'],
    ['paren-closed', '--x', 'url(a(b)'],
    ['brace', '--x', 'url(a{b)'],
    ['escape', '--x', 'url(a\\28 b)'],
    ['quoted', '--x', 'url("a(b")'],
    ['comment', '--x', 'url(a/*q*/b)'],
    ['block', '--x', '{a; top: 7px}'],
    ['bracket', '--x', '[a; b]'],
    ['var-eof', '--x', 'var(--y'],
    ['func-eof', '--x', 'rgb(1, 1'],
    ['semi', '--x', 'url(a; color: red'],
    ['mask', 'mask-image', 'url(a']
  ];
  var lines = [];
  for (var i = 0; i < shapes.length; i++) lines.push(probe(shapes[i][0], shapes[i][1], shapes[i][2]));
  return lines.join('\n');
})()
)JS")
                        .to_string();
        assert(got == "open get= len=0 text= frames=1 next=NOFRAME color=\n"
                      "paren get= len=0 text= frames=1 next=NOFRAME color=\n"
                      // A bad url token whose `)` is still to come: the declaration is none,
                      // the remnant ends at that `)`, and the `color: red` after it stands.
                      "paren-closed get= len=1 text=color: red; frames=2 next=3px color=red\n"
                      // An unterminated url holds a `}` as text of its own (§4.3.6 read §4.3.7):
                      // it is a bad url token, the declaration is none, and the frame keeps the
                      // declaration after it — `url(a{b)` is a url, so the value reads back.
                      "brace get=url(a{b) len=2 text=--x: url(a{b); color: red; frames=2 "
                      "next=3px color=red\n"
                      // What stays a value: an escape is one character of the token it stands in
                      // (§4.3.8), a quoted url keeps what its quotes hold, a comment is no
                      // delimiter, and a `{` or `[` is a token of a custom property's value even
                      // when it holds the `;` that would otherwise end it.
                      "escape get=url(a\\28 b) len=2 text=--x: url(a\\28 b); color: red; "
                      "frames=2 next=3px color=red\n"
                      "quoted get=url(\"a(b\") len=2 text=--x: url(\"a(b\"); color: red; "
                      "frames=2 next=3px color=red\n"
                      "comment get=url(a/*q*/b) len=2 text=--x: url(a/*q*/b); color: red; "
                      "frames=2 next=3px color=red\n"
                      "block get={a; top: 7px} len=2 text=--x: {a; top: 7px}; color: red; "
                      "frames=2 next=3px color=red\n"
                      "bracket get=[a; b] len=2 text=--x: [a; b]; color: red; "
                      "frames=2 next=3px color=red\n"
                      // And what is not a declaration at all: an unterminated `var(`/`rgb(`, a
                      // url whose `;` is swallowed by the token, a `mask-image` that ends the
                      // input — each runs to the end of the block and takes the frame's two
                      // declarations and the frame after it with it.
                      "var-eof get= len=0 text= frames=1 next=NOFRAME color=\n"
                      "func-eof get= len=0 text= frames=1 next=NOFRAME color=\n"
                      "semi get= len=0 text= frames=1 next=NOFRAME color=\n"
                      "mask get= len=0 text= frames=1 next=NOFRAME color=");
    }

    {
        // The same reads through the doors the object model gives a frame besides the sheet's
        // text: the frame inside an `@media` rule, the frame's own `CSSStyleDeclaration`
        // written with `setProperty`, a style rule's own, and `appendRule`. All five are the
        // answer all three engines give.
        const std::string got = js.eval(R"JS(
(function () {
  var out = [];
  var s1 = document.createElement('style');
  s1.textContent = '@media all { @keyframes mm { 0% { --x: url(a\\28 b); color: red } } }';
  document.head.appendChild(s1);
  var mf = s1.sheet.cssRules[0].cssRules[0].cssRules[0];
  out.push('media get=' + mf.style.getPropertyValue('--x') +
           ' color=' + mf.style.getPropertyValue('color'));
  var s2 = document.createElement('style');
  s2.textContent = '@keyframes wr { 0% { --k: 1px } }';
  document.head.appendChild(s2);
  var f = s2.sheet.cssRules[0].cssRules[0];
  f.style.setProperty('--x', '{a; top: 7px}');
  out.push('write get=' + f.style.getPropertyValue('--x') + ' len=' + String(f.style.length) +
           ' text=' + f.cssText);
  var s3 = document.createElement('style');
  s3.textContent = '#w9 { --k: 1px }';
  document.head.appendChild(s3);
  var r = s3.sheet.cssRules[0];
  r.style.setProperty('--y', '[a; b]');
  out.push('rulewrite get=' + r.style.getPropertyValue('--y') + ' text=' + r.cssText);
  var s4 = document.createElement('style');
  s4.textContent = '@keyframes ap { 0% { } }';
  document.head.appendChild(s4);
  var q = s4.sheet.cssRules[0];
  q.appendRule('40% { --x: url(a/*q*/b); color: red }');
  var last = q.cssRules[q.cssRules.length - 1];
  out.push('append frames=' + String(q.cssRules.length) +
           ' get=' + last.style.getPropertyValue('--x') +
           ' color=' + last.style.getPropertyValue('color'));
  var s5 = document.createElement('style');
  s5.textContent = '@keyframes sh { 0% { --x: url(a } }';
  document.head.appendChild(s5);
  out.push('sheet ' + s5.sheet.cssRules[0].cssRules[0].cssText);
  return out.join('\n');
})()
)JS")
                        .to_string();
        assert(got == "media get=url(a\\28 b) color=red\n"
                      // A block written over a frame's own door is kept and serialised whole —
                      // this is the read that was `{a` and `0% { --k: 1px; --x: {a; }`.
                      "write get={a; top: 7px} len=2 text=0% { --k: 1px; --x: {a; top: 7px}; }\n"
                      "rulewrite get=[a; b] text=#w9 { --k: 1px; --y: [a; b]; }\n"
                      "append frames=2 get=url(a/*q*/b) color=red\n"
                      "sheet 0% { }");
    }
}
