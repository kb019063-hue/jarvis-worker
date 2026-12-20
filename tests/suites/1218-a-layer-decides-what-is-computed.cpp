// Phase 1218: `getComputedStyle` ranks a rule by the cascade layer it stands in.
//
// The computed cascade ordered what matched by importance, specificity and
// position, and knew nothing of `@layer`: a layered rule was ranked by its
// specificity as if the layer were not there, while the cascade that paints
// knew the layers and their order. A script and a person looking at the page
// saw two different pages.
//
// Every answer here is Chromium 158's, from the table Phase 999 wrote down on
// 9 December 2026 (`docs/tasks/999-what-is-painted-and-what-getcomputedstyle-
// says-disagree-about-layers.md`), whose rows are numbered here as they are
// there. A and B are two colours and black is the body's.
TEST(a_layer_decides_what_is_computed) {
    using namespace litebird;
    const std::string A = "rgb(255, 0, 0)", B = "rgb(0, 0, 255)";
    const auto document = [](const std::string& sheet, const std::string& attribute = "") {
        return "<!doctype html><style>body{color:rgb(0,0,0)}" + sheet + "</style><p id=p class=p" +
               attribute + ">Q</p>";
    };
    const auto computed_in = [](const std::string& html) {
        TestPage page(TestPage::WithUrl{});
        JsInterpreter& js = page.load(html);
        return js.eval("getComputedStyle(document.getElementById('p')).color").to_string();
    };
    const auto computed = [&](const std::string& sheet, const std::string& attribute = "") {
        return computed_in(document(sheet, attribute));
    };
    // What the letter is painted in: the painting cascade is a second walk of
    // the same declarations, and this phase changed it too, so the colour the
    // display list carries is asserted beside the colour the script reads.
    const auto painted_in = [](const std::string& html) {
        auto doc = HtmlParser::parse(html);
        StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr, 400.0f, 300.0f);
        auto root = LayoutTree::build(doc, resolver, 400.0f, 300.0f);
        assert(root);
        // Named, not iterated from a temporary (the sanitizer job's
        // stack-use-after-scope).
        const DisplayList list = DisplayList::build(root);
        for (const auto& command : list.commands()) {
            if (const auto* text = std::get_if<DrawTextCommand>(&command)) {
                if (text->text == "Q") return text->color;
            }
        }
        assert(false && "the letter is painted");
        return Color{};
    };
    const auto painted = [&](const std::string& sheet, const std::string& attribute = "") {
        return painted_in(document(sheet, attribute));
    };
    const Color red(255, 0, 0), blue(0, 0, 255), black(0, 0, 0);

    // Row 1. A rule of no layer beats a rule of a layer, whatever the
    // specificity: `#p` in `a` was winning with `A` before this phase.
    assert(computed("@layer a{#p{color:" + A + "}} .p{color:" + B + "}") == B);
    // Row 2. The same sheet the other way round: the layer is not a position.
    assert(computed(".p{color:" + B + "} @layer a{#p{color:" + A + "}}") == B);
    // Row 3. `!important` reverses the layer order: the earlier layer's
    // important declaration beats the later unlayered one.
    assert(computed("@layer a{.p{color:" + A + "!important}} #p{color:" + B + "!important}") == A);
    // Row 4. `@layer a, b;` sets the order before either block: `b` is the
    // later layer, so its `A` wins over `a`'s `B`.
    assert(computed("@layer a,b; @layer b{.p{color:" + A + "}} @layer a{#p{color:" + B + "}}") == A);
    // Row 5. A layer inside a `@supports` block is a layer of the sheet.
    assert(computed("@supports (color:red){@layer s{#p{color:" + A + "}}} p.p{color:" + B + "}") == B);
    // Row 10. A layer nested inside another: the parent's own declarations
    // are ranked above the layers nested in it, so `.p`'s `B` wins.
    assert(computed("@layer a{@layer c{#p{color:" + A + "}} .p{color:" + B + "}}") == B);
    // Row 6. `revert-layer` rolls the property back to the layer below the
    // one the declaration is in — `a`'s `A` — where it used to give the
    // initial value.
    assert(computed("@layer a{#p{color:" + A + "}} @layer b{#p{color:revert-layer}}") == A);
    // Row 7. The same rollback from the style attribute, which is its own
    // origin: it lands on the author sheet's `A`.
    assert(computed("#p{color:" + A + "}", " style=\"color:revert-layer\"") == A);
    assert(painted("#p{color:" + A + "}", " style=\"color:revert-layer\"") == red);
    // Rows 8 and 9 computed right before this phase, with `revert-layer` and
    // `revert` reaching nothing to revert to; they are here so that a change
    // to the ordering cannot quietly take them away.
    assert(computed("#p{color:" + A + "} #p{color:revert-layer}") == "rgb(0, 0, 0)");
    assert(computed("#p{color:" + A + "} .p{color:revert!important}") == "rgb(0, 0, 0)");
    assert(painted("#p{color:" + A + "} #p{color:revert-layer}") == black);
    assert(painted("#p{color:" + A + "} .p{color:revert!important}") == black);

    // The painting cascade, on the rows this phase moved there: the unlayered
    // rule wins (row 1), `!important` reverses the order (row 3), the two
    // `revert-layer` rows roll back into the author origin (rows 6 and 7),
    // and a layer nested in another loses to its parent's own declarations
    // (row 10). Row 11, the paused animation's value, is still open in both
    // walks and is not asserted here.
    assert(painted("@layer a{#p{color:" + A + "}} .p{color:" + B + "}") == blue);
    assert(painted("@layer a{.p{color:" + A + "!important}} #p{color:" + B + "!important}") == red);
    assert(painted("@layer a{#p{color:" + A + "}} @layer b{#p{color:revert-layer}}") == red);
    assert(painted("@layer a{@layer c{#p{color:" + A + "}} .p{color:" + B + "}}") == blue);

    // A `revert-layer` rolls back past the whole layer it stands in, not only
    // past the last declaration applied: `b`'s second rule puts back `a`'s
    // colour, which `b`'s first rule had already replaced (the landing
    // session's `t5`).
    const std::string same_layer =
        "@layer a{#p{color:" + A + "}} @layer b{#p{color:" + B + "} #p{color:revert-layer}}";
    assert(computed(same_layer) == A);
    assert(painted(same_layer) == red);

    // Where a rollback leaves the author origin, the property is `unset`, and
    // `color` is inherited: the parent's colour, not black -- the other half of
    // finding 893's trap, which the first cut of this phase re-introduced (the
    // landing session's `t6`, three ways).
    const Color purple(160, 40, 180);
    const std::string purple_page = " style=\"color:rgb(160, 40, 180)\"";
    const auto inherited = [&](const std::string& sheet, const std::string& attribute) {
        return "<!doctype html><style>" + sheet + "</style><div" + purple_page + ">" +
               "<span id=p class=p" + attribute + ">Q</span></div>";
    };
    const std::string layered = "@layer a{#p{color:revert-layer}}";
    assert(computed_in(inherited(layered, "")) == "rgb(160, 40, 180)");
    assert(painted_in(inherited(layered, "")) == purple);
    assert(computed_in(inherited("", " style=\"color:revert\"")) == "rgb(160, 40, 180)");
    assert(painted_in(inherited("", " style=\"color:revert\"")) == purple);
    assert(computed_in(inherited("", " style=\"color:revert-layer\"")) == "rgb(160, 40, 180)");
    assert(painted_in(inherited("", " style=\"color:revert-layer\"")) == purple);
}
