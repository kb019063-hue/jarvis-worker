// Phase 1263, finding 1263: a line that holds an atomic inline took its
// strut's descent from the face's fractional metrics. At 16px monospace
// `FontRenderer::css_baseline_offset` answered 15.54px where Chromium 158's
// strut is a whole pixel below the top of the line -- 15 at `16px/20px`, 15 at
// `line-height: 19px`, 16 at `21px` -- so a 20px inline-block on the baseline
// made a 24.46px line where the browser makes 25px, and 12.54px against 13px
// at 10px/12px.
//
// The baseline is a whole pixel below the top of the line box now, in the one
// function layout and the painter both read. Every number below was measured
// in Chromium 158.0.8127.0 with `tools/reference/reference_boxes.cjs` on this
// page, and then read back out of this engine with `--run-script`; seven hosts
// and the `y` each one starts at, so a host that keeps its height and moves its
// neighbour is a failure too.
TEST(a_line_box_with_a_tall_atomic_inline_is_chromiums) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>html, body { margin: 0; padding: 0 } div { font: 16px monospace }</style>
<div id="n20" style="line-height:20px">x<span style="display:inline-block;height:20px"></span></div>
<div id="n21" style="line-height:21px">x<span style="display:inline-block;height:20px"></span></div>
<div id="n19" style="line-height:19px">x<span style="display:inline-block;height:20px"></span></div>
<div id="nnorm">x<span style="display:inline-block;height:20px"></span></div>
<div id="n10" style="font:10px/12px monospace">x<span style="display:inline-block;height:10px"></span></div>
<div id="ntxt" style="line-height:20px">x<span style="display:inline-block">w</span></div>
<div id="nover" style="line-height:20px">x<span style="display:inline-block;height:20px;overflow:hidden">w</span></div>
)HTML";

    const char* const MEASURE = R"JS((function () {
  var ids = ['n20', 'n21', 'n19', 'nnorm', 'n10', 'ntxt', 'nover'];
  var out = [];
  for (var i = 0; i < ids.length; i++) {
    var r = document.getElementById(ids[i]).getBoundingClientRect();
    out.push(ids[i] + ':' + (Math.round(r.height * 1000) / 1000) + '@' +
             (Math.round(r.y * 1000) / 1000));
  }
  return out.join('\n');
})())JS";

    TestPage page(TestPage::WithUrl{});
    page.load(PAGE);
    const std::string got = page.js.eval(MEASURE).to_string();

    const auto row_of = [&](const std::string& name) {
        const std::string prefix = name + ":";
        const std::size_t at = got.find(prefix);
        if (at == std::string::npos) return std::string();
        const std::size_t end = got.find('\n', at);
        return got.substr(at + prefix.size(),
                          end == std::string::npos ? std::string::npos : end - at - prefix.size());
    };

    // Chromium's answers: `height@y`, measured on this page.
    if (row_of("n20") != "25@0") std::fprintf(stderr, "      got: %s\n", got.c_str());
    assert(row_of("n20") == "25@0");      // 20 + 5: the strut's descent below
    assert(row_of("n21") == "25@25");     // 20 + 5 again at a 21px line-height
    assert(row_of("n19") == "24@50");     // 20 + 4 at 19px
    assert(row_of("nnorm") == "24@74");   // and at the face's own `normal`, 19
    assert(row_of("n10") == "13@98");     // 10 + 3 at 10px/12px
    assert(row_of("ntxt") == "20@111");   // the box's own text is its baseline
    assert(row_of("nover") == "25@131");  // `overflow: hidden`: its bottom edge

    // The painter is handed the same baseline: a `DrawTextCommand` of the
    // 16px/20px monospace line sits 15px below the top of its box, where the
    // face's own metrics put it at 15.54.
    {
        auto doc = HtmlParser::parse(
            "<!doctype html><style>body{margin:0}div{font:16px/20px monospace}</style>"
            "<div>x</div>");
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 400.0f, 300.0f);
        auto root = LayoutTree::build(doc, resolver, 400.0f, 300.0f);
        assert(root);
        const DisplayList list = DisplayList::build(root);
        bool found = false;
        for (const auto& command : list.commands()) {
            const auto* text = std::get_if<DrawTextCommand>(&command);
            if (!text || text->text != "x") continue;
            found = true;
            assert(text->baseline_offset == 15.0f);
        }
        assert(found && "the letter is painted");
    }
    std::printf("      [1263] the strut's baseline is whole pixels: 25, 25, 24, 24, 13, 20, 25\n");
}
