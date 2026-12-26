// Phase 1446: bidi resolution belongs to a paragraph, not to each physical
// line. A soft wrap keeps the paragraph's neutral and embedding context; a
// `<br>` is a forced bidi paragraph break and closes/reopens the CSS-injected
// inline controls. The checks below use fixed-size inline-block markers and
// element rectangles, not Range/caret geometry.
TEST(wrapped_bidi_lines_share_context_but_forced_breaks_do_not) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    page.load(R"HTML(<!doctype html><html><head><meta charset="utf-8"><style>
html,body{margin:0;font:20px/24px monospace}
p{margin:0;white-space:normal}
.m{display:inline-block;width:10px;height:10px;vertical-align:top;background:#f00}
</style></head><body>
<p id="soft" dir="rtl" style="width:60px">aa bb cc dd ee <span id="soft-m" class="m"></span> ff</p>
<p id="nested" dir="rtl" style="width:120px">aa <span dir="rtl">אבג <span dir="ltr">xy</span> <span id="nested-hebrew">דהו</span></span><span id="nested-m" class="m"></span><span id="nested-zz"> zz</span></p>
<p id="forced" dir="rtl" style="width:120px">aa <span dir="rtl">אבג<br><span id="forced-hebrew">דהו</span></span><span id="forced-m" class="m"></span><span id="forced-zz"> zz</span></p>
</body></html>)HTML");

    // Chromium 158 gives the same three orderings. In particular, resolving
    // the nested paragraph one line at a time puts `zz` before the marker;
    // resolving across the explicit `<br>` puts it after the marker. Both are
    // wrong in opposite ways, so the two assertions guard different paths.
    const std::string checks = page.js.eval(R"JS(
        (function () {
            function r(id) { return document.getElementById(id).getBoundingClientRect(); }
            var soft = r('soft'), softMarker = r('soft-m');
            var nestedHebrew = r('nested-hebrew'), nestedMarker = r('nested-m'), nestedZz = r('nested-zz');
            var forcedHebrew = r('forced-hebrew'), forcedMarker = r('forced-m'), forcedZz = r('forced-zz');
            return [
                Math.abs(softMarker.right - soft.right) < 0.1,
                nestedHebrew.left < nestedMarker.left && nestedMarker.left < nestedZz.left,
                forcedZz.left < forcedMarker.left && forcedMarker.left < forcedHebrew.left
            ].join(',');
        })()
    )JS").to_string();
    assert(checks == "true,true,true");
}
