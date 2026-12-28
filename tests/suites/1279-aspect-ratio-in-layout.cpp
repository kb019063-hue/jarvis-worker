// Phase 1279, finding 1279: the layout reads `aspect-ratio` (CSS Sizing 4
// §5) and lets it give a used size where the box's other axis is settled —
// the task row 155's list, measured in Chromium first. A definite width
// takes the transferred height as a floor under the content (`width: 200px;
// aspect-ratio: 16/9` around a 20px line is 112.5 high, and still 300
// around a 300px child); a definite height replaces a block's fill and
// floors an `inline-block`'s shrink-to-fit (`height: 100px; aspect-ratio:
// 16/9` is 177.78 wide, or577.97 where the nowrap line is wider);
// `auto 16/9` behaves as the ratio, `auto` alone as no ratio at all, and a
// ratio of 1 makes a square. `min-height`/`max-height` clamp the transfer
// (the maximum before the minimum, so `min 300 / max 50` is 300), and a
// `border-box` box transfers its border-box number while a content-box one
// transfers the content. On a replaced element a written `<ratio>` without
// `auto` overrides the picture's own (`3/1` on a 96px square with no width
// is 96 by 32), `auto <ratio>` keeps the picture's own, and a percentage
// width inside a shrink-to-fit gets no transfer at all — the containing
// width was measured, so it is not definite.
//
// The empty-box rows also pin the flow: a box the ratio gives a height does
// not collapse through it — `emp` is 112.5 tall and `emp2` sits at y122.5
// under it, where an auto-height empty box would collapse and put `emp2` at
// y0.
//
// The oracle is Chromium 158.0.8127.0, measured on 20 December 2026 with
// the install `make diff-selectors` uses (`build/reference`), page by page
// and then on this page whole. Every expected number is Chromium's as its
// probe printed it. The engine is compared within 0.05px: Chromium's
// layout units round `177.777...` to `177.77` where the engine prints
// `177.78`, and three rows' widths are text measures that differ by 0.01
// (`k1` 4.81 against 4.82, `w` and `fi` 9.64 against 9.63) — all inside
// the tolerance, none inside a decision.

// A well-formed 96 by 96 PNG: the picture `j`, `j2`, `t` and `u` are sized
// from, at file scope because the page string is built once.
const std::string s1279_image =
    "data:image/png;base64,"
    "iVBORw0KGgoAAAANSUhEUgAAAGAAAABgCAIAAABt+uBvAAABC0lEQVR4nO3OMQ0AIAAEsfdv"
    "Ghyw9gaSCujO9j34QZwfxPlBnB/E+UGcH8T5QZwfxPlBnB/E+UGcH8T5QZwfxPlBnB/E+UGc"
    "H8T5QZwfxPlBnB/E+UGcH8T5QZwfxPlBnB/E+UGcH8T5QZwfxPlBnB/E+UGcH8T5QZwfxPlB"
    "nB/E+UGcH8T5QZwfxPlBnB/E+UGcH8T5QZwfxPlBnB/E+UGcH8T5QZwfxPlBnB/E+UGcH8T5"
    "QZwfxPlBnB/E+UGcH8T5QZwfxPlBnB/E+UGcH8T5QZwfxPlBnB/E+UGcH8T5QZwfxPlBnB/E"
    "+UGcH8T5QZwfxPlBnB/E+UGcH8T5QZwfxPlBnB/E+UHcBWwZ3g5gacwjAAAAAElFTkSuQmCC";

