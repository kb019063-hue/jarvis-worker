// Phase 1299: the layout sheet carries the standard's margins, padding and
// type sizes -- the same rules `getComputedStyle` has always answered from
// `kElementDefaults`, now in the sheet layout reads. Row 27 (task 873),
// step 2.
//
// Before the phase the sheet answered `h1` 28px with 16px margins (and h4,
// h5, h6 upright, unmargined 16px), gave `figure`, `dl`, `menu` and `dir` no
// margins, a `dd` no indent, `small`, `sub` and `sup` the page's own size,
// and a `fieldset` and a `legend` no padding, while the standard's sheet said
// `2em`/`0.67em`, `1em 40px`, `40px`, `smaller`, `larger` and the fieldset's
// `0.35em 0.75em 0.625em`.
//
// Chromium 158, measured 19-20 December 2026 on the row's own recipe page,
// agrees with every number below: the em margins resolve against the
// element's own font (a heading's 0.67em of its 2em font is 21.44px), the
// relative size keywords compose (a small inside a small is smaller again),
// and a nested list has no vertical margin. `td` and `th` already had their
// 1px from the cellpadding hint, so they are not this phase's change.
TEST(the_layout_sheet_carries_the_standards_margins_and_type_sizes) {
    using namespace litebird;

    auto build = [](const std::string& html) -> std::shared_ptr<LayoutBox> {
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver =
            DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
        assert(root);
        return root;
    };

    auto style_of = [](const std::shared_ptr<LayoutBox>& root,
                       const std::string& id) -> const ComputedStyle& {
        const ComputedStyle* found = nullptr;
        std::function<void(const std::shared_ptr<LayoutBox>&)> walk =
            [&](const std::shared_ptr<LayoutBox>& b) {
                if (!b || found) return;
                if (b->node && b->node->is_element() &&
                    b->node->as_element()->get_attribute("id") == id) {
                    found = b->style.get();
                    return;
                }
                for (const auto& ch : b->children) walk(ch);
            };
        walk(root);
        assert(found);
        return *found;
    };

    auto near = [](float got, float want) {
        return got > want - 0.01f && got < want + 0.01f;
    };

    const std::string page = R"HTML(<!doctype html>
<style>body { margin: 0; font: 16px/20px monospace; }</style>
<h1 id="h1">x</h1><h2 id="h2">x</h2><h3 id="h3">x</h3>
<h4 id="h4">x</h4><h5 id="h5">x</h5><h6 id="h6">x</h6>
<p id="p">x</p><blockquote id="bq">x</blockquote><figure id="fig">x</figure>
<pre id="pre">x</pre><listing id="listing">x</listing><dl id="dl"><dt>x</dt><dd id="dd">x</dd></dl>
<ul id="ul"><li>x</li></ul><ol id="ol"><li>x</li></ol>
<menu id="menu"><li>x</li></menu><dir id="dir"><li>x</li></dir>
<ul id="outerlist"><li id="outeritem">x<ul id="nested"><li>y</li></ul></li></ul>
<div id="bighost"><big id="big">x</big><small id="small">x</small><sub id="sub">x</sub><sup id="sup">x</sup></div>
<fieldset id="fs"><legend id="lg">x</legend></fieldset>
</body></html>)HTML";
    auto root = build(page);

    // The six headings: the standard's sizes in em of the page's 16px, bold,
    // and margins in em of the heading's own font.
    const struct { const char* id; float size, top, bottom; } headings[] = {
        {"h1", 32.0f, 21.44f, 21.44f},   // 2em; 0.67em of 32
        {"h2", 24.0f, 19.92f, 19.92f},   // 1.5em; 0.83em of 24
        {"h3", 18.72f, 18.72f, 18.72f},  // 1.17em; 1em of 18.72
        {"h4", 16.0f, 21.28f, 21.28f},   // 1em inherited; 1.33em of 16
        {"h5", 13.28f, 22.1776f, 22.1776f},
        {"h6", 10.72f, 24.9776f, 24.9776f},
    };
    for (const auto& h : headings) {
        const ComputedStyle& s = style_of(root, h.id);
        if (!near(s.font_size, h.size)) {
            std::cerr << "ua-type " << h.id << ": font " << s.font_size << ", want " << h.size << "\n";
            assert(false);
        }
        if (s.font_weight != 700) {
            std::cerr << "ua-type " << h.id << " is not bold\n";
            assert(false);
        }
        if (!near(s.margin.top, h.top) || !near(s.margin.bottom, h.bottom)) {
            std::cerr << "ua-type " << h.id << ": margins " << s.margin.top << "/"
                      << s.margin.bottom << ", want " << h.top << "/" << h.bottom << "\n";
            assert(false);
        }
    }

    // The blocks of the standard's sheet: 1em of their own 16px font above
    // and below, and the 40px indents of the blockquote, the figure and the dd.
    const struct { const char* id; float top, left; } blocks[] = {
        {"p", 16.0f, 0.0f},    {"bq", 16.0f, 40.0f}, {"fig", 16.0f, 40.0f},
        {"pre", 16.0f, 0.0f},  {"listing", 16.0f, 0.0f}, {"dl", 16.0f, 0.0f},
        {"ul", 16.0f, 0.0f},   {"ol", 16.0f, 0.0f},  {"menu", 16.0f, 0.0f},
        {"dir", 16.0f, 0.0f},
    };
    for (const auto& b : blocks) {
        const ComputedStyle& s = style_of(root, b.id);
        if (!near(s.margin.top, b.top) || !near(s.margin.bottom, b.top) ||
            !near(s.margin.left, b.left)) {
            std::cerr << "ua-type " << b.id << ": margin " << s.margin.top << "/"
                      << s.margin.left << ", want " << b.top << "/" << b.left << "\n";
            assert(false);
        }
    }
    if (!near(style_of(root, "dd").margin.left, 40.0f)) {
        std::cerr << "ua-type dd: no 40px indent\n";
        assert(false);
    }
    // A list's indent is its padding, for every list element the sheet names.
    for (const char* id : {"ul", "ol", "menu", "dir"}) {
        if (!near(style_of(root, id).padding.left, 40.0f)) {
            std::cerr << "ua-type " << id << ": padding-left is not 40px\n";
            assert(false);
        }
    }
    // A list inside a list has no vertical margin (the sheet's :is() rule,
    // which covers every pairing of the four list elements).
    if (!near(style_of(root, "nested").margin.top, 0.0f) ||
        !near(style_of(root, "nested").margin.bottom, 0.0f)) {
        std::cerr << "ua-type nested: a list inside a list has a vertical margin\n";
        assert(false);
    }

    // The relative sizes: smaller is a sixth off, larger a fifth on, and the
    // keyword composes from the inherited font.
    if (!near(style_of(root, "small").font_size, 13.3333f) ||
        !near(style_of(root, "sub").font_size, 13.3333f) ||
        !near(style_of(root, "sup").font_size, 13.3333f)) {
        std::cerr << "ua-type the small family is not smaller\n";
        assert(false);
    }
    if (!near(style_of(root, "big").font_size, 19.2f)) {
        std::cerr << "ua-type big: font " << style_of(root, "big").font_size << ", want 19.2\n";
        assert(false);
    }

    // The fieldset keeps 2px of margin at its sides and the standard's own
    // em padding inside; the legend keeps 2px at its sides.
    const ComputedStyle& fs = style_of(root, "fs");
    if (!near(fs.margin.left, 2.0f) || !near(fs.margin.right, 2.0f) ||
        !near(fs.padding.top, 5.6f) || !near(fs.padding.right, 12.0f) ||
        !near(fs.padding.bottom, 10.0f) || !near(fs.padding.left, 12.0f)) {
        std::cerr << "ua-type fieldset: margin " << fs.margin.left << ", padding "
                  << fs.padding.top << "/" << fs.padding.right << "/" << fs.padding.bottom
                  << "/" << fs.padding.left << "\n";
        assert(false);
    }
    if (!near(style_of(root, "lg").padding.left, 2.0f) ||
        !near(style_of(root, "lg").padding.right, 2.0f)) {
        std::cerr << "ua-type legend: no 2px side padding\n";
        assert(false);
    }

    // The em composition the fixed pixel numbers of the old sheet could not
    // do: a heading inside a 10px host is sized and margined from 10px, the
    // way Chromium answers it.
    const std::string nested_page = R"HTML(<!doctype html>
<style>body { margin: 0; font: 16px/20px monospace; }</style>
<div id="host" style="font-size: 10px"><h1 id="inner">x</h1></div>
<div id="smallhost" style="font-size: 10px"><small id="inner-small">x</small></div>
</body></html>)HTML";
    auto nested_root = build(nested_page);
    const ComputedStyle& inner = style_of(nested_root, "inner");
    if (!near(inner.font_size, 20.0f) || !near(inner.margin.top, 13.4f)) {
        std::cerr << "ua-type inner h1: font " << inner.font_size << ", margin "
                  << inner.margin.top << ", want 20/13.4\n";
        assert(false);
    }
    // ... and a small inside a 10px host is a sixth off 10px, not a sixth off
    // the page's 16px.
    if (!near(style_of(nested_root, "inner-small").font_size, 8.3333f)) {
        std::cerr << "ua-type inner small: font " << style_of(nested_root, "inner-small").font_size
                  << ", want 8.3333\n";
        assert(false);
    }
}
