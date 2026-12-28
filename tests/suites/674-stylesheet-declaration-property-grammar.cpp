// Phase 674, finding 674: stylesheet keyword declarations bypassed the CSSOM grammar.
//
// `CSSStyleDeclaration` already knew the keyword grammars added in Phase 235,
// but CSSParser kept every declaration and the layout cascade interpreted a
// subset of invalid values as their initial value. An invalid later declaration
// could therefore undo a valid earlier one. Both sheet parsers now share the
// same keyword-value check before a declaration reaches a cascade.
TEST(stylesheet_keyword_declarations_use_the_property_grammar) {
    using namespace litebird;

    struct KeywordCase {
        const char* property;
        const char* valid;
    };
    const KeywordCase cases[] = {
        {"outline-style", "solid"},
        {"display", "block"},
        {"position", "relative"},
        {"visibility", "hidden"},
        {"float", "left"},
        {"clear", "both"},
        {"box-sizing", "border-box"},
        {"overflow-x", "clip"},
        {"overflow-y", "auto"},
        {"flex-direction", "column"},
        {"flex-wrap", "wrap"},
        {"list-style-position", "inside"},
        {"text-align", "center"},
        {"font-style", "italic"},
        {"text-transform", "uppercase"},
        {"table-layout", "fixed"},
        {"border-collapse", "collapse"},
        {"empty-cells", "hide"},
        {"caption-side", "bottom"},
        {"writing-mode", "vertical-rl"},
        {"direction", "rtl"},
        {"unicode-bidi", "isolate"},
        {"mix-blend-mode", "multiply"},
        {"isolation", "isolate"},
        {"object-fit", "cover"},
        {"white-space", "pre-wrap"},
        {"word-break", "break-all"},
        {"overflow-wrap", "anywhere"},
        {"hyphens", "auto"},
        {"vertical-align", "middle"},
        {"pointer-events", "none"},
        {"user-select", "text"},
        {"resize", "horizontal"},
        {"list-style-type", "decimal"},
        {"background-repeat", "repeat-x"},
        {"background-attachment", "fixed"},
        {"background-clip", "content-box"},
        {"background-origin", "padding-box"},
        {"appearance", "checkbox"},
        {"touch-action", "pan-x"},
        {"scroll-behavior", "smooth"},
        {"image-rendering", "pixelated"},
        {"justify-content", "space-between"},
        {"align-items", "center"},
        {"align-self", "stretch"},
        {"align-content", "space-evenly"},
        {"justify-items", "end"},
        {"cursor", "pointer"},
    };

    // Each property keeps an allowed keyword and drops an invalid declaration
    // of the same property, rather than letting the cascade treat it as a
    // reset to the property's initial value.
    for (const auto& c : cases) {
        const std::string css = std::string(".target { ") + c.property + ": " + c.valid + "; " + c.property +
                                ": not-a-keyword; }";
        const StyleSheet sheet = CssParser::parse(css);
        assert(sheet.rules.size() == 1);
        assert(sheet.rules[0].declarations.size() == 1);
        assert(sheet.rules[0].declarations[0].property == c.property);
        assert(sheet.rules[0].declarations[0].value == c.valid);
    }

    // The parser's keyword-only rules must not reject values whose grammar is
    // richer, or values that must wait for custom-property substitution.
    const StyleSheet deferred = CssParser::parse(
        ".target { font-weight: 700; will-change: transform, opacity; display: var(--display); position: inherit; }");
    assert(deferred.rules.size() == 1);
    assert(deferred.rules[0].declarations.size() == 4);

    const StyleSheet keyframes = CssParser::parse(
        "@keyframes sample { to { display: block; display: not-a-keyword; } }");
    assert(keyframes.keyframes.size() == 1);
    assert(keyframes.keyframes[0].keyframes.size() == 1);
    assert(keyframes.keyframes[0].keyframes[0].declarations.size() == 1);
    assert(keyframes.keyframes[0].keyframes[0].declarations[0].value == "block");

    const StyleSheet unsupported = CssParser::parse(
        "@supports (visibility: not-a-keyword) { .target { display: block; } }");
    assert(unsupported.rules.empty());

    // This property used to interpret an invalid declaration as `auto`. In a
    // stylesheet the invalid declaration must disappear, leaving the earlier
    // `fixed` value in the actual layout cascade.
    auto document = HtmlParser::parse(
        "<!doctype html><style>table { table-layout: fixed; table-layout: not-a-keyword; }</style>"
        "<table id='target'></table>");
    auto table = document->get_element_by_id("target");
    assert(table);
    const StyleResolver resolver = DocumentStyles::build_resolver(*document, nullptr, 200.0f, 100.0f);
    assert(resolver.resolve_style(table).table_layout == TableLayout::Fixed);

    // The script-facing CSSOM parser uses the same keyword grammar. It must
    // serialize the kept declaration and compute the same value for a <style>
    // rule, rather than exposing the invalid raw declaration.
    TestPage page;
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><style>table { table-layout: fixed; table-layout: not-a-keyword; }</style>"
                 "<table id='target'></table>");
    js.notify_document_loaded();
    assert(js.eval("document.querySelector('style').sheet.cssRules[0].style.cssText").to_string() ==
           "table-layout: fixed;");
    assert(js.eval("getComputedStyle(document.getElementById('target')).tableLayout").to_string() == "fixed");
}
