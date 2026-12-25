// Phase 1418, finding 1418: `object-fit` and `object-position` paint
// (CSS Images 3 §4.4 and §4.3). The cascade read both before this phase —
// `getComputedStyle` answered `contain` and `50% 50%` — and the painter
// stretched every picture into its content box whatever the declaration
// said: all five fits painted `fill`, and no position moved anything. The
// picture is now sized by the fit (`contain` letterboxes, `cover` crops
// through a clip, `none` draws at the intrinsic size, `scale-down` takes
// whichever of `none` and `contain` scales down less) and moved by the
// position through the leftover space, a percentage of the free space with
// the keyword positions at 0% / 50% / 100%, exactly as a background's
// first tile is placed.
//
// The oracle is Chromium 158.0.0 (the install `tools/watch/chrome.sh`
// puts in `build/reference`), measured page by page with `--files` on
// 24 December 2026: five pages, then this page whole — every expected
// sample below is a Chromium pixel, read at the box's own coordinates.
// The engine is compared to exact colours, no tolerance needed: the
// samples sit in the middle of flat regions.
//
// The rows also pin what must not move: `fill` (the initial value) is the
// stretch the engine has always painted, a picture nobody fits is the
// box's own content rectangle, and an inline picture on its line behaves
// as the block one does (the fragment emission takes the same path).

// A well-formed 80 by 20 PNG: its left sixty pixels red, its right twenty
// blue, so a fit that letterboxes, one that crops and one that keeps the
// intrinsic size are three different pictures on the page.
const std::string s1418_half =
    "data:image/png;base64,"
    "iVBORw0KGgoAAAANSUhEUgAAAFAAAAAUCAIAAACVui2AAAAANklEQVR4nO3PwQkAAAwCMfdfuh2i"
    "jyIE7iuYTFLXaf3+HhgYGBgYGLgqYGBg4KqAgYGBq7qsF0iyOhsDYxVrAAAAAElFTkSuQmCC";

// A well-formed 400 by 100 PNG: red to x 200, blue after. `scale-down`
// against a 160px box is `contain` here (0.4 scales down,1 does not).
const std::string s1418_big =
    "data:image/png;base64,"
    "iVBORw0KGgoAAAANSUhEUgAAAZAAAABkCAIAAAAnqfEgAAACWklEQVR4nO3NwQkAMBDDsOy/dLvE"
    "gcEY9Nfelpyj/0jRf5zoP1L0Hyf6jxT9x4n+I0X/caL/SNF/nOg/UvQfJ/qPFP3Hif4jRf9xov9I"
    "0X+c6D9S9B8n+o8U/ceJ/iNF/3Gi/0jRf5zoP1L0Hyf6jxT9x4n+I0X/caL/SNF/nOg/UvQfJ/qP"
    "FP3Hif4jRf9xov9I0X+c6D9S9B8n+o8U/ceJ/iNF/3Gi/0jRf5zoP1L0Hyf6jxT9x4n+I0X/caL/"
    "SNF/nOg/UvQfJ/qPFP3Hif4jRf9xov9I0X+c6D9S9B8n+o8U/ceJ/iNF/3Gi/0jRf5zoP1L0Hyf6"
    "jxT9x4n+I0X/caL/SNF/nOg/UvQfJ/qPFP3Hif4jRf9xov9I0X+c6D9S9B8n+o8U/ceJ/iNF/3Gi"
    "/0jRf5zoP1L0Hyf6jxT9x4n+I0X/caL/SNF/nOg/UvQfJ/qPFP3Hif4jRf9xov9I0X+c6D9S9B8n"
    "+o8U/ceJ/iNF/3Gi/0jRf5zoP1L0Hyf6jxT9x4n+I0X/caL/SNF/nOg/UvQfJ/qPFP3Hif4jRf9x"
    "ov9I0X+c6D9S9B8n+o8U/ceJ/iNF/3Gi/0jRf5zoP1L0Hyf6jxT9x4n+I0X/caL/SNF/nOg/UvQf"
    "J/qPFP3Hif4jRf9xov9I0X+c6D9S9B8n+o8U/ceJ/iNF/3Gi/0jRf5zoP1L0Hyf6jxT9x4n+I0X/"
    "caL/SNF/nOg/UvQfJ/qPFP3Hif4jRf9xov9I0X+c6D9S9B8n+o8U/ceJ/iNF/3Gi/0jRf5zoP1L0"
    "Hyf6jxT9x4n+4/QBYLas1nLXrEUAAAAASUVORK5CYII=";

