// Phase 1274, finding 1274: the alternative text of `content` is written with a
// spaced slash (`"a" / "alt"`), and a declaration that is not a `content` value
// (`"a" b`, a bare `a`, a dangling `"a" /`) is dropped, in a style attribute,
// through the CSSOM setter and in a rule alike, so the value before it stays.
// Chromium 158 gives the same answers (docs/probe-1274/chrome.out). Open, and not
// asserted here: relative URLs, escaped or non-ASCII URLs, counter arguments,
// alternative text of an attr(), and the uppercase SVG names.
TEST(content_keeps_its_text_and_drops_what_is_not_content) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(R"HTML(<!doctype html><html><head><meta charset="utf-8"><title>x</title>
<style>
#r1::before { content: "a"/"alt" }
#r2::before { content: "a" b }
#r3::before { content: counter(x) / "alt" }
#r4::before { content: url(a/b) }
#r5::before { content: "a" open-quote }
#r6::before { content: "a" / }
</style></head><body title="T">
<div id=s1 style='content:"a"/"alt"'></div>
<div id=s2 style='content:"a" b'></div>
<div id=s3 style='content:a'></div>
<div id=s4 style='content:"q" "r"'></div>
<div id=s5 style='content:attr(title)'></div>
<div id=s6 style='content:counter(x)/"alt"'></div>
<div id=r1></div><div id=r2></div><div id=r3></div><div id=r4></div><div id=r5></div><div id=r6></div>
<div id=p></div>
</body></html>)HTML");
    js.notify_document_loaded();
    js.eval(R"JS(
        var failures = [];
        function eq(label, got, want) {
            if (String(got) !== String(want)) failures.push(label + ': ' + got + ' != ' + want);
        }
        function box(id) { return document.getElementById(id); }
        function before(id) { return getComputedStyle(box(id), '::before').content; }
        // Chromium 158 values (the probe of Phase 1274).
        eq('s1 decl', box('s1').style.content, '"a" / "alt"');
        eq('s1 computed', getComputedStyle(box('s1')).content, '"a" / "alt"');
        eq('s2 decl', box('s2').style.content, '');
        eq('s2 computed', getComputedStyle(box('s2')).content, 'normal');
        eq('s3 decl', box('s3').style.content, '');
        eq('s3 computed', getComputedStyle(box('s3')).content, 'normal');
        eq('s4 computed', getComputedStyle(box('s4')).content, '"qr"');
        eq('s5 decl', box('s5').style.content, 'attr(title)');
        eq('s6 computed', getComputedStyle(box('s6')).content, 'counter(x) / "alt"');
        eq('r1 before', before('r1'), '"a" / "alt"');
        eq('r2 before', before('r2'), 'none');
        eq('r3 before', before('r3'), 'counter(x) / "alt"');
        eq('r4 before', before('r4'), 'url("a/b")');
        eq('r5 before', before('r5'), '"a" open-quote');
        eq('r6 before', before('r6'), 'none');
        eq('rule 0', document.styleSheets[0].cssRules[0].cssText, '#r1::before { content: "a" / "alt"; }');
        eq('rule 1', document.styleSheets[0].cssRules[1].cssText, '#r2::before { }');
        // The setter: an invalid value leaves the one before it.
        var p = box('p');
        p.style.content = '"x"';
        p.style.content = '"a" b';
        eq('invalid keeps', p.style.content, '"x"');
        p.style.content = 'inherit';
        eq('inherit', p.style.content, 'inherit');
        p.style.content = 'none';
        eq('none', p.style.content, 'none');
        p.style.content = '"p"/"q"';
        eq('slash decl', p.style.content, '"p" / "q"');
        eq('slash computed', getComputedStyle(p).content, '"p" / "q"');
        p.style.content = '"a" /';
        eq('dangling keeps', p.style.content, '"p" / "q"');
        p.style.content = 'normal';
        eq('normal', p.style.content, 'normal');
    )JS");
    auto failures = js.eval("failures.join('; ')").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    if (!failures.empty()) std::abort();
}
