#pragma once

#include "litebird/common/Color.hpp"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <tuple>
#include <algorithm>

namespace litebird {

class SelectorList;
namespace dom {
// The browser-visible media-query evaluator shared by matchMedia, stylesheet
// gating, @media rules, and the layout cascade.
bool evaluate_media_query(const std::string& query, float viewport_width, float viewport_height);
}

enum class Combinator : uint8_t {
    Descendant = 0,
    Child,
    AdjacentSibling,
    GeneralSibling
};

struct Specificity {
    int ids{0};
    int classes{0};
    int tags{0};

    auto to_tuple() const {
        return std::make_tuple(ids, classes, tags);
    }

    bool operator<(const Specificity& o) const {
        return to_tuple() < o.to_tuple();
    }
    bool operator>(const Specificity& o) const {
        return to_tuple() > o.to_tuple();
    }
    bool operator==(const Specificity& o) const {
        return to_tuple() == o.to_tuple();
    }
};

struct PseudoClass {
    std::string name; // "first-child", "last-child", "nth-child", "nth-of-type", "hover", "focus", "active", "disabled", "checked", "not"
    std::string argument;
    std::shared_ptr<SelectorList> compiled_arg;
    /// The entry that stands for a pseudo-element rather than a pseudo-class:
    /// `::backdrop`. Selectors 4 §17 counts a pseudo-element as a type
    /// selector, where every pseudo-class is a class.
    bool is_pseudo_element{false};
    /// For `:host(arg)`: the specificity of `arg`, packed as the script
    /// matcher packs it (ids * 1000000 + classes * 1000 + tags). CSS Shadow 1
    /// §3.1: the specificity of `:host()` is that of a pseudo-class plus the
    /// specificity of its argument. 0 for every other pseudo-class.
    long argument_specificity{0};
};

struct AttributeMatch {
    std::string name;
    std::string op; // "", "=", "~=", "|=", "^=", "$=", "*="
    std::string value;
    bool ignore_case{false};
    /// The `s` flag: HTML 4.16.2 folds the *values* of its own list of
    /// attribute names even where no `i` was written; `s` asks for that
    /// folding to be undone (Phase 735). The rule itself is
    /// `attribute_value_folds`, shared with the script matcher.
    bool case_sensitive{false};
};

struct SimpleSelector {
    std::string tag_name;
    std::string id;
    std::vector<std::string> classes;
    std::vector<std::pair<std::string, std::string>> attributes;
    std::vector<PseudoClass> pseudo_classes;
    std::vector<AttributeMatch> attribute_matches;
    std::shared_ptr<SelectorList> compiled;
    bool has_dynamic_specificity{false};

    Specificity specificity() const {
        Specificity s;
        if (!id.empty()) s.ids += 1;
        const std::size_t attr_count = !attribute_matches.empty() ? attribute_matches.size() : attributes.size();
        s.classes += static_cast<int>(classes.size() + attr_count);
        for (const auto& pc : pseudo_classes) {
            if (pc.is_pseudo_element) s.tags += 1;
            else if (pc.name != "where") s.classes += 1;
            if (pc.argument_specificity > 0) {
                const long packed = pc.argument_specificity;
                s.ids += static_cast<int>(packed / 1000000L);
                s.classes += static_cast<int>((packed / 1000L) % 1000L);
                s.tags += static_cast<int>(packed % 1000L);
            }
        }
        if (!tag_name.empty() && tag_name != "*") s.tags += 1;
        return s;
    }
};

enum class CombinatorKind : uint8_t {
    Single = 0,
    AllDescendant,
    AllDeterministic,
    AllGeneralSibling,
    Mixed
};

struct Selector {
    // Chain of simple selectors with combinators: e.g. "div > .card + p"
    std::vector<SimpleSelector> parts;
    std::vector<Combinator> combinators;
    std::shared_ptr<SelectorList> compiled;
    bool has_host{false};
    bool has_pseudo_element{false};
    /// Which pseudo-element, when `has_pseudo_element`: 0 none, 1 `::before`,
    /// 2 `::after`, 3 `::backdrop`. The other pseudo-elements (`::first-line`,
    /// `::first-letter`) set the flag and leave this 0 -- they still make a
    /// selector that matches no element, but no generated box is made for them
    /// yet.
    uint8_t pseudo_element{0};
    /// A selector that names `::backdrop` somewhere the grammar does not
    /// allow it: a second pseudo-element, or anything after the one that is
    /// the subject. Such a selector is not a selector, and its rule is
    /// dropped (Selectors 4 §3.2).
    bool invalid{false};
    bool metadata_computed{false};
    bool any_dynamic_specificity{false};
    CombinatorKind combinator_kind{CombinatorKind::Single};
    std::size_t min_ancestors{0};
    Specificity cached_specificity;

