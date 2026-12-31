// Phase 1713, finding 1713: a grid item whose `width` is `auto` and whose
// alignment in its track is not `stretch` is as wide as its content, not as
// wide as the track (CSS Box Alignment 3 §6; CSS Grid 1 §6.6). The engine
// laid the item out at the width of its track and then only moved it, so
// `justify-items: center` centred a full-width box: the box's left edge was
// the track's, and an empty item was 50 wide where Chromium 158 has it 0
// wide at the track's middle.
//
// The measurements below are Chromium 158.0.0's own, taken from the page in
// the browser (`tools/watch/chrome.sh`): the empty item under `center` in a
// 300px grid is at x = 275 with width 0 (the track runs 250 to 300, and the
// middle of it is 275), `start` puts it at the track's start (250), `end` at
// its far edge (300), and `justify-self: end` does the same for one item.
// The text item is as wide as its own line and centred in the track; a
// declared width is not changed by the alignment; and the default
// `stretch` still fills the track.
//
// The one value written from a browser is the empty item's: the rest follow
// from the same rule, and are the spec's.
TEST(a_grid_item_under_a_non_stretch_alignment_is_as_wide_as_its_content) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load(R"HTML(<!doctype html><html><head><meta charset="utf-8"></head><body style="margin:0">
<div id="gc" style="display:grid;grid-template-columns:auto 50px;justify-items:center;width:300px">
  <div style="width:30px;height:10px"></div>
  <div id="ec" style="height:10px"></div>
</div>
<div id="gs" style="display:grid;grid-template-columns:auto 50px;justify-items:start;width:300px">
  <div style="width:30px;height:10px"></div>
  <div id="es" style="height:10px"></div>
</div>
<div id="ge" style="display:grid;grid-template-columns:auto 50px;justify-items:end;width:300px">
  <div style="width:30px;height:10px"></div>
  <div id="ee" style="height:10px"></div>
</div>
<div id="gself" style="display:grid;grid-template-columns:auto 50px;width:300px">
  <div style="width:30px;height:10px"></div>
  <div id="eself" style="height:10px;justify-self:end"></div>
</div>
<div id="gtext" style="display:grid;grid-template-columns:auto 50px;justify-items:center;width:300px">
  <div style="width:30px;height:10px"></div>
  <div id="ttext" style="height:10px">hi</div>
</div>
<div id="gfixed" style="display:grid;grid-template-columns:auto 50px;justify-items:center;width:300px">
  <div style="width:30px;height:10px"></div>
  <div id="fixed" style="width:40px;height:10px"></div>
</div>
<div id="gpct" style="display:grid;grid-template-columns:auto 50px;justify-items:center;width:300px">
  <div style="width:30px;height:10px"></div>
  <div id="pct" style="width:25%;height:10px"></div>
</div>
<div id="gstretch" style="display:grid;grid-template-columns:auto 50px;width:300px">
  <div style="width:30px;height:10px"></div>
  <div id="stretched" style="height:10px"></div>
</div>
</body></html>)HTML");
    JsInterpreter& js = page.js;
    const std::string checks = js.eval(R"JS(
        function r(id) { return document.getElementById(id).getBoundingClientRect(); }
        function near(a, b) { return Math.abs(a - b) < 0.01; }
        var out = [];
        // The browser's answer: an empty item under `center` in a 300px grid.
        out.push(near(r('ec').x, 275) && near(r('ec').width, 0));
        // `start` puts it at the track's start, `end` at its far edge.
        out.push(near(r('es').x, 250) && near(r('es').width, 0));
        out.push(near(r('ee').x, 300) && near(r('ee').width, 0));
        // `justify-self` does the same as `justify-items`.
        out.push(near(r('eself').x, 300) && near(r('eself').width, 0));
        // Text is as wide as its own line, centred in the track. The track
        // runs from 250 to 300 (the `auto` track is 250 wide after the free
        // space is shared out), so its middle is 250 + (50 - w) / 2.
        var t = r('ttext');
        out.push(t.width > 0 && t.width < 50 && near(t.x, 250 + (50 - t.width) / 2));
        // A width the page declares is not changed by the alignment: 40px
        // centred in a 50px track.
        out.push(near(r('fixed').x, 255) && near(r('fixed').width, 40));
        // A percentage width is the page's own share of the track: 25% of 50.
        out.push(near(r('pct').x, 268.75) && near(r('pct').width, 12.5));
        // The default `stretch` still fills the track.
        out.push(near(r('stretched').x, 250) && near(r('stretched').width, 50));
        out.join(',');
    )JS").to_string();
    const std::string expected = "true,true,true,true,true,true,true,true";
    if (checks != expected) {
        // Say what was measured, so a failure is not a bare `false`.
        const std::string rects = js.eval(R"JS(
            function r(id) { var b = document.getElementById(id).getBoundingClientRect(); return b.x + '/' + b.width; }
            ['ec', 'es', 'ee', 'eself', 'ttext', 'fixed', 'pct', 'stretched']
                .map(function (id) { return id + '=' + r(id); }).join(' ');
        )JS").to_string();
        std::fprintf(stderr, "VERDICTS: %s\nRECTS: %s\n", checks.c_str(), rects.c_str());
    }
    assert(checks == expected);
}
