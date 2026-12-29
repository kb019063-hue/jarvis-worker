// Phase 1547, finding 1547: a min or max size has two spellings and they are
// one value. `min-inline-size: 11px` in a horizontal mode *is* `min-width:
// 11px` -- whichever one a script asks -- and the inline axis is the vertical
// one in every other writing mode, where the same declaration is the height
// (CSS Logical 1 §4, CSS Writing Modes 3 §6, CSS Sizing 3 §4.1). This engine
// answered the logical names only when they were declared and never let them
// reach `min-width`/`min-height`, and the four `max-` bounds read nothing where
// Chromium answers `none`.
//
// Every reading below was taken through the same script from Chromium
// 158.0.8127.0, which agrees on all 33 (`/tmp/lg/p{,c}.js`, `/tmp/lg2/p{,c}.js`),
// on a 300px block with `font: 10px/12px monospace`. A value nobody wrote is
// the property's initial value -- `auto` for a min size, which is `0px` on
// every box but an item of a flex or grid container (Phase 1504), and `none`
// for a max size.
TEST(the_min_and_max_sizes_are_one_family_in_both_spellings) {
    using namespace litebird;
    TestPage page;
    page.load(
        "<!doctype html><html><body style='margin:0;font:10px/12px monospace'>"
        "<div id='wrap' style='width:300px'></div></body></html>");
    auto ask = [&](const std::string& body) {
        return page.js.eval("(function () { " + body + " })()").to_string();
    };
    const std::string at =
        "function bound(style) { var d = document.createElement('div');"
        " document.getElementById('wrap').appendChild(d); if (style) d.setAttribute('style', style);"
        " var cs = getComputedStyle(d);"
        " return cs.minWidth + ',' + cs.minHeight + ',' + cs.minInlineSize + ',' + cs.minBlockSize"
        " + ',' + cs.maxWidth + ',' + cs.maxHeight + ',' + cs.maxInlineSize + ',' + cs.maxBlockSize; }";

    {
        // The min sizes in `horizontal-tb`: the logical declaration answers all
        // four names, the physical one answers the logical ones, and the
        // declaration applied last wins in the one slot both spellings share.
        assert(ask(at + "return [bound(''),"
                          " bound('min-inline-size: 11px; min-block-size: 21px'),"
                          " bound('min-width: 10px; min-height: 20px'),"
                          " bound('min-width: 10px; min-inline-size: 11px'),"
                          " bound('min-inline-size: 11px; min-width: 10px')].join(' | ');") ==
               "0px,0px,0px,0px,none,none,none,none"
               " | 11px,21px,11px,21px,none,none,none,none"
               " | 10px,20px,10px,20px,none,none,none,none"
               " | 11px,0px,11px,0px,none,none,none,none"
               " | 10px,0px,10px,0px,none,none,none,none");
    }
    {
        // A vertical writing mode turns the pair round: the inline axis is the
        // vertical one, so `min-inline-size` is the height and `min-block-size`
        // the width, for both spellings alike.
        assert(ask(at + "return [bound('writing-mode: vertical-rl; min-inline-size: 11px; min-block-size: 21px'),"
                          " bound('writing-mode: vertical-rl; min-width: 10px; min-height: 20px'),"
                          " bound('writing-mode: vertical-lr; min-inline-size: 11px; min-block-size: 21px')].join(' | ');") ==
               "21px,11px,11px,21px,none,none,none,none"
               " | 10px,20px,20px,10px,none,none,none,none"
               " | 21px,11px,11px,21px,none,none,none,none");
    }
    {
        // The max sizes follow the same table, and an undeclared one is `none`.
        assert(ask(at + "return [bound('max-inline-size: 11px; max-block-size: 21px'),"
                          " bound('writing-mode: vertical-rl; max-inline-size: 11px; max-block-size: 21px'),"
                          " bound('max-width: 10px; max-inline-size: 11px'),"
                          " bound('max-inline-size: 11px; max-width: 10px')].join(' | ');") ==
               "0px,0px,0px,0px,11px,21px,11px,21px"
               " | 0px,0px,0px,0px,21px,11px,11px,21px"
               " | 0px,0px,0px,0px,11px,none,11px,none"
               " | 0px,0px,0px,0px,10px,none,10px,none");
    }
    {
        // Through the alias, an `auto` min size is still `0px` on a box and
        // `auto` on an item, however the item's container runs; and a written
        // length, a percentage, a `calc()` and an intrinsic-size keyword are
        // carried unchanged from one spelling to the other.
        assert(ask(at + "function item(container, style) { var c = document.createElement('div');"
                          " c.setAttribute('style', container); document.getElementById('wrap').appendChild(c);"
                          " var i = document.createElement('div'); if (style) i.setAttribute('style', style);"
                          " c.appendChild(i); var cs = getComputedStyle(i);"
                          " return cs.minWidth + ',' + cs.minHeight + ',' + cs.minInlineSize + ',' + cs.minBlockSize"
                          " + ',' + cs.maxInlineSize + ',' + cs.maxBlockSize; }"
                          " return [item('display: flex', 'min-inline-size: auto; min-block-size: auto'),"
                          " item('display: flex', ''),"
                          " item('display: flex; writing-mode: vertical-rl', 'min-inline-size: 5px'),"
                          " bound('min-inline-size: 25%'),"
                          " bound('min-block-size: calc(10px + 5px)'),"
                          " bound('min-inline-size: min-content')].join(' | ');") ==
               "auto,auto,auto,auto,none,none"
               " | auto,auto,auto,auto,none,none"
               " | auto,5px,5px,auto,none,none"
               " | 25%,0px,25%,0px,none,none,none,none"
               " | 0px,15px,0px,15px,none,none,none,none"
               " | min-content,0px,min-content,0px,none,none,none,none");
    }
}
