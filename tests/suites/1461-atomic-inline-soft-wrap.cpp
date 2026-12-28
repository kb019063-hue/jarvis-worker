// Phase 1461, finding 1461: CSS isolates remain open across a soft wrap,
// but a forced break closes them. Atomic-inline markers make the placement
// difference visible without relying on Range/caret geometry.
TEST(isolated_atomic_inline_stays_open_across_a_soft_wrap_only) {
    using namespace litebird;

    TestPage page(TestPage::WithUrl{});
    page.load(R"HTML(<!doctype html><html><head><meta charset="utf-8"><style>
html,body{margin:0;font:20px/24px monospace}
p{margin:0;white-space:normal;width:60px}
.m{display:inline-block;width:10px;height:10px;vertical-align:top;background:#f00}
</style></head><body>
<p id="soft" dir="rtl">aa<span dir="rtl" style="unicode-bidi:isolate">ab<span id="soft-m" class="m"></span>cd</span>ef</p>
<p id="forced" dir="rtl">aa<span dir="rtl" style="unicode-bidi:isolate">ab<span id="forced-m" class="m"></span><br>cd</span>ef</p>
</body></html>)HTML");

    const std::string checks = page.js.eval(R"JS(
        (function () {
            function r(id) { return document.getElementById(id).getBoundingClientRect(); }
            var soft = r('soft'), softMarker = r('soft-m');
            var forced = r('forced'), forcedMarker = r('forced-m');
            return [
                Math.abs(softMarker.right - soft.right) < 0.1,
                forcedMarker.left < forced.left + forced.width / 2
            ].join(',');
        })()
    )JS").to_string();
    assert(checks == "true,true");
}
