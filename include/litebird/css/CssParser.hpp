#pragma once

#include "litebird/css/StyleSheet.hpp"
#include <string_view>

namespace litebird {

/// Whether `value` satisfies the keyword-only property grammars shared by
/// stylesheet parsing and CSSStyleDeclaration. Properties without one of
/// these grammars are left to their own value parser. CSS-wide keywords and
/// var() are accepted for resolution by the cascade.
bool css_keyword_value_is_valid(std::string_view property, std::string_view value);

/// Whether this engine keeps a declaration of this property in a style: the
/// names `element.style`, a `style` attribute and `setProperty` accept.
/// CSS Conditional Rules 3 defines a declaration as supported when the
/// processor accepts it in a style rule (the landing session's note, 10
/// December 2026: the paragraph number was wrong in an earlier head), so
/// `CSS.supports` and `@supports` ask this table as well as the cascade's own.
bool css_property_is_known(std::string_view property);

/// The engine's own parser for `property: value` in a style rule, as the style
/// layer holds it: does a rule keep this declaration? The style layer installs
/// it, because it is the layer that owns the per-property value grammars.
/// `CssParser::supports_declaration` asks it, so that a feature query cannot
/// answer yes to a declaration the engine would drop -- CSS Conditional Rules 3
/// makes support exactly that question: a processor supports a declaration if
/// it accepts it in a style rule. The name is asked as the style object knows
/// it, aliases resolved, and the value is checked as well as the name.
using CssDeclarationValidator = bool (*)(std::string_view property, std::string_view value);
void install_css_declaration_validator(CssDeclarationValidator validator);

/// What a value's `var()` functions say about the declaration that holds it
/// (CSS Variables 1 §3). `Present`: at least one well-formed `var()`, and
/// nothing the declaration grammar of §3 refuses -- the declaration is kept as
/// it stands, whatever property it is (its validity is decided when the
/// substitution is known). `Broken`: a `var()` whose argument is not
/// `<custom-property-name> [, <declaration-value>?]?`, or a `var()` left open
/// with something after its name, or one inside a `url()` token, or a `)` at
/// the top level -- the declaration is invalid. `None`: no `var()`; the
/// property's own grammar answers. Strings and comments are their own tokens:
/// `"var(--x)"` holds no var-function, and `/*var(--x)*/ 1px` holds none
/// either.
enum class CssVarScan { None, Present, Broken };
CssVarScan css_scan_var_functions(std::string_view value);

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
/// CSS Variables 1 §3, on what a `var()` call may hold. Two readings, and both
/// are the end of a declaration rather than a value inside one: a semicolon at
/// the top level of a variable's argument list (`--x: var(--y, 1px; 2px)`) ends a
/// value instead of filling in a fallback, and a call with nothing before its
/// first comma (`var()`, `var(,)`, `var( , 1px)`) names no property to
/// substitute. jsdom 31.0.0 and Chromium 158.0.0 drop the declaration for either,
/// at the `style` attribute, at a `cssText` write, in a sheet and through
/// `setProperty` alike. The semicolon has to sit in the innermost frame open at
/// it, and that frame has to be a `var(` call — so `func(a; b)` and
/// `--x: { a: b }` stay (a block, a bracket and a plain parenthesis are not
/// `var`), while `(var(a; b))`, `{ var(a; b) }` and `url(var(a;b))` do not. The
/// name has to be `var` exactly, and it is read as a token: whichever way the page
/// spells its case, with an escape spelling the character it stands for, and with
/// the bracket standing at the end of the run and not after a number, an at-keyword
/// or a hash — so `V\41R(a; b)` is `VAR(a; b)` and is refused, while `1var(a; b)`,
/// `@var(a; b)` and `#var(a; b)` are ordinary text and are kept. It is the scan of
/// `css_variable_call_at` in `litebird/css/CssText.hpp`, which the substitution
/// reads through too: a value cannot be refused at one door for a reference that
/// the same letters make at another.
bool variable_call_invalid(std::string_view text);

/// CSS Nesting: the prelude of a nested at-rule, written `@keyword rest` with
/// white space and comments stripped around it. `keyword` is the at-keyword
/// lowercased, `rest` the condition as written after it (possibly empty).
/// False when `prelude` does not start with `@`. Both readers of a nested
/// at-rule -- the layout parser and the CSSOM one -- use this, so a block is
/// kept or dropped the same way by both.
bool nested_at_rule_prelude(std::string_view prelude, std::string& keyword, std::string& rest);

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

    /// What an `@import` says after its URL, CSS Cascading 5 §4.1: `layer` or
    /// `layer(name)`, then `supports(...)`, then a media list. A malformed
    /// layer or supports makes the import invalid. `supports` is the text as
    /// written inside the parentheses; `layer` is the name, empty for the bare
    /// anonymous `layer`. Comments are not part of any of it.
    struct ImportConditions {
        bool layered{false};
        std::string layer;
        bool supported{false};
        std::string supports;
        std::string media;
    };
    static bool parse_import_conditions(std::string_view after_url, ImportConditions& out);
    /// The condition a `supports(...)` of an `@import` means: a declaration
    /// `prop: value` is `(prop: value)`, and a condition (`not (...)`, `(...)`,
    /// `selector(...)`) is as written.
    static std::string import_supports_condition(std::string_view as_written);

    /// Is this a declaration, or a condition over declarations, that this
    /// engine understands? The one evaluator behind `@supports (...) { }` and
    /// `CSS.supports(...)` (CSS Conditional Rules 3 §3, CSSOM §3.2): a
    /// declaration `prop: value`, a `not`/`and`/`or` combination of those in
    /// parentheses, or `selector(...)`. Both surfaces ask this same function,
    /// so they cannot answer differently -- which is what the standard asks of
    /// them, and what a page that features a rule and then writes it relies on.
    static bool supports_condition(std::string_view condition);

    /// `CSS.supports(property, value)`: one declaration, read as a declaration
    /// and not as a condition -- what the text leaves open is closed by the end
    /// of the input (CSS Syntax 3 §4.3.9), so `CSS.supports('--x', 'calc[1px')`
    /// is true, as Chromium 158 has it, where the condition form of the same
    /// text is false.
    static bool supports_declaration_text(std::string_view decl);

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
    /// The conditions the nested at-rules (`@media`, `@container`) written in
    /// the blocks being read put on what their contents flatten to: an at-rule
    /// nested in a style rule does not make a rule of its own here, its block's
    /// declarations and nested rules carry the condition instead (CSS
    /// Nesting). Outermost first; each must apply.
    std::vector<MediaQuery> m_nested_media;
    std::vector<ContainerPrelude> m_nested_container;
    /// True while a nested at-rule's own block is being read: every declaration
    /// run in it is conditional on the at-rule, so each becomes a rule of its
    /// own in `m_nested_rules`, on the enclosing rule's own selectors, rather
    /// than declarations of that rule.
    bool m_runs_to_nested_rules{false};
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
