// Phase 1263, finding 1263: a line that holds an atomic inline took its
// strut's descent from the face's fractional metrics. At 16px/20px monospace
// `FontRenderer::css_baseline_offset` answers 15.54px where Chromium 158's
// strut is 15px above the baseline and 5px below it -- its face metrics are
// whole pixels -- so a 20px inline-block on the baseline made a 24.46px line
// where the browser makes 25px, and 12.54px against 13px at 10px/12px.
//
// The baseline is a whole pixel below the top of the line box now, in the one
// function layout and the painter both read. The answers below are the ones
// the task records (docs/tasks/990-a-line-box-with-a-tall-atomic-inline-is-
// taller-than-chromiums.md), measured against Chromium 158.0.8127.0 on
// `86fbc10e3`; the last two rows are the same rule read two ways.
TEST(a_line_box_with_a_tall_atomic_inline_is_chromiums) {
    using namespace litebird;

    const char* const PAGE = R"HTML(<!doctype html>
<meta charset="utf-8">
<style>body { margin: 0 } div { font: 16px/20px monospace }</style>
<div id="a">x<span style="display:inline-block;height:20px"></span></div>
<div id="b">x<span style="display:inline-block;height:20px;overflow:hidden"><div>y</div></span></div>
<div id="c">x<span style="display:inline-block">w</span></div>
<div id="d" style="font:10px/12px monospace">x<span style="display:inline-block;height:10px"></span></div>
<div id="e">x</div>
<div id="f">x<span style="display:inline-block;height:20px;overflow:hidden">w</span></div>
)HTML";

    const char* const MEASURE = R"JS((function () {
  var ids = ['a', 'b', 'c', 'd', 'e', 'f'];
  var out = [];
  for (var i = 0; i < ids.length; i++) {
    var r = document.getElementById(ids[i]).getBoundingClientRect();
    out.push(ids[i] + ':h=' + (Math.round(r.height * 1000) / 1000));
  }
  return out.join('\n');
})())JS";

    TestPage page(TestPage::WithUrl{});
    page.load(PAGE);
    const std::string got = page.js.eval(MEASURE).to_string();

    const auto height_of = [&](const std::string& name) {
        const std::string prefix = name + ":h=";
        const std::size_t at = got.find(prefix);
        if (at == std::string::npos) return std::string();
        const std::size_t end = got.find('\n', at);
        return got.substr(at + prefix.size(),
                          end == std::string::npos ? std::string::npos : end - at - prefix.size());
    };

    // Row 1: a 20px inline-block on the baseline, with a 20px line-height.
    assert(height_of("a") == "25");
    // Row 2: the same block behind `overflow: hidden`, holding a block of its
    // own -- its baseline is its bottom margin edge either way.
    assert(height_of("b") == "25");
    // Row 3: an inline-block with text of its own keeps the line at 20px: its
    // baseline is the baseline of the text inside it, which is whole-pixel too.
    assert(height_of("c") == "20");
    // Row 4: the same two numbers at 10px/12px -- 10 + (12 - 9) = 13.
    assert(height_of("d") == "13");
    // Row 5: a line of text alone is its line-height, unchanged.
    assert(height_of("e") == "20");
    // Row 6: `overflow: hidden` on an inline-block that has text of its own --
    // its baseline is its bottom margin edge, so the line is the same 25px.
    assert(height_of("f") == "25");

    // The painter is handed the same baseline: a `DrawTextCommand` of the
    // 16px/20px monospace line sits 15px below the top of its box.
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
            if (const auto* text = std::get_if<DrawTextCommand>(&command)) {
                if (text->text != "x") continue;
                found = true;
                assert(text->baseline_offset == 15.0f);
            }
        }
        assert(found && "the letter is painted");
    }
    std::printf("      [1263] a line box's baseline is whole pixels: 25, 25, 20, 13, 20, 25\n");
}
