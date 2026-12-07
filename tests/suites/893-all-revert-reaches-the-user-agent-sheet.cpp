// Phase 893, finding 893: `all: revert` gives the element back what the
// user-agent sheet says of it -- every property, not `display` alone.
//
// Phase 817 answered `revert` from the user-agent layer for the properties the
// cascade loop reaches, but `font-size`, `color` and `color-scheme` are settled
// *above* that loop and the loop skips them, so `all` never reached those three
// at all. An `h1` under `.r { all: revert }` kept 16px and the inherited colour
// instead of the sheet's 28px and its own colour. Phase 817's own suite missed
// it because it tested one `<div>`, which the sheet gives no font, weight,
// margin or colour, so the defect is invisible on it; the task file asked for
// "one element of each kind above".
//
// The expected values are the user-agent sheet in `StyleResolver.cpp` and
// CSS Cascade 5 §7.3.1 (`revert` rolls back to the previous origin). The second
// half is the same defect one level down: in one block a declaration followed
// by `all: revert` or `all: unset` was undone for `getComputedStyle` and not
// for layout and paint, so a script was told of a box that is not on the page.
TEST(all_revert_reaches_the_user_agent_sheet) {
    using namespace litebird;

    TestPage page;
    auto& js = page.js;
    js.load_page(
        "<style>"
        ".r { all: revert }"
        "#e { color: rgb(200, 0, 0); all: unset }"
        "#r { color: rgb(200, 0, 0); all: revert }"
        "#s1 { font-size: 30px; all: revert }"
        "#u1 { font-size: 30px; all: unset }"
        "#i1 { font-size: 30px; all: initial }"
        "</style>"
        "<h1 class=r id=h1>H</h1>"
        "<p class=r id=p>P</p>"
        "<ul class=r id=ul><li>i</li></ul>"
        "<b class=r id=b>b</b>"
        "<i class=r id=i>i</i>"
        "<a class=r id=a href='#'>a</a>"
        "<pre class=r id=pre>p</pre>"
        "<div id=e>e</div><div id=r>r</div>"
        "<div id=s1>s</div><div id=u1>u</div><div id=i1>x</div>"
    );

    auto cs = [&](const char* id, const char* prop) {
        return js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                       "')).getPropertyValue('" + prop + "')")
            .to_string();
    };

    // ---- 1. `all: revert` under a class: every property kind --------------
    // The sheet says `h1 { font-size: 28px; font-weight: 700; margin: 16px 0 }`,
    // `p { margin: 16px 0 }`, `ul { margin: 16px 0; padding-left: 40px }`,
    // `b, strong { font-weight: 700 }`, `i { font-style: italic }`,
    // `a { color: #0066cc; text-decoration: underline }`,
    // `pre { font-family: monospace; white-space: pre }`.
    assert(cs("h1", "font-size") == "28px");
    assert(cs("h1", "font-weight") == "700");
    assert(cs("h1", "margin-top") == "16px");
    assert(cs("p", "margin-top") == "16px");
    assert(cs("ul", "margin-top") == "16px");
    assert(cs("ul", "padding-left") == "40px");
    assert(cs("b", "font-weight") == "700");
    assert(cs("i", "font-style") == "italic");
    assert(cs("a", "color") == "rgb(0, 102, 204)");
    assert(cs("a", "text-decoration-line") == "underline");
    assert(cs("pre", "font-family") == "monospace");
    assert(cs("pre", "white-space") == "pre");

    // ---- 2. and the layout path agrees: `display` is still the sheet's ----
    assert(cs("h1", "display") == "block");
    assert(cs("b", "display") == "inline");
    assert(cs("pre", "display") == "block");

    // ---- 3. one block, a declaration then `all`: the `all` wins ----------
    // `color` is inherited, so `all: unset` is `inherit`: the parent's colour,
    // not the `rgb(200, 0, 0)` written before it and not the initial black.
    assert(cs("e", "color") == "rgb(0, 0, 0)");
    assert(cs("r", "color") == "rgb(0, 0, 0)");
    // `font-size` is inherited too, and the initial value is `medium` = 16px.
    assert(cs("s1", "font-size") == "16px");
    assert(cs("u1", "font-size") == "16px");
    assert(cs("i1", "font-size") == "16px");
}
