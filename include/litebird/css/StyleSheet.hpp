#pragma once

#include "litebird/common/Color.hpp"
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>
#include <tuple>
#include <algorithm>

namespace litebird {

class SelectorList;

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

/// Whether a media query list holds for a window: the one evaluator every
/// reader asks — `matchMedia`, a sheet's `media` list, an `@media` rule in
/// the cascade that paints and the one behind `getComputedStyle` (Media
/// Queries 4 §3). Defined in CssParser.cpp beside the query's parser;
/// `evaluate_media_query` in DomBindings.cpp is the realm wrapper that
/// supplies the page's own window.
bool media_query_text_matches(const std::string& query, double viewport_w, double viewport_h,
                              const std::string& device_type = "screen", double device_w = -1.0,
                              double device_h = -1.0, bool hover_is_none = false);

/// The canonical text of a media query list (CSSOM §4.2, serialising): a
/// query that does not parse reads `not all`, a type lowercases and `all`
/// drops where features follow, a feature the parser knows re-serialises
/// name and value (`(COLOR: 8)` reads `(color: 8)`, `(aspect-ratio: 4/3)`
/// reads `(aspect-ratio: 4 / 3)`, `(width>=768px)` reads
/// `(width >= 768px)`), and a feature the parser does not know — an unknown
/// name, a value its grammar refuses, a `==` where one `=` stands — is kept
/// as the source wrote it, spaces and capitals and all. Defined in
/// CssParser.cpp.
std::string canonical_media_text(const std::string& query);

/// The list's items as a browser counts them: the canonical text split back
/// on its top-level commas — no list at all has no items, and a hole where
/// an alternative stood is an item that reads `not all`. Defined in
/// CssParser.cpp.
std::vector<std::string> canonical_media_list_items(const std::string& query);

struct MediaQuery {
    enum class BoundAxis : uint8_t {
        Width,
        Height,
        DeviceWidth,
        DeviceHeight,
        AspectRatio,
        DeviceAspectRatio,
        Resolution,
        Color,
        Zero
    };
    struct Bound {
        BoundAxis axis{BoundAxis::Width};
        bool is_min{false};
        bool exclusive{false};
        bool is_exact{false};
        bool negated{false};
        float value{0.0f};
        float vw{0.0f};
        float vh{0.0f};
        float vmin{0.0f};
        float vmax{0.0f};
    };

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
    bool has_unknown{false};
    int orientation{0}; // 0 = any, 1 = portrait, 2 = landscape
    std::vector<Bound> bounds;
    std::vector<MediaQuery> conjunctive;
    /// The query this was parsed from, as written — the text the one
    /// evaluator answers, so an `@media` rule reads the same grammar
    /// `matchMedia` does (Phase 1234: the bound model above is a fraction
    /// of the features a query carries, and a rule whose query named one of
    /// the rest matched whatever the fields left).
    std::string text;
    /// The answer the text was last given, and the window it was given for:
    /// a rule's query is asked about by every element the cascade computes,
    /// and the answer does not change between them (the same one-window
    /// memo the CSSOM cascade keeps on a `@media` rule).
    mutable bool answer_known{false};
    mutable double answer_w{0.0};
    mutable double answer_h{0.0};
    mutable double answer_dw{0.0};
    mutable double answer_dh{0.0};
    mutable std::string answer_type;
    mutable bool answer{false};
    std::vector<MediaQuery> alternatives;

    enum class TriResult : uint8_t { False, True, Unknown };

