// Phase 1675, finding 1675: an auto-width grid item under a non-stretch alignment (`justify-items`,
// `justify-self` other than `stretch`) was laid out at the width of its track, and the alignment
// then only moved it. The item is as wide as its content (CSS Box Alignment 3 §6), so an empty item
// under `center` is a zero-width box at the middle of its track, and `end` puts it at the far edge.
//
// The one value written from a browser is the first: a grid 300px wide with `auto 50px`, a 30px
// first item and an empty second item under `justify-items: center`, where Chromium 158 puts the
// second item at x = 275 with width 0 (docs/tasks/1661-justify-items-centres-an-empty-auto-item.md).
// The others follow from the same rule and are the spec's, not measured here.
TEST(grid_item_with_no_width_is_as_wide_as_its_content_under_a_non_stretch_alignment) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load(R"HTML(<!doctype html><html><head><meta charset="utf-8"></head><body style="margin:0">
<div id="g300" style="display:grid;grid-template-columns:auto 50px;justify-items:center;width:300px">
  <div id="p300" style="width:30px;height:10px"></div>
  <div id="e300" style="height:10px"></div>
</div>
<div id="g200" style="display:grid;grid-template-columns:auto 50px;justify-items:center;width:200px">
  <div style="width:30px;height:10px"></div>
  <div id="e200" style="height:10px"></div>
</div>
<div id="g50" style="display:grid;grid-template-columns:50px;justify-items:center;width:200px">
  <div id="t200" style="height:10px">hi</div>
</div>
<div id="gend" style="display:grid;grid-template-columns:100px;justify-items:end;width:200px">
  <div id="eend" style="height:10px"></div>
</div>
<div id="gstart" style="display:grid;grid-template-columns:200px;justify-items:start;width:200px">
  <div id="tstart" style="height:10px">hi</div>
</div>
<div id="gself" style="display:grid;grid-template-columns:100px;width:200px">
  <div id="eself" style="height:10px;justify-self:end"></div>
</div>
<div id="gfixed" style="display:grid;grid-template-columns:100px;justify-items:center;width:200px">
  <div id="fixed" style="width:40px;height:10px"></div>
</div>
</body></html>)HTML");
    JsInterpreter& js = page.js;
    const std::string checks = js.eval(R"JS(
        function r(id) { return document.getElementById(id).getBoundingClientRect(); }
        function near(a, b) { return Math.abs(a - b) < 0.01; }
        var out = [];
        // The browser's answer: an empty item under center in a 300px grid.
        out.push(near(r('e300').x, 275) && near(r('e300').width, 0));
        // The spec's answer for the same rule in a 200px grid: the middle of the 50px track.
        out.push(near(r('e200').x, 175) && near(r('e200').width, 0));
        // Text is as wide as its own line, centred in its track.
        var t = r('t200');
        out.push(t.width > 0 && t.width < 50 && near(t.x, (50 - t.width) / 2));
        // `end` puts an empty item at the far edge of its track.
        out.push(near(r('eend').x, 100) && near(r('eend').width, 0));
        // `start` keeps text at the track's start, as wide as its line.
        var ts = r('tstart');
        out.push(near(ts.x, 0) && ts.width > 0 && ts.width < 200);
        // `justify-self` does the same as `justify-items`.
        out.push(near(r('eself').x, 100) && near(r('eself').width, 0));
        // A width the page declares is not changed by the alignment: 40px centred in 100px.
        out.push(near(r('fixed').x, 30) && near(r('fixed').width, 40));
        out.join(',');
    )JS").to_string();
    const std::string expected = "true,true,true,true,true,true,true";
    if (checks != expected) {
        // Say what was measured, so a failure is not a bare `false`.
        const std::string rects = js.eval(R"JS(
            function r(id) { var b = document.getElementById(id).getBoundingClientRect(); return b.x + '/' + b.width; }
            ['e300', 'e200', 't200', 'eend', 'tstart', 'eself', 'fixed'].map(function (id) { return id + '=' + r(id); }).join(' ');
        )JS").to_string();
        std::fprintf(stderr, "VERDICTS: %s\nRECTS: %s\n", checks.c_str(), rects.c_str());
    }
    assert(checks == expected);
}
