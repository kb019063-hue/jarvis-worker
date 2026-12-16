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
  #empty-edges::before { content: ""; display: inline; padding: 4px; border: 1px solid #000; }
  #empty-margin::before { content: ""; display: inline; margin: 0 5px; padding: 4px; border: 1px solid #000; }
  #real-control span { padding: 4px; border: 1px solid #000; }
</style>
<div id="text-edges" class="shrink">host</div>
<div id="empty-edges" class="shrink">host</div>
<div id="empty-margin" class="shrink">host</div>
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

    // Chromium 158: the text run is 48.17px; its pseudo-element's 10px of
    // horizontal padding and border must be counted by the shrink-to-fit host.
    assert_near(width("text-edges"), 58.17f, "text generated box edges");
    // An empty inline pseudo-element still contributes its horizontal edges.
    assert_near(width("empty-edges"), 48.53f, "empty generated box edges");
    // Horizontal margins are part of that same empty inline box.
    assert_near(width("empty-margin"), 58.53f, "empty generated box margins");
    // A real empty inline element is the control for the pseudo-element.
    assert_near(width("real-control"), 48.53f, "real inline edge control");
}