    TriResult matches_single_tri(float viewport_w, float viewport_h = 0.0f, const std::string& type = "screen",
                                 float device_w = -1.0f, float device_h = -1.0f) const {
        if (device_w < 0.0f) {
            device_w = viewport_w;
            device_h = viewport_h;
        }
        TriResult ok = TriResult::True;
        auto combine_and = [](TriResult a, TriResult b) {
            if (a == TriResult::False || b == TriResult::False) return TriResult::False;
            if (a == TriResult::Unknown || b == TriResult::Unknown) return TriResult::Unknown;
            return TriResult::True;
        };
        if (always_false) ok = TriResult::False;
        if (ok == TriResult::True && !media_type.empty() && media_type != "all" && media_type != type) ok = TriResult::False;
        if (ok == TriResult::True && max_width >= 0.0f && (max_width_exclusive ? (viewport_w >= max_width) : (viewport_w > max_width))) ok = TriResult::False;
        if (ok == TriResult::True && min_width >= 0.0f && (min_width_exclusive ? (viewport_w <= min_width) : (viewport_w < min_width))) ok = TriResult::False;
        if (ok == TriResult::True && max_height >= 0.0f && (max_height_exclusive ? (viewport_h >= max_height) : (viewport_h > max_height))) ok = TriResult::False;
        if (ok == TriResult::True && min_height >= 0.0f && (min_height_exclusive ? (viewport_h <= min_height) : (viewport_h < min_height))) ok = TriResult::False;
        if (ok == TriResult::True && orientation == 1 && viewport_h < viewport_w) ok = TriResult::False;
        if (ok == TriResult::True && orientation == 2 && viewport_w <= viewport_h) ok = TriResult::False;
        if (ok == TriResult::True && !bounds.empty()) {
            const float vmin_px = std::min(viewport_w, viewport_h);
            const float vmax_px = std::max(viewport_w, viewport_h);
            for (const auto& b : bounds) {
                bool pass = true;
                if (b.axis == BoundAxis::AspectRatio || b.axis == BoundAxis::DeviceAspectRatio) {
                    const float aw = (b.axis == BoundAxis::AspectRatio) ? viewport_w : device_w;
                    const float ah = (b.axis == BoundAxis::AspectRatio) ? viewport_h : device_h;
                    if (!(aw == 0.0f && ah == 0.0f)) {
                        const float actual = (ah > 0.0f) ? (aw / ah) : std::numeric_limits<float>::infinity();
                        if (b.is_exact) {
                            if (actual != b.value &&
                                !(std::isfinite(actual) && std::isfinite(b.value) &&
                                  std::abs(actual - b.value) <= 1e-4f)) {
                                pass = false;
                            }
                        } else if (b.is_min) {
                            if (b.exclusive ? (actual <= b.value) : (actual < b.value - 1e-4f)) pass = false;
                        } else {
                            if (b.exclusive ? (actual >= b.value) : (actual > b.value + 1e-4f)) pass = false;
                        }
                    }
                } else if (b.axis == BoundAxis::Resolution || b.axis == BoundAxis::Color ||
                           b.axis == BoundAxis::Zero) {
                    const float actual = (b.axis == BoundAxis::Resolution) ? 1.0f
                                       : (b.axis == BoundAxis::Color) ? 8.0f : 0.0f;
                    if (b.is_exact) {
                        if (std::abs(actual - b.value) > 1e-4f) pass = false;
                    } else if (b.is_min) {
                        if (b.exclusive ? (actual <= b.value) : (actual < b.value - 1e-4f)) pass = false;
                    } else {
                        if (b.exclusive ? (actual >= b.value) : (actual > b.value + 1e-4f)) pass = false;
                    }
                } else {
                    float actual = viewport_w;
                    if (b.axis == BoundAxis::Height) actual = viewport_h;
                    else if (b.axis == BoundAxis::DeviceWidth) actual = device_w;
                    else if (b.axis == BoundAxis::DeviceHeight) actual = device_h;
                    const float wanted = b.value + (b.vw * viewport_w + b.vh * viewport_h +
                                                    b.vmin * vmin_px + b.vmax * vmax_px) / 100.0f;
                    if (b.is_exact) {
                        if (std::abs(actual - wanted) > 1e-3f) pass = false;
                    } else if (b.is_min) {
                        if (b.exclusive ? (actual <= wanted) : (actual < wanted - 1e-3f)) pass = false;
                    } else {
                        if (b.exclusive ? (actual >= wanted) : (actual > wanted + 1e-3f)) pass = false;
                    }
                }
                if (b.negated) pass = !pass;
                if (!pass) { ok = TriResult::False; break; }
            }
        }
        if (has_unknown) ok = combine_and(ok, TriResult::Unknown);
        for (const auto& sub : conjunctive) {
            ok = combine_and(ok, sub.matches_tri(viewport_w, viewport_h, type, device_w, device_h));
            if (ok == TriResult::False) break;
        }
        if (negated) {
            if (ok == TriResult::True) ok = TriResult::False;
            else if (ok == TriResult::False) ok = TriResult::True;
        }
        return ok;
    }

