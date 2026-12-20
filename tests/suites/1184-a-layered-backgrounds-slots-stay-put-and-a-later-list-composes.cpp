// Phase 1184, finding 1184: the two shapes row 172 (task 1155, "A loss of
// #1000's own, written down") held, both mended on the side of the store the
// way the browser's own answers say it must work.
//
// The law the browser's reads give (measured, Chromium 158.0.0): a layered
// `background` keeps one *slot* per layer for its image and its position, a
// hole where the layer names nothing, and the other components join as their
// own per-layer lists. A declared read shapes those lists -- a position hole
// is no entry at all (`none, none right bottom` reads `right bottom`,
// `none 1px 2px, none, none 5px 6px` reads `1px 2px, 5px 6px`), every other
// hole reads the word `initial` (`initial, initial` for a size, and
// `url("a.png"), initial` where a colour-only layer left an image hole), and a
// one-layer shorthand's own expansion answers `initial` for a position it
// never named while a two-layer one answers nothing. The computed read keeps
// the slots: layer 1 is slot 1 (`0% 0%, 100% 100%`, not the last layer's value
// twice), a hole computes the component's initial value, a list shorter than
// the images cycles across them (`background-position: center` beside three
// images is `50% 50%` three times), and the layer count is the image slots'
// own count -- which lives in the whole `background` entry of a cascade block
// as well as in the style object's slots. Cutting the images keeps the slots
// and reads the first layer's slot (`0% 0%` for `none, none right bottom`,
// `10px 20px` for `none 10px 20px, none, none`), and the style object's
// shorthand composes one layer per slot, dropping the silent middle
// (`background-image: none` cut down to one image beside a three-slot
// position composes `none 1px 2px, 5px 6px`).
//
// The second shape: a one-layer `background` and then a longhand with a list
// composes `background: left top, right bottom red;` in cssText and reads
// `background` back as that text -- where #1000 spelled the longhands out and
// read `background` empty. The style attribute carries the longhands verbatim
// (the computed read re-parses it, and a composed `background:` text would
// rebuild per-layer slots where a follow-up longhand left one slot that
// cycles); the cssText read composes.
//
// Every expected string below is the browser's own answer, taken from the
// graded run of tools/computed/1184-layered-background-position-probe.py
// against Chromium 158.0.0 on 19 December 2026 (46 cases, 0 differences); the
// jsdom 31 columns agree wherever jsdom answers.
TEST(a_layered_backgrounds_slots_stay_put_and_a_later_list_composes) {
    using namespace litebird;
    TestPage page;
    page.load("<!doctype html><html><body><div id='x'></div><div id='y'></div>"
              "<style>#y{}</style></body></html>");

    auto attr = [&](const char* js) {
        page.js.eval(std::string("document.getElementById('x').setAttribute('style',") + js + ");");
    };
    auto set = [&](const char* js) {
        page.js.eval(std::string("document.getElementById('x').style.setProperty(") + js + ");");
    };
    auto rule = [&](const char* text) {
        page.js.eval(std::string("document.querySelector('style').textContent = '#y{" ) + text + "}';");
    };
    auto declared = [&](const char* property) {
        return page.js.eval(std::string("document.getElementById('x').style.getPropertyValue('") +
                            property + "')").to_string();
    };
    auto css_text = [&]() {
        return page.js.eval("document.getElementById('x').style.cssText").to_string();
    };
    auto computed = [&](const char* property, const char* id = "x") {
        return page.js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                            "')).getPropertyValue('" + property + "')").to_string();
    };
    auto forget = [&]() {
        page.js.eval("document.getElementById('x').removeAttribute('style');");
    };

    // ------------------------------------------------------------------
    // The order law, through the attribute: slot 1 is layer 1.
    // ------------------------------------------------------------------
    attr("'background: none, none right bottom'");
    assert(declared("background-image") == "none, none");
    assert(declared("background-position") == "right bottom");
    assert(declared("background-size") == "initial, initial");
    assert(declared("background-repeat") == "initial, initial");
    assert(declared("background-attachment") == "initial, initial");
    assert(declared("background-origin") == "initial, initial");
    assert(declared("background-clip") == "initial, initial");
    assert(declared("background-color") == "initial");
    assert(computed("background-position") == "0% 0%, 100% 100%");
    assert(computed("background-size") == "auto, auto");
    assert(declared("background") == "none, none right bottom");
    assert(css_text() == "background: none, none right bottom;");
    assert(computed("background") ==
           "none repeat scroll 0% 0% / auto padding-box border-box, "
           "rgba(0, 0, 0, 0) none repeat scroll 100% 100% / auto padding-box border-box");

    // An interior hole stays an empty entry in the declared read and `0% 0%`
    // in the computed one; the trailing hole leaves its comma.
    forget();
    attr("'background: none 1px 2px, none, none 5px 6px'");
    assert(declared("background-position") == "1px 2px, 5px 6px");
    assert(computed("background-position") == "1px 2px, 0% 0%, 5px 6px");
    assert(declared("background") == "none 1px 2px, none, none 5px 6px");
    assert(css_text() == "background: none 1px 2px, none, none 5px 6px;");
    forget();
    attr("'background: none, none center, none blue'");
    assert(declared("background-position") == "center center");
    assert(computed("background-position") == "0% 0%, 50% 50%, 0% 0%");
    assert(declared("background") == "none, none center center, none blue");
    forget();
    attr("'background: none, none'");
    assert(declared("background-position") == "");
    assert(computed("background-position") == "0% 0%, 0% 0%");
    assert(css_text() == "background: none, none;");

    // Where every layer names one the list is right, and so is the cascade's
    // own route: the rule door reads the same slots from the whole entry.
    forget();
    attr("'background: none 1px 2px, none 3px 4px, none 5px 6px'");
    assert(computed("background-position") == "1px 2px, 3px 4px, 5px 6px");
    forget();
    rule("background: none, none right bottom");
    assert(computed("background-position", "y") == "0% 0%, 100% 100%");
    assert(computed("background", "y") ==
           "none repeat scroll 0% 0% / auto padding-box border-box, "
           "rgba(0, 0, 0, 0) none repeat scroll 100% 100% / auto padding-box border-box");

    // ------------------------------------------------------------------
    // One keyword alone names its own axis and centres the other; a length
    // in the pair is the two-edge form and keeps its order.
    // ------------------------------------------------------------------
    forget();
    attr("'background: none center right, none red'");
    assert(declared("background-position") == "right center");
    assert(computed("background-position") == "100% 50%, 0% 0%");
    forget();
    attr("'background: none bottom center, none red'");
    assert(declared("background-position") == "center bottom");
    assert(computed("background-position") == "50% 100%, 0% 0%");
    forget();
    attr("'background: none top, none red'");
    assert(declared("background-position") == "center top");
    assert(computed("background-position") == "50% 0%, 0% 0%");
    forget();
    attr("'background: none left 10px, none red'");
    assert(declared("background-position") == "left 10px");
    assert(computed("background-position") == "0% 10px, 0% 0%");
    assert(declared("background") == "none left 10px, none red");

    // ------------------------------------------------------------------
    // A list shorter than the images cycles across them, whichever door
    // wrote it; the layer count is the image slots' own count.
    // ------------------------------------------------------------------
    forget();
    attr("'background:none, none center, none blue;background-position:center, left'");
    assert(declared("background-position") == "center center, left center");
    assert(computed("background-position") == "50% 50%, 0% 50%, 50% 50%");
    assert(declared("background") == "none center center, none left center, none blue");
    forget();
    attr("'background:none, none center, none blue;background-position:center'");
    assert(computed("background-position") == "50% 50%, 50% 50%, 50% 50%");
    assert(declared("background") == "none center center, none, none blue");
    assert(css_text() == "background: none center center, none, none blue;");
    forget();
    attr("'background:none, none center, none blue;background-size:cover, contain'");
    assert(declared("background-size") == "cover, contain");
    assert(computed("background-size") == "cover, contain, cover");
    assert(declared("background") == "none 0% 0% / cover, none center center / contain, none blue");
    forget();
    attr("'background:none, none red;background-size:cover'");
    assert(computed("background-size") == "cover, cover");
    assert(computed("background-position") == "0% 0%, 0% 0%");
    assert(declared("background") == "none 0% 0% / cover, none red");

    // A colour-only layer leaves an image hole; the declared read answers
    // `initial` for it and the composed shorthand says nothing there.
    forget();
    attr("'background:url(a.png), red'");
    assert(declared("background-image") == "url(\"a.png\"), initial");
    assert(computed("background-position") == "0% 0%, 0% 0%");
    assert(declared("background") == "url(\"a.png\"), red");
    assert(css_text() == "background: url(\"a.png\"), red;");

    // ------------------------------------------------------------------
    // The cut: `background-image: none` keeps the slots and reads the first
    // layer's slot. Through the attribute and by setProperty alike.
    // ------------------------------------------------------------------
    forget();
    attr("'background:none, none right bottom;background-image:none'");
    assert(computed("background-position") == "0% 0%");
    assert(declared("background-position") == "right bottom");
    assert(declared("background") == "none, right bottom");
    assert(css_text() == "background: none, right bottom;");
    assert(computed("background-size") == "auto");
    forget();
    set("'background', 'none, none right bottom'");
    set("'background-image', 'none'");
    assert(computed("background-position") == "0% 0%");
    assert(declared("background") == "none, right bottom");
    assert(css_text() == "background: none, right bottom;");
    forget();
    set("'background', 'none, none red'");
    set("'background-image', 'none'");
    assert(computed("background-position") == "0% 0%");
    assert(declared("background") == "none, red");
    forget();
    set("'background', 'none 1px 2px, none, none 5px 6px'");
    set("'background-image', 'none'");
    assert(computed("background-position") == "1px 2px");
    assert(declared("background") == "none 1px 2px, 5px 6px");
    assert(css_text() == "background: none 1px 2px, 5px 6px;");
    // The middle layer is silent and the composition drops it, keeping the
    // slots the position still holds: the browser composes so too.
    forget();
    attr("'background:none, none center, none blue;background-image:none'");
    assert(declared("background") == "none, center center, blue");
    forget();

    // ------------------------------------------------------------------
    // Piece 2: a one-layer `background` and then a longhand with a list
    // composes in cssText and reads back, through the attribute and by
    // setProperty alike. The never-named components read `initial` where a
    // declaration stands, and the position a one-layer shorthand never named
    // reads `initial` too.
    // ------------------------------------------------------------------
    forget();
    attr("'background:red;background-position:left top, right bottom'");
    assert(declared("background") == "left top, right bottom red");
    assert(css_text() == "background: left top, right bottom red;");
    assert(declared("background-image") == "initial");
    assert(computed("background-image") == "none");
    assert(declared("background-position") == "left top, right bottom");
    assert(computed("background-position") == "0% 0%");
    assert(declared("background-repeat") == "initial");
    assert(declared("background-color") == "red");
    forget();
    set("'background', 'red'");
    set("'background-position', 'left top, right bottom'");
    assert(declared("background") == "left top, right bottom red");
    assert(css_text() == "background: left top, right bottom red;");
    forget();
    attr("'background:red;background-repeat:no-repeat, repeat-x'");
    assert(declared("background") == "no-repeat, repeat-x red");
    assert(css_text() == "background: no-repeat, repeat-x red;");
    assert(declared("background-position") == "initial");
    assert(computed("background-position") == "0% 0%");
    assert(declared("background-repeat") == "no-repeat, repeat-x");
    forget();
    attr("'background:red;background-position:left top, right bottom;background-repeat:no-repeat'");
    assert(declared("background") == "left top no-repeat, right bottom red");
    assert(css_text() == "background: left top no-repeat, right bottom red;");
    forget();
    attr("'background:red;background-position:left top'");
    assert(declared("background") == "left top red");
    assert(css_text() == "background: left top red;");
    forget();
    set("'background', 'red'");
    set("'background-position', 'left top, right bottom'");
    set("'background', 'background-image: none'");
    // The composed text re-parses to two layers: the cssText read wrote the
    // layers the lists hold, and reading it back finds them again.
    page.js.eval("const s = document.getElementById('x').style;"
                 "s.setProperty('background', 'red');"
                 "s.setProperty('background-position', 'left top, right bottom');"
                 "s.cssText = s.cssText;");
    assert(declared("background") == "left top, right bottom red");
    assert(css_text() == "background: left top, right bottom red;");
    assert(computed("background-image") == "none, none");
    assert(computed("background-position") == "0% 0%, 100% 100%");
    assert(computed("background") ==
           "none repeat scroll 0% 0% / auto padding-box border-box, "
           "rgb(255, 0, 0) none repeat scroll 100% 100% / auto padding-box border-box");
}
