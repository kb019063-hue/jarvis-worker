// Phase 776, finding 776: `::backdrop` is a pseudo-element an author can
// style.
//
// The row asked for it in one line: "`::backdrop` is not author-addressable
// (the colour lives in the painter)". The parser knew the name and threw the
// selector away (`Pseudo::Never`, `has_pseudo_element` with no box), and the
// painter drew `Color(0, 0, 0, 26)` from a constant. CSS Positioned Layout 4
// §7.2: "Each element rendered in the top layer has a ::backdrop
// pseudo-element, for which it is the originating element ... The ::backdrop
// pseudo-element is a fully styleable pseudo-element", with the UA rule
// `::backdrop { position: fixed; inset: 0; }` and HTML §15.3.3's
// `dialog::backdrop { background: rgba(0, 0, 0, 0.1) }`.
//
// Four things are checked, each where it is decided: the selector in both
// matchers (Part 1), the cascade the layout resolver gives the pseudo-element
// (Part 2), the colour the painter draws (Part 3), and what
// `getComputedStyle(el, "::backdrop")` answers (Part 4). The oracle for the
// selector grammar and for the second argument of `getComputedStyle` is
// Chromium 158, measured; the inheritance is the standard's, which Chromium
// 158 does not follow (it inherits from the originating element).
TEST(backdrop_is_author_addressable) {
    using namespace litebird;

    // -----------------------------------------------------------------------
    // Part 1: the selector, in the cascade's parser and in the script's.
    // -----------------------------------------------------------------------
    {
        const StyleSheet sheet = CssParser::parse(R"(
            ::backdrop { opacity: 0.1 }
            dialog::backdrop { opacity: 0.2 }
            #d::backdrop { opacity: 0.3 }
            .x::backdrop { opacity: 0.4 }
            #w ::backdrop { opacity: 0.5 }
            #w > ::backdrop { opacity: 0.6 }
            :is(dialog)::backdrop { opacity: 0.7 }
            :backdrop { opacity: 0.8 }
            ::backdrop:hover { opacity: 0.9 }
            ::backdrop span { opacity: 0.91 }
            ::backdrop::before { opacity: 0.92 }
            ::backdrop.x { opacity: 0.93 }
            ::backdrop(red) { opacity: 0.94 }
            ::backdrop::backdrop { opacity: 0.95 }
            dialog::before::backdrop { opacity: 0.96 }
            ::backdrop, #d::backdrop { opacity: 0.97 }
        )");
        // Seven selectors are selectors; eight are not. The seven that are
        // keep `::backdrop` as the subject, and the sixteenth rule is a list
        // of two of them.
        assert(sheet.rules.size() == 8);
        for (std::size_t i = 0; i < 7; ++i) {
            assert(sheet.rules[i].selectors.size() == 1);
            const Selector& sel = sheet.rules[i].selectors[0];
            assert(!sel.invalid);
            assert(sel.has_pseudo_element);
            assert(sel.pseudo_element == 3);
        }
        assert(sheet.rules[7].selectors.size() == 2);
        // Selectors 4 §17: a pseudo-element counts as a type selector, where
        // `::before` and `::after` are still counted as classes in this
        // matcher.
        assert(sheet.rules[0].selectors[0].cached_specificity == (Specificity{0, 0, 1}));
        assert(sheet.rules[1].selectors[0].cached_specificity == (Specificity{0, 0, 2}));
        assert(sheet.rules[2].selectors[0].cached_specificity == (Specificity{1, 0, 1}));
        assert(sheet.rules[3].selectors[0].cached_specificity == (Specificity{0, 1, 1}));
        assert(sheet.rules[4].selectors[0].cached_specificity == (Specificity{1, 0, 1}));
        assert(sheet.rules[5].selectors[0].cached_specificity == (Specificity{1, 0, 1}));
        // `::before` and `::after` keep the specificity they had.
        const StyleSheet generated = CssParser::parse("p::before { opacity: 0.1 } p::after { opacity: 0.2 }");
        assert(generated.rules.size() == 2);
        assert(generated.rules[0].selectors[0].pseudo_element == 1);
        assert(generated.rules[0].selectors[0].cached_specificity == (Specificity{0, 1, 1}));
        assert(generated.rules[1].selectors[0].pseudo_element == 2);

        // The script's matcher: the same grammar, and a pseudo-element is not
        // an element, so no selector that names one matches one.
        auto doc = HtmlParser::parse(
            "<!doctype html><html><body><div id='w'><dialog id='d' class='x'>hello</dialog>"
            "<dialog id='e'>two</dialog></div></body></html>");
        auto w = doc->get_element_by_id("w");
        auto d = doc->get_element_by_id("d");
        auto e = doc->get_element_by_id("e");
        assert(w && d && e);
        SelectorList list;
        assert(SelectorList::parse("::backdrop", list));
        assert(!list.matches(*d));
        assert(list.matching_specificity(*d) == -1);
        assert(list.matching_specificity_for_pseudo(*d, "backdrop") == 1);
        assert(list.matching_specificity_for_pseudo(*d, "before") == -1);
        assert(SelectorList::parse("dialog::backdrop", list));
        assert(list.matching_specificity_for_pseudo(*d, "backdrop") == 2);
        assert(list.matching_specificity_for_pseudo(*e, "backdrop") == 2);
        assert(list.matching_specificity_for_pseudo(*w, "backdrop") == -1);
        assert(SelectorList::parse("#d::backdrop", list));
        assert(list.matching_specificity_for_pseudo(*d, "backdrop") == 1000001);
        assert(list.matching_specificity_for_pseudo(*e, "backdrop") == -1);
        assert(SelectorList::parse(".x::backdrop", list));
        assert(list.matching_specificity_for_pseudo(*d, "backdrop") == 1001);
        assert(SelectorList::parse("#w ::backdrop", list));
        assert(list.matching_specificity_for_pseudo(*d, "backdrop") == 1000001);
        assert(list.matching_specificity_for_pseudo(*w, "backdrop") == -1);
        assert(SelectorList::parse("#w > ::backdrop", list));
        assert(list.matching_specificity_for_pseudo(*d, "backdrop") == 1000001);
        assert(SelectorList::parse("div ::backdrop", list));
        assert(list.matching_specificity_for_pseudo(*d, "backdrop") == 2);
        assert(list.matching_specificity_for_pseudo(*e, "backdrop") == 2);
        assert(SelectorList::parse("dialog:not([open])::backdrop", list));
        assert(list.matching_specificity_for_pseudo(*d, "backdrop") == 1002);
        assert(SelectorList::parse("::BACKDROP", list));
        assert(list.matching_specificity_for_pseudo(*d, "backdrop") == 1);
        // What Chromium 158 answers a SyntaxError to.
        assert(!SelectorList::parse(":backdrop", list));
        assert(!SelectorList::parse("::backdrop span", list));
        assert(!SelectorList::parse("::backdrop:hover", list));
        assert(!SelectorList::parse("::backdrop::before", list));
        assert(!SelectorList::parse("::backdrop.x", list));
        assert(!SelectorList::parse("::backdrop::backdrop", list));
        assert(!SelectorList::parse(":not(::backdrop)", list));
        assert(!SelectorList::parse(":has(::backdrop)", list));
        // A pseudo-element is not valid inside a functional pseudo-class
        // (Selectors 4 §3.2): non-forgiving `:not()` and `:has()` reject it
        // (`!SelectorList::parse` above), while forgiving `:is()` and
        // `:where()` (Phase 1144, §4.2) drop the branch and stay valid as empty
        // lists that match neither elements nor `::backdrop`.
        assert(SelectorList::parse(":is(::backdrop)", list));
        assert(!list.matches(*d));
        assert(list.matching_specificity_for_pseudo(*d, "backdrop") == -1);
        assert(SelectorList::parse(":where(::backdrop)", list));
        assert(!list.matches(*d));
        assert(list.matching_specificity_for_pseudo(*d, "backdrop") == -1);
        const StyleSheet arguments = CssParser::parse(R"(
            :not(::backdrop) { opacity: 0.1 }
            :is(::backdrop) { opacity: 0.2 }
            :where(::backdrop) { opacity: 0.3 }
            :has(::backdrop) { opacity: 0.4 }
            ::backdrop span, dialog::backdrop { opacity: 0.5 }
        )");
        assert(arguments.rules.size() == 3);
        assert(arguments.rules[0].selectors.size() == 1);
        assert(arguments.rules[1].selectors.size() == 1);
        assert(arguments.rules[2].selectors.size() == 1);
        assert(arguments.rules[2].selectors[0].cached_specificity == (Specificity{0, 0, 2}));
        // And what it does not: `::before` is still a selector that matches
        // nothing. `::before span` parsed when Phase 776 was written; since
        // Phase 930 the matcher records `::before` and `::after` as the
        // pseudo-elements they are, so nothing may follow them, and both
        // references answer a SyntaxError to this selector.
        assert(SelectorList::parse("::before", list));
        assert(!list.matches(*d));
        assert(!SelectorList::parse("::before span", list));
    }

    // -----------------------------------------------------------------------
    // Part 2: the cascade the layout resolver gives the pseudo-element.
    // -----------------------------------------------------------------------
    auto doc = HtmlParser::parse(R"html(
        <!doctype html>
        <html><head><style>
          body { color: rgb(255, 0, 0); font-size: 40px; font-family: monospace; }
          dialog { color: rgb(0, 0, 255); font-size: 11px; font-weight: bold;
                   background-color: rgb(0, 255, 0); }
        </style></head>
        <body><div id="w"><dialog id="d" class="x">hello</dialog><dialog id="e">two</dialog></div></body></html>
    )html");
    auto d = doc->get_element_by_id("d");
    auto e = doc->get_element_by_id("e");
    auto w = doc->get_element_by_id("w");
    assert(d && e && w);
    d->set_attribute("open", "");
    doc->set_modal_dialog(d);
    d->set_modal_dialog(true);

    // The UA sheet alone: HTML §15.3.3's `rgba(0, 0, 0, 0.1)`, which is the
    // colour the painter drew from a constant before this.
    {
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 800.0f, 600.0f);
        const ComputedStyle ua = resolver.resolve_backdrop(d);
        assert(ua.background_color == Color(0, 0, 0, 26));
        assert(ua.opacity == 1.0f);
        assert(ua.position == Position::Fixed);
        assert(ua.display == Display::Block);
        // It inherits from nothing: the dialog's blue, the body's red and
        // 40px, and the UA sheet's `dialog { font-weight: bold }` stop at
        // the originating element.
        assert(ua.color == Color::black());
        assert(ua.font_size == 16.0f);
        assert(ua.font_weight == 400);
        // The originating element's own style is untouched by the rules that
        // name its pseudo-element.
        const ComputedStyle own = resolver.resolve_style(d);
        assert(own.background_color == Color(0, 255, 0, 255));
        assert(own.color == Color(0, 0, 255, 255));
        // `e` is a dialog and is not in the top layer: it has no backdrop, so
        // the UA sheet's rules are not its either.
        const ComputedStyle none = resolver.resolve_backdrop(e);
        assert(none.background_color == Color(0, 0, 0, 0));
        assert(none.position == Position::Static);
        assert(none.display == Display::Inline);
    }

    auto backdrop_of = [&](const std::string& css, const std::shared_ptr<Element>& el) {
        StyleResolver resolver;
        resolver.add_stylesheet(CssParser::parse(css));
        return resolver.resolve_backdrop(el);
    };

    // An author rule beats the UA sheet's, whatever its specificity.
    assert(backdrop_of("::backdrop { background-color: rgb(1, 2, 3) }", d).background_color == Color(1, 2, 3, 255));
    assert(backdrop_of("dialog::backdrop { background-color: rgb(1, 2, 3) }", d).background_color ==
           Color(1, 2, 3, 255));
    assert(backdrop_of("#d::backdrop { background-color: rgb(1, 2, 3) }", d).background_color == Color(1, 2, 3, 255));
    // The `background` shorthand reaches it.
    assert(backdrop_of("::backdrop { background: rgb(1, 2, 3) }", d).background_color == Color(1, 2, 3, 255));
    {
        const Color half = backdrop_of("::backdrop { background: rgba(1, 2, 3, 0.5) }", d).background_color;
        assert(half.r == 1 && half.g == 2 && half.b == 3 && half.a >= 127 && half.a <= 128);
    }

    // Specificity, then order. `dialog::backdrop` (0,0,2) beats `::backdrop`
    // (0,0,1) written after it; `#d::backdrop` and `#w ::backdrop` (1,0,1)
    // beat both; a class (0,1,1) beats a type; two (0,0,2) selectors are
    // settled by order.
    assert(backdrop_of("::backdrop { background-color: rgb(1, 2, 3) }"
                       "dialog::backdrop { background-color: rgb(4, 5, 6) }", d).background_color ==
           Color(4, 5, 6, 255));
    assert(backdrop_of("dialog::backdrop { background-color: rgb(4, 5, 6) }"
                       "::backdrop { background-color: rgb(1, 2, 3) }", d).background_color ==
           Color(4, 5, 6, 255));
    assert(backdrop_of("dialog::backdrop { background-color: rgb(4, 5, 6) }"
                       "#d::backdrop { background-color: rgb(7, 8, 9) }", d).background_color ==
           Color(7, 8, 9, 255));
    assert(backdrop_of("#d::backdrop { background-color: rgb(7, 8, 9) }"
                       "dialog::backdrop { background-color: rgb(4, 5, 6) }", d).background_color ==
           Color(7, 8, 9, 255));
    assert(backdrop_of("dialog::backdrop { background-color: rgb(4, 5, 6) }"
                       ".x::backdrop { background-color: rgb(10, 11, 12) }", d).background_color ==
           Color(10, 11, 12, 255));
    assert(backdrop_of("div ::backdrop { background-color: rgb(13, 14, 15) }"
                       "dialog::backdrop { background-color: rgb(4, 5, 6) }", d).background_color ==
           Color(4, 5, 6, 255));
    assert(backdrop_of("dialog::backdrop { background-color: rgb(4, 5, 6) }"
                       "div ::backdrop { background-color: rgb(13, 14, 15) }", d).background_color ==
           Color(13, 14, 15, 255));
    assert(backdrop_of("dialog::backdrop { background-color: rgb(4, 5, 6) }"
                       "#w ::backdrop { background-color: rgb(16, 17, 18) }", d).background_color ==
           Color(16, 17, 18, 255));
    assert(backdrop_of("#w ::backdrop { background-color: rgb(16, 17, 18) }"
                       "dialog::backdrop { background-color: rgb(4, 5, 6) }", d).background_color ==
           Color(16, 17, 18, 255));
    // `:is()` has the specificity of the argument that matches (Selectors 4
    // §17), as it has for an element's own rules: `:is(dialog)::backdrop` is
    // (0,0,2) and order settles it against `dialog::backdrop`; `:is(#d)` is
    // (1,0,0) and beats it; `:where()` adds nothing, so `:where(#d)` is
    // (0,0,1) and loses.
    assert(backdrop_of("dialog::backdrop { background-color: rgb(21, 22, 23) }"
                       ":is(dialog)::backdrop { background-color: rgb(24, 25, 26) }", d).background_color ==
           Color(24, 25, 26, 255));
    assert(backdrop_of(":is(dialog)::backdrop { background-color: rgb(24, 25, 26) }"
                       "dialog::backdrop { background-color: rgb(21, 22, 23) }", d).background_color ==
           Color(21, 22, 23, 255));
    assert(backdrop_of("dialog::backdrop { background-color: rgb(21, 22, 23) }"
                       ":is(#d)::backdrop { background-color: rgb(27, 28, 29) }", d).background_color ==
           Color(27, 28, 29, 255));
    assert(backdrop_of("dialog::backdrop { background-color: rgb(21, 22, 23) }"
                       ":where(#d)::backdrop { background-color: rgb(30, 31, 32) }", d).background_color ==
           Color(21, 22, 23, 255));
    // `:not()` has that of its argument whether or not it matches: on the
    // `div` it is (0,0,1), so `:not(dialog)::backdrop` is (0,0,2) and order
    // settles it against `div::backdrop`; on a dialog it matches nothing.
    assert(backdrop_of("div::backdrop { background-color: rgb(33, 34, 35) }"
                       ":not(dialog)::backdrop { background-color: rgb(36, 37, 38) }", w).background_color ==
           Color(36, 37, 38, 255));
    assert(backdrop_of(":not(dialog)::backdrop { background-color: rgb(36, 37, 38) }"
                       "div::backdrop { background-color: rgb(33, 34, 35) }", w).background_color ==
           Color(33, 34, 35, 255));
    assert(backdrop_of("::backdrop { background-color: rgb(39, 40, 41) }"
                       ":not(dialog)::backdrop { background-color: rgb(36, 37, 38) }", w).background_color ==
           Color(36, 37, 38, 255));
    assert(backdrop_of("::backdrop { background-color: rgb(39, 40, 41) }"
                       ":not(dialog)::backdrop { background-color: rgb(36, 37, 38) }", d).background_color ==
           Color(39, 40, 41, 255));
    // `!important` beats specificity, as everywhere.
    assert(backdrop_of("#d::backdrop { background-color: rgb(7, 8, 9) }"
                       "dialog::backdrop { background-color: rgb(4, 5, 6) !important }", d).background_color ==
           Color(4, 5, 6, 255));

    // The originating element is matched by everything but the pseudo-element:
    // another element's backdrop is not this one's, and a rule that says
    // nothing about the backdrop does not reach it.
    assert(backdrop_of("#e::backdrop { background-color: rgb(1, 2, 3) }", d).background_color == Color(0, 0, 0, 26));
    assert(backdrop_of("#d { background-color: rgb(1, 2, 3) }", d).background_color == Color(0, 0, 0, 26));
    assert(backdrop_of("::backdrop { background-color: rgb(1, 2, 3) }", e).background_color == Color(1, 2, 3, 255));
    assert(backdrop_of("::before { background-color: rgb(1, 2, 3) }", d).background_color == Color(0, 0, 0, 26));

    // What is not a selector styles nothing.
    assert(backdrop_of(":backdrop { background-color: rgb(1, 2, 3) }"
                       "::backdrop:hover { background-color: rgb(1, 2, 3) }"
                       "::backdrop span { background-color: rgb(1, 2, 3) }"
                       "::backdrop::before { background-color: rgb(1, 2, 3) }"
                       "::backdrop.x { background-color: rgb(1, 2, 3) }"
                       "::backdrop(red) { background-color: rgb(1, 2, 3) }", d).background_color ==
           Color(0, 0, 0, 26));

    // No inheritance, and `inherit` has no parent to ask: the initial value.
    {
        const ComputedStyle style = backdrop_of("::backdrop { color: inherit; font-size: inherit; "
                                                "font-weight: inherit; opacity: 0.5 }", d);
        assert(style.color == Color::black());
        assert(style.font_size == 16.0f);
        assert(style.font_weight == 400);
        assert(style.opacity == 0.5f);
        const ComputedStyle declared = backdrop_of("::backdrop { color: rgb(1, 2, 3); font-size: 20px }", d);
        assert(declared.color == Color(1, 2, 3, 255));
        assert(declared.font_size == 20.0f);
        // `currentColor` is the backdrop's own colour, not the dialog's.
        assert(backdrop_of("::backdrop { color: rgb(1, 2, 3); background-color: currentColor }", d).background_color ==
               Color(1, 2, 3, 255));
    }

    // -----------------------------------------------------------------------
    // Part 3: the colour the painter draws.
    // -----------------------------------------------------------------------
    {
        auto page = HtmlParser::parse(R"html(
            <!doctype html>
            <html><body style="margin:0;background-color:rgb(255,255,255)">
              <dialog id="modal" style="position:fixed;left:10px;top:10px;width:40px;height:40px;margin:0;
                  padding:0;border:0;background-color:rgb(0,255,0)"></dialog>
            </body></html>
        )html");
        auto modal = page->get_element_by_id("modal");
        assert(modal);
        modal->set_attribute("open", "");
        page->set_modal_dialog(modal);
        modal->set_modal_dialog(true);
        StyleResolver resolver = DocumentStyles::build_resolver(*page, nullptr, 100.0f, 100.0f);
        auto root = LayoutTree::build(page, resolver, 100.0f, 100.0f);
        assert(root);
        // The top-layer dialog is centred by the UA sheet's `dialog:modal`
        // rule, so its place is read from the layout rather than assumed.
        std::function<std::shared_ptr<LayoutBox>(const std::shared_ptr<LayoutBox>&)> find_modal =
            [&](const std::shared_ptr<LayoutBox>& box) -> std::shared_ptr<LayoutBox> {
                if (!box) return nullptr;
                if (box->node.get() == modal.get()) return box;
                for (const auto& child : box->children) {
                    if (auto found = find_modal(child)) return found;
                }
                return nullptr;
            };
        const auto dialog_box = find_modal(root);
        assert(dialog_box);
        const Rect dialog = dialog_box->dimensions.border_box();
        assert(dialog.x > 4.0f && dialog.y > 4.0f && dialog.right() < 96.0f && dialog.bottom() < 96.0f);
        const int in_x = static_cast<int>(dialog.x + dialog.width / 2.0f);
        const int in_y = static_cast<int>(dialog.y + dialog.height / 2.0f);

        auto backdrop_commands = [](const DisplayList& list) {
            std::vector<Color> colors;
            for (const auto& command : list.commands()) {
                if (std::holds_alternative<DrawBackdropCommand>(command)) {
                    colors.push_back(std::get<DrawBackdropCommand>(command).color);
                }
            }
            return colors;
        };
        // One pixel of a white page under the display list: (2, 2) is
        // outside the dialog, its centre is inside it.
        auto pixel_at = [&](const DisplayList& list, int x, int y) {
            BitmapRenderer renderer(100, 100);
            renderer.clear(Color::white());
            renderer.render(list);
            return renderer.get_pixel(x, y);
        };

        // The UA sheet's own colour, read through the resolver: black at 10%
        // over white is (229, 229, 229), the number the holdout oracle has.
        const ComputedStyle ua = resolver.resolve_backdrop(modal);
        const DisplayList ua_list = DisplayList::build(root, modal.get(), &ua);
        assert(backdrop_commands(ua_list).size() == 1);
        assert(backdrop_commands(ua_list)[0] == Color(0, 0, 0, 26));
        {
            const Color outside = pixel_at(ua_list, 2, 2);
            assert(outside.r == 229 && outside.g == 229 && outside.b == 229);
            const Color inside = pixel_at(ua_list, in_x, in_y);
            assert(inside.r == 0 && inside.g == 255 && inside.b == 0);
        }
        // With no style to ask, the painter's own UA colour is the same one.
        assert(backdrop_commands(DisplayList::build(root, modal.get())).size() == 1);
        assert(backdrop_commands(DisplayList::build(root, modal.get()))[0] == Color(0, 0, 0, 26));
        // No element in the top layer, no backdrop.
        assert(backdrop_commands(DisplayList::build(root, nullptr)).empty());
        assert(backdrop_commands(DisplayList::build(root, nullptr, &ua)).empty());

        // An author's colour, opaque.
        const ComputedStyle red = backdrop_of("::backdrop { background-color: rgb(255, 0, 0) }", modal);
        {
            const DisplayList red_list = DisplayList::build(root, modal.get(), &red);
            const Color outside = pixel_at(red_list, 2, 2);
            assert(outside.r == 255 && outside.g == 0 && outside.b == 0);
            const Color inside = pixel_at(red_list, in_x, in_y);
            assert(inside.r == 0 && inside.g == 255 && inside.b == 0);
        }
        // Half-transparent black, and then opacity on top of it.
        const ComputedStyle half = backdrop_of("::backdrop { background-color: rgba(0, 0, 0, 0.5) }", modal);
        {
            const Color outside = pixel_at(DisplayList::build(root, modal.get(), &half), 2, 2);
            assert(outside.r >= 126 && outside.r <= 129 && outside.g == outside.r && outside.b == outside.r);
        }
        const ComputedStyle faded = backdrop_of("::backdrop { background-color: rgb(255, 0, 0); opacity: 0.5 }", modal);
        assert(backdrop_commands(DisplayList::build(root, modal.get(), &faded))[0] == Color(255, 0, 0, 128));
        {
            const Color outside = pixel_at(DisplayList::build(root, modal.get(), &faded), 2, 2);
            assert(outside.r == 255 && outside.g >= 126 && outside.g <= 129 && outside.b == outside.g);
        }
        // `opacity: 0` paints nothing at all.
        const ComputedStyle clear = backdrop_of("::backdrop { opacity: 0 }", modal);
        {
            const Color outside = pixel_at(DisplayList::build(root, modal.get(), &clear), 2, 2);
            assert(outside.r == 255 && outside.g == 255 && outside.b == 255);
        }
    }

    // -----------------------------------------------------------------------
    // Part 4: what `getComputedStyle(el, "::backdrop")` answers.
    // -----------------------------------------------------------------------
    {
        const auto dir = std::filesystem::temp_directory_path() /
                         ("litebird-backdrop-" + std::to_string(getpid()));
        std::filesystem::create_directories(dir);
        {
            std::ofstream page(dir / "page.html");
            page << R"html(<!doctype html><html><head><style>
                body { color: rgb(255, 0, 0); font-size: 40px; font-family: monospace; }
                dialog { color: rgb(0, 0, 255); font-size: 11px; font-weight: bold;
                         background-color: rgb(0, 255, 0); }
                #d::backdrop { background-color: rgb(1, 2, 3) }
                dialog::backdrop { opacity: 0.5 }
                ::backdrop { color: rgb(7, 8, 9); font-size: 10px }
                #e::backdrop { background-color: rgb(4, 5, 6) }
                :backdrop { background-color: rgb(80, 81, 82) }
                ::backdrop span { background-color: rgb(100, 101, 102) }
                ::backdrop:hover { background-color: rgb(90, 91, 92) }
                #f::backdrop { color: inherit; font-size: inherit; font-weight: inherit }
            </style></head><body><div id="w"><dialog id="d">hello</dialog><dialog id="e">two</dialog>
            <dialog id="f">three</dialog><dialog id="g">four</dialog></div></body></html>)html";
        }
        ResourceLoader::set_origin_root_for_testing("http://backdrop.test", dir.string());
        BrowserShell shell(800, 600);
        assert(shell.navigate_to("http://backdrop.test/page.html"));
        JsInterpreter& js = *shell.js_engine();
        auto ask = [&](const std::string& script) { return js.eval(script).to_string(); };

        // The rules that are not selectors are not rules: ten were written
        // and seven are.
        assert(ask("document.styleSheets[0].cssRules.length") == "7");

        // Before `showModal()`: the author's rules cascade and read back; the
        // element is not in the top layer, so it has no backdrop and none of
        // the UA sheet's rules for one.
        assert(ask("getComputedStyle(document.getElementById('d'), '::backdrop').backgroundColor") == "rgb(1, 2, 3)");
        assert(ask("getComputedStyle(document.getElementById('d'), '::backdrop').color") == "rgb(7, 8, 9)");
        assert(ask("getComputedStyle(document.getElementById('d'), '::backdrop').fontSize") == "10px");
        assert(ask("getComputedStyle(document.getElementById('d'), '::backdrop').opacity") == "0.5");
        assert(ask("getComputedStyle(document.getElementById('d'), '::backdrop').position") == "static");
        assert(ask("getComputedStyle(document.getElementById('d'), '::backdrop').display") == "inline");
        // The UA sheet's own colour is there only for the element in the top
        // layer.
        assert(ask("getComputedStyle(document.getElementById('g'), '::backdrop').backgroundColor") ==
               "rgba(0, 0, 0, 0)");
        assert(ask("(function () { document.getElementById('d').showModal();"
                   " return getComputedStyle(document.getElementById('d'), '::backdrop').position; })()") == "fixed");
        assert(ask("getComputedStyle(document.getElementById('d'), '::backdrop').display") == "block");
        assert(ask("getComputedStyle(document.getElementById('d'), '::backdrop').top") == "0px");
        assert(ask("getComputedStyle(document.getElementById('d'), '::backdrop').left") == "0px");
        assert(ask("getComputedStyle(document.getElementById('d'), '::backdrop').right") == "0px");
        assert(ask("getComputedStyle(document.getElementById('d'), '::backdrop').bottom") == "0px");
        assert(ask("getComputedStyle(document.getElementById('d'), '::backdrop').backgroundColor") == "rgb(1, 2, 3)");
        // Only the element in the top layer has a backdrop, so only its gets
        // the UA sheet's rules: `g` is a dialog and is not modal.
        assert(ask("getComputedStyle(document.getElementById('g'), '::backdrop').backgroundColor") ==
               "rgba(0, 0, 0, 0)");
        assert(ask("getComputedStyle(document.getElementById('g'), '::backdrop').position") == "static");
        // And `d` loses them again when it leaves the top layer.
        assert(ask("(function () { document.getElementById('d').close();"
                   " return getComputedStyle(document.getElementById('d'), '::backdrop').position; })()") == "static");
        assert(ask("getComputedStyle(document.getElementById('d'), '::backdrop').backgroundColor") == "rgb(1, 2, 3)");
        assert(ask("(function () { document.getElementById('d').showModal(); return 'ok'; })()") == "ok");
        // Another element's backdrop is not this one's.
        assert(ask("getComputedStyle(document.getElementById('e'), '::backdrop').backgroundColor") == "rgb(4, 5, 6)");
        // No inheritance from the dialog or the body, and `inherit` is the
        // initial value.
        assert(ask("getComputedStyle(document.getElementById('f'), '::backdrop').color") == "rgb(0, 0, 0)");
        assert(ask("getComputedStyle(document.getElementById('f'), '::backdrop').fontSize") == "16px");
        assert(ask("getComputedStyle(document.getElementById('f'), '::backdrop').fontFamily") == "serif");
        assert(ask("getComputedStyle(document.getElementById('f'), '::backdrop').fontWeight") == "400");
        assert(ask("getComputedStyle(document.getElementById('f'), '::backdrop').textAlign") == "start");
        // The originating element's own computed style is unchanged.
        assert(ask("getComputedStyle(document.getElementById('d')).backgroundColor") == "rgb(0, 255, 0)");
        assert(ask("getComputedStyle(document.getElementById('d')).color") == "rgb(0, 0, 255)");

        // The second argument: what Chromium 158 answers for each of these.
        assert(ask("getComputedStyle(document.getElementById('d')).backgroundColor") == "rgb(0, 255, 0)");
        assert(ask("getComputedStyle(document.getElementById('d'), null).backgroundColor") == "rgb(0, 255, 0)");
        assert(ask("getComputedStyle(document.getElementById('d'), undefined).backgroundColor") == "rgb(0, 255, 0)");
        assert(ask("getComputedStyle(document.getElementById('d'), '').backgroundColor") == "rgb(0, 255, 0)");
        assert(ask("getComputedStyle(document.getElementById('d'), 5).backgroundColor") == "rgb(0, 255, 0)");
        assert(ask("getComputedStyle(document.getElementById('d'), 'backdrop').backgroundColor") == "rgb(0, 255, 0)");
        assert(ask("getComputedStyle(document.getElementById('d'), '::BACKDROP').backgroundColor") == "rgb(1, 2, 3)");
        assert(ask("getComputedStyle(document.getElementById('d'), '::backdrop').getPropertyValue('background-color')") ==
               "rgb(1, 2, 3)");
        // Computed styles are read-only.
        assert(ask("(function () { try { getComputedStyle(document.getElementById('d'), '::backdrop')"
                   ".backgroundColor = 'red'; return 'no throw'; } catch (e) { return e.name; } })()") ==
               "NoModificationAllowedError");
        // Not an element.
        assert(ask("(function () { try { getComputedStyle(document, '::backdrop'); return 'no throw'; }"
                   " catch (e) { return e.name; } })()") == "TypeError");

        // The script's selector API, which is the same grammar.
        assert(ask("document.querySelectorAll('::backdrop').length") == "0");
        assert(ask("document.querySelectorAll('dialog::backdrop').length") == "0");
        assert(ask("document.querySelectorAll('::backdrop, dialog').length") == "4");
        assert(ask("document.getElementById('d').matches('dialog::backdrop')") == "false");
        assert(ask("(function () { try { document.querySelectorAll('::backdrop span'); return 'no throw'; }"
                   " catch (e) { return e.name; } })()") == "SyntaxError");
        assert(ask("(function () { try { document.querySelectorAll(':backdrop'); return 'no throw'; }"
                   " catch (e) { return e.name; } })()") == "SyntaxError");
        assert(ask("(function () { try { document.querySelectorAll('::backdrop:hover'); return 'no throw'; }"
                   " catch (e) { return e.name; } })()") == "SyntaxError");
        assert(ask("(function () { try { document.querySelectorAll('::backdrop::before'); return 'no throw'; }"
                   " catch (e) { return e.name; } })()") == "SyntaxError");
        assert(ask("(function () { try { document.querySelectorAll('::backdrop.x'); return 'no throw'; }"
                   " catch (e) { return e.name; } })()") == "SyntaxError");
    }
}
