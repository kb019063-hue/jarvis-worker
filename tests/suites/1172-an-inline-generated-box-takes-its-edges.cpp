// Phase 1172, finding 1172: an inline generated box participates in its
// host's inline formatting context with its horizontal margins, padding and
// border, including when its generated content is empty.
TEST(an_inline_generated_box_takes_its_edges) {
    using namespace litebird;

    TestPage page(TestPage::Built([](litebird::Document& d) { d.set_url("https://example.test/"); }));
    page.load(R"HTML(<!doctype html>
<style>
  body { margin: 0; font: 16px/20px monospace; }
  .shrink { display: inline-block; }
  #text-edges::before { content: "x"; display: inline; padding: 4px; border: 1px solid #000; }
  #text-edge-control::before { content: "x"; display: inline; }
  #empty-edges::before { content: ""; display: inline; padding: 4px; border: 1px solid #000; }
  #empty-margin::before { content: ""; display: inline; margin: 0 5px; padding: 4px; border: 1px solid #000; }
  #margin-before::before, #margin-after::after, #empty-margin-only::before {
    content: ""; display: inline; margin: 0 5px;
  }
  #line-margin::before, #nested-host::before { content: ""; display: inline; margin: 0 5px; }
  #line-real span:first-child { margin: 0 5px; }
  #narrow-line { width: 0; }
  #narrow-before, #narrow-control, #narrow-after { display: inline-block; }
  #narrow-before::before, #narrow-after::after { content: ""; display: inline; margin: 0 5px; }
  #real-control span { padding: 4px; border: 1px solid #000; }
</style>
<div id="text-edges" class="shrink">host</div>
<div id="text-edge-control" class="shrink">host</div>
<div id="empty-edges" class="shrink">host</div>
<div id="empty-control" class="shrink">host</div>
<div id="empty-margin" class="shrink">host</div>
<div id="margin-before" class="shrink">host</div>
<div id="margin-after" class="shrink">host</div>
<div id="empty-margin-only" class="shrink"></div>
<div id="narrow-line"><span id="narrow-before">host</span><span id="narrow-control">host</span><span id="narrow-after">host</span></div>
<div id="line-margin"><span id="line-margin-text">host</span></div>
<div id="line-real"><span></span><span id="line-real-text">host</span></div>
<div><span id="nested-host"><span id="nested-text">host</span></span></div>
<div id="real-control" class="shrink"><span></span>host</div>
</body></html>)HTML");

    auto width = [&page](const char* id) {
        return static_cast<float>(page.js.eval(
            "document.getElementById('" + std::string(id) + "').getBoundingClientRect().width").to_number());
    };
    auto assert_near = [](float got, float want, const char* what) {
        if (got < want - 0.1f || got > want + 0.1f) {
            std::cerr << what << ": got " << got << ", want " << want << "\n";
            assert(false);
        }
    };

    // Chromium 158 measures 58.17px for the text case: padding and border
    // add 10px over the same generated text without edges.
    assert_near(width("text-edges") - width("text-edge-control"), 10.0f,
                "text generated box edges");
    // Empty inline pseudo-elements retain their box and horizontal edges;
    // the real-span control has the same measured 48.53px width in Chromium.
    assert_near(width("empty-edges"), width("real-control"), "empty generated box edges");
    // Chromium measures 58.53px with margins, 10px beyond the same padded box.
    assert_near(width("empty-margin") - width("empty-edges"), 10.0f,
                "empty generated box margins");
    assert_near(width("margin-before") - width("empty-control"), 10.0f,
                "margin-only generated before box");
    assert_near(width("margin-after") - width("empty-control"), 10.0f,
                "margin-only generated after box");
    assert_near(width("empty-margin-only"), 10.0f, "empty host with margin-only generated box");
    // At a zero-width containing block, min-content must include both margins
    // of an empty inline pseudo before or after an unbreakable word.
    assert_near(width("narrow-before") - width("narrow-control"), 10.0f,
                "min-content includes before pseudo margins");
    assert_near(width("narrow-after") - width("narrow-control"), 10.0f,
                "min-content includes after pseudo margins");
    // Margins advance text in an ordinary line and inside an inline host just
    // as they do on a real empty inline element.
    auto left = [&page](const char* id) {
        return static_cast<float>(page.js.eval(
            "document.getElementById('" + std::string(id) + "').getBoundingClientRect().left").to_number());
    };
    assert_near(left("line-margin-text"), 10.0f, "generated margins before line text");
    assert_near(left("line-real-text"), 10.0f, "real margins before line text");
    assert_near(left("nested-text"), 10.0f, "generated margins in inline host");
    // A real empty inline element is the control for the generated box.
    assert_near(width("real-control"), width("empty-edges"), "real inline edge control");
}
