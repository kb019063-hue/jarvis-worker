// Phase 1098: `all: revert` and `font-size: revert` answer a heading's size from
// the user-agent sheet's relative value, against the parent. Before the phase
// the walk stopped at the first relative size, so `h1` read 32px in a 30px
// parent (Chromium 158 and jsdom 31: 60px).
TEST(all_revert_reads_a_heading_size_from_its_parent) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>.r { all: revert } .u { font-size: revert } .au * { font-size: 40px }</style></head><body>"
              "<div style=\"font-size: 30px\">"
              "<h1 id=h1 class=r>x</h1><h2 id=h2 class=r>x</h2><h3 id=h3 class=r>x</h3>"
              "<small id=sm class=r>x</small><sub id=sb class=r>x</sub>"
              "<h1 id=hu class=u>x</h1>"
              "<div class=\"au\"><div><h1 id=rl style=\"font-size: revert-layer\">x</h1></div></div>"
              "</div>"
              "<div style=\"font-size: 30px\"><div style=\"font-size: 10px\">"
              "<h2 id=nest class=r>x</h2></div></div>"
              "</body></html>");
    JsInterpreter& js = page.js;
    // The sheet's relative sizes are the parent's: 2em, 1.5em, 1.17em, smaller.
    assert(js.eval("getComputedStyle(document.getElementById('h1')).fontSize").to_string() == "60px");
    assert(js.eval("getComputedStyle(document.getElementById('h2')).fontSize").to_string() == "45px");
    assert(js.eval("getComputedStyle(document.getElementById('h3')).fontSize").to_string() == "35.1px");
    assert(js.eval("getComputedStyle(document.getElementById('sm')).fontSize").to_string() == "25px");
    assert(js.eval("getComputedStyle(document.getElementById('sb')).fontSize").to_string() == "25px");
    // The same through `font-size: revert` written alone.
    assert(js.eval("getComputedStyle(document.getElementById('hu')).fontSize").to_string() == "60px");
    // `revert-layer` in a style attribute is answered as `main` answers it: it
    // inherits, so under an author rule of 40px the heading is 40px (not 80px).
    assert(js.eval("getComputedStyle(document.getElementById('rl')).fontSize").to_string() == "40px");
    // The parent of the nested heading is 10px: 1.5em of that.
    assert(js.eval("getComputedStyle(document.getElementById('nest')).fontSize").to_string() == "15px");
}
