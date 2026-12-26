// Phase 1229, finding 1229: the elements the HTML standard's sheet makes blocks are
// blocks in layout, not a line of inline text the reader calls block. Row 27's
// step 1: `form`, `aside`, `figure`, `figcaption`, `fieldset`, `legend`, `dl`,
// `dt`, `dd`, `address`, `center`, `hgroup`, `menu`, `dir`, `search`,
// `listing` (and `hr`, whose box the row's later steps give height) each start
// a line of their own, the same thing `getComputedStyle` says of them.
//
// The discriminator is the row's own recipe: two of the element after each
// other are on one line exactly when layout takes them for inline. An inline
// element that follows a full-width block still lands alone on a line, so a
// column of singles proves nothing — two short copies in a row do. Chromium
// 158, measured 19 December 2026, agrees with every expectation below. The
// layout sheet carries no margins for these elements yet — step 2's business
// — so every expectation is one bare 20px line per element.
TEST(the_elements_the_standard_makes_blocks_are_blocks_in_layout) {
    using namespace litebird;

    TestPage page(TestPage::Built([](litebird::Document& d) { d.set_url("https://example.test/"); }));
    page.load(R"HTML(<!doctype html>
<style>
  body { margin: 0; font: 16px/20px monospace; }
  /* The sheet's margins and padding are row 27's step 2 (Phase 1299), not
     this suite's: pinned here so every expectation stays one bare 20px line
     per element and the suite holds only the display question. */
  p, figure, fieldset, legend, menu, dir, dl, dd, listing { margin: 0; }
  figure, fieldset, legend, menu, dir { padding: 0; }
</style>
<form id="f1">a</form><form id="f2">b</form>
<aside id="a1">c</aside><aside id="a2">d</aside>
<figure id="g1">e</figure><figure id="g2">f</figure>
<figcaption id="c1">g</figcaption><figcaption id="c2">h</figcaption>
<fieldset id="s1">i</fieldset><fieldset id="s2">j</fieldset>
<legend id="l1">k</legend><legend id="l2">l</legend>
<address id="r1">m</address><address id="r2">n</address>
<center id="t1">o</center><center id="t2">p</center>
<hgroup id="h1">q</hgroup><hgroup id="h2">r</hgroup>
<menu id="m1">s</menu><menu id="m2">t</menu>
<dir id="i1">u</dir><dir id="i2">v</dir>
<search id="e1">w</search><search id="e2">x</search>
<listing id="n1">y</listing><listing id="n2">z</listing>
<dl id="dl1"><dt id="dt1">term</dt><dd id="dd1">def</dd></dl>
<p id="before">before</p>
<hr id="thehr">
<p id="after">after</p>
</body></html>)HTML");

    // One eval gathers every number and every display at one layout state:
    // an eval that forces a style recalc can move a later eval's boxes here,
    // and the suite wants the layout that a script sees after it settles.
    const std::string gathered = page.js.eval(R"JS(
        var out = '';
        var ids = ['f1','f2','a1','a2','g1','g2','c1','c2','s1','s2','l1','l2',
                   'r1','r2','t1','t2','h1','h2','m1','m2','i1','i2','e1','e2',
                   'n1','n2','dl1','dt1','dd1','before','thehr','after'];
        for (var i = 0; i < ids.length; i++) {
            var r = document.getElementById(ids[i]).getBoundingClientRect();
            out += ids[i] + '=' + Math.round(r.top) + ',' + Math.round(r.left) + ',' +
                   Math.round(r.width) + ',' + Math.round(r.height) + ';';
        }
        for (i = 0; i < ids.length; i++) {
            out += 'D' + ids[i] + '=' + getComputedStyle(document.getElementById(ids[i])).display + ';';
        }
        out;
    )JS").to_string();

    auto value_of = [&gathered](const std::string& key) {
        const std::size_t at = gathered.find(key + "=");
        assert(at != std::string::npos);
        const std::size_t finish = gathered.find(';', at);
        return gathered.substr(at + key.size() + 1, finish - at - key.size() - 1);
    };
    auto rect_of = [&value_of](const char* id, int which) {
        // which: 0 top, 1 left, 2 width, 3 height
        std::string v = value_of(id);
        for (int i = 0; i < which; ++i) v = v.substr(v.find(',') + 1);
        return std::atof(v.substr(0, v.find(',')).c_str());
    };
    auto assert_near = [](float got, float want, const char* what) {
        if (got < want - 0.01f || got > want + 0.01f) {
            std::cerr << "ua-block " << what << ": got " << got << "px, want " << want << "px\n";
            assert(false);
        }
    };

    // Two of the same element in a row: the second starts its own line, one
    // bare 20px line below the first, at the left edge. Inline layout would
    // put the second beside the first (same top, left > 0).
    const char* pairs[][2] = {
        {"f1", "f2"},     {"a1", "a2"},   {"g1", "g2"},   {"c1", "c2"},
        {"s1", "s2"},     {"l1", "l2"},   {"r1", "r2"},   {"t1", "t2"},
        {"h1", "h2"},     {"m1", "m2"},   {"i1", "i2"},   {"e1", "e2"},
        {"n1", "n2"},
    };
    int line = 0;
    for (const auto& p : pairs) {
        assert_near(rect_of(p[0], 0), static_cast<float>(line * 20), p[0]);
        assert_near(rect_of(p[0], 1), 0, p[0]);
        assert_near(rect_of(p[1], 0), static_cast<float>((line + 1) * 20), p[1]);
        assert_near(rect_of(p[1], 1), 0, p[1]);
        line += 2;
    }

    // Inside the definition list: `dl`, `dt` and `dd` are blocks of their
    // own — the list is two lines, the term above the definition.
    assert_near(rect_of("dl1", 0), 520, "dl top: the next line after the pairs");
    assert_near(rect_of("dt1", 0), 520, "dt top: the dl's first line");
    assert_near(rect_of("dd1", 0), 540, "dd top: the dl's second line");
    assert_near(rect_of("dl1", 3), 40, "dl height: two lines");

    // Every element answers `block` from the style world; the column and the
    // pairs above are that answer's layout half.
    const char* ids[] = {"f1", "a1", "g1", "c1", "s1", "l1", "dl1", "dt1", "dd1",
                         "r1", "t1", "h1", "m1", "i1", "e1", "n1"};
    for (const char* id : ids) {
        const std::string shown = value_of(std::string("D") + id);
        if (shown != "block") {
            std::cerr << "ua-block " << id << ": getComputedStyle says " << shown << "\n";
            assert(false);
        }
    }

    // An `hr` has a box in the flow: as wide as the body, between the two
    // paragraphs. Its 1px inset top and bottom borders (step 5, Phase 1399)
    // give it a 2px border box; no margin is introduced here. A step-1 check
    // cannot tell a block `hr` from an inline one that fills its line, and
    // that is named in the phase record's mutation table.
    assert_near(rect_of("before", 0), 560, "the paragraph before the hr");
    assert_near(rect_of("thehr", 1), 0, "hr left: the full width starts at the edge");
    if (rect_of("thehr", 2) < 700) {
        std::cerr << "ua-block hr: width " << rect_of("thehr", 2) << ", want the body's\n";
        assert(false);
    }
    assert_near(rect_of("after", 0), 582, "the paragraph after the hr's 2px border box");
}
