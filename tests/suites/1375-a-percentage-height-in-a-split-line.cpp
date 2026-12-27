// Phase 1375, finding 1375: a percentage height on an inline-level box —
// a picture or an `inline-block` — is a share of the containing block's
// height (CSS 2.1 §10.5), and the anonymous block that a block-level
// sibling's arrival wraps the inline run into (§9.2.2.1) does not swallow
// that share: the box's height is its content's and was never declared,
// and Chromium 158 keeps resolving the children's percentage against the
// height *it* was laid out against. `height: 50%` on a picture in a
// 300px-tall block beside a plain `<div>` is 150 there and was 100 here
// (the ratio's transfer of the declared width), an `inline-block` of the
// same declaration was its text's 19, and with no width declared the
// picture fell back to its intrinsic 40 by 20. The share was also never
// handed to an atomic inline at all — an `inline-block` alone in a 300px
// block, with no split anywhere near it, was 19 tall where Chromium 158
// has 150.
//
// What must NOT change is just as pinned: a real block whose height is
// content's (the `c3` middle div, the `c2` outer) still makes the share
// indefinite, so the picture takes its ratio's transfer of the declared
// width instead (200 by 100) — Chromium 158 answers the same, and the
// rule is the containing block's own height, not the nearest declared
// ancestor's. A declared height with both axes set keeps the declaration
// (`c7` 200 by 60), a `max-height` still clamps the share (`c11` 200 by
// 100), and one declared dimension still takes the other from the
// picture's intrinsic ratio (`c8` 200 by 100, `c9` the 96px square
// 200 by 200).
//
// The oracle is Chromium 158.0.0 (the install `tools/watch/chrome.sh`
// puts in `build/reference`), measured page by page on 23 December 2026
// with `--files`, so the pictures' file URLs resolved. Every expected
// number is Chromium's as its probe printed it: width, height, x and y.
// The engine is compared within 0.05px, the tolerance suite 1279 chose
// for the same reason (Chromium's layout units round where the engine
// prints full).

// A well-formed 40 by 20 PNG (2:1) and a 96 by 96 PNG, at file scope
// because the page string is built once.
const std::string s1375_image40 =
    "data:image/png;base64,"
    "iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAI0lEQVR4nGNgaGAYGDRq8ajF"
    "oxaPWjxq8ajFoxaPWjxyLAYAGEGQEP72SvUAAAAASUVORK5CYII=";

const std::string s1375_image96 =
    "data:image/png;base64,"
    "iVBORw0KGgoAAAANSUhEUgAAAGAAAABgCAIAAABt+uBvAAAAMklEQVR4nO3BMQEAAADCoPVP"
    "bQ0PoAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAgBcDbGAAAVwixpAAAAAASUVORK5CYII=";

