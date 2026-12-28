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
  #none-edge::before, #normal-edge::after {
    display: inline; padding: 0 20px; margin: 0 20px; border: 5px solid #000;
  }
  #none-edge::before { content: none; }
  #normal-edge::after { content: normal; }
  #text-edges::before { content: "x"; display: inline; padding: 4px; border: 1px solid #000; }
  #text-edge-control::before { content: "x"; display: inline; }
  #empty-edges::before { content: ""; display: inline; padding: 4px; border: 1px solid #000; }
  #empty-margin::before { content: ""; display: inline; margin: 0 5px; padding: 4px; border: 1px solid #000; }
  #margin-before::before, #margin-after::after, #empty-margin-only::before {
    content: ""; display: inline; margin: 0 5px;
  }
  #between-generated::before, #between-shrink-pseudo::before {
    content: ""; display: inline; margin: 0 5px;
  }
  #line-margin::before, #nested-host::before, #nested-margin-pseudo::before,
  #empty-nested-margin-pseudo::before, #sibling-pseudo::before, #sibling-after-pseudo::after,
  #wrap-margin::before { content: ""; display: inline; margin: 0 5px; }
  #line-real span:first-child { margin: 0 5px; }
  #narrow-line { width: 0; }
  .wrap-lines { width: 60px; }
  .narrow-generated { width: 70px; }
  .edge-no-wrap::before {
    content: "AB"; display: inline; padding: 0 6px; border: 2px solid #000;
  }
  .narrow-inline-block { display: inline-block; width: 70px; }
  .narrow-float { float: left; width: 70px; }
  .narrow-flex { display: flex; width: 70px; }
  .narrow-grid { display: grid; grid-auto-flow: column; width: 70px; }
  .narrow-absolute { position: absolute; top: 0; left: 0; width: 70px; }
  .line-context { width: 70px; }
  #none-flex, #none-flex-control { display: flex; width: 200px; }
  #none-grid, #none-grid-control { display: grid; grid-auto-flow: column; width: 200px; }
  #none-flex::before, #none-grid::before {
    display: inline; padding: 0 20px; margin: 0 20px; border: 5px solid #000;
  }
  #none-flex::before, #none-grid::before { content: none; }
  #owner-rect-margin::before, #owner-rect-empty::before {
    content: ""; display: inline; margin: 0 10px;
  }
  #narrow-before, #narrow-control, #narrow-after { display: inline-block; }
  #narrow-before::before, #narrow-after::after {
    content: ""; display: inline; margin: 0 5px;
  }
  #real-control span { padding: 4px; border: 1px solid #000; }
