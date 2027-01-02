// Phase 1729, finding 1729. A `:host` rule in the document's
// own stylesheet styles the host element. CSS Scoping 1 §3: `:host` matches the
// host of a shadow tree from that tree's own stylesheet; in a document stylesheet
// it matches nothing. `main` matched it in the layout cascade on every element
// with a shadow root, so a host with no `:host` rule of its own was painted with
// the document's (`#090909` for `:host{color:rgb(9,9,9)}`), and the document's
// `:host::before` was painted in the host's before box. `getComputedStyle` was
// already right (black), so the paint and the computed style disagreed.
//
// Held against Chromium 158.0.0 (the reference browser of tools/watch/chrome.sh,
// measured on 3 December 2026 at 800x600), on the same page:
//   - the host `#h1`, no `:host` rule in its tree: text colour rgb(0,0,0), and
//     `getComputedStyle` rgb(0, 0, 0); the document's `:host::before` is not
//     generated (`content` none);
//   - the host `#h2`, with `:host{color:rgb(7,7,7)}` in its own tree: rgb(7,7,7)
//     in both, the tree's rule and not the document's `rgb(9,9,9)`;
//   - `div:not(:host)` still matches a plain `div`: rgb(3,3,3).
// The check reads the display list (the paint), and the computed colour is read
// from the script, so a fix in only one of the two would not pass.
TEST(a_document_host_rule_styles_the_host) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    page.js.load_page(
        "<!doctype html><html><head><style id=docsheet>"
        ":host{color:rgb(9,9,9)} :host(.a){color:rgb(1,1,1)}"
        " :host::before{content:\"B\";color:rgb(2,2,2)}"
        " div:not(:host){color:rgb(3,3,3)}"
        "</style></head><body>"
        "<div id=d1>divtext</div>"
        "<p id=h1>hosttext</p>"
        "<p id=h2 class=a>treetext</p>"
        "<script>"
        "var s1 = document.getElementById('h1').attachShadow({mode: 'open'});"
        "s1.innerHTML = '<slot></slot>';"
        "var s2 = document.getElementById('h2').attachShadow({mode: 'open'});"
        "s2.innerHTML = '<style>:host{color:rgb(7,7,7)}</style><slot></slot>';"
        "</script></body></html>");
    page.js.notify_document_loaded();

    const std::string seen = page.js.eval(
        "[getComputedStyle(document.getElementById('h1')).color,"
        " getComputedStyle(document.getElementById('h2')).color,"
        " getComputedStyle(document.getElementById('h1'), '::before').content].join(' | ')").to_string();
    if (seen != "rgb(0, 0, 0) | rgb(7, 7, 7) | none") {
        std::cerr << "computed style is \"" << seen << "\", want \"rgb(0, 0, 0) | rgb(7, 7, 7) | none\" (Chromium 158)\n";
        assert(false);
    }

    auto doc = std::static_pointer_cast<Document>(page.document().shared_from_this());
    StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
    auto root = LayoutTree::build(doc, resolver, 800.0f, 600.0f);
    assert(root);
    const DisplayList list = DisplayList::build(root);

    // The colour of the text run that reads `word` in the display list.
    const auto text_colour = [&](const std::string& word, bool& found) {
        Color colour{};
        found = false;
        for (const auto& cmd : list.commands()) {
            const auto* text = std::get_if<DrawTextCommand>(&cmd);
            if (text && text->text == word) {
                colour = text->color;
                found = true;
            }
        }
        return colour;
    };

    bool found = false;
    const Color host1 = text_colour("hosttext", found);
    assert(found);
    if (!(host1 == Color{0, 0, 0})) {
        std::cerr << "the host without a tree rule is painted with its document's :host rule, want black (Chromium 158)\n";
        assert(false);
    }

    const Color host2 = text_colour("treetext", found);
    assert(found);
    if (!(host2 == Color{7, 7, 7})) {
        std::cerr << "the host with a tree rule is not painted with the tree's :host rule, want rgb(7,7,7) (Chromium 158)\n";
        assert(false);
    }

    const Color div = text_colour("divtext", found);
    assert(found);
    if (!(div == Color{3, 3, 3})) {
        std::cerr << "div:not(:host) no longer matches a plain div, want rgb(3,3,3) (Chromium 158)\n";
        assert(false);
    }

    text_colour("B", found);
    if (found) {
        std::cerr << "the document's :host::before is painted, want no before box (Chromium 158)\n";
        assert(false);
    }
}
