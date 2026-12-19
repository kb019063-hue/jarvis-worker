#pragma once

#include "litebird/css/StyleSheet.hpp"
#include <string_view>

namespace litebird {

/// Whether `value` satisfies the keyword-only property grammars shared by
/// stylesheet parsing and CSSStyleDeclaration. Properties without one of
/// these grammars are left to their own value parser. CSS-wide keywords and
/// var() are accepted for resolution by the cascade.
bool css_keyword_value_is_valid(std::string_view property, std::string_view value);

/// Whether the property is one whose value GridGrammar.hpp parses from the
/// source text with its escapes intact: `grid-column-end: \31st` is the
/// ident `1st` and `grid-column-end: 1st` is a number and an ident and
/// invalid, and only the source says which was written. A value of one of
/// these is not decoded before the grammar sees it (Phase 944).
bool is_grid_property(const std::string& property);

/// The prelude of an `@container` at-rule, read whole (CSS Containment 3
/// §4.4): an optional `<container-name>` and a `<container-condition>` of
/// `not`, `and` and `or` over size features, or a list of such conditions of
/// which any one makes the at-rule apply. `valid` is false when the prelude
/// does not parse; such an at-rule is dropped. Both readers of a container
/// query -- the cascade of layout and paint, and `getComputedStyle` -- use
/// this, so that they cannot answer differently.
ContainerPrelude parse_container_prelude(std::string_view prelude);

/// CSS Nesting: the selector list of a style rule nested in one whose selector
/// list, as written, is `parent`. `&` is replaced by `:is(parent)`; a selector
/// without `&` is a descendant of it. Empty when `prelude` is not a list.
std::string resolve_nested_selector_list(std::string_view parent, std::string_view prelude);
/// The `{` that opens a style rule nested at `from`: the first `{` before any
/// `;` or `}`, outside brackets, strings and comments. npos when the next thing
/// is a declaration, including a custom property whose value holds braces.
std::size_t nested_rule_open_brace(std::string_view text, std::size_t from);
/// The `}` that closes the block opened by the `{` at `open`, or npos.
std::size_t matching_close_brace(std::string_view text, std::size_t open);
/// The index just past the `;` that ends the declaration at `from`, outside
/// brackets, braces and strings; the end of `text` when there is none.
std::size_t declaration_end(std::string_view text, std::size_t from);

class CssParser {
public:
    static StyleSheet parse(std::string_view css);
    /// Whether a `@supports` condition holds — the answer the cascade that
    /// paints asks when the sheet is parsed, `CSS.supports` asks directly,
    /// and (since Phase 1007) the cascade behind `getComputedStyle` asks
    /// without re-parsing the sheet. The condition is a fact of the engine,
    /// so every caller gets the same answer. A condition that is not
    /// well-formed does not hold.
    static bool supports_condition_holds(std::string_view cond);
    /// Whether a `@supports` condition is well-formed at all — the grammar
    /// CSS Conditional Rules 3 gives it, which both references ask before
    /// they ask whether it holds: a malformed condition makes the whole
    /// at-rule invalid, and an invalid at-rule is not in the sheet. This is
    /// the half `supports_condition_holds` answers no to for free; the CSSOM
    /// needs it on its own to decide whether the block exists.
    static bool supports_condition_valid(std::string_view cond);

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
    /// Reads a rule's block: declarations, and nested style rules (CSS Nesting),
    /// which go to `m_nested_rules` in source order, a parent before its own.
    void parse_rule_body(Rule& rule);
    /// True when the next thing in a block is a nested rule: a `{` comes before
    /// any `;` or `}`, outside brackets and strings. A custom property's value
    /// may hold braces and is not one.
    bool nested_rule_follows() const;
    /// The selector list of a nested rule, written against the enclosing
    /// rule's: `&` is replaced by `:is(parent)`, and without `&` the child is
    /// a descendant of it. Empty when the list is not one.
    std::string resolve_nested_selectors(std::string_view prelude) const;
    /// The rules nested in the block being read, taken by the caller after it.
    std::vector<Rule> m_nested_rules;
    /// The selector list of the rule whose block is being read, as written.
    std::string m_parent_selector_text;
    /// How many style rules a nested rule is inside. A block nested deeper than
    /// kMaxNestedRuleDepth is skipped, not resolved: resolving every level copies
    /// the whole parent selector, so n unclosed blocks cost O(n^2) or worse.
    static constexpr int kMaxNestedRuleDepth = 64;
    int m_nested_rule_depth{0};
    MediaQuery parse_media_query(std::string_view str);
    MediaQuery parse_single_media_query(std::string_view str);
    KeyframesRule parse_keyframes();
    FontFaceRule parse_font_face();

    std::string_view m_css;
    size_t m_cursor{0};
    size_t m_anon_layer_counter{0};
};

} // namespace litebird