// A well-formed 200 by 200 opaque green PNG: bigger than the box on both
// axes, so `none` draws it at its intrinsic size and the box clips it.
const std::string s1418_green =
    "data:image/png;base64,"
    "iVBORw0KGgoAAAANSUhEUgAAAMgAAADICAIAAAAiOjnJAAACdElEQVR4nO3OAQkAMBDEsPOvYlJn"
    "4qFQChGQ7S25xw+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+i"
    "xA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+i"
    "xA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+i"
    "xA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+i"
    "xA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+i"
    "xA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+i"
    "xA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+i"
    "xA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+i"
    "xA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+i"
    "xA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+i"
    "xA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA+ixA9i9AEbUq2wPBCISwAAAABJRU5ErkJg"
    "gg==";

TEST(object_fit_and_object_position_paint) {
    using namespace litebird;

    const std::string page_html = std::string(R"HTML(<!doctype html><meta charset=utf-8>
<style>
body { margin:0; font:16px/20px monospace; background:#fff; }
.b { width:160px; background:#dddddd; }
.cell { display:inline-block; vertical-align:top; margin:4px; background:rgb(50,50,60); }
img { width:160px; height:160px; display:block; }
.inline { display:inline; }
</style>
)HTML");
    // A well-formed 40 by 20 PNG in four quadrants: red top-left, green
// top-right, blue bottom-left, yellow bottom-right — Virel's trial page
// shape, so a rounded box that carves the picture's corners shows which
// colour lost (Phase 1418's mend).
const std::string s1418_quad =
    "data:image/png;base64,"
    "iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAANElEQVR4nGO4IyJCNhLZokE2Yhi1"
    "eNTiUYtHLSbbYjmbO2SjZydEyEajFo9aPGrxqMVkIwBIQdiOcpdjMwAAAABJRU5ErkJggg==";

// The boxes, built in the page string so the ids box_of reads are the
    // ones the samples name.
    std::string boxes;
    const char* const fits[] = {
        "object-fit:fill", "object-fit:contain", "object-fit:cover",
        "object-fit:none", "object-fit:scale-down",
        "object-fit:contain; object-position:0% 0%",
        "object-fit:contain; object-position:100% 100%",
        "object-fit:cover; object-position:0% 0%",
        "object-fit:cover; object-position:100% 100%",
    };
    for (int i = 0; i < 9; ++i) {
        boxes += "<div class=b><img id=a" + std::to_string(i) +
                 " src=\"" + s1418_half + "\" style=\"" + fits[i] + "\"></div>";
    }
    const char* const inline_fits[] = {
        "object-fit:contain", "object-fit:none",
        "object-fit:cover;object-position:100% 100%",
    };
    for (int i = 0; i < 3; ++i) {
        boxes += "<div class=b><img id=b" + std::to_string(i) +
                 " class=inline src=\"" + s1418_half + "\" style=\"" + inline_fits[i] + "\"></div>";
    }
    const char* const last_fits[] = {
        "object-fit:scale-down", "object-fit:none",
        "object-fit:contain;object-position:left top",
        "object-fit:contain;object-position:20px 10px",
    };
    const std::string* const last_images[] = {
        &s1418_big, &s1418_green, &s1418_half, &s1418_half,
    };
    for (int i = 0; i < 4; ++i) {
        boxes += "<div class=b><img id=c" + std::to_string(i) +
                 " src=\"" + *last_images[i] + "\" style=\"" + last_fits[i] + "\"></div>";
    }
    // The rounded-box row: the border radius belongs to the box, so a
    // letterboxed or shifted picture keeps crisp corners where the box's
    // edge is straight (the six samples Virel's trial lost before the
    // mend).
    boxes += "<div style=\"height:68px\">";
    const char* const round_fits[] = {
        "object-fit:none; object-position:-10px -4px",
        "object-fit:fill; object-position:20px 15px",
        "border-radius:16px; object-fit:fill",
        "border-radius:16px; object-fit:cover",
        "border-radius:16px; object-fit:contain",
        "border-radius:16px; object-fit:fill; object-position:20px 0px",
    };
    for (int i = 0; i < 6; ++i) {
        boxes += "<img id=d" + std::to_string(i) + " class=\"cell\" src=\"" +
                 s1418_quad + "\" style=\"width:60px;height:60px;" + round_fits[i] + "\">";
    }
    boxes += "</div>";
    const std::string html = page_html + boxes + "</body>";

    auto doc = HtmlParser::parse(html);
    StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 2700.0f);
    auto root = LayoutTree::build(doc, resolver, 800.0f, 2700.0f);
    assert(root);
    const DisplayList list = DisplayList::build(root);
    BitmapRenderer bmp(800, 2700);
    bmp.clear(Color::white());
    bmp.render(list);

    auto box_of = [](const std::shared_ptr<LayoutBox>& root_box, const std::string& id) -> Rect {
        Rect found{};
        bool hit = false;
        std::function<void(const std::shared_ptr<LayoutBox>&)> walk =
            [&](const std::shared_ptr<LayoutBox>& b) {
                if (!b || hit) return;
                if (b->node && b->node->is_element() &&
                    b->node->as_element()->get_attribute("id") == id) {
                    found = b->dimensions.border_box();
                    hit = true;
                    return;
                }
                for (const auto& ch : b->children) walk(ch);
            };
        walk(root_box);
        return found;
    };

    struct Sample {
        const char* box;
        int dx, dy;
        const char* colour;
    };
    // Chromium's pixels, at each box's own coordinates: the box (id), an
    // offset inside it, and the colour the browser put there.
    const Sample samples[] = {
        {"a0", 10, 10, "red"},
        {"a0", 150, 10, "blue"},
        {"a1", 10, 10, "gray"},
        {"a1", 10, 80, "red"},
        {"a1", 150, 80, "blue"},
        {"a2", 10, 10, "red"},
        {"a2", 150, 150, "red"},
        {"a3", 10, 10, "gray"},
        {"a3", 60, 80, "red"},
        {"a3", 110, 80, "blue"},
        {"a4", 10, 10, "gray"},
        {"a4", 60, 80, "red"},
        {"a4", 110, 80, "blue"},
        {"a5", 10, 10, "red"},
        {"a5", 10, 150, "gray"},
        {"a6", 10, 10, "gray"},
        {"a6", 10, 140, "red"},
        {"a7", 10, 10, "red"},
        {"a7", 150, 150, "red"},
        {"a8", 10, 10, "blue"},
        {"a8", 150, 150, "blue"},
        {"b0", 10, 10, "gray"},
        {"b0", 10, 80, "red"},
        {"b0", 150, 80, "blue"},
        {"b1", 10, 10, "gray"},
        {"b1", 60, 80, "red"},
        {"b1", 110, 80, "blue"},
        {"b1", 10, 90, "gray"},
        {"b2", 10, 10, "blue"},
        {"b2", 150, 150, "blue"},
        {"c0", 10, 10, "gray"},
        {"c0", 10, 80, "red"},
        {"c0", 150, 80, "blue"},
        {"c1", 10, 10, "green"},
        {"c1", 150, 150, "green"},
        {"c2", 10, 10, "red"},
        {"c2", 150, 10, "blue"},
        {"c2", 10, 110, "gray"},
        {"c3", 10, 10, "gray"},
        {"c3", 30, 30, "red"},
        {"c3", 150, 30, "blue"},
        {"c3", 30, 70, "gray"},
        {"d4", 2, 17, "red"}, {"d4", 57, 17, "green"},
        {"d4", 2, 42, "blue"}, {"d4", 57, 42, "yellow"},
        {"d5", 22, 2, "red"}, {"d5", 22, 57, "blue"},
        {"d0", 5, 5, "red"}, {"d0", 45, 30, "cell"},
        {"d1", 10, 10, "cell"}, {"d1", 30, 30, "red"}, {"d1", 55, 30, "green"},
        {"d2", 2, 2, "white"}, {"d2", 45, 45, "yellow"},
        {"d3", 10, 10, "red"}, {"d3", 2, 2, "white"}, {"d3", 50, 50, "yellow"},
    };

    auto named = [](const Color& p) -> std::string {
        if (p.r > 200 && p.g < 80 && p.b < 80) return "red";
        if (p.b > 200 && p.r < 80 && p.g < 80) return "blue";
        if (p.r > 200 && p.g > 160 && p.b < 80) return "yellow";
        if (p.g > 120 && p.r < 60 && p.b < 60) return "green";
        if (p.r > 190 && p.r < 235 && p.g > 190 && p.g < 235 && p.b > 190 && p.b < 235)
            return "gray";
        if (p.r == 50 && p.g == 50 && p.b == 60) return "cell";
        if (p.r > 240 && p.g > 240 && p.b > 240) return "white";
        return "rgb(" + std::to_string(p.r) + "," + std::to_string(p.g) + "," +
               std::to_string(p.b) + ")";
    };

    int wrong = 0;
    for (const Sample& s : samples) {
        const Rect box = box_of(root, s.box);
        if (box.width <= 0.0f) {
            std::cerr << "object-fit: the page has no box " << s.box << "\n";
            ++wrong;
            continue;
        }
        const int x = static_cast<int>(box.x) + s.dx;
        const int y = static_cast<int>(box.y) + s.dy;
        const std::string got = named(bmp.get_pixel(x, y));
        if (got != s.colour) {
            std::cerr << "object-fit: " << s.box << " at (" << s.dx << "," << s.dy
                      << ") wants " << s.colour << ", got " << got << "\n";
            ++wrong;
        }
    }
    assert(wrong == 0);
}
