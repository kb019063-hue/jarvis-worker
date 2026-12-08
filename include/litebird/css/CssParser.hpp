#pragma once

#include "litebird/css/StyleSheet.hpp"
#include <string_view>

namespace litebird {

/// Whether `value` satisfies the keyword-only property grammars shared by
/// stylesheet parsing and CSSStyleDeclaration. Properties without one of
/// these grammars are left to their own value parser. CSS-wide keywords and
/// var() are accepted for resolution by the cascade.
bool css_keyword_value_is_valid(std::string_view property, std::string_view value);

/// The prelude of an `@container` at-rule, read whole (CSS Containment 3
/// §4.4): an optional `<container-name>` and a `<container-condition>` of
/// `not`, `and` and `or` over size features, or a list of such conditions of
/// which any one makes the at-rule apply. `valid` is false when the prelude
/// does not parse; such an at-rule is dropped. Both readers of a container
/// query -- the cascade of layout and paint, and `getComputedStyle` -- use
/// this, so that they cannot answer differently.
ContainerPrelude parse_container_prelude(std::string_view prelude);

class CssParser {
public:
    static StyleSheet parse(std::string_view css);

    /// Is this a declaration, or a condition over declarations, that this
    /// engine understands? The one evaluator behind `@supports (...) { }` and
    /// `CSS.supports(...)` (CSS Conditional Rules 3 §3, CSSOM §3.2): a
    /// declaration `prop: value`, a `not`/`and`/`or` combination of those in
    /// parentheses, or `selector(...)`. Both surfaces ask this same function,
    /// so they cannot answer differently -- which is what the standard asks of
    /// them, and what a page that features a rule and then writes it relies on.
    static bool supports_condition(std::string_view condition);

    /// A media query list, parsed (Phase 870): the one evaluator
    /// `window.matchMedia` and a sheet's `media` list share, with `not`,
    /// `only`, the alternatives' any-of, an unknown type negatable and an
    /// unknown or malformed feature false even negated (Media Queries 4 §2.1,
    /// §3). Ask `MediaQuery::matches` with the window for the answer.
    static MediaQuery parse_media_query_list(std::string_view str);

private:
    explicit CssParser(std::string_view css);
    StyleSheet parse_stylesheet();

    void consume_whitespace_and_comments();
    char peek(size_t offset = 0) const;
    char advance();
    bool match(char expected);

    void parse_stylesheet_blocks(StyleSheet& sheet);
    void skip_at_rule_remainder();
    std::string read_prelude_before_brace_or_semicolon();
    bool evaluate_supports_condition(std::string_view cond, int depth = 0) const;
    bool supports_declaration(std::string_view decl) const;

    Selector parse_selector();
    SimpleSelector parse_simple_selector(std::string& raw_out, bool& has_host, bool& has_pseudo_element);
    /// Which pseudo-element the last `parse_simple_selector` call saw: 0 none,
    /// 1 `::before`, 2 `::after`. A member rather than a fourth out-parameter so
    /// the signature stays as the callers know it.
    uint8_t last_pseudo_element{0};
    /// The selector being read put `::backdrop` where the grammar does not
    /// allow it: with one colon or with an argument (the pseudo-element has
    /// one spelling and takes no argument), as the argument of a functional
    /// pseudo-class, after another pseudo-element, or before anything else in
    /// its compound. Such a selector is not one.
    bool m_backdrop_invalid{false};
    Declaration parse_declaration();
    Rule parse_rule();
    static MediaQuery parse_media_query(std::string_view str);
    static MediaQuery parse_single_media_query(std::string_view str);
    KeyframesRule parse_keyframes();
    FontFaceRule parse_font_face();

    std::string_view m_css;
    size_t m_cursor{0};
    size_t m_anon_layer_counter{0};
};

} // namespace litebird
