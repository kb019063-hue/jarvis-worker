// Phase 1546, finding 1546: an `inline-flex` box is aligned on the baseline of
// its FIRST in-flow item (CSS Flexbox 1 §8.5), and a line that holds it is as
// high as the two baselines say. The engine read the last item's line.
//
// Chromium 158, measured on 28 December 2026 in a block with `line-height:
// 20px` in a `16px/20px serif` body, the box then the block after it:
//   - an item of 30px first, then a 16px one: the box is 20px high, the next
//     block is at 25; the same items in the other order: next block at 20;
//   - an empty block first, then the 30px item: next block at 25 (a block with
//     no line has no baseline, and is passed over);
//   - an image first (30px high): next block at 35, its baseline its bottom
//     edge; and an image with `position: relative; top: 10px`, the same 35
//     (the baseline is read where the normal flow put the image);
//   - one 30px item alone: next block at 25, the control; an inline-block with
//     the 30px item, the control too.
TEST(an_inline_flex_box_is_aligned_by_its_first_items_baseline) {
    using namespace litebird;

    const std::string gif =
        "data:image/gif;base64,R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7";

    struct Case { std::string html; float box_height; float next_top; };
    const Case cases[] = {
        {"<span id=x style=\"display:inline-flex\"><span style=\"font-size:30px\">a</span><span>b</span></span>", 20, 25},
        {"<span id=x style=\"display:inline-flex\"><span>b</span><span style=\"font-size:30px\">a</span></span>", 20, 20},
        {"<span id=x style=\"display:inline-flex\"><div></div><span style=\"font-size:30px\">b</span></span>", 20, 25},
        {"<span id=x style=\"display:inline-flex\"><img style=\"height:30px;width:10px\" src=\"" + gif + "\"><span>b</span></span>", 30, 35},
        {"<span id=x style=\"display:inline-flex\"><img style=\"height:30px;width:10px;position:relative;top:10px\" src=\"" + gif + "\"><span>b</span></span>", 30, 35},
        {"<span id=x style=\"display:inline-flex\"><div style=\"font-size:30px\">a</div></span>", 20, 25},
        {"<span id=x style=\"display:inline-block\"><span style=\"font-size:30px\">a</span><span>b</span></span>", 25, 25},
    };

    for (const Case& c : cases) {
        TestPage page(TestPage::Built([](litebird::Document& d) { d.set_url("https://example.test/"); }));
        const std::string source =
            "<!doctype html>\n<style>body { margin: 0; font: 16px/20px serif; }</style>\n"
            "<div id=c style=\"line-height:20px\">" + c.html + "</div>\n"
            "<div id=n>n</div>\n</body></html>";
        page.load(source.c_str());

        const float box_h = page.js.eval("document.getElementById('x').getBoundingClientRect().height").to_number();
        const float next_top = page.js.eval("document.getElementById('n').getBoundingClientRect().top").to_number();
        if (box_h < c.box_height - 0.01f || box_h > c.box_height + 0.01f) {
            std::cerr << "box height " << box_h << "px, want " << c.box_height << "px in: " << c.html << "\n";
            assert(false);
        }
        if (next_top < c.next_top - 0.01f || next_top > c.next_top + 0.01f) {
            std::cerr << "next block top " << next_top << "px, want " << c.next_top << "px in: " << c.html << "\n";
            assert(false);
        }
    }
}