    void finalize_metadata() {
        metadata_computed = true;
        any_dynamic_specificity = false;
        min_ancestors = 0;
        cached_specificity = Specificity{};
        for (const auto& part : parts) {
            if (part.has_dynamic_specificity) any_dynamic_specificity = true;
            auto s = part.specificity();
            cached_specificity.ids += s.ids;
            cached_specificity.classes += s.classes;
            cached_specificity.tags += s.tags;
        }
        if (parts.size() <= 1) {
            combinator_kind = CombinatorKind::Single;
            return;
        }
        bool all_desc = true;
        bool all_det = true;
        bool all_gsib = true;
        for (std::size_t i = 0; i + 1 < parts.size(); ++i) {
            Combinator c = (i < combinators.size()) ? combinators[i] : Combinator::Descendant;
            if (c == Combinator::Descendant || c == Combinator::Child) ++min_ancestors;
            if (c != Combinator::Descendant) all_desc = false;
            if (c != Combinator::Child && c != Combinator::AdjacentSibling) all_det = false;
            if (c != Combinator::GeneralSibling) all_gsib = false;
        }
        if (all_det) combinator_kind = CombinatorKind::AllDeterministic;
        else if (all_desc) combinator_kind = CombinatorKind::AllDescendant;
        else if (all_gsib) combinator_kind = CombinatorKind::AllGeneralSibling;
        else combinator_kind = CombinatorKind::Mixed;
    }

    Specificity specificity() const {
        if (metadata_computed) return cached_specificity;
        Specificity total;
        for (const auto& part : parts) {
            auto s = part.specificity();
            total.ids += s.ids;
            total.classes += s.classes;
            total.tags += s.tags;
        }
        return total;
    }
};

struct Declaration {
    std::string property;
    std::string value;
    bool important{false};
};

struct MediaRangeCondition {
    std::string feature;
    std::string op;
    float value{0.0f};
};

struct MediaQuery {
    float max_width{-1.0f};
    float min_width{-1.0f};
    float max_height{-1.0f};
    float min_height{-1.0f};
    std::string media_type{"all"};
    bool min_width_exclusive{false};
    bool max_width_exclusive{false};
    bool min_height_exclusive{false};
    bool max_height_exclusive{false};
    bool negated{false};
    bool always_false{false};
    /// A feature or value this engine cannot evaluate has the MQ unknown
    /// result. It is not made true by `not`, but false AND unknown is false
    /// and a true OR sibling still makes a condition true.
    bool unknown_feature{false};
    /// A malformed query is `not all`: unlike a valid false media type, it
    /// cannot be made to match by a leading `not`.
    bool syntax_invalid{false};
    int orientation{0}; // 0 = any, 1 = portrait, 2 = landscape
    // Preserve the original list text so all readers ask the same evaluator;
    // the structured fields below remain useful to CSSOM and parser checks.
    std::string source_text;
    std::vector<MediaQuery> alternatives; // comma-separated media-query list
    std::vector<MediaQuery> condition_and;
    std::vector<std::vector<MediaQuery>> condition_or_groups;
    std::vector<MediaRangeCondition> ranges;

    enum class MatchState { False, True, Unknown };

