// Phase 1247: a generated block's resolved height preserves pre-line segment
// breaks while collapsing spaces and wrapping inside each segment.
TEST(generated_pre_line_used_height_counts_segment_breaks) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.load(R"HTML(<!doctype html><style>
      .h { width:200px; font:10px/12px monospace; white-space:pre-line }
      .h::before, .h::after { display:block; width:50px; }
      #pair::before { content:"a\A b" }
      #after::after { content:"a\A b" }
      #lead::before { content:"\A a" }
      #trail::before { content:"a\A " }
      #break::before { content:"\A " }
      #twobreaks::before { content:"\A \A " }
      #blank::before { content:"a\A \A b" }
      #spaces::before { content:"  \A   " }
      #empty::before { content:"" }
      #wrap::before { width:20px; content:"a b c d\A e f g h" }
      #normal::before { white-space:normal; content:"a\A b" }
      #atomic::before { display:inline-block; content:"a\A b" }
      #auto::before { width:auto; content:"a\A b" }
      #attribute::before { content:attr(data-text) }
    </style><div id=pair class=h></div><div id=after class=h></div>
    <div id=lead class=h></div><div id=trail class=h></div><div id=break class=h></div>
    <div id=twobreaks class=h></div><div id=blank class=h></div><div id=spaces class=h></div>
    <div id=empty class=h></div><div id=wrap class=h></div><div id=normal class=h></div>
    <div id=atomic class=h></div><div id=auto class=h></div><div id=attribute class=h></div>)HTML");
    const auto height = [&](const char* id, const char* pseudo = "::before") {
        return page.js.eval("getComputedStyle(document.getElementById('" + std::string(id) + "'),'" +
                            pseudo + "').height").to_string();
    };
    assert(height("pair") == "24px");
    assert(height("after", "::after") == "24px");
    assert(height("lead") == "24px");
    assert(height("trail") == "12px");
    assert(height("break") == "12px");
    assert(height("twobreaks") == "24px");
    assert(height("blank") == "36px");
    assert(height("spaces") == "12px");
    assert(height("empty") == "0px");
    assert(height("wrap") == "48px");
    assert(height("normal") == "12px");
    assert(height("atomic") == "24px");
    assert(height("auto") == "24px");
    page.js.eval("document.getElementById('attribute').setAttribute('data-text','a\\nb')");
    assert(height("attribute") == "24px");
    // The inherited white-space is live; no preserved break in normal mode.
    page.js.eval("document.getElementById('pair').style.whiteSpace='normal'");
    assert(height("pair") == "12px");
    page.js.eval("document.getElementById('pair').style.whiteSpace='pre-line'");
    assert(height("pair") == "24px");
}
