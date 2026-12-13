// Phase 1085: `all: revert` answers the user-agent sheet's margin-left, and a
// list has none: its 40px is padding-left (Chromium 158 and jsdom 31 agree).
// Before the phase `ul`, `ol` and `dl` read `margin-left: 40px`.
TEST(all_revert_gives_a_list_no_margin_left) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><head><style>.r { all: revert }</style></head><body>"
              "<ul id=u class=r><li>x</li></ul><ol id=o class=r><li>x</li></ol>"
              "<dl id=d class=r><dt>x</dt></dl><blockquote id=b class=r>x</blockquote>"
              "<ul id=p><li>x</li></ul></body></html>");
    JsInterpreter& js = page.js;
    // A list under revert: no margin on the left, its indent is its padding.
    assert(js.eval("getComputedStyle(document.getElementById('u')).marginLeft").to_string() == "0px");
    assert(js.eval("getComputedStyle(document.getElementById('u')).paddingLeft").to_string() == "40px");
    assert(js.eval("getComputedStyle(document.getElementById('o')).marginLeft").to_string() == "0px");
    assert(js.eval("getComputedStyle(document.getElementById('o')).paddingLeft").to_string() == "40px");
    assert(js.eval("getComputedStyle(document.getElementById('d')).marginLeft").to_string() == "0px");
    // A blockquote keeps its margin under revert.
    assert(js.eval("getComputedStyle(document.getElementById('b')).marginLeft").to_string() == "40px");
    // A plain list is the same as the reverted one.
    assert(js.eval("getComputedStyle(document.getElementById('p')).marginLeft").to_string() == "0px");
    assert(js.eval("getComputedStyle(document.getElementById('p')).paddingLeft").to_string() == "40px");
}