    MatchState state_single(float viewport_w, float viewport_h = 0.0f, const std::string& type = "screen") const {
        if (syntax_invalid) return MatchState::False;
        MatchState state = unknown_feature ? MatchState::Unknown : MatchState::True;
        const auto and_with = [](MatchState a, MatchState b) {
            if (a == MatchState::False || b == MatchState::False) return MatchState::False;
            if (a == MatchState::Unknown || b == MatchState::Unknown) return MatchState::Unknown;
            return MatchState::True;
        };
        if (always_false || (!media_type.empty() && media_type != "all" && media_type != type) ||
            (max_width >= 0.0f && (max_width_exclusive ? viewport_w >= max_width : viewport_w > max_width)) ||
            (min_width >= 0.0f && (min_width_exclusive ? viewport_w <= min_width : viewport_w < min_width)) ||
            (max_height >= 0.0f && (max_height_exclusive ? viewport_h >= max_height : viewport_h > max_height)) ||
            (min_height >= 0.0f && (min_height_exclusive ? viewport_h <= min_height : viewport_h < min_height)) ||
            (orientation == 1 && viewport_h < viewport_w) ||
            (orientation == 2 && viewport_w < viewport_h)) {
            state = MatchState::False;
        }
        for (const auto& range : ranges) {
            float actual = 0.0f;
            if (range.feature == "resolution" || range.feature == "device-pixel-ratio") actual = 1.0f;
            else if (range.feature == "width" || range.feature == "device-width") actual = viewport_w;
            else if (range.feature == "height" || range.feature == "device-height") actual = viewport_h;
            else if (range.feature == "aspect-ratio" || range.feature == "device-aspect-ratio")
                actual = viewport_h > 0.0f ? viewport_w / viewport_h : 0.0f;
            else if (range.feature == "color") actual = 8.0f;
            else if (range.feature == "color-index" || range.feature == "monochrome") actual = 0.0f;
            const bool pass = range.op == ">" ? actual > range.value :
                              range.op == ">=" ? actual >= range.value :
                              range.op == "<" ? actual < range.value :
                              range.op == "<=" ? actual <= range.value : actual == range.value;
            if (!pass) state = MatchState::False;
        }
        for (const auto& condition : condition_and) {
            state = and_with(state, condition.state_single(viewport_w, viewport_h, type));
        }
        for (const auto& group : condition_or_groups) {
            bool any_true = false;
            bool any_unknown = false;
            for (const auto& condition : group) {
                const MatchState branch = condition.state_single(viewport_w, viewport_h, type);
                any_true |= branch == MatchState::True;
                any_unknown |= branch == MatchState::Unknown;
            }
            state = and_with(state, any_true ? MatchState::True :
                                    any_unknown ? MatchState::Unknown : MatchState::False);
        }
        if (negated) {
            if (state == MatchState::True) state = MatchState::False;
            else if (state == MatchState::False) state = MatchState::True;
        }
        return state;
    }

    bool matches_single(float viewport_w, float viewport_h = 0.0f, const std::string& type = "screen") const {
        if (!source_text.empty()) return dom::evaluate_media_query(source_text, viewport_w, viewport_h);
        return state_single(viewport_w, viewport_h, type) == MatchState::True;
    }