TEST(aspect_ratio_is_read_in_layout) {
    using namespace litebird;

    const std::string page_html = std::string(R"HTML(<!doctype html><meta charset=utf-8>
<style>
body { margin:0; font:16px/20px monospace; }
div { background:#eef; }
img { display:block; }
</style>
<div id=emp style="width:200px; aspect-ratio:16/9"></div>
<div id=emp2 style="width:200px; aspect-ratio:16/9; margin:10px 0"></div>
<div id=a style="width:200px; aspect-ratio:16/9">x</div>
<div id=b style="height:100px; aspect-ratio:16/9">x</div>
<div id=b2 style="display:inline-block; height:100px; aspect-ratio:16/9">x</div>
<div id=c style="width:200px; aspect-ratio:auto 16/9">x</div>
<div id=d style="width:200px; aspect-ratio:auto">x</div>
<div id=e style="width:200px; aspect-ratio:1">x</div>
<div id=f style="width:200px; aspect-ratio:16/9; min-height:200px">x</div>
<div id=g style="width:200px; aspect-ratio:16/9; max-height:50px">x</div>
<div id=h style="box-sizing:border-box; width:200px; padding:20px; border:10px solid #000; aspect-ratio:16/9">x</div>
<div id=i style="width:200px; padding:20px; border:10px solid #000; aspect-ratio:16/9">x</div>
<img id=j src=")HTML" + s1279_image + R"HTML(" style="width:200px; aspect-ratio:3/1">
<img id=j2 src=")HTML" + s1279_image + R"HTML(" style="width:200px">
<div id=k style="display:inline-block"><div id=k1 style="width:50%; aspect-ratio:2/1; background:#efe">x</div></div>
<div id=m style="height:100px; aspect-ratio:16/9; max-width:100px">x</div>
<div id=n style="width:200px">x</div>
<div id=o style="aspect-ratio:16/9">x</div>
<div id=p style="width:300px"><div id=p1 style="aspect-ratio:16/9">x</div></div>
<div id=q style="height:100px; aspect-ratio:16/9; min-width:400px">x</div>
<div id=r style="width:400px"><div id=r1 style="width:50%; aspect-ratio:2/1">x</div></div>
<div id=s style="width:400px"><div id=s1 style="width:100%; aspect-ratio:2/1">x</div></div>
<img id=t src=")HTML" + s1279_image + R"HTML(" style="width:200px; aspect-ratio:auto 3/1">
<img id=u src=")HTML" + s1279_image + R"HTML(" style="aspect-ratio:3/1">
<div id=v style="width:200px; aspect-ratio:16/9; box-sizing:border-box; height:112.5px">x</div>
<div id=w style="display:inline-block; aspect-ratio:16/9">x</div>
<div id=x style="width:200px; aspect-ratio:16/9; padding-top:10px; padding-bottom:10px">x</div>
<div id=k2 style="display:inline-block; width:200px"><div id=k21 style="width:50%; aspect-ratio:2/1">x</div></div>
<div id=k3 style="width:800px"><div id=k31 style="width:50%; aspect-ratio:2/1">x</div></div>
<div id=y1 style="width:200px; aspect-ratio:16/9"><div style="height:300px; background:#fec">tall</div></div>
<div id=z1 style="display:inline-block; height:100px; aspect-ratio:16/9"><span style="white-space:nowrap">xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx</span></div>
<div id=m1 style="width:200px; aspect-ratio:16/9; min-height:300px; max-height:50px">x</div>
<div id=m2 style="height:100px; aspect-ratio:16/9; width:auto; margin-left:auto; margin-right:auto">x</div>
<div id=bw style="height:100px; aspect-ratio:16/9"><div style="height:40px; background:#cfc">child</div></div>
<div id=fiw style="display:flex"><div id=fi style="aspect-ratio:16/9">x</div></div>
<div id=giw style="display:grid; grid-template-columns:200px"><div id=gi style="aspect-ratio:16/9">x</div></div>
<div id=ib style="display:inline-block; width:200px; aspect-ratio:16/9">x</div>
</body>)HTML");

    // A document that holds this page and nothing else: the page `TestPage`
    // would load by default is an empty one, and a second `load` appends
    // beside it rather than replacing it — two bodies, no layout for this
    // page's boxes (the same read suite 990 makes).
    TestPage page(TestPage::WithUrl{});
    // The oracle's viewport: Chromium ran headless at 800 by 600
    // (`tools/watch/chrome.sh`), and a box that fills the containing block
    // (`o`) is as wide as the viewport says — the default 1024 would make
    // every row after it 126px taller and shift the rest of the page.
    page.document().set_viewport_size(800.0f, 600.0f);
    page.load(page_html);
    const std::string got = page.js.eval(R"JS(
        (function () {
            var ids = ["emp","emp2","a","b","b2","c","d","e","f","g","h","i","j","j2",
                       "k1","m","n","o","p1","q","r1","s1","t","u","v","w","x",
                       "k21","k31","y1","z1","m1","m2","bw","fi","gi","ib"];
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
        "emp:200,112.5,0,0",
        "emp2:200,112.5,0,122.5",
        "a:200,112.5,0,245",
        "b:177.77,100,0,357.5",
        "b2:177.77,100,0,457.5",
        "c:200,112.5,0,557.5",
        "d:200,20,0,670",
        "e:200,200,0,690",
        "f:200,200,0,890",
        "g:200,50,0,1090",
        "h:200,112.5,0,1140",
        "i:260,172.5,0,1252.5",
        "j:200,66.66,0,1425",
        "j2:200,200,0,1491.66",
        "k1:4.81,20,0,1691.66",
        "m:100,100,0,1711.66",
        "n:200,20,0,1811.66",
        "o:800,450,0,1831.66",
        "p1:300,168.75,0,2281.66",
        "q:400,100,0,2450.41",
        "r1:200,100,0,2550.41",
        "s1:400,200,0,2650.41",
        "t:200,200,0,2850.41",
        "u:96,32,0,3050.41",
        "v:200,112.5,0,3082.41",
        "w:9.64,20,0,3194.91",
        "x:200,132.5,0,3214.91",
        "k21:100,50,0,3347.41",
        "k31:400,200,0,3397.41",
        "y1:200,300,0,3597.41",
        "z1:577.97,100,0,3897.41",
        "m1:200,300,0,3997.41",
        "m2:177.77,100,311.11,4297.41",
        "bw:177.77,100,0,4397.41",
        "fi:9.64,20,0,4497.41",
        "gi:200,112.5,0,4517.41",
        "ib:200,112.5,0,4629.91",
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
            std::cerr << "aspect-ratio: " << name << ": the page has no such row\n";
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
                std::cerr << "aspect-ratio: " << name << ": want " << want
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
