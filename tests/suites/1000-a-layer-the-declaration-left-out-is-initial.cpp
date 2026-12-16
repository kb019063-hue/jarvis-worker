// Junco's `bg` matrix (13 December 2026): 36 of 5,473 readings were lost in
// two shapes, both this phase's. A layer the declaration left out is an
// *initial value*, not an empty one -- and the number of layers is the number
// of images the declaration wrote, not the number the computed
// `background-image` shows, which is `none` for a two-entry list of `none`.
TEST(a_layer_the_declaration_left_out_is_initial) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><div id='a'></div><div id='b'></div>"
              "<div id='c'></div><div id='d'></div></body></html>");
    auto style = [&](const char* id, const char* js) {
        page.js.eval(std::string("document.getElementById('") + id + "').setAttribute('style'," + js + ");");
    };
    auto read = [&](const char* id, const char* property) {
        return page.js.eval(std::string("document.getElementById('") + id +
                            "').style.getPropertyValue('" + property + "')").to_string();
    };
    auto computed = [&](const char* id, const char* property) {
        return page.js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                            "')).getPropertyValue('" + property + "')").to_string();
    };
    // A colour and then an explicit two-layer image list keeps both `none`s.
    // The computed image is `none` -- a list of `none`s collapses -- but the
    // declaration's layer count must not come from it.
    style("a", "'background: red'");
    page.js.eval("document.getElementById('a').style.setProperty('background-image','none, none');");
    assert(read("a", "background") == "none, none red");
    assert(computed("a", "background-image") == "none, none");
    // An rgba colour takes the same road.
    style("b", "'background: rgba(10, 20, 30, 0.4)'");
    page.js.eval("document.getElementById('b').style.setProperty('background-image','none, none');");
    assert(read("b", "background") == "none, none rgba(10, 20, 30, 0.4)");
    // A position no layer declares is *absent* from the declaration and
    // `0% 0%` when computed, not `0% 0%` in both. Chromium 158 answers so.
    style("c", "'background: none, none red'");
    assert(read("c", "background-position") == "");
    assert(computed("c", "background-position") == "0% 0%, 0% 0%");
    assert(read("c", "background") == "none, none red");
    // A lone layer needs no `none`: `red` is the whole of it.
    style("d", "'background: red'");
    assert(read("d", "background") == "red");
}