    bool matches(float viewport_w, float viewport_h = 0.0f, const std::string& type = "screen") const {
        if (!source_text.empty()) return dom::evaluate_media_query(source_text, viewport_w, viewport_h);
        if (!alternatives.empty()) {
            for (const auto& alt : alternatives) {
                if (alt.state_single(viewport_w, viewport_h, type) == MatchState::True) return true;
            }
            return false;
        }
        return matches_single(viewport_w, viewport_h, type);
    }
};

/// What a container condition answers for one element. `Unknown` is the third
/// answer the standard gives (CSS Containment 3 §5.1: a size feature the
/// query container does not support is unknown): `not unknown` is unknown, an
/// `and` with an unknown operand is unknown unless one is false, an `or` with
/// one is unknown unless one is true, and a condition that is not true does
/// not apply.
enum class ContainerResult { False, True, Unknown };

/// One `<container-condition>`: `not`, `and` and `or` over size features
/// (CSS Containment 3 §4.4), read whole. A leaf is one size feature, kept as
/// the `min_width`/`max_width` bounds `MediaQuery` already reads; `block_axis`
/// says that it asks for the query container's block size, which no reader
/// here knows yet. `Unknown` is a feature this engine cannot evaluate
/// (`style()`, `aspect-ratio`, a name it does not know).
struct ContainerCondition {
    enum class Kind { Feature, Not, And, Or, Unknown };
    Kind kind{Kind::Unknown};
    bool block_axis{false};
    MediaQuery feature;
    std::vector<ContainerCondition> children;
};

/// `[ <container-name> ]? <container-condition>`. The name filters the query
/// containers to those of that name. A condition with no query is a name
/// alone, which any ancestor that has the name satisfies whatever its
/// `container-type` (CSS Conditional 5 §5.4; WPT `query-container-name.html`).
struct ContainerQuery {
    std::string name;
    bool has_condition{false};
    ContainerCondition condition;
};

/// One `@container` at-rule's prelude: its conditions, any one of which makes
/// the at-rule apply. `valid` is false when the prelude does not parse; such
/// an at-rule is dropped, and none of its rules is in the sheet.
struct ContainerPrelude {
    std::vector<ContainerQuery> conditions;
    bool valid{true};
};

inline ContainerResult container_not(ContainerResult r) {
    if (r == ContainerResult::True) return ContainerResult::False;
    if (r == ContainerResult::False) return ContainerResult::True;
    return ContainerResult::Unknown;
}

inline ContainerResult container_and(ContainerResult a, ContainerResult b) {
    if (a == ContainerResult::False || b == ContainerResult::False) return ContainerResult::False;
    if (a == ContainerResult::True && b == ContainerResult::True) return ContainerResult::True;
    return ContainerResult::Unknown;
}

inline ContainerResult container_or(ContainerResult a, ContainerResult b) {
    if (a == ContainerResult::True || b == ContainerResult::True) return ContainerResult::True;
    if (a == ContainerResult::False && b == ContainerResult::False) return ContainerResult::False;
    return ContainerResult::Unknown;
}

/// Whether every feature of `condition` is one a reader can evaluate against
/// a query container: none unknown, and none of the block size unless the
/// reader has it. CSS Conditional 5 §5.4 selects no query container for a
/// condition whose query has an unknown or unsupported feature, so such a
/// condition is unknown as a whole: an `or` beside an operand that is true
/// and a `not` around it do not make it true.
inline bool container_condition_known(const ContainerCondition& condition, bool block_known = false) {
    switch (condition.kind) {
    case ContainerCondition::Kind::Feature:
        return !condition.block_axis || block_known;
    case ContainerCondition::Kind::Not:
        return container_condition_known(condition.children.front(), block_known);
    case ContainerCondition::Kind::And:
    case ContainerCondition::Kind::Or:
        for (const auto& child : condition.children) {
            if (!container_condition_known(child, block_known)) return false;
        }
        return true;
    case ContainerCondition::Kind::Unknown:
        break;
    }
    return false;
}

/// What `condition` answers for a query container whose inline size is
/// `inline_size`. `block_known` is false until a reader has the container's
/// block size: a feature of that axis is then unknown, not false. A reader
/// asks `container_condition_known` first, so what comes back here is true or
/// false.
inline ContainerResult container_condition_result(const ContainerCondition& condition, float inline_size,
                                                  bool block_known = false, float block_size = 0.0f) {
    switch (condition.kind) {
    case ContainerCondition::Kind::Feature:
        if (condition.block_axis) {
            if (!block_known) return ContainerResult::Unknown;
            return condition.feature.matches_single(0.0f, block_size) ? ContainerResult::True : ContainerResult::False;
        }
        return condition.feature.matches_single(inline_size, 0.0f) ? ContainerResult::True : ContainerResult::False;
    case ContainerCondition::Kind::Not:
        return container_not(container_condition_result(condition.children.front(), inline_size, block_known, block_size));
    case ContainerCondition::Kind::And: {
        ContainerResult all = ContainerResult::True;
        for (const auto& child : condition.children) {
            all = container_and(all, container_condition_result(child, inline_size, block_known, block_size));
        }
        return all;
    }
    case ContainerCondition::Kind::Or: {
        ContainerResult any = ContainerResult::False;
        for (const auto& child : condition.children) {
            any = container_or(any, container_condition_result(child, inline_size, block_known, block_size));
        }
        return any;
    }
    case ContainerCondition::Kind::Unknown:
        break;
    }
    return ContainerResult::Unknown;
}

struct Keyframe {
    float offset{0.0f}; // 0.0 to 1.0
    std::vector<Declaration> declarations;
};

struct KeyframesRule {
    std::string name;
    std::vector<Keyframe> keyframes;
};

struct Rule {
    std::vector<Selector> selectors;
    std::vector<Declaration> declarations;
    std::vector<MediaQuery> media_queries;
    /// The `@container` at-rules this rule is inside, outermost first; each
    /// must apply.
    std::vector<ContainerPrelude> container_queries;
    std::string layer_name;
};

/// One entry of an `@font-face` `src` list.
///
/// A source is either a URL to fetch or `local()`, which names a font already
/// on the host. `format()` says what the bytes are *claimed* to be, and lets a
/// face the engine cannot parse be skipped before anything is fetched for it.
struct FontFaceSrc {
    std::string url;      ///< empty when this is a `local()`
    std::string local;    ///< the family name `local()` asks for; empty for a URL
    std::string format;   ///< lower-cased `format()` hint: "truetype", "woff", "" when none
};

/// One `@font-face` rule.
///
/// The family is the name the *rule* declares and not the name inside the file:
/// a page is entitled to call a font anything it likes, and two rules may serve
/// two weights of the same family from two different files. That is the whole
/// difference between a webfont and a face found on disk, where the file's own
/// `name` table is the only name there is.
struct FontFaceRule {
    std::string family;
    std::vector<FontFaceSrc> sources;
    int weight_min{400};   ///< both ends inclusive; `font-weight: 100 400` is a range
    int weight_max{400};
    bool italic{false};
    // Normalized inclusive codepoint intervals; default covers all Unicode.
    std::vector<std::pair<uint32_t, uint32_t>> unicode_ranges{{0, 0x10ffff}};
};

struct StyleSheet {
    std::vector<Rule> rules;
    std::vector<KeyframesRule> keyframes;
    std::vector<FontFaceRule> font_faces;
    std::vector<std::string> layers;
};

} // namespace litebird