    bool matches(float viewport_w, float viewport_h = 0.0f, const std::string& type = "screen",
                 float device_w = -1.0f, float device_h = -1.0f) const {
        // The query as written, through the one evaluator: the grammar's
        // three answers (a feature the engine does not know is unknown, not
        // false), the range forms, and a query that does not parse is
        // `not all`. Asked once per window and device, then remembered.
        if (!text.empty()) {
            if (answer_known && answer_w == viewport_w && answer_h == viewport_h &&
                answer_dw == device_w && answer_dh == device_h && answer_type == type) {
                return answer;
            }
            const bool now = media_query_text_matches(text, viewport_w, viewport_h, type,
                                                      device_w, device_h);
            answer_known = true;
            answer_w = viewport_w;
            answer_h = viewport_h;
            answer_dw = device_w;
            answer_dh = device_h;
            answer_type = type;
            answer = now;
            return now;
        }
        return matches_tri(viewport_w, viewport_h, type, device_w, device_h) == TriResult::True;
    }

    TriResult matches_tri(float viewport_w, float viewport_h = 0.0f, const std::string& type = "screen",
                          float device_w = -1.0f, float device_h = -1.0f) const {
        if (!alternatives.empty()) {
            TriResult acc = TriResult::False;
            for (const auto& alt : alternatives) {
                const TriResult r = alt.matches_tri(viewport_w, viewport_h, type, device_w, device_h);
                if (r == TriResult::True) return TriResult::True;
                if (r == TriResult::Unknown) acc = TriResult::Unknown;
            }
            return acc;
        }
        return matches_single_tri(viewport_w, viewport_h, type, device_w, device_h);
    }

    bool matches_single(float viewport_w, float viewport_h = 0.0f, const std::string& type = "screen",
                        float device_w = -1.0f, float device_h = -1.0f) const {
        return matches_single_tri(viewport_w, viewport_h, type, device_w, device_h) == TriResult::True;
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

/// Whether `condition` asks for the query container's block size: any leaf
/// feature of that axis, under any `and`/`or`/`not`. A reader uses this to
/// select the query container the way CSS Conditional 5 §5.4 does -- with a
/// block feature in the query an `inline-size` ancestor is not a valid query
/// container and is passed over, so an outer `size` one answers -- and to
/// decide whether it has to read the container's block size at all.
inline bool container_condition_has_block_axis(const ContainerCondition& condition) {
    switch (condition.kind) {
    case ContainerCondition::Kind::Feature:
        return condition.block_axis;
    case ContainerCondition::Kind::Not:
        return container_condition_has_block_axis(condition.children.front());
    case ContainerCondition::Kind::And:
    case ContainerCondition::Kind::Or:
        for (const auto& child : condition.children) {
            if (container_condition_has_block_axis(child)) return true;
        }
        return false;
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
    /// Whether the source wrote a `format(...)` at all. An absent hint is the
    /// normal webfont case -- the bytes are judged when they arrive -- while
    /// a hint that is present but empty (`format('')`, `format('  ')`, bare
    /// `format()`) names no format a browser knows and skips the source, as
    /// an unknown keyword does.
    bool has_format{false};
    /// False when the written `format(...)`/`tech(...)` is invalid as syntax:
    /// the format text does not match a keyword exactly (quoted spaces stay in
    /// the match) or a second `format(` appears, or a `tech(` names a technology
    /// the engine has none of. Such a source is skipped whole, before its bytes.
    bool valid_format{true};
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
    /// `font-stretch`, as `OS/2.usWidthClass` rungs 1..9 (5 normal), both ends
    /// inclusive: `font-stretch: condensed` is 3, `font-stretch: 50% 200%` is
    /// the whole ladder. A face is eligible for a width asked for inside this
    /// range, and the distance outside it is what matching ranks by.
    ///
    /// A static face states its own width class in `OS/2`; this is how a
    /// *webfont* states it, because a rule may serve a file whose `OS/2` says
    /// nothing or says something the page disagrees with. It was accepted and
    /// dropped until Phase 1322 — every webfont was width class 5, so a page
    /// with a condensed and an expanded face of one family got whichever was
    /// registered last.
    int width_min{5};
    int width_max{5};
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
