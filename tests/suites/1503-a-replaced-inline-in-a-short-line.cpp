// Phase 1503, finding 1503: a replaced inline shorter than the strut, in a line
// whose `line-height` is smaller than the face's content area.
//
// Phase 1402/1422 made a text line as tall as the `line-height` the page asked
// for, half-leading included when it is negative, and left one clause:
// "the same arithmetic decides what a *replaced* inline does to a short line".
// Measured 27 December 2026 with `tools/watch/chrome.sh` (Chromium 158.0.8127.0),
// `getBoundingClientRect()` on `<div style="font:16px/<lh>px monospace"><img
// width=8 height=4></div>`:
//
//   line-height   engine, before   Chromium (and the engine now)
//   0             5                5
//   1             6                6
//   4             7                7
//   8             8                9
//   10            10               10
//   12            12               12
//   20            20               20
//   24            24               24
//
// One row differed, and it is the row where the strut's own line-height box lies
// entirely above its baseline: `line-height: 8px` under a 16px monospace face
// puts the baseline at 9 (8 minus half a content area's worth of negative
// leading, floored), so the strut reaches from 9 above the baseline to 1 above
// it. The engine clamped the strut's ascent to its line height — 8 — added a
// zero descent, and called the line 8 tall; the picture on it, 4 tall with its
// bottom on that baseline, then ended a pixel above the line's bottom and every
// box after it stood a pixel high. The line now reaches from the highest edge
// above its baseline to the lowest below it, and its baseline is where the
// highest box on it put it.
//
// The numbers below are `monospace` at 16px, as in Phase 1402's suite: they are
// the face's and the browser's, not this sandbox's, and Phase 1402 pins the same
// family for the same reason.
TEST(a_replaced_inline_in_a_short_line) {
    using namespace litebird;

    // A well-formed 4 by 4 opaque black PNG, the fixture Phase 1006 uses: a real
    // image, because an `<img>` whose bytes never arrive is not a replaced box.
    const std::string image =
        "data:image/png;base64,"
        "iVBORw0KGgoAAAANSUhEUgAAAAQAAAAECAYAAACp8Z5+AAAAEUlEQVR4nGNgYGD4j4ZJ"
        "FQAABloP8SzApEkAAAAASUVORK5CYII=";

    auto layout = [&](const std::string& body) {
        auto doc = HtmlParser::parse(body);
        StyleResolver resolver =
            DocumentStyles::build_resolver(*doc, nullptr, 400.0f, 2000.0f);
        return LayoutTree::build(doc, resolver, 400.0f, 2000.0f);
    };
    auto rect_of = [](const std::shared_ptr<LayoutBox>& root, const std::string& id) -> Rect {
        Rect found{};
        std::function<void(const std::shared_ptr<LayoutBox>&)> walk =
            [&](const std::shared_ptr<LayoutBox>& b) {
                if (!b || found.height > 0.0f) return;
                if (b->node && b->node->is_element() &&
                    b->node->as_element()->get_attribute("id") == id) {
                    found = b->dimensions.border_box();
                    return;
                }
                for (const auto& ch : b->children) walk(ch);
            };
        walk(root);
        return found;
    };
    auto page = [&](const std::string& body) {
        return "<!doctype html><body style='margin:0'>"
               "<div id=wrap style='width:400px;font-family:monospace'>" + body + "</div>";
    };
    // One line: a `font:16px/<lh>px monospace` block holding a picture.
    auto line_of = [&](int lh, int pic_h, const char* text) {
        return "<div id=line style='font:16px/" + std::to_string(lh) + "px monospace'>" +
               std::string(text) + "<img id=pic src='" + image + "' style='width:8px;height:" +
               std::to_string(pic_h) + "px'></div>";
    };

    // ---- 1. The row that was wrong: a 4px picture in an 8px line -------------
    // Chromium 158 answers 9; before this phase the engine answered 8, and the
    // picture's bottom edge stood a pixel above the line's.
    {
        auto root = layout(page(line_of(8, 4, "")));
        const Rect line = rect_of(root, "line");
        const Rect pic = rect_of(root, "pic");
        assert(std::fabs(line.height - 9.0f) < 0.01f);
        // The picture sits on the line's baseline, and a negative half-leading
        // leaves no descent: its bottom edge and the line's bottom edge are one.
        assert(std::fabs(pic.y + pic.height - (line.y + line.height)) < 0.01f);
        // …and it is five pixels below the line's top, not four.
        assert(std::fabs(pic.y - line.y - 5.0f) < 0.01f);
    }

    // ---- 2. The rest of the ladder, which did not change --------------------
    // Under the face's content area the line is taller than its line-height by
    // what the strut's baseline adds; over it, the line-height decides.
    const struct { int lh; float height; } ladder[] = {
        {0, 4.0f}, {1, 6.0f}, {4, 7.0f}, {10, 10.0f}, {12, 12.0f}, {20, 20.0f}, {24, 24.0f},
    };
    for (const auto& row : ladder) {
        auto root = layout(page(line_of(row.lh, 4, "")));
        assert(std::fabs(rect_of(root, "line").height - row.height) < 0.01f);
    }

    // ---- 3. A picture taller than the strut still decides the line ----------
    // 20px in an 8px line is 20 in both engines: the line reaches the picture's
    // own top and no further, and the mended pixel is not a licence to grow a
    // line past what stands on it.
    {
        auto root = layout(page(line_of(8, 20, "")));
        const Rect line = rect_of(root, "line");
        const Rect pic = rect_of(root, "pic");
        assert(std::fabs(line.height - 20.0f) < 0.01f);
        assert(std::fabs(pic.y - line.y) < 0.01f);
    }

    // ---- 4. Text beside the short picture sits on the same baseline ---------
    {
        auto root = layout(page(line_of(8, 4, "x")));
        const Rect line = rect_of(root, "line");
        const Rect pic = rect_of(root, "pic");
        assert(std::fabs(line.height - 9.0f) < 0.01f);
        assert(std::fabs(pic.y - line.y - 5.0f) < 0.01f);
    }
}
