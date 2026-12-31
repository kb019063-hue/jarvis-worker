#pragma once

// Selectors for scripts: querySelector, querySelectorAll, matches, closest.
//
// The stylesheet cascade has its own selector type (css/StyleSheet.hpp), built
// for matching every rule against every element quickly and for a parser that
// must keep going after anything it does not understand. A script's selector
// is the opposite case: one selector, usually matched once, and a selector
// that does not parse is an error the script must be told about (a
// SyntaxError). The cascade's matcher also knows nothing about what only a
// live page has: whether a checkbox is checked now, which element has focus,
// what `:scope` is.
//
// So this is a second, complete implementation of Selectors Level 4 as pages
// use it: compound selectors with type, id, class and attribute parts
// (all seven operators and the `i` flag), the four combinators, selector
// lists, the structural pseudo-classes including `:nth-child(an+b of S)`,
// `:not()`, `:is()`, `:where()`, `:has()`, `:scope`, `:root`, `:empty`, the
// form states (`:checked`, `:disabled`, `:required`, `:valid`, ...), the link
// and focus states, and `:defined`. A pseudo-element parses and matches no
// element, as the standard says for these methods.
//
// Matching does not recurse over the tree and keeps no state between calls.

#include "litebird/dom/Element.hpp"

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace litebird {

class SelectorList;

/// The `@namespace` declarations of one stylesheet (CSS Namespaces 1 §3):
/// the default namespace and the prefix map its selectors are written
/// against. Selectors are qualified when their rules are parsed, so a
/// sheet's namespaces are fixed when the sheet is parsed — the browser
/// qualifies at match time, which answers the same for a sheet whose
/// declarations do not move.
struct SelectorNamespaces {
    bool has_default{false};
    std::string default_uri;
    std::map<std::string, std::string> prefixes;
};

namespace selector_detail {

/// How the namespace of a compound's type part was written: `none` for a
/// bare part — which a sheet that declares a default namespace qualifies
/// (CSS Namespaces 1 §4) — `any` for `*|`, `uri` for `|`, `prefix|` and a
/// bare part of a sheet with a default. The browser gates every compound
/// of such a sheet by it (its `.c` under a default svg namespace matches
/// no HTML element), which is what `uri` stands for here.
enum class NamespaceForm { none, any, uri };

enum class AttributeNamespaceForm { none, any, uri };

struct AttributePart {
    std::string name;           // local name, compared lowercased on HTML elements
    std::string name_lower;
    char op{0};                 // 0 presence, '=' exact, '~' word, '|' prefix-dash, '^', '$', '*'
    std::string value;
    bool ignore_case{false};
    /// The `s` flag. HTML 4.16.2 folds the *values* of its own list of
    /// attribute names even where no `i` was written; `s` asks for that
    /// folding to be undone and the comparison made case-sensitive again.
    bool case_sensitive{false};
    /// An attribute namespace qualifier: `[*|name]` matches any namespace,
    /// while `[name]` and `[|name]` match no namespace; declared prefixes
    /// resolve to their stylesheet's namespace URI.
    AttributeNamespaceForm namespace_form{AttributeNamespaceForm::none};
    std::string namespace_uri;
};

enum class Pseudo {
    FirstChild, LastChild, OnlyChild, NthChild, NthLastChild,
    FirstOfType, LastOfType, OnlyOfType, NthOfType, NthLastOfType,
    Not, Is, Has, Empty, Root, Scope,
    Checked, Disabled, Enabled, Required, Optional, ReadOnly, ReadWrite, PlaceholderShown,
    Valid, Invalid, Link, Hover, Active, Focus, FocusWithin, Target, Defined,
    /// `:modal`: this element is the dialog the document has made modal
    /// (`showModal()`), HTML's "blocked by a modal dialog". Not a static
    /// property of the tree, so it is answered from the document at match time
    /// the way `:target` and `:focus` are.
    Modal,
    /// `:open`: an HTML `<details>` or `<dialog>` element carrying its `open`
    /// attribute (HTML §4.14.2 / Selectors 4 §9.4).
    Open,
    /// `:popover-open`: an HTML popover in its showing state.
    PopoverOpen,
    /// `:playing`, `:paused`, `:muted`: live playback and mute states of an
    /// HTML `<video>` or `<audio>` element (HTML §4.14.2 / Selectors 4 §10).
    Playing, Paused, Muted,
    /// `:lang()`: the element is in one of the language ranges in the
    /// argument. Selectors 4; the language is the nearest `lang` or
    /// `xml:lang` attribute on the element or an ancestor (Phase 735).
    Lang,
    /// `:host` and `:host(...)`: the shadow host, from its own tree (CSS
    /// Scoping 1 §3.2). A script query never matches it -- the host is not
    /// in the tree a query walks, and it matched nothing before -- but the
    /// computed cascade asks it of the host directly, with the argument
    /// kept for the specificity §3.1 gives `:host()`.
    Host,
    /// `:host-context(...)`: the host question about the flat ancestors —
    /// the host itself and its parent chain, crossing a shadow boundary
    /// upward (CSS Scoping 1 §3.2, as Chromium 158 answers it: the nested
    /// host of the watch's page answers through the outer host's light
    /// chain, and the host itself answers its own class).
    HostContext,
    Never                       // a pseudo-element, or a state nothing here is ever in
};

struct PseudoPart {
    Pseudo kind{Pseudo::Never};
    int a{0};                   // an+b
    int b{0};
    std::shared_ptr<SelectorList> list;     // :not, :is, :where, :has, and `of S`
    bool no_specificity{false};             // :where(): matches like :is(), counts for nothing
    /// `:lang()`'s language range, ASCII lowercased at parse time: a language
    /// tag carries no case (RFC 5646 section 2.1), and the comparison is
    /// ASCII case-insensitive whatever the selector wrote. One bare range:
    /// Selectors 4 also allows a comma-separated list, quoted strings and
    /// escaped wildcards, but the two references of the differential reject
    /// all three (measured, Phase 735), and the engine follows them.
    std::string lang_range;
    /// `::part(name)`'s argument (CSS Shadow Parts §3), the one identifier
    /// the pseudo-element names. Empty for every other pseudo.
    std::string part_name;
};

struct Compound {
    bool any_type{true};
    std::string type;           // as written
    std::string type_lower;
    /// `*` and `*|*`: a universal selector was written here. It adds nothing
    /// to the specificity (Selectors 4 §17), and a compound that holds it
    /// beside a `:host` matches nothing — the host has no features for it to
    /// match (CSS Scoping 1 §3.2, the watch's trial of 10 December).
    bool universal{false};
    /// The namespace the compound was written in: `any` matches whatever
    /// namespace the element has, `uri` only `namespace_uri` (empty is an
    /// element in no namespace), `none` whatever it has — the compound of a
    /// sheet without a default namespace, or one written `*|`.
    NamespaceForm ns_form{NamespaceForm::none};
    std::string namespace_uri;
    std::vector<std::string> ids;
    std::vector<std::string> classes;
    std::vector<AttributePart> attributes;
    std::vector<PseudoPart> pseudos;
    /// The pseudo-element this compound ends in, when it names one that has a
    /// cascade of its own: `::before` and `::after` (CSS Pseudo-Elements 4
    /// §4.1) and `::backdrop` (CSS Positioned Layout 4 §3.2). A
    /// pseudo-element is the subject of its selector, so a compound that
    /// names one matches no element; `pseudo_element_index` is the entry of
    /// `pseudos` that stands for it, which the pseudo-element cascade leaves
    /// out of the match and the specificity counts as a type.
    std::string pseudo_element;
    int pseudo_element_index{-1};
    /// True when the compound names any pseudo-element (`::before`, `::first-line`,
    /// `::selection`, `::part()`, etc.), including those without a cascade of
    /// their own, so functional pseudo-classes (`:not()`, `:has()`, `:is()`,
    /// `:where()`, `:nth-child(... of ...)`, `:host()`) can reject or drop it.
    bool has_pseudo_element{false};
};

struct Complex {
    /// Left to right. combinators[i] stands between compounds[i] and
    /// compounds[i + 1]: ' ' descendant, '>' child, '+' next sibling,
    /// '~' later sibling.
    std::vector<Compound> compounds;
    std::vector<char> combinators;
    /// Inside :has() only: how the first compound relates to the element
    /// :has() is asked about. ' ' when none was written.
    char leading{' '};
};

} // namespace selector_detail

/// The shadow host of the tree `element` belongs to: the host of the shadow
/// root at the top of its parent chain, or null when the chain ends at a
/// document. This is the tree context `:host` is judged in (CSS Scoping 1
/// §4) — the subject's own tree for `matches()`, the queried root's tree for
/// a query, the tree a cascade rule is matched against. A walk that climbs
/// itself derives it once and passes it on, or asking about an element two
/// hundred thousand levels down would take the square of that.
const Element* tree_host_of(const Element& element);


class SelectorList {
public:
    /// Parses a selector list. False when it is not a valid one; `out` is
    /// then unusable. `namespaces` is the `@namespace` context of the sheet
    /// the selector is part of, when it has one: the default namespace and
    /// the prefixes qualify its type parts (CSS Namespaces 1 §4). A selector
    /// a script gives has nowhere to declare one and parses without.
    static bool parse(std::string_view text, SelectorList& out,
                      const SelectorNamespaces* namespaces = nullptr);

    /// Whether `element` matches any selector of the list. `scope` is what
    /// `:scope` matches: the element a query was started on. With none,
    /// `:scope` matches the root element, like `:root`. `tree_host` is the
    /// shadow host of the tree `element` belongs to when the caller knows
    /// it already (a cascade deriving it once for its whole walk); with
    /// none it is derived here. `tree_host_known` says the caller did that
    /// deriving — `tree_host` is then the answer even when it is null,
    /// which is what a document-tree element's is, and a null `tree_host`
    /// without the flag means "not derived yet".
    bool matches(const Element& element, const Node* scope = nullptr,
                 const Element* tree_host = nullptr, bool tree_host_known = false) const;

    /// For the cascade: the specificity of the most specific selector of the
    /// list that `element` matches, as ids * 1,000,000 + classes * 1,000 +
    /// types (attribute selectors and pseudo-classes count as classes), or -1
    /// when it matches none.
    long matching_specificity(const Element& element, const Node* scope = nullptr,
                              const Element* tree_host = nullptr, bool tree_host_known = false) const;

    /// The specificity of the most specific selector of the list, whatever it
    /// matches, packed as `matching_specificity` packs it: Selectors 4 §17 for
    /// `:not()` and `:has()`, whose specificity is that of their argument.
    long most_specific() const;

    /// For the cascade of a pseudo-element: the specificity of the most
    /// specific selector of the list whose *subject* compound names
    /// `pseudo_element` (ASCII lower-case, no colons: "before", "after" or
    /// "backdrop") and whose
    /// every other part `element` matches, or -1 when there is none. The
    /// pseudo-element itself is left out of the match, so the originating
    /// element is matched by everything else the selector says.
    long matching_specificity_for_pseudo(const Element& element, std::string_view pseudo_element,
                                         const Node* scope = nullptr, const Element* tree_host = nullptr,
                                         bool tree_host_known = false) const;

    /// For the cascade of a shadow tree's part (CSS Shadow Parts §3): the
    /// specificity of the most specific selector of the list whose subject is
    /// `::part(name)` for one of `part_names`, and whose other parts the shadow
    /// host `host` matches (the pseudo-element left out, its type counted), or
    /// -1 when there is none. The rule is an outer one to the part's element.
    long matching_specificity_for_part(const Element& host, const std::vector<std::string>& part_names,
                                       const Node* scope = nullptr, const Element* tree_host = nullptr,
                                       bool tree_host_known = false) const;

    /// For the cascade of a shadow host (CSS Scoping 1 §3.2): the
    /// specificity of the most specific selector of the list that names
    /// the host as the browser lets a compound name it — a compound whose
    /// every part is `:host`, `:host(...)` or an `:is()`, `:where()`,
    /// `:not()` judged branch by branch the same way, with at least one
    /// `:host`-family part answering yes — or -1 when there is none.
    /// §3.1 gives `:host()` the specificity of a pseudo-class plus its
    /// argument, which the static count below already packs.
    long matching_specificity_for_host(const Element& element) const;

private:
    /// The host-context judgment, branch by branch: 0 when the list holds
    /// no question about the host at all, 1 when every question answers
    /// no, 2 when some question answers yes. A question about the host is
    /// a `:host` / `:host(...)` / `:host-context(...)` part, or an
    /// `:is()`, `:where()` or `:not()` whose qualifying branches are
    /// judged the same way; a type, a universal, a class, an id, an
    /// attribute, any other pseudo-class and any pseudo-element is not a
    /// question, and neither is a `:has()`. `names` is true when a
    /// `:host`-family part anywhere under the list has its own argument
    /// match the element's own features.
    static int host_question(const SelectorList& list, const Element& element, bool& names);
    static int host_question_compound(const selector_detail::Compound& compound,
                                      const Element& element, bool& names);

public:
    /// The descendants of `root` that match, in tree order; `root` itself is
    /// never among them. `first_only` stops at the first.
    std::vector<std::shared_ptr<Element>> select(const Node& root, bool first_only) const;

    bool empty() const { return m_selectors.empty(); }

private:
    friend struct SelectorParser;
    friend struct SelectorMatcher;
    friend struct SelectorSpecificity;
    friend bool list_names_host(const SelectorList&);
    std::vector<selector_detail::Complex> m_selectors;
    bool m_relative{false};     // the list of a :has()
    /// True when the list was parsed for a sheet that declares a default
    /// namespace: the browser refuses `:host` inside a functional argument
    /// of such a sheet (`:is(:host)` styles nothing under a default svg or
    /// xhtml namespace, though the host is of the xhtml one), which the
    /// host judgment asks the list's flag for (the watch's fifth probe).
    bool m_parsed_under_default_namespace{false};
};

/// Serialize recognized attribute values and forgiving `:is()`/`:where()`
/// selector lists for CSSStyleRule after CSS Syntax preprocessing, without
/// changing the stored selector.
std::string serialize_selector_attribute_values(std::string_view text,
                                              const SelectorNamespaces* namespaces = nullptr);

/// CSS.escape(): `text` written as a CSS identifier.
std::string css_escape_identifier(std::string_view text);

// ---------------------------------------------------------------------------
// The two rules the cascade's matcher shares with the script matcher (Phase
// 735). The stylesheet cascade has its own selector type and its own matcher,
// "kept in step by hand" — and the two selector gaps Phase 733's differential
// recorded were each missing from both matchers in the same way. The rule,
// once per gap, lives here so the two cannot drift apart on it again.
// ---------------------------------------------------------------------------

/// Whether `element` is an HTML element (not a foreign one) in an HTML
/// document, or an element of no document at all: the gate both case rules
/// below ask. `names_ignore_case` in src/dom/Selector.cpp is the same gate
/// for attribute and element *names*.
bool element_in_html_document(const Element& element);

/// HTML 4.16.2: the attribute *values* an attribute selector on an HTML
/// element in an HTML document matches ASCII case-insensitively, whatever the
/// element and whatever meaning the attribute has there — `lang` and `type`
/// among the forty-six names, `data-kind` and `title` not. `name_lower` is
/// the attribute name already ASCII lowercased. The `i` flag folds every
/// attribute and the `s` flag folds none; this is the rule between them.
bool html_attribute_value_ignore_case(std::string_view name_lower);

/// The whole value rule for one attribute comparison: `ignore_case` is the
/// `i` flag and folds every attribute, `case_sensitive` the `s` flag and
/// folds none, and between them the forty-six names fold on an HTML element
/// in an HTML document. `name_lower` as above.
bool attribute_value_folds(const Element& element, std::string_view name_lower,
                           bool ignore_case, bool case_sensitive);

/// Selectors 4 `:lang()`: the element's content language — in an HTML
/// document the nearest non-empty `lang` attribute on the element or an
/// ancestor, in an XML document the nearest non-empty `xml:lang`, ASCII
/// lowercased — and false when the element is in no language. The walk stops
/// at the first element carrying the attribute: an empty value is no language
/// there and is not inherited past (measured, Phase 735).
bool element_language(const Element& element, std::string& lang_out);

/// Whether a language range matches a language, both already ASCII lowercased:
/// the two are equal, or the range is the language up to a subtag boundary,
/// `en` matching `en-gb` and `en-us` but not `enc-bc`. A range or a language
/// that is not well-formed — an empty subtag anywhere, `en-`, `-en`, `en--gb`
/// — matches nothing, which is what Selectors 4 says of tags that are not
/// valid and what both references do (measured, Phase 735).
bool language_range_matches(std::string_view range_lower, std::string_view lang_lower);

} // namespace litebird