</style>
<div id="none-edge" class="shrink">host</div>
<div id="none-control" class="shrink">host</div>
<div id="normal-edge" class="shrink">host</div>
<div id="normal-control" class="shrink">host</div>
<div id="text-edges" class="shrink">host</div>
<div id="text-edge-control" class="shrink">host</div>
<div id="empty-edges" class="shrink">host</div>
<div id="empty-control" class="shrink">host</div>
<div id="empty-margin" class="shrink">host</div>
<div id="margin-before" class="shrink">host</div>
<div id="margin-after" class="shrink">host</div>
<div id="empty-margin-only" class="shrink"></div>
<div id="narrow-line"><span id="narrow-before">host</span><span id="narrow-control">host</span><span id="narrow-after">host</span></div>
<div id="narrow-edge-line" class="narrow-generated"><span id="narrow-edge-word" class="edge-no-wrap">word</span><span id="narrow-edge-tail">Z</span></div>
<div id="narrow-edge-inline-block" class="narrow-inline-block"><span id="ib-edge-word" class="edge-no-wrap">word</span><span id="ib-edge-tail">Z</span></div>
<div style="clear:both"></div>
<div id="narrow-edge-float" class="narrow-float"><span id="float-edge-word" class="edge-no-wrap">word</span><span id="float-edge-tail">Z</span></div>
<div style="clear:both"></div>
<div id="narrow-edge-flex" class="narrow-flex"><div class="line-context"><span id="flex-edge-word" class="edge-no-wrap">word</span><span id="flex-edge-tail">Z</span></div></div>
<div id="narrow-edge-grid" class="narrow-grid"><div class="line-context"><span id="grid-edge-word" class="edge-no-wrap">word</span><span id="grid-edge-tail">Z</span></div></div>
<div style="display:table"><div class="line-context" style="display:table-cell"><span id="cell-edge-word" class="edge-no-wrap">word</span><span id="cell-edge-tail">Z</span></div></div>
<div id="absolute-context" style="position:relative;height:30px"><div id="narrow-edge-absolute" class="narrow-absolute"><span id="abs-edge-word" class="edge-no-wrap">word</span><span id="abs-edge-tail">Z</span></div></div>
<div id="none-flex"><span id="none-flex-child">host</span></div>
<div id="none-flex-control"><span id="none-flex-control-child">host</span></div>
<div id="none-grid"><span id="none-grid-child">host</span></div>
<div id="none-grid-control"><span id="none-grid-control-child">host</span></div>
<div><span id="owner-rect-control">word</span> <span id="owner-rect-margin">word</span></div>
<div id="owner-rect-shrink" class="shrink"><span id="owner-rect-empty"></span>x</div>
<div id="owner-rect-text-control" class="shrink">x</div>
<div><span>left</span><span id="between-control-owner"></span><span id="between-control">right</span></div>
<div><span>left</span><span id="between-generated"></span><span id="between-margin">right</span></div>
<div id="between-shrink-control" class="shrink">left<span></span>right</div>
<div id="between-shrink" class="shrink">left<span id="between-shrink-pseudo"></span>right</div>
<div id="line-margin"><span id="line-margin-text">host</span></div>
<div id="line-real"><span></span><span id="line-real-text">host</span></div>
<div id="sibling-line"><span id="sibling-pseudo"></span><span id="sibling-text">host</span></div>
<div id="sibling-after-line"><span id="sibling-after-pseudo"></span><span id="after-sibling-text">host</span></div>
<div><span id="nested-host"><span id="nested-text">host</span></span></div>
<div id="nested-margin-control" class="shrink"><span></span>host</div>
<div id="nested-margin" class="shrink"><span id="nested-margin-pseudo"></span>host</div>
<div id="empty-nested-margin" class="shrink"><span id="empty-nested-margin-pseudo"></span></div>
<div class="wrap-lines"><span id="wrap-control">host</span> <span id="tail-control">x</span></div>
<div class="wrap-lines"><span id="wrap-margin">host</span> <span id="tail-margin">x</span></div>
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

    assert_near(width("none-edge"), width("none-control"),
                "content none does not generate a box with edges");
    assert_near(width("normal-edge"), width("normal-control"),
                "content normal does not generate a box with edges");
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
    auto top = [&page](const char* id) {
        return static_cast<float>(page.js.eval(
            "document.getElementById('" + std::string(id) + "').getBoundingClientRect().top").to_number());
    };
    auto height = [&page](const char* id) {
        return static_cast<float>(page.js.eval(
            "document.getElementById('" + std::string(id) + "').getBoundingClientRect().height").to_number());
    };
    assert_near(width("between-generated"), 10.0f,
                "empty generated inline owner rect contains its generated margins");
    assert_near(width("between-control-owner"), 0.0f, "empty inline control owner rect");
    assert_near(left("between-margin") - left("between-control"), 10.0f,
                "empty generated inline margins between surrounding text");
    assert_near(width("between-shrink") - width("between-shrink-control"), 10.0f,
                "empty generated inline margins add to a shrink-to-fit text line");
    assert_near(left("line-margin-text"), 10.0f, "generated margins before line text");
    assert_near(left("line-real-text"), 10.0f, "real margins before line text");
    assert_near(left("sibling-text"), 10.0f, "empty inline owner's pseudo margins before sibling text");
    assert_near(left("after-sibling-text"), 10.0f, "empty inline owner's pseudo margins after sibling text");
    assert_near(left("nested-text"), 10.0f, "generated margins in inline host");
    assert_near(top("tail-control"), top("wrap-control"), "control words fit on the same line");
    assert(top("tail-margin") > top("wrap-margin"));
    assert_near(top("narrow-edge-tail"), top("narrow-edge-word"),
                "unspaced text does not wrap at generated inline edges");
    assert_near(height("narrow-edge-line"), 20.0f,
                "unspaced generated inline run stays one line when it overflows");
    for (const auto& [word_id, tail_id] : {
             std::pair<const char*, const char*>{"ib-edge-word", "ib-edge-tail"},
             {"float-edge-word", "float-edge-tail"},
             {"flex-edge-word", "flex-edge-tail"},
             {"grid-edge-word", "grid-edge-tail"},
             {"cell-edge-word", "cell-edge-tail"},
             {"abs-edge-word", "abs-edge-tail"}}) {
        assert_near(top(tail_id), top(word_id), "unspaced text stays together across container types");
    }
    assert_near(left("none-flex-child"), left("none-flex-control-child"),
                "content none creates no flex item");
    assert_near(left("none-grid-child"), left("none-grid-control-child"),
                "content none creates no grid item");
    assert_near(width("owner-rect-margin") - width("owner-rect-control"), 20.0f,
                "generated inline margins widen the owning span rectangle");
    assert_near(height("owner-rect-margin"), height("owner-rect-control"),
                "generated horizontal margins do not inflate owner rect height");
    assert_near(width("owner-rect-empty"), 20.0f,
                "empty generated-inline owner rect includes both 10px margins");
    assert_near(width("owner-rect-shrink") - width("owner-rect-empty"),
                width("owner-rect-text-control"),
                "empty generated-inline margins and adjacent text size the shrink-to-fit host");
    assert_near(height("owner-rect-shrink"), 20.0f,
                "empty generated-inline margins leave the shrink-to-fit host one line tall");
    assert_near(width("nested-margin") - width("nested-margin-control"), 10.0f,
                "empty inline owner's pseudo margins in shrink-to-fit host");
    assert_near(width("empty-nested-margin"), 10.0f,
                "empty nested inline owner's pseudo margins in shrink-to-fit host");
    // A real empty inline element is the control for the generated box.
    assert_near(width("real-control"), width("empty-edges"), "real inline edge control");

    TestPage body_page(TestPage::Built([](litebird::Document& d) { d.set_url("https://example.test/"); }));
    body_page.load(R"HTML(<!doctype html>
<style>
  body { margin: 0; font: 16px/20px monospace; }
  body::before { content: ""; display: inline; margin: 0 5px; }
</style>
<body><span id="body-text">host</span></body></html>)HTML");
    const float body_text_left = static_cast<float>(body_page.js.eval(
        "document.getElementById('body-text').getBoundingClientRect().left").to_number());
    assert_near(body_text_left, 10.0f, "generated margins on the body line");
}