TEST(percentage_heights_of_inline_level_boxes) {
    using namespace litebird;

    const std::string page_html = std::string(R"HTML(<!doctype html><meta charset=utf-8>
<style>
body { margin:0; font:16px/20px monospace; }
div { background:#eef; }
img { display:block; }
span { background:#efe; }
</style>
<div id=c1 style="width:400px;height:300px"><img id=c1i src=")HTML" + s1375_image40 + R"HTML(" style="width:200px;height:50%"><div>plain</div></div>
<div id=c2 style="width:400px"><img id=c2i src=")HTML" + s1375_image40 + R"HTML(" style="width:200px;height:50%"><div>plain</div></div>
<div id=c3 style="width:400px;height:300px"><div style="width:100%"><img id=c3i src=")HTML" + s1375_image40 + R"HTML(" style="width:200px;height:50%"><div>plain</div></div></div>
<div id=c4 style="width:400px;height:300px"><span id=c4i style="display:inline-block;width:200px;height:50%">ib</span></div>
<div id=c5 style="width:400px;height:300px"><span id=c5i style="display:inline-block;width:200px;height:50%">ib</span><div>plain</div></div>
<div id=c6 style="width:400px;height:300px"><img id=c6i src=")HTML" + s1375_image40 + R"HTML(" style="height:50%"><div>plain</div></div>
<div id=c7 style="width:400px;height:300px"><img id=c7i src=")HTML" + s1375_image40 + R"HTML(" style="width:50%;height:60px"><div>plain</div></div>
<div id=c8 style="width:400px;height:300px"><img id=c8i src=")HTML" + s1375_image40 + R"HTML(" style="width:200px"></div>
<div id=c9 style="width:400px;height:300px"><img id=c9i src=")HTML" + s1375_image96 + R"HTML(" style="width:200px"><div>plain</div></div>
<div id=c10 style="width:400px;height:300px"><img id=c10i src=")HTML" + s1375_image96 + R"HTML(" style="width:200px;height:50%"><div>plain</div></div>
<div id=c11 style="width:400px;height:300px"><img id=c11i src=")HTML" + s1375_image40 + R"HTML(" style="width:200px;height:50%;max-height:100px"><div>plain</div></div>
</body>)HTML");

    // A document that holds this page and nothing else: the page `TestPage`
    // would load by default is an empty one, and a second `load` appends
    // beside it rather than replacing it (the same read suites 990 and
    // 1279 make).
    TestPage page(TestPage::WithUrl{});
    // The oracle's viewport: Chromium ran headless at 800 by 600
    // (`tools/watch/chrome.sh --files`), and the default 1024 would be a
    // different page than the one the numbers were measured on.
    page.document().set_viewport_size(800.0f, 600.0f);
    page.load(page_html);
    const std::string got = page.js.eval(R"JS(
        (function () {
            var ids = ["c1i","c2i","c3i","c4i","c5i","c6i","c7i","c8i","c9i","c10i","c11i"];
            var out = [];
            for (var i = 0; i < ids.length; i++) {
                var el = document.getElementById(ids[i]);
                if (!el) { out.push(ids[i] + ":missing"); continue; }
                var r = el.getBoundingClientRect();
                out.push(ids[i] + ":" + (Math.round(r.width*100)/100) + "," +
                         (Math.round(r.height*100)/100) + "," +
                         (Math.round(r.x*100)/100) + "," + (Math.round(r.y*100)/100));
            }
            return out.join("\n");
        })()
    )JS").to_string();

    // Chromium's answers, width, height, x and y, as its probe printed them.
    const char* const EXPECTED[] = {
        "c1i:200,150,0,0",
        "c2i:200,100,0,300",
        "c3i:200,100,0,420",
        "c4i:200,150,0,720",
        "c5i:200,150,0,1020",
        "c6i:300,150,0,1320",
        "c7i:200,60,0,1620",
        "c8i:200,100,0,1920",
        "c9i:200,200,0,2220",
        "c10i:200,150,0,2520",
        "c11i:200,100,0,2820",
    };

    const auto line_of = [&](const std::string& name) {
        const std::string prefix = name + ":";
        std::size_t at = 0;
        while (at < got.size()) {
            const std::size_t end = got.find('\n', at);
            const std::string line =
                got.substr(at, end == std::string::npos ? std::string::npos : end - at);
            if (line.compare(0, prefix.size(), prefix) == 0) return line;
            if (end == std::string::npos) break;
            at = end + 1;
        }
        return std::string();
    };

    int wrong = 0;
    for (const char* expected : EXPECTED) {
        const std::string want(expected);
        const std::string name = want.substr(0, want.find(':'));
        const std::string line = line_of(name);
        if (line.empty()) {
            std::cerr << "percentage-height: " << name << ": the page has no such row\n";
            ++wrong;
            continue;
        }
        std::size_t at = want.find(':') + 1;
        std::size_t got_at = line.find(':') + 1;
        while (at <= want.size()) {
            const std::size_t comma = want.find(',', at);
            const std::string field =
                want.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
            const std::size_t gcomma =
                (got_at == std::string::npos) ? std::string::npos : line.find(',', got_at);
            const std::string got_field =
                (got_at == std::string::npos || got_at > line.size())
                    ? std::string()
                    : line.substr(got_at, gcomma == std::string::npos
                                            ? std::string::npos
                                            : gcomma - got_at);
            const double want_value = std::stod(field);
            double got_value = 0.0;
            try {
                got_value = std::stod(got_field);
            } catch (...) {
                got_value = want_value + 1000.0;
            }
            if (std::fabs(got_value - want_value) > 0.05) {
                std::cerr << "percentage-height: " << name << ": want " << want
                          << ", got " << line << "\n";
                ++wrong;
                break;
            }
            if (comma == std::string::npos) break;
            at = comma + 1;
            got_at = gcomma == std::string::npos ? std::string::npos : gcomma + 1;
        }
    }
    assert(wrong == 0);
}
