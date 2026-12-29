#include "litebird/layout/LayoutTree.hpp"
#include "litebird/render/PaintCommand.hpp"
#include "litebird/css/DocumentStyles.hpp"
#include "litebird/dom/Document.hpp"
#include "litebird/dom/FormState.hpp"
#include "litebird/dom/ShadowRoot.hpp"
#include "litebird/dom/TreeWalk.hpp"
#include "litebird/net/DataUrl.hpp"
#include "litebird/net/ResourceLoader.hpp"
#include "litebird/render/BitmapRenderer.hpp"
#include "litebird/render/FontRenderer.hpp"
#include "litebird/render/Canvas2D.hpp"
#include "litebird/render/ImageDecoder.hpp"
#include "litebird/render/PaintCommand.hpp"
#include "litebird/render/SvgRenderer.hpp"
#include <cctype>
#include <cmath>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace litebird {

namespace {

/// The height of an inline box's content area: the face's ascent and its
/// descent, each rounded to a whole pixel before they are added, which is how
/// Chromium's `SimpleFontData` rounds them and the two parts
/// `FontRenderer::normal_line_height` adds before the line gap (Phase 1198).
/// CSS 2.1 §10.8.1 gives the box that area, not the line box: `<span>one</span>`
/// in a 12px line is 11px tall in Chromium 158, and 11px in a 30px line too,
/// where this engine said 12 and 30 (finding 1212).
float inline_content_height(const ComputedStyle& style) {
    if (!(style.font_size > 0.0f)) return 0.0f;
    const auto [ascent, descent] = FontRenderer::instance().em_ascent_descent(
        style.font_size, style.font_weight, style.font_family,
        style.font_style != FontStyle::Normal, 5);
    return static_cast<float>(std::lround(ascent) + std::lround(descent));
}

struct CounterContext {
    std::unordered_map<std::string, std::vector<int>> stacks;
    // The same values in the order they were pushed (Phase 1655): the
    // scope list a `counters()` evaluation joins, outer scopes first.
    // Increments and sets rewrite the innermost value in place, in
    // `stacks` and here alike; a reset pushes, a restore truncates.
    std::vector<std::pair<std::string, int>> ordered;
    // Apply reset: push new level for each name, return names pushed for later pop
    std::vector<std::string> apply_reset(const std::vector<CounterOp>& ops) {
        std::vector<std::string> pushed;
        for (const auto& op : ops) {
            std::string lname = op.name;
            for (char& c : lname) c = static_cast<char>(std::tolower((unsigned char)c));
            stacks[lname].push_back(op.value);
            ordered.push_back({lname, op.value});
            pushed.push_back(lname);
        }
        return pushed;
    }
    void apply_set(const std::vector<CounterOp>& ops) {
        for (const auto& op : ops) {
            std::string lname = op.name;
            for (char& c : lname) c = static_cast<char>(std::tolower((unsigned char)c));
            auto& st = stacks[lname];
            if (st.empty()) {
                st.push_back(op.value);
                ordered.push_back({lname, op.value});
            } else {
                st.back() = op.value;
                // The innermost scope of this name, in push order.
                for (auto it = ordered.rbegin(); it != ordered.rend(); ++it) {
                    if (it->first == lname) {
                        it->second = op.value;
                        break;
                    }
                }
            }
        }
    }
    void apply_increment(const std::vector<CounterOp>& ops) {
        for (const auto& op : ops) {
            std::string lname = op.name;
            for (char& c : lname) c = static_cast<char>(std::tolower((unsigned char)c));
            auto& st = stacks[lname];
            if (st.empty()) {
                st.push_back(op.value);
                ordered.push_back({lname, op.value});
            } else {
                st.back() += op.value;
                // The innermost scope of this name, in push order.
                for (auto it = ordered.rbegin(); it != ordered.rend(); ++it) {
                    if (it->first == lname) {
                        it->second = st.back();
                        break;
                    }
                }
            }
        }
    }
    void pop_resets(const std::vector<std::string>& pushed) {
        for (const auto& lname : pushed) {
            auto it = stacks.find(lname);
            if (it != stacks.end() && !it->second.empty()) {
                it->second.pop_back();
                // Drop the innermost pushed entry of this name.
                for (auto itr = ordered.rbegin(); itr != ordered.rend(); ++itr) {
                    if (itr->first == lname) {
                        ordered.erase(std::next(itr).base());
                        break;
                    }
                }
            }
        }
    }
    // The in-scope counters as a list in push order, for a `counters()`
    // evaluation (Phase 1655): a copy, since evaluation must not see the
    // context change under it.
    std::shared_ptr<const std::vector<std::pair<std::string, int>>> scope_list() const {
        return std::make_shared<const std::vector<std::pair<std::string, int>>>(ordered);
    }
    std::unordered_map<std::string, size_t> snapshot() const {
        std::unordered_map<std::string, size_t> s;
        s.reserve(stacks.size());
        for (const auto& kv : stacks) s[kv.first] = kv.second.size();
        return s;
    }
    void restore(const std::unordered_map<std::string, size_t>& snap) {
        for (auto it = stacks.begin(); it != stacks.end(); ) {
            auto f = snap.find(it->first);
            size_t target = (f == snap.end() ? 0 : f->second);
            if (it->second.size() > target) it->second.resize(target);
            if (it->second.empty()) it = stacks.erase(it);
            else ++it;
        }
        // Rebuild the push order to the restored depths: the last
        // `target` entries of each name, in their push order.
        std::vector<std::pair<std::string, int>> kept;
        for (auto it = ordered.rbegin(); it != ordered.rend(); ++it) {
            auto f = snap.find(it->first);
            size_t target = (f == snap.end() ? 0 : f->second);
            size_t seen = 0;
            for (const auto& e : kept) {
                if (e.first == it->first) ++seen;
            }
            if (seen < target) kept.push_back(*it);
        }
        ordered.assign(kept.rbegin(), kept.rend());
    }
};

thread_local CounterContext* t_counter_ctx = nullptr;

// The computed style of the parent in the flat tree, for the next box built,
// when that parent makes no box of its own (a `display: contents` element, the
// fallback of a slot). Consumed on entry to build_boxes.
thread_local const ComputedStyle* t_flat_parent_style = nullptr;

// The document's request context for the layout tree build in progress
// (Phase 1106). `DocumentStyles::request_context` finds the first `<base href>`
// by walking every node of the document, so asking it once for every box with
// a background picture pays for the document's size once a box: 8,000
// paragraphs took 2,270ms more than `main`, where 4,000 took 580ms more. A
// generated box's picture is decoded for the box alone, so nothing keeps the
// context between two boxes; it reads the document's from here instead. A
// document does not change while its layout tree is built. An element's own
// picture is untouched: it asks for itself, as `main` does.
struct BuildRequestContext {
    std::weak_ptr<Document> document;
    ResourceRequestContext ctx;
};
thread_local BuildRequestContext t_build_request_context;

// A build starts with no context and leaves none behind, so that a later
// build (after a `<base href>` changed, or of another document) never reads
// what a build before it asked for. A nested build, an iframe's document,
// starts afresh the same way; the build around it asks again if it still
// needs the context.
struct BuildRequestContextGuard {
    BuildRequestContextGuard() { t_build_request_context = BuildRequestContext{}; }
    ~BuildRequestContextGuard() { t_build_request_context = BuildRequestContext{}; }
};

namespace CounterUtil {
    // Helper to normalize name for lookup
}

bool is_all_whitespace(std::string_view s) {
    for (char c : s) {
        if (!std::isspace(static_cast<unsigned char>(c))) return false;
    }
    return true;
}

std::string collapse_whitespace(std::string_view s) {
    std::string res;
    bool in_ws = false;
    for (char c : s) {
        if (std::isspace(static_cast<unsigned char>(c))) {
            if (!in_ws) {
                res += ' ';
                in_ws = true;
            }
        } else {
            res += c;
            in_ws = false;
        }
    }
    return res;
}

std::string normalize_preserved_newlines(std::string_view s) {
    std::string res;
    res.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\r') {
            if (i + 1 < s.size() && s[i + 1] == '\n') ++i;
            res += '\n';
        } else {
            res += s[i];
        }
    }
    return res;
}

std::string collapse_spaces_preserve_newlines(std::string_view s) {
    std::string norm = normalize_preserved_newlines(s);
    std::string res;
    res.reserve(norm.size());
    bool in_space = false;
    for (char c : norm) {
        if (c == '\n') {
            // CSS Text 3 §4.1.1: discard collapsible spaces immediately before a forced break.
            while (!res.empty() && res.back() == ' ') res.pop_back();
            res += '\n';
            in_space = true; // also discard collapsible spaces immediately after a forced break
        } else if (std::isspace(static_cast<unsigned char>(c))) {
            if (!in_space) {
                res += ' ';
                in_space = true;
            }
        } else {
            res += c;
            in_space = false;
        }
    }
    return res;
}

// CSS Generated Content 3 §2: a pseudo-element generates a box unless its
// `content` is `normal` or `none`. An empty string is a box with no text in
// it, which is what a block-level `::before` with a height or a `clear` is.
// A value made only of the items the engine ignores (`url()`) generates
// nothing, as Phase 364 has it, and a `var()` is left to the text the
// cascade resolved for it.
bool content_generates_box(const std::string& raw, bool has_text) {
    std::size_t i = 0;
    const std::size_t n = raw.size();
    bool any = false;
    auto is_ident_start = [](char c) {
        return std::isalpha(static_cast<unsigned char>(c)) || c == '-' || c == '_';
    };
    auto is_ident_char = [](char c) {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_';
    };
    while (i < n) {
        while (i < n && std::isspace(static_cast<unsigned char>(raw[i]))) ++i;
        if (i >= n) break;
        const char c = raw[i];
        if (c == '"' || c == '\'') {
            ++i;
            while (i < n && raw[i] != c) {
                if (raw[i] == '\\' && i + 1 < n) ++i;
                ++i;
            }
            if (i < n) ++i;
            any = true;
            continue;
        }
        if (is_ident_start(c)) {
            const std::size_t start = i;
            while (i < n && is_ident_char(raw[i])) ++i;
            std::string ident = raw.substr(start, i - start);
            for (char& ch : ident) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            std::size_t j = i;
            while (j < n && std::isspace(static_cast<unsigned char>(raw[j]))) ++j;
            if (j < n && raw[j] == '(') {
                int depth = 1;
                std::size_t k = j + 1;
                char quote = '\0';
                while (k < n && depth > 0) {
                    const char cc = raw[k];
                    if (quote) {
                        if (cc == '\\' && k + 1 < n) { k += 2; continue; }
                        if (cc == quote) quote = '\0';
                        ++k;
                        continue;
                    }
                    if (cc == '"' || cc == '\'') { quote = cc; ++k; continue; }
                    if (cc == '(') ++depth;
                    else if (cc == ')') --depth;
                    ++k;
                }
                i = k;
                if (ident == "attr" || ident == "counter" || ident == "counters") any = true;
                else if (ident == "var") return has_text;
                continue;
            }
            if (ident == "normal" || ident == "none" || ident == "inherit" ||
                ident == "initial" || ident == "unset") return false;
            if (ident == "open-quote" || ident == "close-quote" ||
                ident == "no-open-quote" || ident == "no-close-quote") any = true;
            continue;
        }
        ++i;
    }
    return any || has_text;
}

bool preserves_whitespace_text(const LayoutBox& box) {
    if (!box.style) return false;
    if (box.style->preserves_spaces()) return true;
    return box.style->preserves_newlines() && box.text.find('\n') != std::string::npos;
}

std::string_view trim_ascii_sv(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return s;
}

bool starts_with_data_scheme(std::string_view s) {
    if (s.size() < 5) return false;
    auto lo = [](char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; };
    return lo(s[0]) == 'd' && lo(s[1]) == 'a' && lo(s[2]) == 't' && lo(s[3]) == 'a' && s[4] == ':';
}

// Whether a child takes a line of its own, in CSS 2.1 §9.2.1.1's terms: only a
// block-level box interrupts an inline formatting context.
//
// `display: inline-block` is *not* one, though it is built as a block box --
// §9.2.2.1 makes it an atomic **inline-level** box, which sits on its parent's
// line exactly like a replaced element and wraps only at a soft wrap
// opportunity beside it. Asking the box type alone therefore lifted every
// inline-block out of its line and split the line in three, so `x <kbd
// style="display:inline-block">Tab</kbd> y` became three lines. `LayoutBox`
// already lays such a child out atomically and `establishes_ifc()` already
// treats it as inline content; only this predicate disagreed.
//
// The guard names the atomic inline-level displays (`is_atomic_inline`)
// rather than deferring to `ComputedStyle::is_block_level()`, because that
// predicate also leaves out `table-caption`/`table-column`/`table-column-group`,
// which §17.4 does define as block-level; sweeping them in would change how a
// caption interrupts a line, which is not this phase's subject. `inline flex`
// and `inline grid` (CSS Display 3 §2.1) are atomic inline-level the same way
// `inline-block` is: their box type is `FlexNode`/`GridNode`, but the line
// holds them beside the text rather than breaking around them.
bool is_block_level_box(const LayoutBox& box) {
    if (box.style && box.style->is_atomic_inline()) return false;
    // Replaced elements keep their specialized box type, but `display:block`
    // still makes them block-level for mixed inline/block child normalization.
    if (box.box_type == BoxType::ImageNode)
        return box.style && box.style->is_block_level();
    return box.box_type == BoxType::BlockNode || box.box_type == BoxType::FlexNode ||
           box.box_type == BoxType::GridNode || box.box_type == BoxType::AnonymousBlock ||
           box.box_type == BoxType::TableNode || box.box_type == BoxType::TableRowNode ||
           box.box_type == BoxType::TableCellNode;
}

// Auto margins must be zero while calculating an auto width. Longhand
// `margin-left:auto` can otherwise retain the user-agent body's old 8px in
// the style's pixel field, so resolve just this root box's auto edges before
// layout. The final horizontal auto margins depend on the used width below.
void prepare_document_body(LayoutBox& box) {
    const auto& s = *box.style;
    if (!s.margin_top_auto && !s.margin_right_auto && !s.margin_bottom_auto && !s.margin_left_auto) return;
    ComputedStyle used = s;
    if (s.margin_top_auto) { used.margin.top = 0.0f; used.margin_percent.top = kNoPercent; }
    if (s.margin_right_auto) { used.margin.right = 0.0f; used.margin_percent.right = kNoPercent; }
    if (s.margin_bottom_auto) { used.margin.bottom = 0.0f; used.margin_percent.bottom = kNoPercent; }
    if (s.margin_left_auto) { used.margin.left = 0.0f; used.margin_percent.left = kNoPercent; }
    box.style = std::make_shared<const ComputedStyle>(std::move(used));
}

// The document tree currently starts at <body>, not <html>. Its coordinates
// are content-box coordinates, so laying it out at (0, 0) without placing it
// leaves the margin, border and padding above/to the left of the viewport.
// Do this *after* layout: percentages and auto margins need the used width.
void place_document_body(LayoutBox& box, float viewport_width, float viewport_height,
                         const EdgeSizes* root_margin = nullptr) {
    auto& d = box.dimensions;
    const auto& s = *box.style;

    if (s.margin_top_auto) d.margin.top = 0.0f;
    if (s.margin_bottom_auto) d.margin.bottom = 0.0f;
    if (!s.is_out_of_flow() && (s.margin_left_auto || s.margin_right_auto)) {
        const float fixed = d.content.width + d.border.left + d.border.right +
                            d.padding.left + d.padding.right +
                            (s.margin_left_auto ? 0.0f : d.margin.left) +
                            (s.margin_right_auto ? 0.0f : d.margin.right);
        const float remaining = viewport_width - fixed;
        if (s.margin_left_auto && s.margin_right_auto) {
            // CSS 2.1 10.3.3, for the engine's left-to-right block direction.
            d.margin.left = std::max(0.0f, remaining / 2.0f);
            d.margin.right = remaining - d.margin.left;
        } else if (s.margin_left_auto) {
            d.margin.left = remaining;
        } else {
            d.margin.right = remaining;
        }
    }

    // `layout_block()` already collapsed the body's top margin through any
    // leading empty blocks and first-child chain (and adjusted descendant
    // positions and auto heights accordingly). Use its collapsed top strut
    // directly for the body's vertical placement inside the viewport.
    const float body_top = box.has_collapsed_margins
                               ? box.collapsed_margin_top.value()
                               : d.margin.top;

    float x = d.margin.left + d.border.left + d.padding.left;
    float y = body_top + d.border.top + d.padding.top;

    // The `<html>` root has no box of its own here, so its margin used to be
    // ignored entirely: `<html style="margin:30px">` moved nothing. CSS 2.1
    // 8.3 puts the body inside the root's content box, and a margin on the root
    // is outside it, so both edges move by the root's used margin. A root that
    // states no margin contributes nothing and this is the previous behaviour.
    if (root_margin) {
        x += root_margin->left;
        y += root_margin->top;
    }
    const auto inset = s.used_insets(viewport_width, viewport_height);
    if (s.position == Position::Relative) {
        if (s.has_left) x += inset.left;
        else if (s.has_right) x -= inset.right;
        if (s.has_top) y += inset.top;
        else if (s.has_bottom) y -= inset.bottom;
    } else if (s.is_out_of_flow()) {
        if (s.has_left) x += inset.left;
        else if (s.has_right) x = viewport_width - inset.right - d.margin.right -
                                  d.border.right - d.padding.right - d.content.width;
        if (s.has_top) y += inset.top;
        else if (s.has_bottom) y = viewport_height - inset.bottom - d.margin.bottom -
                                   d.border.bottom - d.padding.bottom - d.content.height;
    }
    const float dx = x - d.content.x;
    const float dy = y - d.content.y;
    if (dx == 0.0f && dy == 0.0f) return;
    std::vector<LayoutBox*> stack{&box};
    while (!stack.empty()) {
        LayoutBox* current = stack.back();
        stack.pop_back();
        current->dimensions.content.x += dx;
        current->dimensions.content.y += dy;
        for (auto& line : current->line_boxes) {
            line.rect.x += dx;
            line.rect.y += dy;
            for (auto& frag : line.fragments) {
                frag.rect.x += dx;
                frag.rect.y += dy;
            }
        }
        for (auto& child : current->children) {
            if (!child->style->is_out_of_flow()) {
                stack.push_back(child.get());
            }
        }
    }
}

SharedComputedStyle resolve_element_style(
    const std::shared_ptr<Element>& element,
    const StyleResolver& resolver,
    const SharedComputedStyle& parent_style,
    ComputedStylePool& pool,
    const ComputedStyle* flat_parent = nullptr
) {
    const std::string& tag = element->tag_name();
    if (!element->is_foreign() && tag == "input" && forms::input_type(*element) == "hidden") {
        return nullptr;
    }

    ComputedStyle computed = resolver.resolve_style(element, parent_style.get(), flat_parent);
    if (!element->is_foreign()) {
        if ((tag == "button" || tag == "input" || tag == "select" || tag == "textarea") &&
            computed.display == Display::Inline) {
            computed.display = Display::InlineBlock;
        }
        if (tag == "input") {
            const std::string itype = forms::input_type(*element);
            if (itype != "checkbox" && itype != "radio" && itype != "submit" &&
                itype != "button" && itype != "reset") {
                if (computed.width < 0.0f && computed.width_percent < 0.0f) {
                    computed.width = 180.0f;
                }
                if (computed.height < 0.0f && computed.height_percent < 0.0f) {
                    computed.min_height = std::max(computed.min_height, computed.font_size * 1.4f);
                }
                if (computed.background_color.is_transparent()) {
                    computed.background_color = Color(255, 255, 255, 255);
                }
            }
        }
    }
    // CSS Overflow: with visible overflow on the HTML root, the first
    // body's overflow applies to the viewport, not to its own padding box.
    // An absolutely positioned canvas can fill the viewport even if almost
    // nothing contributes to the body's in-flow height. Keep ordinary clips
    // and containment intact; the framebuffer itself bounds viewport paint.
    if (tag == "body" && !element->is_foreign() && computed.overflow != Overflow::Visible && !computed.containment) {
        auto doc = element->owner_document();
        auto html = doc ? doc->document_element() : nullptr;
        if (html && !html->is_foreign() && html->tag_name() == "html" && element->parent() == html && doc->body() == element) {
            const auto root_style = resolver.resolve_style(html, nullptr);
            if (root_style.overflow == Overflow::Visible && !root_style.containment) computed.overflow = Overflow::Visible;
        }
    }
    if (computed.is_none()) return nullptr;
    return pool.intern(std::move(computed));
}

// A whitespace-only text box that a block parent kept (see build_boxes) is a
// space of the line only when inline content stands on both sides of it. CSS
// 2.1 §9.2.2.1: whitespace between block-level boxes generates no anonymous
// box; §16.6.1: a collapsible space at the start or end of a line is removed.
// Out-of-flow and floated children do not break the line, so they are looked
// past. Flex and grid containers, and table structure, take no whitespace box
// at all, as before (they are not block containers here).
bool is_whitespace_text_box(const LayoutBox& box) {
    return box.box_type == BoxType::TextNode && is_all_whitespace(box.text) && !preserves_whitespace_text(box);
}

void drop_collapsible_whitespace(const std::shared_ptr<LayoutBox>& box) {
    if (!box || box->box_type == BoxType::InlineNode) return;
    auto& kids = box->children;
    const bool inline_flow = box->box_type == BoxType::BlockNode || box->box_type == BoxType::TableCellNode;
    auto is_skipped = [](const LayoutBox& c) {
        return c.style && (c.style->is_out_of_flow() || c.style->is_floated());
    };
    std::vector<std::shared_ptr<LayoutBox>> kept;
    kept.reserve(kids.size());
    for (size_t i = 0; i < kids.size(); ++i) {
        const auto& ch = kids[i];
        if (!is_whitespace_text_box(*ch)) {
            kept.push_back(ch);
            continue;
        }
        bool keep = false;
        if (inline_flow) {
            const LayoutBox* before = nullptr;
            for (size_t j = i; j-- > 0;) {
                if (is_whitespace_text_box(*kids[j]) || is_skipped(*kids[j])) continue;
                before = kids[j].get();
                break;
            }
            const LayoutBox* after = nullptr;
            for (size_t j = i + 1; j < kids.size(); ++j) {
                if (is_whitespace_text_box(*kids[j]) || is_skipped(*kids[j])) continue;
                after = kids[j].get();
                break;
            }
            keep = before && after && !is_block_level_box(*before) && !is_block_level_box(*after);
        }
        if (keep) kept.push_back(ch);
    }
    if (kept.size() != kids.size()) {
        kids = std::move(kept);
        for (auto& ch : kids) ch->parent = box;
    }
}

void normalize_block_children(
    const std::shared_ptr<LayoutBox>& box,
    const SharedComputedStyle& parent_style,
    ComputedStylePool& pool
) {
    if (!box) return;
    if (box->box_type != BoxType::BlockNode && box->box_type != BoxType::AnonymousBlock &&
        box->box_type != BoxType::TableCellNode) return;
    if (box->children.empty()) return;

    // An out-of-flow box is not part of the flow and never splits an inline
    // run (finding 940). Keep it in the adjacent anonymous inline run as a
    // zero-width marker, though, so layout can record the line's static
    // position before skipping it. `establishes_ifc` and the inline collector
    // ignore the box for line breaking, so a blockified `position: absolute`
    // span among text leaves the paragraph one line -- Chromium 158 keeps
    // `abcd efgh` on a single line with the span at (100,120) above it.
    auto in_flow = [](const std::shared_ptr<LayoutBox>& ch) {
        // A `list-item`'s marker box is out of the flow as an out-of-flow box
        // is (finding 940's rule for it): it neither joins an inline run nor
        // splits one, and the wrapping below keeps it where it stands.
        return !(ch && ch->style && ch->style->is_out_of_flow()) &&
               !(ch && ch->is_marker);
    };

    bool has_block = false;
    bool has_inline = false;

    for (const auto& ch : box->children) {
        if (!in_flow(ch)) continue;
        if (is_block_level_box(*ch)) {
            has_block = true;
        } else {
            has_inline = true;
        }
    }

    if (!has_block || !has_inline) return;

    std::vector<std::shared_ptr<LayoutBox>> normalized;
    std::shared_ptr<LayoutBox> current_anon = nullptr;
    SharedComputedStyle anon_style;

    auto ensure_inline_run = [&]() {
        if (current_anon) return;
        if (!anon_style) {
            anon_style = pool.inherited_only(parent_style, Display::Block);
        }
        current_anon = LayoutBox::create_anonymous(anon_style);
        normalized.push_back(current_anon);
    };

    for (size_t i = 0; i < box->children.size(); ++i) {
        const auto& ch = box->children[i];
        if (ch && ch->style && ch->style->is_floated()) {
            // Kept where it is, between the runs: a float is out of the flow as
            // well (CSS 2.1 §9.5) — it is shifted to the left or right of the
            // current line box, and the line is laid out around it, so it does
            // not end the run either. Chromium 158 keeps an `inline-block`, a
            // float and a word on one line of 20px in a 300px block, where a
            // run split at the float put the word on a second line and the
            // block stood 40px tall. `layout_block` places a float that follows
            // a run on the run's last line when it fits there and lays the run
            // out again around it.
            normalized.push_back(ch);
            continue;
        }
        if (!in_flow(ch)) {
            // An out-of-flow box is not part of the flow: it neither joins an
            // inline run nor splits one (finding 940). An originally inline-level
            // one still has a static position in the line it would have been in
            // (CSS 2.1 §10.3.7), so it joins the adjacent anonymous run as a
            // zero-width marker; the collector keeps it in source order and the
            // line pass reads the pen without making a fragment. An originally
            // block-level one keeps the block flow's cursor and stays a sibling.
            // If a block precedes an inline-level marker, look ahead past
            // out-of-flow and collapsible whitespace children so the marker
            // joins the next inline run rather than sitting between blocks.
            bool belongs_to_inline_run = false;
            if (ch && ch->style && ch->style->out_of_flow_was_inline_level) {
                belongs_to_inline_run = static_cast<bool>(current_anon);
                for (size_t j = i + 1; !belongs_to_inline_run && j < box->children.size(); ++j) {
                    if (!in_flow(box->children[j]) ||
                        is_whitespace_text_box(*box->children[j])) {
                        continue;
                    }
                    belongs_to_inline_run = !is_block_level_box(*box->children[j]);
                }
            }
            if (belongs_to_inline_run) {
                ensure_inline_run();
                current_anon->append_child(ch);
            } else {
                normalized.push_back(ch);
            }
            continue;
        }
        if (is_block_level_box(*ch)) {
            current_anon = nullptr;
            normalized.push_back(ch);
        } else {
            // Whitespace that survived drop_collapsible_whitespace stands
            // between two inline children, so it stays in their group.
            ensure_inline_run();
            // The box a block sibling's arrival split the inline run into
            // (CSS 2.1 §9.2.2.1): its height is its content's and must not
            // swallow the percentage heights inside it -- they are shares of
            // the height this run's parent was laid out against (row 111,
            // `split_from_inline`).
            current_anon->split_from_inline = true;
            current_anon->append_child(ch);
        }
    }

    box->children = std::move(normalized);
    for (auto& ch : box->children) {
        ch->parent = box;
    }
}

// CSS Display 3 §2.7: the display type of a flex or grid item is blockified,
// so an inline-level box that is a child of a flex or grid container is a
// block-level item with its own style, and its width, height, margins,
// padding and border are the item's (CSS Flexbox 1 §4, CSS Grid 1 §4). An
// inline generated box is a run of text in the tree, which is what it is in
// an inline formatting context and not what it is here. Chromium 158 gives a
// `display: flex` host whose `::after` is `display: inline; content: "X";
// padding: 2px; border: 1px solid` a 32px border box: a 26px item, a 20px
// line box under the padding and border of the item. The run wrapped in an
// anonymous item took the container's style and none of its own, and the host
// came out 26px.
std::shared_ptr<LayoutBox> blockified_generated_box(const std::shared_ptr<LayoutBox>& run,
                                                    ComputedStylePool& pool) {
    ComputedStyle item_style = *run->style;
    item_style.display = Display::Block;
    // The item's style is a new one (`display: block`), so the generated box's
    // own `url()` background images, which the run's style carries, are
    // carried over to it (Phase 1106).
    SharedComputedStyle interned =
        std::get_deleter<GeneratedBackgroundDeleter>(run->style)
            ? pool.intern_generated(std::move(item_style), generated_background_images(run->style))
            : pool.intern(std::move(item_style));
    auto item = LayoutBox::create_block(nullptr, interned);
    item->append_child(LayoutBox::create_text(nullptr, run->text,
                                              pool.inherited_only(interned, Display::Inline)));
    return item;
}

// A `br` or a `wbr` stands in the run of text around it and is no item of
// its own: Chromium 158 keeps `a<br>b` of a flex column one anonymous item
// of two lines — the container 40px high, the `br` a 0-wide 19px rectangle
// at the end of the first line, the `wbr` no rectangle — where a `br` as an
// item is a 400x20 box that makes the container 60px (Phase 1276). They
// stay the inline boxes they are, as `main` lays them; their computed
// `display` still blockifies, as the browser reads it.
bool element_stays_in_the_text_run(const std::shared_ptr<Node>& node) {
    if (!node || !node->is_element()) return false;
    const auto element = std::static_pointer_cast<Element>(node);
    return element->tag_name() == "br" || element->tag_name() == "wbr";
}

// CSS Display 3 §2.7: the display type of a flex or grid item is
// blockified. An inline *element* child of a flex or grid container (`<span>`
// in `nav { display: flex }`) was left as the inline box it is in the tree,
// and an inline box is laid out only as the fragments of a line box — of
// which a flex item has none: the item got no geometry at all, its
// `getBoundingClientRect` was `0 0 0 0`, `offsetWidth` 0, and the computed
// `display` stayed `inline`, where Chromium 158 blockifies it — a 24x12
// item that stands beside the container's other items, `display: block`
// (Phase 1276, row 85). The item is the element's block: its own style with
// `display: block`, its inline box kept as the child a block element's
// inline content is, so the text is laid out as line boxes and the
// element's geometry is the item's border box. A text run is not this: an
// element child, whose node the box carries.
std::shared_ptr<LayoutBox> blockified_element_item(const std::shared_ptr<LayoutBox>& inline_box,
                                                   ComputedStylePool& pool) {
    ComputedStyle item_style = *inline_box->style;
    item_style.display = Display::Block;
    SharedComputedStyle interned = pool.intern(std::move(item_style));
    auto item = LayoutBox::create_block(inline_box->node, interned);
    // The item's border box carries the element's padding, border and
    // margin; the inline box kept inside it is the run of the element's
    // text and must not carry them a second time: Chromium 158 gives
    // `<span style="padding:5px">xy</span>` of a flex row a 29.27px item
    // (text 19.27 + the padding once), where the same style on both boxes
    // measured 39.27 (Phase 1276). The inner box keeps the inherited style
    // its text lays out with, the shape a text carrier has.
    inline_box->style = pool.inherited_only(inline_box->style, Display::Inline);
    item->append_child(inline_box);
    return item;
}

// Whether the element's inline box is the only box of its element among a
// container's children. `split_inline_box_around_blocks` gives an inline
// element that contains a block-level child several boxes — the inline
// pieces beside the lifted blocks — and those are gathered back into one
// item by `split_item_element`/`blockified_split_element_item` below
// (Phase 1631); this asks only whether what is left is the unsplit case
// `blockified_element_item` above handles.
bool inline_box_is_its_element_only_box(const std::shared_ptr<LayoutBox>& inline_box,
                                        const std::vector<std::shared_ptr<LayoutBox>>& siblings) {
    for (const auto& other : siblings) {
        if (other && other != inline_box && other->node == inline_box->node) return false;
    }
    return true;
}

// The inline element of a flex or grid container a child box belongs to
// through the split of `split_inline_box_around_blocks` (Phase 1631): an
// inline piece of the element, or a block-level descendant the split lifted
// beside the pieces. The element is the ancestor-or-self of the box's node
// whose own parent is the container's element. A genuine block child of the
// container answers null (it is its own item, its parent the container),
// and so does a box of a descendant of a block item, which is never a child
// of the container to begin with. Out-of-flow and floated boxes are not
// lifted by the split and are no part of the item.
std::shared_ptr<Element> split_item_element(const std::shared_ptr<LayoutBox>& container,
                                            const std::shared_ptr<LayoutBox>& ch) {
    if (!container || !container->node || !container->node->is_element() ||
        !ch || !ch->node || !ch->node->is_element() || !ch->style ||
        ch->style->is_out_of_flow() || ch->style->is_floated()) {
        return nullptr;
    }
    for (auto anc = ch->node; anc; anc = anc->parent()) {
        if (anc == container->node) return nullptr;
        if (anc->parent() != container->node) continue;
        if (anc == ch->node) {
            // The box itself: only an inline piece carries its element here.
            if (ch->box_type == BoxType::InlineNode && ch->style->is_inline()) {
                return std::static_pointer_cast<Element>(anc);
            }
            return nullptr;
        }
        // A lifted descendant: the ancestor is the item's element. That it
        // was an inline box is settled by a piece of it in the same run,
        // which `blockified_split_element_item` requires.
        return std::static_pointer_cast<Element>(anc);
    }
    return nullptr;
}

// One flex or grid item for a split inline element and the lifted blocks
// beside its pieces: the element's own style with `display: block` (as
// `blockified_element_item`), its pieces inside it shedding the box model
// the item carries, and the in-flow run between the blocks wrapped as a
// block container's mixed children are (`normalize_block_children`), so the
// text stands as line boxes above and below the blocks. Phase 1631: before
// this, the pieces and the lifted block were separate items in a row —
// `<span>before<div style="height:30px">in</div>after</span>` of an
// inline-flex was three items 78.27px wide and 30px high, where the browser
// lays one item 54px high (the two 12px lines and the block).
std::shared_ptr<LayoutBox> blockified_split_element_item(
        const std::shared_ptr<LayoutBox>& piece,
        const std::vector<std::shared_ptr<LayoutBox>>& run,
        ComputedStylePool& pool) {
    ComputedStyle item_style = *piece->style;
    item_style.display = Display::Block;
    SharedComputedStyle interned = pool.intern(std::move(item_style));
    auto item = LayoutBox::create_block(piece->node, interned);
    for (const auto& ch : run) {
        if (ch && ch->node == piece->node && ch->box_type == BoxType::InlineNode && ch->style) {
            ch->style = pool.inherited_only(ch->style, Display::Inline);
        }
        item->append_child(ch);
    }
    normalize_block_children(item, item->style, pool);
    return item;
}

// CSS Flexbox 1 §4 and CSS Grid 1 §4: each in-flow child of a flex or grid
// container becomes a flex or grid item, and each contiguous sequence of
// child text runs is wrapped in an anonymous block container item. Without the
// wrapper a text run was an item of its own, laid out as a bare text box: its
// height was the font's 1.25em whatever `line-height` said (Chromium 158
// gives `display: flex; line-height: 40px` with `content: 'x'` a 40px box in
// a 60px cell, where the bare run made it 20px), and it had no line box for
// an ancestor inline-block to take its baseline from (CSS 2.1 §10.8.1:
// 24.46px for a line where the browser has 20px). The wrapper is a block
// container, so the run is laid out as the line boxes it is, at the
// container's used `line-height`. An inline element child is an item too,
// and is blockified (`blockified_element_item`); only text runs are wrapped
// here. A generated inline box is not a
// text run of its element: it is an item, blockified by `blockified_generated_box`
// above.
//
// Phase 1157 (CSS Flexbox 1 §4, CSS Grid 1 §4): a contiguous run of a flex
// or grid container's own text that holds only white space is not rendered
// (as if `display: none`), whatever `white-space` says. `build_layout_tree`
// keeps whitespace-only text nodes when `white-space` preserves spaces or
// newlines (`pre`, `pre-wrap`, `pre-line`, `break-spaces`), so before this
// check every preserved whitespace node became an anonymous item with a
// line box of its own. A whitespace-only node that immediately follows a
// kept text run (even with an out-of-flow box or collapsed DOM comment
// between them) stays part of the text sequence, matching Chromium 158; every
// other whitespace-only node — alone, leading, trailing after an in-flow
// child, or between non-text items — is dropped.
void normalize_flex_or_grid_children(const std::shared_ptr<LayoutBox>& box,
                                     ComputedStylePool& pool) {
    if (!box || box->children.empty()) return;

    std::vector<std::shared_ptr<LayoutBox>> normalized;
    normalized.reserve(box->children.size());
    std::shared_ptr<LayoutBox> current_anon = nullptr;
    SharedComputedStyle anon_style;
    bool preceded_by_kept_text = false;
    bool changed = false;

    // An inline element child split around block-level descendants
    // (`split_inline_box_around_blocks`) stands among the container's
    // children as its inline pieces with the lifted blocks between and
    // around them. Gather each such run — consecutive boxes of one element
    // (`split_item_element`) holding at least one of its pieces — back into
    // the one blockified item it is in the browser (Phase 1631), before the
    // walk below items what is left. Three separate children that merely
    // stand in a row (`<span>before</span><div>…</div><span>after</span>`)
    // are not gathered: the block's parent is the container, so it belongs
    // to no inline element's run.
    {
        std::vector<std::shared_ptr<LayoutBox>> gathered;
        gathered.reserve(box->children.size());
        for (std::size_t i = 0; i < box->children.size();) {
            const auto& ch = box->children[i];
            const auto element = split_item_element(box, ch);
            std::size_t j = i + 1;
            std::shared_ptr<LayoutBox> piece = nullptr;
            if (element) {
                if (ch->node == element && ch->box_type == BoxType::InlineNode) piece = ch;
                while (j < box->children.size() &&
                       split_item_element(box, box->children[j]) == element) {
                    const auto& next = box->children[j];
                    if (!piece && next->node == element &&
                        next->box_type == BoxType::InlineNode) {
                        piece = next;
                    }
                    ++j;
                }
            }
            if (piece && j > i + 1) {
                const std::vector<std::shared_ptr<LayoutBox>> run(
                    box->children.begin() + static_cast<std::ptrdiff_t>(i),
                    box->children.begin() + static_cast<std::ptrdiff_t>(j));
                gathered.push_back(blockified_split_element_item(piece, run, pool));
                changed = true;
                i = j;
                continue;
            }
            gathered.push_back(ch);
            ++i;
        }
        if (changed) {
            box->children = std::move(gathered);
            for (auto& ch : box->children) ch->parent = box;
        }
    }

    for (const auto& ch : box->children) {
        const bool is_text = ch && ch->style && ch->box_type == BoxType::TextNode &&
                             !ch->style->is_out_of_flow();
        if (!is_text) {
            // An inline element child is an item, and an item is blockified
            // (CSS Display 3 §2.7): Chromium 158 gives the `span` of
            // `nav { display: flex }` a 24x12 rectangle and `display: block`.
            // Out of flow or floated, it is not an item; its box stays what
            // it was. A split element's pieces and lifted blocks were
            // gathered into one item above (`blockified_split_element_item`),
            // so what reaches here is an unsplit element, and a `br` or a
            // `wbr` stays in the run of text (`element_stays_in_the_text_run`).
            if (ch && ch->node && ch->box_type == BoxType::InlineNode && ch->style &&
                ch->style->is_inline() && !ch->style->is_out_of_flow() && !ch->style->is_floated() &&
                !element_stays_in_the_text_run(ch->node) &&
                inline_box_is_its_element_only_box(ch, box->children)) {
                current_anon = nullptr;
                preceded_by_kept_text = false;
                normalized.push_back(blockified_element_item(ch, pool));
                changed = true;
                continue;
            }
            current_anon = nullptr;
            if (!ch || !ch->style || !ch->style->is_out_of_flow()) {
                preceded_by_kept_text = false;
            }
            normalized.push_back(ch);
            continue;
        }
        if (!ch->node && ch->style->is_inline()) {
            // A generated inline box: an item of its own, not a run of its
            // element's text.
            current_anon = nullptr;
            preceded_by_kept_text = false;
            normalized.push_back(blockified_generated_box(ch, pool));
            changed = true;
            continue;
        }
        if (!preceded_by_kept_text && is_all_whitespace(ch->text)) {
            changed = true;
            continue;
        }
        if (!current_anon) {
            if (!anon_style) anon_style = pool.inherited_only(box->style, Display::Block);
            current_anon = LayoutBox::create_anonymous(anon_style);
            normalized.push_back(current_anon);
        }
        current_anon->append_child(ch);
        preceded_by_kept_text = true;
        changed = true;
    }

    if (!changed) return;
    box->children = std::move(normalized);
    for (auto& ch : box->children) {
        ch->parent = box;
    }
}

void normalize_flex_children(const std::shared_ptr<LayoutBox>& box, ComputedStylePool& pool) {
    if (!box || box->box_type != BoxType::FlexNode) return;
    normalize_flex_or_grid_children(box, pool);
}

// CSS Grid 1 §4: same anonymous-item wrapping and whitespace-item suppression
// as flex containers (shared in `normalize_flex_or_grid_children`), plus
// blockification of generated inline boxes (`blockified_generated_box`).
void normalize_grid_children(const std::shared_ptr<LayoutBox>& box, ComputedStylePool& pool) {
    if (!box || box->box_type != BoxType::GridNode) return;
    normalize_flex_or_grid_children(box, pool);
}

// CSS 2.1 §17.2.1. Ordinary children of a CSS table still need to enter
// its grid. Generate layout-only rows/cells for consecutive improper boxes;
// never invent a DOM node or split adjacent content into separate columns.
void normalize_table_children(const std::shared_ptr<LayoutBox>& box, ComputedStylePool& pool) {
    const bool table = box->style->is_table();
    const bool row = box->style->is_table_row();
    if (!table && !row && !box->style->is_table_row_group()) return;
    auto children = std::move(box->children);
    box->children.clear();
    std::shared_ptr<LayoutBox> implicit_row, implicit_cell;
    for (const auto& child : children) {
        if (!row && (child->style->is_table_row() ||
                (table && (child->style->is_table_caption() || child->style->is_table_row_group() ||
                           child->style->is_table_column() || child->style->is_table_column_group())))) {
            implicit_row.reset();
            implicit_cell.reset();
            box->append_child(child);
            continue;
        }
        if (!row && !implicit_row) {
            implicit_row = LayoutBox::create_table_row(nullptr, pool.inherited_only(box->style, Display::TableRow));
            box->append_child(implicit_row);
        }
        const auto& parent = row ? box : implicit_row;
        if (child->style->is_table_cell()) {
            implicit_cell.reset();
            parent->append_child(child);
        } else {
            if (!implicit_cell) {
                implicit_cell = LayoutBox::create_table_cell(nullptr, pool.inherited_only(parent->style, Display::TableCell));
                parent->append_child(implicit_cell);
            }
            implicit_cell->append_child(child);
        }
    }
    // A generated cell wasn't visited by build_boxes; normalize its mixed
    // block/inline content just as for a DOM-backed cell.
    auto finish_cells = [&](const auto& r) {
        for (const auto& c : r->children) {
            if (!c->node && c->box_type == BoxType::TableCellNode) normalize_block_children(c, c->style, pool);
        }
    };
    if (row) finish_cells(box);
    else for (const auto& r : box->children) if (!r->node && r->box_type == BoxType::TableRowNode) finish_cells(r);
}

// Origin-safe `<img src>` loader with per-document subresource caching.
// Kept out of `build_boxes` so recursive stack frames stay tiny.

void populate_special_element_box(
    const std::shared_ptr<Element>& element,
    const std::shared_ptr<LayoutBox>& box,
    ComputedStylePool& pool,
    const StyleResolver& resolver
) {
    const std::string& tag = element->tag_name();
    if (tag == "img") {
        box->box_type = BoxType::ImageNode;
        std::shared_ptr<AnimatedImage> animation;
        std::shared_ptr<ImageData> img_data = load_image_and_animation_for_element(*element, &animation);

        // The replacement size of a replaced element (CSS 2.1 §10.3.2). The
        // three sources are, in order: the CSS `width`, the `width` attribute
        // — a presentational hint, and a **share** when it ends in `%` — and
        // the image's intrinsic size. A percentage CSS width is not a length:
        // it is kept for layout to resolve (§10.3.2's "the containing block's
        // width"), so the intrinsic size must not be written under it.
        ComputedStyle updated = *box->style;
        bool restyled = false;

        if (updated.width < 0.0f && updated.width_percent < 0.0f) {
            // The attributes are a presentational hint (HTML §15.3.3): they
            // lose to any `width` in the cascade, which is why this is asked
            // only when the CSS said nothing.
            if (element->has_attribute("width")) {
                const std::string& attribute = element->get_attribute("width");
                const bool share = !attribute.empty() && attribute.back() == '%';
                const float value = resolver.length_value(attribute, -1.0f);
                if (share) {
                    // `width="50%"` is 50% of the containing block, not 50px:
                    // `std::stof` read the number and dropped the sign, which
                    // made a half-width picture half a letter wide.
                    if (value >= 0.0f) {
                        updated.width_percent = value;
                        updated.width = -1.0f;
                        restyled = true;
                    }
                } else if (value >= 0.0f) {
                    updated.width = value;
                    restyled = true;
                }
            }
            // Nothing said anything: the intrinsic size is the size (CSS 2.1
            // §10.3.2). This was unreachable before the phase: the branch
            // wrote 0 here, and `layout_image` only asks its own image for a
            // size when the style is below zero.
            if (!restyled) {
                updated.width = img_data ? static_cast<float>(img_data->width) : 0.0f;
            }
        }
        // A declared width suppresses the intrinsic height, because one
        // declared dimension takes the other from the picture's ratio in
        // `layout_image` (CSS 2.1 §10.4): a height written here would look
        // like a declaration and defeat it.
        const bool width_answered = updated.width >= 0.0f || updated.width_percent >= 0.0f;
        // `restyled` is about the *width* above; the height starts its own
        // count. Sharing one flag meant that once the width was taken from the
        // picture, the height branch saw it as already set and never asked for
        // the intrinsic height — so `width="0"` on a 40 by 20 picture became
        // 0 by 20 here and a row 40 high, where the browser makes it 0 by 0.
        bool restyled_height = false;
        if (updated.height < 0.0f && updated.height_percent < 0.0f) {
            if (element->has_attribute("height")) {
                const std::string& attribute = element->get_attribute("height");
                const bool share = !attribute.empty() && attribute.back() == '%';
                const float value = resolver.length_value(attribute, -1.0f);
                if (share) {
                    if (value >= 0.0f) {
                        updated.height_percent = value;
                        updated.height = -1.0f;
                        restyled_height = true;
                    }
                } else if (value >= 0.0f) {
                    updated.height = value;
                    restyled_height = true;
                }
            }
            if (!restyled_height && !width_answered) {
                updated.height = img_data ? static_cast<float>(img_data->height) : 0.0f;
                restyled_height = true;
            }
        }
        if (restyled || restyled_height) box->style = pool.intern(std::move(updated));
        // Whether the picture's own size is what the style now says: a CSS
        // `width` has already been resolved into the computed style above, so
        // asking `width < 0` here would only say the cascade said nothing.
        // `img.width` answers the intrinsic size when nothing was declared and
        // the used content box when something was (see `setup_image`).
        const bool declared_size =
            box->style->width >= 0.0f || box->style->width_percent >= 0.0f ||
            box->style->height >= 0.0f || box->style->height_percent >= 0.0f ||
            element->has_attribute("width") || element->has_attribute("height");
        element->set_image_intrinsic_size_written(img_data != nullptr && !declared_size);
        box->image = img_data;
        // The animation belongs to the element (and shares through the
        // document cache); the box reads it through its node at paint time,
        // so a rebuild finds the same clock instead of restarting it.
        element->set_image_animation(animation);
    } else if (tag == "canvas") {
        box->box_type = BoxType::ImageNode;
        auto ctx = element->get_or_create_canvas_context_2d();
        float resolved_w = box->style->width;
        float resolved_h = box->style->height;
        if (resolved_w < 0.0f) {
            if (element->has_attribute("width")) {
                try { resolved_w = std::stof(element->get_attribute("width")); } catch (...) {}
            } else if (ctx) {
                resolved_w = static_cast<float>(ctx->width());
            } else {
                resolved_w = 300.0f;
            }
        }
        if (resolved_h < 0.0f) {
            if (element->has_attribute("height")) {
                try { resolved_h = std::stof(element->get_attribute("height")); } catch (...) {}
            } else if (ctx) {
                resolved_h = static_cast<float>(ctx->height());
            } else {
                resolved_h = 150.0f;
            }
        }
        if (resolved_w != box->style->width || resolved_h != box->style->height) {
            ComputedStyle updated = *box->style;
            updated.width = resolved_w;
            updated.height = resolved_h;
            box->style = pool.intern(std::move(updated));
        }
        if (ctx) {
            int target_w = static_cast<int>(resolved_w);
            int target_h = static_cast<int>(resolved_h);
            if (target_w > 0 && target_h > 0 && (ctx->width() != target_w || ctx->height() != target_h)) {
                ctx->resize(target_w, target_h);
            }
            box->image = ctx->image_data();
        }
    } else if (tag == "svg") {
        box->box_type = BoxType::ImageNode;
        float svg_w = box->style->width;
        float svg_h = box->style->height;
        if (svg_w < 0.0f) {
            if (element->has_attribute("width")) {
                try { svg_w = std::stof(element->get_attribute("width")); } catch (...) {}
            }
            if (svg_w < 0.0f) svg_w = 300.0f;
        }
        if (svg_h < 0.0f) {
            if (element->has_attribute("height")) {
                try { svg_h = std::stof(element->get_attribute("height")); } catch (...) {}
            }
            if (svg_h < 0.0f) svg_h = 150.0f;
        }
        if (svg_w != box->style->width || svg_h != box->style->height) {
            ComputedStyle updated = *box->style;
            updated.width = svg_w;
            updated.height = svg_h;
            box->style = pool.intern(std::move(updated));
        }
        box->image = SvgRenderer::render(element, svg_w, svg_h);
    } else if (!element->is_foreign() && tag == "iframe") {
        box->box_type = BoxType::ImageNode;
        auto parse_percent_attr = [&](const char* attr_name, float& out_pct) -> bool {
            const std::string* raw = element->attribute(attr_name);
            if (!raw) return false;
            std::size_t start = 0;
            while (start < raw->size() && std::isspace(static_cast<unsigned char>((*raw)[start]))) ++start;
            std::size_t end_ws = raw->size();
            while (end_ws > start && std::isspace(static_cast<unsigned char>((*raw)[end_ws - 1]))) --end_ws;
            if (end_ws <= start || (*raw)[end_ws - 1] != '%') return false;
            const std::string num_str = raw->substr(start, end_ws - start - 1);
            char* end = nullptr;
            const float v = std::strtof(num_str.c_str(), &end);
            if (end == num_str.c_str() || !std::isfinite(v) || v < 0.0f) return false;
            for (const char* p = end; *p; ++p) {
                if (!std::isspace(static_cast<unsigned char>(*p))) return false;
            }
            out_pct = v;
            return true;
        };
        float pct_w = box->style->width_percent;
        float pct_h = box->style->height_percent;
        bool updated_pct = false;
        if (box->style->width < 0.0f && pct_w == kNoPercent && parse_percent_attr("width", pct_w)) {
            updated_pct = true;
        }
        if (box->style->height < 0.0f && pct_h == kNoPercent && parse_percent_attr("height", pct_h)) {
            updated_pct = true;
        }
        if (updated_pct) {
            ComputedStyle updated = *box->style;
            updated.width_percent = pct_w;
            updated.height_percent = pct_h;
            box->style = pool.intern(std::move(updated));
        }
    }
}

// Splits an `InlineNode` that contains one or more block-level children into
// alternating inline runs (clones of `inline_box` referencing the same DOM
// `element`) and lifted block-level boxes (CSS 2.1 §9.2.1.1), in O(children).
void split_inline_box_around_blocks(
    const std::shared_ptr<Element>& element,
    const std::shared_ptr<LayoutBox>& inline_box,
    std::vector<std::shared_ptr<LayoutBox>>& out,
    std::vector<std::pair<std::shared_ptr<Element>, std::shared_ptr<LayoutBox>>>& split_inline_blocks
) {
    bool has_block = false;
    for (const auto& ch : inline_box->children) {
        if (is_block_level_box(*ch) && !ch->style->is_out_of_flow() && !ch->style->is_floated()) {
            has_block = true;
            break;
        }
    }
    if (!has_block) {
        out.push_back(inline_box);
        return;
    }

    std::shared_ptr<LayoutBox> current_inline = nullptr;
    for (const auto& ch : inline_box->children) {
        const bool lift_block = is_block_level_box(*ch) && !ch->style->is_out_of_flow() && !ch->style->is_floated();
        if (lift_block) {
            current_inline = nullptr;
            out.push_back(ch);
            split_inline_blocks.emplace_back(element, ch);
        } else {
            if (ch->box_type == BoxType::TextNode && is_all_whitespace(ch->text) &&
                !preserves_whitespace_text(*ch) && !current_inline) {
                continue;
            }
            if (!current_inline) {
                current_inline = LayoutBox::create_inline(element, inline_box->style);
                out.push_back(current_inline);
            }
            current_inline->append_child(ch);
        }
    }
}

} // namespace

/// The decoded `url()` background images of a style (Phase 662; one entry per
/// layer since Phase 808). A data URI is its own bytes; anything else is
/// resolved against the document and shares the document's image cache with
/// `<img>` of the same URL — one download, one decode. One entry per style
/// layer in the style's order, `nullptr` where a layer names no `url()`.
std::vector<std::shared_ptr<ImageData>> decode_background_images(const Element& element,
                                                                 const ComputedStyle& style,
                                                                 bool generated_box) {
    std::vector<std::shared_ptr<ImageData>> images(style.background_layers.size(), nullptr);
    if (!style.has_background_image) return images;
    bool any = false;
    for (const BackgroundImageLayer& layer : style.background_layers) {
        if (!layer.url.empty()) any = true;
    }
    if (!any) return images;

    std::shared_ptr<Document> doc = element.owner_document();
    // A data URI is its own immutable cache key: two elements of one URI share
    // the decode, the way `<img>` of one URL does.
    auto load_data_uri = [&](const std::string& url_spec) -> std::shared_ptr<ImageData> {
        MimeType mime;
        std::string body;
        if (!process_data_url(url_spec, mime, body)) return nullptr;
        const uint8_t* data = reinterpret_cast<const uint8_t*>(body.data());
        if (doc) {
            bool in_cache = false;
            auto cached = doc->find_cached_image(url_spec, in_cache);
            if (in_cache) return cached;
            auto image = ImageDecoder::decode_bytes(data, body.size(), mime.essence());
            if (image) doc->store_cached_image(url_spec, image);
            return image;
        }
        return ImageDecoder::decode_bytes(data, body.size(), mime.essence());
    };
    if (!doc) return images;
    ResourceRequestContext ctx;
    RequestMode mode = RequestMode::NoCors;
    bool creds = false;
    if (element.has_attribute("crossorigin")) {
        mode = RequestMode::Cors;
        std::string co(trim_ascii_sv(element.get_attribute("crossorigin")));
        for (char& ch : co) if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
        if (co == "use-credentials") creds = true;
    }
    if (generated_box) {
        // The context of the build in progress, asked for once a build. The
        // mode and the credentials are all that `request_context` takes from
        // its parameters; the rest it reads from the document, which is the
        // one this build is laying out.
        if (t_build_request_context.document.expired() ||
            t_build_request_context.document.lock() != doc) {
            t_build_request_context.document = doc;
            t_build_request_context.ctx = DocumentStyles::request_context(*doc, mode, creds);
        }
        ctx = t_build_request_context.ctx;
        ctx.mode = mode;
        ctx.include_credentials = creds;
    } else {
        ctx = DocumentStyles::request_context(*doc, mode, creds);
    }
    for (std::size_t i = 0; i < images.size(); ++i) {
        const std::string& url_spec = style.background_layers[i].url;
        if (url_spec.empty()) continue;
        std::string raw_url;
        const CssUrlOrigin* sheet_origin = nullptr;
        DocumentStyles::untag_sheet_url(*doc, url_spec, raw_url, sheet_origin);
        if (raw_url.empty()) continue;
        if (starts_with_data_scheme(raw_url)) {
            images[i] = load_data_uri(raw_url);
            continue;
        }
        ResourceRequestContext layer_ctx = ctx;
        if (sheet_origin) {
            layer_ctx.base_url = sheet_origin->base_url;
            layer_ctx.send_referrer = true;
            layer_ctx.referrer_url = sheet_origin->referrer_url;
            layer_ctx.referrer_policy = sheet_origin->referrer_policy;
        }
        const std::string resolved = ResourceLoader::resolve_url(layer_ctx.base_url, raw_url);
        if (resolved.empty()) continue;
        bool in_cache = false;
        auto cached = doc->find_cached_image(resolved, in_cache);
        if (in_cache) {
            images[i] = cached;
            continue;
        }
        if (!doc->allow_external_image_fetch()) continue;
        ResourceResponse resp = ResourceLoader::load_for_page(raw_url, layer_ctx);
        std::shared_ptr<ImageData> image;
        if (resp.success && !resp.body.empty()) {
            const uint8_t* body_data = reinterpret_cast<const uint8_t*>(resp.body.data());
            image = ImageDecoder::decode_bytes(body_data, resp.body.size(), resp.content_type);
            if (image) doc->store_cached_image(resolved, image);
        }
        images[i] = image;
    }
    return images;
}

/// The element's own decoded `url()` background images, for the style it was
/// resolved with: decoded as above and kept in the element's Rare slot, which
/// the painter reads through the box's node.
std::vector<std::shared_ptr<ImageData>> load_background_image_for_element(const Element& element,
                                                                          const ComputedStyle& style) {
    std::vector<std::shared_ptr<ImageData>> images = decode_background_images(element, style, false);
    element.set_background_images(std::move(images));
    return element.background_images();
}

std::shared_ptr<ImageData> load_image_for_element(const Element& element) {
    return load_image_and_animation_for_element(element, nullptr);
}

std::shared_ptr<ImageData> load_image_and_animation_for_element(const Element& element,
                                                                std::shared_ptr<AnimatedImage>* out_animation) {
    if (out_animation) *out_animation = nullptr;
    std::shared_ptr<Document> doc = element.owner_document();
    // HTML §4.8.4.3.7: an image whose owner document has no browsing context
    // (createHTMLDocument, DOMParser, createDocument, template_document) never loads.
    if (doc && doc->is_windowless()) return nullptr;
    const std::string src(trim_ascii_sv(element.get_attribute("src")));
    if (src.empty()) return nullptr;

    if (starts_with_data_scheme(src)) {
        if (doc && !doc->csp().allows_url("img-src", src, doc->url())) return nullptr;
        MimeType mime;
        std::string body;
        if (!process_data_url(src, mime, body)) return nullptr;
        const uint8_t* data = reinterpret_cast<const uint8_t*>(body.data());
        // A data URI is its own bytes and its own cache key — the URI is
        // immutable, so the animation can be shared like a fetched one, and
        // a rebuild must find the same AnimatedImage: a fresh decode would
        // restart the clock on every rebuild.
        if (doc) {
            if (out_animation) {
                bool animation_cached = false;
                *out_animation = doc->find_cached_animation(src, animation_cached);
                if (!animation_cached) {
                    *out_animation = ImageDecoder::decode_animation(data, body.size(), mime.essence());
                    if (*out_animation) doc->store_cached_animation(src, *out_animation);
                }
            }
        } else if (out_animation) {
            // No document to share through: the animation is this img's own.
            *out_animation = ImageDecoder::decode_animation(data, body.size(), mime.essence());
        }
        return ImageDecoder::decode_bytes(data, body.size(), mime.essence());
    }

    ResourceRequestContext ctx;
    if (doc) {
        RequestMode mode = RequestMode::NoCors;
        bool creds = false;
        if (element.has_attribute("crossorigin")) {
            mode = RequestMode::Cors;
            std::string co(trim_ascii_sv(element.get_attribute("crossorigin")));
            for (char& c : co) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
            if (co == "use-credentials") creds = true;
        }
        ctx = DocumentStyles::request_context(*doc, mode, creds);
        // The img's own `referrerpolicy` attribute overrides the document's
        // for this one request (Phase 919).
        ctx.referrer_policy = Document::element_referrer_policy(element, *doc);
    } else {
        ctx.document_url = "about:blank";
        ctx.base_url = "about:blank";
        ctx.mode = RequestMode::NoCors;
    }

    const std::string resolved = ResourceLoader::resolve_url(ctx.base_url, src);
    if (resolved.empty()) return nullptr;
    if (doc && !doc->csp().allows_url("img-src", resolved, doc->url())) return nullptr;

    if (doc) {
        bool in_cache = false;
        auto cached = doc->find_cached_image(resolved, in_cache);
        if (in_cache) {
            if (out_animation) {
                bool animation_cached = false;
                *out_animation = doc->find_cached_animation(resolved, animation_cached);
            }
            return cached;
        }
        if (!doc->allow_external_image_fetch()) return nullptr;
    }

    ResourceResponse resp = ResourceLoader::load_for_page(src, ctx);
    std::shared_ptr<ImageData> decoded = nullptr;
    if (resp.success && !resp.body.empty()) {
        const uint8_t* body_data = reinterpret_cast<const uint8_t*>(resp.body.data());
        decoded = ImageDecoder::decode_bytes(body_data, resp.body.size(), resp.content_type);
        if (out_animation || doc) {
            // The animation of the URL's own bytes, cached beside the pixels:
            // two `<img>` of one URL share one AnimatedImage and animate in
            // phase, as one download does.
            bool animation_cached = false;
            std::shared_ptr<AnimatedImage> cached_anim =
                doc ? doc->find_cached_animation(resolved, animation_cached) : nullptr;
            if (!animation_cached) {
                cached_anim = ImageDecoder::decode_animation(body_data, resp.body.size(), resp.content_type);
                if (doc && cached_anim) doc->store_cached_animation(resolved, cached_anim);
            }
            if (out_animation) *out_animation = std::move(cached_anim);
        }
        // Whether these pixels may be read back by a script is decided here,
        // once, and carried on the element: a fetch that was not
        // CORS-same-origin taints any canvas it is drawn on (§4.12.5.1), and
        // `cross_origin` reports that the final hop, after any redirects, was
        // not the document's own origin under a CORS request.
        element.set_image_source_cross_origin(resp.cross_origin);
    }

    if (doc) {
        doc->store_cached_image(resolved, decoded);
    }
    return decoded;
}

void LayoutTree::build_boxes(
    const std::shared_ptr<Node>& node,
    const StyleResolver& resolver,
    const SharedComputedStyle& parent_style,
    ComputedStylePool& pool,
    int depth,
    std::vector<std::shared_ptr<LayoutBox>>& out,
    std::vector<std::pair<std::shared_ptr<Element>, std::shared_ptr<LayoutBox>>>& split_inline_blocks
) {
    // The flat-tree parent is for this node only: taken here, whatever it is.
    const ComputedStyle* flat_parent = std::exchange(t_flat_parent_style, nullptr);
    if (!node) return;
    if (depth >= kMaxBuildDepth) return;
    if (stack_is_exhausted()) return;
    if (node->is_comment()) return;

    if (node->is_text()) {
        auto text_node = std::static_pointer_cast<Text>(node);
        std::string raw = text_node->text();
        const bool preserve_sp = parent_style && parent_style->preserves_spaces();
        const bool preserve_nl = parent_style && parent_style->preserves_newlines();
        if (preserve_sp) {
            if (raw.empty()) return;
            SharedComputedStyle text_style = pool.inherited_only(parent_style, Display::Inline);
            out.push_back(LayoutBox::create_text(node, normalize_preserved_newlines(raw), std::move(text_style)));
            return;
        }
        if (preserve_nl && (raw.find('\n') != std::string::npos || raw.find('\r') != std::string::npos)) {
            SharedComputedStyle text_style = pool.inherited_only(parent_style, Display::Inline);
            out.push_back(LayoutBox::create_text(node, collapse_spaces_preserve_newlines(raw), std::move(text_style)));
            return;
        }
        if (is_all_whitespace(raw)) {
            // Kept under any styled parent: whether it is a space that
            // separates two inline children, or whitespace the box model
            // drops, is decided by the parent's box once its children are
            // known (drop_collapsible_whitespace). A block parent used to
            // drop it here, which lost the space between `<b>` and `<i>`.
            if (parent_style) {
                SharedComputedStyle text_style = pool.inherited_only(parent_style, Display::Inline);
                out.push_back(LayoutBox::create_text(node, " ", std::move(text_style)));
            }
            return;
        }

        SharedComputedStyle text_style = parent_style
            ? pool.inherited_only(parent_style, Display::Inline)
            : default_computed_style();
        std::string collapsed = collapse_whitespace(raw);
        out.push_back(LayoutBox::create_text(node, std::move(collapsed), std::move(text_style)));
        return;
    }

    if (node->is_element()) {
        auto element = std::static_pointer_cast<Element>(node);
        // What the last layout put in this element's generated boxes is not
        // what this one puts there; each visit forgets it (Phase 1249).
        element->clear_generated_text();
        const std::string& tag = element->tag_name();
        if (tag == "noscript" && !element->is_foreign()) {
            auto doc = element->owner_document();
            if (doc && doc->scripting_enabled()) return;
        }
        if (tag == "head" || tag == "style" || tag == "script" || tag == "meta" ||
            tag == "link" || tag == "base" || tag == "title" || tag == "template") {
            return;
        }
        if (tag == "br") {
            // Represent <br> as a newline/line-break inline box if needed, or preserve existing behavior
        }

        SharedComputedStyle style = resolve_element_style(element, resolver, parent_style, pool, flat_parent);
        if (!style) return;

        // CSS Counter handling (Phase 385): each element may reset/set/increment
        // counters. Resets push a new instance that scopes to the element and
        // its following siblings (CSS Lists 3). Increments modify the nearest
        // instance. Pushing is not popped at element exit but when leaving the
        // parent — implemented via snapshot/restore around the children loop.
        if (t_counter_ctx) {
            t_counter_ctx->apply_reset(style->counter_reset);
            t_counter_ctx->apply_set(style->counter_set);
            t_counter_ctx->apply_increment(style->counter_increment);
        }

        // CSS Display 3 §2.7 `display: contents`: the element generates no box
        // of its own and its children take part in its parent's formatting
        // context, as if the element had been replaced by them. `None` would
        // throw the children away as well, and the engine used to fall through
        // to `block` because the value was never parsed -- which is the row's
        // documented regression (a boxless body wrongly coloured the canvas).
        //
        // The children are built against the *parent's* style, not this
        // element's: with no box there is nothing for them to inherit through
        // in layout, and the element's own inherited properties have already
        // been passed down by `resolve_element_style` when it resolved them.
        if (style->is_contents()) {
            const auto& contents_children =
                element->shadow_root() ? element->shadow_root()->children() : element->children();
            auto snap = t_counter_ctx ? t_counter_ctx->snapshot() : std::unordered_map<std::string, size_t>{};
            for (const auto& ch : contents_children) {
                // Their parent in the flat tree is this element, which has no box.
                t_flat_parent_style = style.get();
                build_boxes(ch, resolver, parent_style, pool, depth + 1, out, split_inline_blocks);
            }
            if (t_counter_ctx) t_counter_ctx->restore(snap);
            return;
        }

        std::shared_ptr<LayoutBox> box;
        if (style->is_table()) {
            box = LayoutBox::create_table(element, style);
        } else if (style->is_table_row()) {
            box = LayoutBox::create_table_row(element, style);
        } else if (style->is_table_cell()) {
            box = LayoutBox::create_table_cell(element, style);
        } else if (style->is_flex()) {
            box = LayoutBox::create_flex(element, style);
        } else if (style->is_grid()) {
            box = LayoutBox::create_grid(element, style);
        } else if (style->is_block() || style->is_block_level() || style->is_inline_block() ||
                   style->is_table_caption() || style->is_table_column() ||
                   style->is_table_column_group()) {
            box = LayoutBox::create_block(element, style);
        } else {
            box = LayoutBox::create_inline(element, style);
        }

        // A `url()` background image loads at layout time (Phase 662): the
        // style carries the URLs as written, the decoded pixels land in the
        // element's Rare slot one per layer, and the painter tiles them. The
        // cost is one flag check for every element that names no image.
        if (style->has_background_image) {
            bool any_url = false;
            for (const BackgroundImageLayer& layer : style->background_layers) {
                if (!layer.url.empty()) any_url = true;
            }
            if (any_url) load_background_image_for_element(*element, *style);
        }

        // CSS Lists 3: a `list-item` generates a marker box outside its
        // principal box, its content from `list-style-type`. The box is made
        // here, as a first child of the principal box; every flow that lays
        // the principal box's children skips it (`is_marker`), and
        // `resolve_list_markers` numbers it (`decimal`), measures it and
        // places it after the layout has been placed. The marker inherits
        // what inherits from the item -- the font and the colour it is drawn
        // with -- and has the initial value of everything else, the same
        // rule a generated `::before` follows (Phase 215).
        // Display 3 §2.7: the children of a flex or grid container
        // blockify, and Chromium 158 grows no marker for a `list-item`
        // flex/grid item -- the marker belongs to a list's flow, not to an
        // item the container places on its own.
        if (style->is_list_item() && parent_style && !parent_style->is_flex() && !parent_style->is_grid()) {
            std::string marker_text;
            switch (style->list_style_type) {
                case ListStyleType::Disc:   marker_text = "\u2022 "; break;
                case ListStyleType::Circle: marker_text = "\u25E6 "; break;
                case ListStyleType::Square: marker_text = "\u25AA "; break;
                case ListStyleType::Decimal: marker_text = "0. "; break;
                default: break;  // `none`, and keywords whose marker is not drawn here
            }
            if (!marker_text.empty()) {
                ComputedStyle marker_style = *pool.inherited_only(style, Display::Inline);
                marker_style.list_style_type = style->list_style_type;
                auto marker = LayoutBox::create_text(
                    nullptr, std::move(marker_text), pool.intern(std::move(marker_style)));
                marker->is_marker = true;
                box->append_child(std::move(marker));
            }
        }

        // Synthesize visual content for void/form controls (<input>, <select>, dirty <textarea>).
        // Checkbox/radio ASCII is the terminal fallback for native appearance;
        // appearance:none removes it without removing the control's box.
        if (!element->is_foreign() && tag == "input") {
            const std::string itype = forms::input_type(*element);
            SharedComputedStyle ctrl_style = pool.inherited_only(style, Display::Inline);
            std::string label;
            if (itype == "checkbox") {
                if (style->appearance != Appearance::None) label = forms::checked(*element) ? "[x]" : "[ ]";
            } else if (itype == "radio") {
                if (style->appearance != Appearance::None) label = forms::checked(*element) ? "(*)" : "( )";
            } else if (itype == "submit" || itype == "reset" || itype == "button") {
                label = forms::value(*element);
                if (label.empty()) {
                    label = (itype == "reset") ? "Reset" : (itype == "submit" ? "Submit" : "");
                }
            } else {
                std::string cur = forms::value(*element);
                if (!cur.empty()) {
                    if (itype == "password") {
                        label.assign(cur.size(), '*');
                    } else {
                        label = collapse_whitespace(cur);
                    }
                } else if (element->has_attribute("placeholder")) {
                    label = collapse_whitespace(element->get_attribute("placeholder"));
                    ComputedStyle ph_style = *ctrl_style;
                    ph_style.color = Color(100, 116, 139, 255);
                    ctrl_style = pool.intern(std::move(ph_style));
                }
            }
            if (!label.empty()) {
                box->append_child(LayoutBox::create_text(nullptr, std::move(label), std::move(ctrl_style)));
            }
        } else if (!element->is_foreign() && tag == "select") {
            auto sel_opts = forms::selected_options(*element);
            if (!sel_opts.empty() && sel_opts.front()) {
                SharedComputedStyle ctrl_style = pool.inherited_only(style, Display::Inline);
                std::string label = collapse_whitespace(forms::option_label(*sel_opts.front()));
                if (!label.empty()) {
                    box->append_child(LayoutBox::create_text(nullptr, std::move(label), std::move(ctrl_style)));
                }
            }
        } else if (!element->is_foreign() && tag == "textarea") {
            std::string cur = forms::value(*element);
            if (!cur.empty() || element->has_attribute("placeholder")) {
                SharedComputedStyle ctrl_style = pool.inherited_only(style, Display::Inline);
                std::string label = !cur.empty()
                                        ? collapse_whitespace(cur)
                                        : collapse_whitespace(element->get_attribute("placeholder"));
                if (cur.empty()) {
                    ComputedStyle ph_style = *ctrl_style;
                    ph_style.color = Color(100, 116, 139, 255);
                    ctrl_style = pool.intern(std::move(ph_style));
                }
                if (!label.empty()) {
                    box->append_child(LayoutBox::create_text(nullptr, std::move(label), std::move(ctrl_style)));
                }
            }
        } else if (tag != "svg" && (element->is_foreign() || tag != "iframe")) {
            // CSS Generated Content 3 `::before` and `::after` (Phase 215): an
            // element with a `content` on one of them generates a box, in the
            // DOM order the pseudo-elements take -- the before box first, then
            // the children, then the after box.
            //
            // Every object in it is made for this layout and dies with the
            // tree, so nothing is inserted into the document: `textContent`,
            // the children list and every live collection stay exactly as the
            // page made them, which is what CSSOM says a pseudo-element is.
            //
            // An inline box is a run of text in its element's inline
            // formatting context, a TextBox with no node of its own, as it
            // always was. A box whose computed `display` is anything else is a
            // box of its own (Phase 990): block-level in its element's flow
            // (CSS 2.1 §9.2.1), or an atomic inline for `inline-block`
            // (§9.2.2.1), with its text as a run inside it. That is what makes
            // a block-level `::before` a line of its element's height, and an
            // `inline-block` one no taller than its own box.
            auto generated_box = [&](int which) -> std::shared_ptr<LayoutBox> {
                // CSS Pseudo-Elements 4 §2: a generated box inherits from its
                // element what inherits, and has the initial value of every
                // other property. It is not a copy of the element's own box:
                // the element's padding, border, margin, size, position and
                // background are the element's, not its. (`inherit` still
                // takes the element's value.) The three properties
                // `inherited_only` does not carry are set here.
                ComputedStyle inherited = *pool.inherited_only(style, Display::Inline);
                inherited.dark_color_scheme = style->dark_color_scheme;
                inherited.empty_cells = style->empty_cells;
                inherited.caption_side = style->caption_side;
                const ComputedStyle pseudo =
                    resolver.resolve_pseudo_element(element, which, inherited, style.get());
                if (pseudo.content_raw.empty() && pseudo.content.empty()) return nullptr;
                if (pseudo.is_none() || pseudo.is_contents()) return nullptr;
                std::string final_content;
                if (!pseudo.content_raw.empty()) {
                    // `plain` says the list held nothing but the text
                    // components; it is kept with the text below, for the
                    // reader of the box's used size (Phase 1249).
                    bool plain = true;
                    if (t_counter_ctx)
                        final_content = resolver.evaluate_content(pseudo.content_raw, element.get(), pseudo.custom_properties, nullptr, &plain, t_counter_ctx->scope_list());
                    else
                        final_content = resolver.evaluate_content(pseudo.content_raw, element.get(), pseudo.custom_properties, nullptr, &plain);
                    // Kept even when empty (Phase 1655): a list that
                    // evaluates to nothing — `no-open-quote` alone, a
                    // `counters()`/`counter()` whose style is `none` —
                    // still has a box whose used size the reader must
                    // answer (0px in Chromium 158, not `auto`), and the
                    // kept empty text with `plain` is what tells it apart
                    // from a list it cannot read (`plain` false).
                    element->set_generated_text(which == 1 ? 0 : 1, final_content, plain);
                } else {
                    final_content = pseudo.content;
                }
                const bool has_text = !final_content.empty();
                // A generated box's own `url()` background images (Phase 1106):
                // decoded here, as the element's are above, and carried by the
                // box's style, since a generated box has no node for the
                // painter to read its element's images through. A style that
                // names no `url()` is the pool's shared one, as before.
                auto own_style = [&](ComputedStyle box_style) -> SharedComputedStyle {
                    bool any_url = false;
                    for (const BackgroundImageLayer& layer : box_style.background_layers) {
                        if (!layer.url.empty()) any_url = true;
                    }
                    if (!box_style.has_background_image || !any_url) return pool.intern(std::move(box_style));
                    return pool.intern_generated(std::move(box_style),
                                                 decode_background_images(*element, box_style, true));
                };
                if (pseudo.is_inline()) {
                    if (!content_generates_box(pseudo.content_raw, has_text)) return nullptr;
                    const bool flex_or_grid_host = box->box_type == BoxType::FlexNode ||
                                                   box->box_type == BoxType::GridNode;
                    if (!has_text && flex_or_grid_host) {
                        // In a flex or grid container the inline box is
                        // blockified (CSS Display 3 §2.7), so it is still an
                        // item when its content is empty. Chromium 158 gives
                        // a grid host with `content: ""; display: inline;
                        // height: 10px` a 10px item before its other items.
                        ComputedStyle item_style = pseudo;
                        item_style.display = Display::Block;
                        return LayoutBox::create_block(nullptr, own_style(std::move(item_style)));
                    }
                    // The run's text is a text node of an element, so keep
                    // preserved spaces and newlines according to its
                    // white-space value (finding 1217).
                    std::string text;
                    if (pseudo.preserves_spaces()) {
                        text = normalize_preserved_newlines(final_content);
                    } else if (pseudo.preserves_newlines() &&
                               (final_content.find('\n') != std::string::npos ||
                                final_content.find('\r') != std::string::npos)) {
                        text = collapse_spaces_preserve_newlines(final_content);
                    } else {
                        text = collapse_whitespace(final_content);
                    }
                    SharedComputedStyle run_style = own_style(pseudo);
                    if (flex_or_grid_host) {
                        return LayoutBox::create_text(nullptr, std::move(text),
                                                      std::move(run_style));
                    }
                    // Elsewhere this is an inline box in the host's IFC, not
                    // a bare text node: keeping the box lets collect_items
                    // account for its margins, padding and border, including
                    // on an empty generated inline box.
                    auto run = LayoutBox::create_inline(nullptr, run_style);
                    if (has_text) {
                        SharedComputedStyle text_style = pool.inherited_only(run_style, Display::Inline);
                        // Keep the generated inline's image layers on its text
                        // fragments as before; the other non-inherited box
                        // decorations belong to the InlineNode wrapper.
                        if (std::get_deleter<GeneratedBackgroundDeleter>(run_style)) {
                            ComputedStyle image_style = *text_style;
                            image_style.background_layers = run_style->background_layers;
                            image_style.has_background_image = run_style->has_background_image;
                            image_style.background_repeat = run_style->background_repeat;
                            image_style.background_clip_layers = run_style->background_clip_layers;
                            image_style.background_image_layers = run_style->background_image_layers;
                            image_style.background_origin_layers = run_style->background_origin_layers;
                            image_style.background_position_x_layers = run_style->background_position_x_layers;
                            image_style.background_position_y_layers = run_style->background_position_y_layers;
                            image_style.background_size_layers = run_style->background_size_layers;
                            image_style.background_repeat_layers = run_style->background_repeat_layers;
                            image_style.background_repeat_axes_layers = run_style->background_repeat_axes_layers;
                            image_style.background_attachment_layers = run_style->background_attachment_layers;
                            // The image painter suppresses a generated box's
                            // picture when that box declares a transform.
                            image_style.has_transform = run_style->has_transform;
                            image_style.transform_str = run_style->transform_str;
                            text_style = pool.intern_generated(
                                std::move(image_style), generated_background_images(run_style));
                        }
                        run->append_child(LayoutBox::create_text(
                            nullptr, std::move(text), std::move(text_style)));
                    }
                    return run;
                }
                if (!content_generates_box(pseudo.content_raw, has_text)) return nullptr;
                SharedComputedStyle box_style = own_style(pseudo);
                std::shared_ptr<LayoutBox> own;
                if (pseudo.is_table()) own = LayoutBox::create_table(nullptr, box_style);
                else if (pseudo.is_table_row()) own = LayoutBox::create_table_row(nullptr, box_style);
                else if (pseudo.is_table_cell()) own = LayoutBox::create_table_cell(nullptr, box_style);
                else if (pseudo.is_flex()) own = LayoutBox::create_flex(nullptr, box_style);
                else if (pseudo.is_grid()) own = LayoutBox::create_grid(nullptr, box_style);
                else own = LayoutBox::create_block(nullptr, box_style);
                if (has_text) {
                    // The text is a text node of the box, by the rules a text
                    // node of an element follows.
                    SharedComputedStyle text_style = pool.inherited_only(box_style, Display::Inline);
                    std::string text;
                    if (pseudo.preserves_spaces()) {
                        text = normalize_preserved_newlines(final_content);
                    } else if (pseudo.preserves_newlines() &&
                               (final_content.find('\n') != std::string::npos ||
                                final_content.find('\r') != std::string::npos)) {
                        text = collapse_spaces_preserve_newlines(final_content);
                    } else {
                        text = collapse_whitespace(final_content);
                    }
                    own->append_child(LayoutBox::create_text(nullptr, std::move(text), std::move(text_style)));
                }
                drop_collapsible_whitespace(own);
                normalize_table_children(own, pool);
                normalize_flex_children(own, pool);
                normalize_grid_children(own, pool);
                return own;
            };
            if (auto before = generated_box(1)) box->append_child(std::move(before));
            const auto& children_to_process =
                element->shadow_root() ? element->shadow_root()->children() : element->children();
            std::vector<std::shared_ptr<LayoutBox>> child_boxes;
            auto snap = t_counter_ctx ? t_counter_ctx->snapshot() : std::unordered_map<std::string, size_t>{};
            // With an explicit summary, a closed disclosure lays out only
            // its first summary child. The DOM and its listeners stay intact.
            const Node* closed_summary = nullptr;
            if (!element->is_foreign() && tag == "details" && !element->has_attribute("open")) {
                for (const auto& ch : children_to_process) {
                    if (ch->is_element() && !ch->as_element()->is_foreign() && ch->as_element()->tag_name() == "summary") {
                        closed_summary = ch.get();
                        break;
                    }
                }
            }
            for (const auto& ch : children_to_process) {
                if (closed_summary && ch.get() != closed_summary) continue;
                child_boxes.clear();
                if (ch->is_element() && ch->as_element()->tag_name() == "slot") {
                    auto slot_el = std::static_pointer_cast<Element>(ch);
                    auto assigned = ShadowRoot::assigned_nodes(slot_el);
                    if (!assigned.empty()) {
                        for (const auto& a : assigned) {
                            build_boxes(a, resolver, style, pool, depth + 1, child_boxes, split_inline_blocks);
                        }
                    } else {
                        // The fallback's parent in the flat tree is the slot.
                        const ComputedStyle slot_style = resolver.resolve_style(slot_el, style.get());
                        for (const auto& slot_ch : slot_el->children()) {
                            t_flat_parent_style = &slot_style;
                            build_boxes(slot_ch, resolver, style, pool, depth + 1, child_boxes, split_inline_blocks);
                        }
                    }
                } else {
                    build_boxes(ch, resolver, style, pool, depth + 1, child_boxes, split_inline_blocks);
                }
                for (auto& cb : child_boxes) {
                    if (cb) box->append_child(cb);
                }
            }
            if (t_counter_ctx) t_counter_ctx->restore(snap);
            if (auto after = generated_box(2)) box->append_child(std::move(after));

            // `::first-letter` (CSS Pseudo-Elements 4 §1): the first typographic
            // letter unit of the element's first formatted line is wrapped in its
            // own inline box, styled by the `::first-letter` pseudo-element. The
            // box is structured exactly like a real `<span>` (an InlineNode with a
            // text run), so the real inline-element picture path paints its
            // `url()` background over the fragment band -- which is what makes
            // `css-backgrounds/background-image-first-letter.html` match its
            // `::first-letter`-styled reference. Only the background-image
            // regression is in scope here: the box is built only when the
            // pseudo-element resolves to a `url()` picture, so first-letter
            // styling that is not a background leaves layout untouched, and the
            // wide family of non-background first-letter tests is unaffected.
            auto build_first_letter = [&]() {
                if (box->box_type != BoxType::BlockNode) return;
                // The first letter comes from the element's own inline content,
                // not from a `::before`/`::after`. Walk the block's children for
                // the first text node that carries a letter, but bail the moment
                // the content has already started inside a real inline element or
                // an anonymous block -- those carry their own first-letter, which
                // this engine does not model, so labelling a letter there would
                // be wrong. Generated (node-less) text nodes are skipped, so a
                // A `::before` whose content is text contributes the
                // `::first-letter` (CSS Pseudo-Elements 4 section 2.1): the
                // generated `::before` text node is node-less, so it is the
                // first content and is taken here. A `::after` is last and is
                // never the first letter. We still bail the moment the content
                // has already started inside a real inline element or an
                // anonymous block -- those carry their own first-letter, which
                // this engine does not model, so labelling a letter there would
                // be wrong.
                std::shared_ptr<LayoutBox> letter_text;
                for (auto& ch : box->children) {
                    if (ch->box_type == BoxType::TextNode) {
                        bool only_ws = true;
                        for (char c : ch->text)
                            if (!std::isspace(static_cast<unsigned char>(c))) { only_ws = false; break; }
                        if (!only_ws) { letter_text = ch; break; }
                    } else if (ch->box_type == BoxType::InlineNode ||
                               ch->box_type == BoxType::AnonymousBlock) {
                        return;
                    }
                }
                if (!letter_text) return;
                std::string& t = letter_text->text;
                std::size_t start = 0;
                while (start < t.size() && std::isspace(static_cast<unsigned char>(t[start]))) ++start;
                if (start >= t.size()) return;
                unsigned char lead = static_cast<unsigned char>(t[start]);
                std::size_t cp_len = 1;
                if (lead >= 0xF0) cp_len = 4;
                else if (lead >= 0xE0) cp_len = 3;
                else if (lead >= 0xC0) cp_len = 2;
                if (start + cp_len > t.size()) cp_len = 1;
                std::string letter = t.substr(start, cp_len);
                std::string rest = t.substr(0, start) + t.substr(start + cp_len);
                // The first-letter pseudo-element inherits from the element and
                // starts as an inline box, as `::before`/`::after` do.
                ComputedStyle inherited = *pool.inherited_only(style, Display::Inline);
                inherited.dark_color_scheme = style->dark_color_scheme;
                inherited.empty_cells = style->empty_cells;
                inherited.caption_side = style->caption_side;
                ComputedStyle pseudo =
                    resolver.resolve_pseudo_element(element, 4, inherited, style.get());
                // The `fl_box` path only paints a `url()` picture over the
                // first-letter's band (see the note at the top of this lambda):
                // a gradient or other non-`url()` background-image is out of
                // scope and must not build a box here, so gate on a resolved
                // `url()`, not on the mere presence of a background-image.
                bool any_url = false;
                for (const auto& layer : pseudo.background_layers)
                    if (!layer.url.empty()) any_url = true;
                if (!any_url) return;
                auto images = decode_background_images(*element, pseudo, /*generated_box=*/true);
                SharedComputedStyle fl_style =
                    pool.intern_generated(std::move(pseudo), std::move(images));
                auto fl_box = LayoutBox::create_inline(nullptr, fl_style);
                SharedComputedStyle letter_run_style = pool.inherited_only(fl_style, Display::Inline);
                fl_box->append_child(LayoutBox::create_text(nullptr, std::move(letter), std::move(letter_run_style)));
                letter_text->text = std::move(rest);
                auto& ch = box->children;
                auto it = std::find(ch.begin(), ch.end(), letter_text);
                if (it != ch.end()) ch.insert(it, fl_box);
            };
            build_first_letter();
        }

        drop_collapsible_whitespace(box);
        normalize_table_children(box, pool);
        normalize_block_children(box, box->style, pool);
        normalize_flex_children(box, pool);
        normalize_grid_children(box, pool);

        if (tag == "img" || tag == "canvas" || tag == "svg" || (!element->is_foreign() && tag == "iframe")) {
            populate_special_element_box(element, box, pool, resolver);
        }

        if (box->box_type == BoxType::InlineNode) {
            split_inline_box_around_blocks(element, box, out, split_inline_blocks);
        } else {
            out.push_back(box);
        }
        return;
    }

    if (node->is_document()) {
        auto doc = std::static_pointer_cast<Document>(node);
        auto body = doc->body();
        if (body) {
            build_boxes(body, resolver, nullptr, pool, depth + 1, out, split_inline_blocks);
            return;
        }
        auto doc_el = doc->document_element();
        if (doc_el) {
            build_boxes(doc_el, resolver, nullptr, pool, depth + 1, out, split_inline_blocks);
            return;
        }
    }
}

std::shared_ptr<LayoutBox> LayoutTree::build_box(
    const std::shared_ptr<Node>& node,
    const StyleResolver& resolver,
    const SharedComputedStyle& parent_style,
    ComputedStylePool& pool,
    int depth
) {
    std::vector<std::shared_ptr<LayoutBox>> boxes;
    std::vector<std::pair<std::shared_ptr<Element>, std::shared_ptr<LayoutBox>>> split_inline_blocks;
    CounterContext counter_ctx;
    CounterContext* prev = t_counter_ctx;
    if (!prev) t_counter_ctx = &counter_ctx;
    BuildRequestContextGuard build_request_context;
    build_boxes(node, resolver, parent_style, pool, depth, boxes, split_inline_blocks);
    if (!prev) t_counter_ctx = nullptr;
    if (boxes.empty()) return nullptr;
    if (boxes.size() == 1) return boxes.front();

    SharedComputedStyle wrapper_style = pool.inherited_only(parent_style, Display::Block);
    auto wrapper = LayoutBox::create_anonymous(wrapper_style);
    for (auto& b : boxes) {
        wrapper->append_child(b);
    }
    normalize_block_children(wrapper, wrapper_style, pool);
    return wrapper;
}

std::shared_ptr<LayoutBox> LayoutTree::build(
    const std::shared_ptr<Node>& root_node,
    const StyleResolver& resolver,
    float viewport_width,
    float viewport_height
) {
    LayoutBox::clear_collapsed_bands();
    if (root_node) {
        if (root_node->is_element()) {
            static_cast<Element&>(*root_node).clear_layout_box();
        }
        for_each_descendant(*root_node, [](const Node& n) {
            if (n.is_element()) {
                const_cast<Element&>(static_cast<const Element&>(n)).clear_layout_box();
            }
            return true;
        });
    }

    // Only a whole HTML document owns a canvas. In particular, building a
    // layout for an arbitrary <body> or <div> subtree must not turn that
    // subtree's background into a viewport-wide paint.
    std::shared_ptr<Document> document;
    std::shared_ptr<Element> html;
    std::optional<ComputedStyle> html_style;
    if (root_node && root_node->is_document()) {
        document = std::static_pointer_cast<Document>(root_node);
    }
    Document::LayoutUpdateGuard layout_update_guard(document.get());
    if (document) {
        // The document's viewport is what this layout was built against
        // (Phase 832): background-attachment: fixed positions against it, and
        // the display list reads it from the document. The shell has usually
        // set the same values already; setting them here makes the subtree
        // and suite paths carry them too.
        document->set_viewport_size(viewport_width, viewport_height);
        auto element = document->document_element();
        if (element && !element->is_foreign() && element->tag_name() == "html") {
            html = element;
            html_style = resolver.resolve_style(html, nullptr);
        }
    }

    ComputedStylePool pool;
    std::vector<std::shared_ptr<LayoutBox>> root_boxes;
    std::vector<std::pair<std::shared_ptr<Element>, std::shared_ptr<LayoutBox>>> split_inline_blocks;
    // CSS counters (Phase 379): fresh scope per layout.
    CounterContext counter_ctx;
    t_counter_ctx = &counter_ctx;
    // The document's request context, for the generated boxes of this build.
    BuildRequestContextGuard build_request_context;
    // The tree normally starts at body, but a display:none HTML ancestor hides
    // that whole tree, including both candidates for canvas propagation.
    if (!html_style || !html_style->is_none()) {
        build_boxes(root_node, resolver, nullptr, pool, 0, root_boxes, split_inline_blocks);
    }
    t_counter_ctx = nullptr;

    std::shared_ptr<LayoutBox> root_box;
    if (root_boxes.size() == 1 && is_block_level_box(*root_boxes.front())) {
        root_box = root_boxes.front();
    } else if (!root_boxes.empty()) {
        SharedComputedStyle root_style = pool.inherited_only(default_computed_style(), Display::Block);
        root_box = LayoutBox::create_anonymous(root_style);
        for (auto& b : root_boxes) {
            root_box->append_child(b);
        }
        normalize_block_children(root_box, root_style, pool);
    } else {
        SharedComputedStyle root_style = pool.inherited_only(default_computed_style(), Display::Block);
        root_box = LayoutBox::create_block(nullptr, std::move(root_style));
    }

    // Full <html> root layout box (Phase 423): the document element now owns
    // a real box when its style is not none/contents, so html margins,
    // borders and padding are layout geometry rather than a viewport offset.
    // The html box becomes the layout root and the body subtree is its child;
    // its own margin blocks collapse with the body (addition not max) so
    // html(30)+body(8)=38 matches Chromium. See LayoutBox::blocks_collapse
    // html special case.
    std::shared_ptr<LayoutBox> html_root_box;
    if (document && html && html_style && !html_style->is_none() && !html_style->is_contents()) {
        html_root_box = LayoutBox::create_block(html, pool.intern(*html_style));
        if (root_box) html_root_box->append_child(root_box);
        normalize_block_children(html_root_box, html_root_box->style, pool);
        root_box = html_root_box;
    }

    // Even an uncolored HTML document owns a transparent canvas: embedded
    // documents preserve its alpha, while a top-level terminal needs to know
    // that it should show the browser's white backdrop rather than its default
    // dark grid. Subtree and non-HTML layout roots do not own one.
    root_box->has_document_canvas = html_style.has_value();

    // CSS Backgrounds 3 §2.11.2: the HTML root supplies the canvas unless its
    // background-color is transparent AND its background-image is none, in
    // which case the first HTML body child supplies it. The used background on
    // the source box is then transparent; keep the computed style intact and
    // mark its boxes instead. Root opacity applies to the entire document
    // paint including the canvas (CSS Color 4 §3.2).
    std::shared_ptr<Element> canvas_source;
    if (html_style && !html_style->is_none()) {
        root_box->root_opacity = html_style->opacity;
        const bool html_has_bg = !html_style->background_color.is_transparent() ||
                                 html_style->has_background_image;
        if (html_has_bg) {
            root_box->canvas_background = html_style->background_color;
            // The whole layer stack goes to the canvas (CSS Backgrounds 3
            // §2.14.2); the painter walks it bottom to top.
            root_box->canvas_layers =
                std::make_shared<const std::vector<BackgroundImageLayer>>(html_style->background_layers);
            canvas_source = html;
        } else if (auto body = document->body();
                   body && !body->is_foreign() && body->parent() == html) {
            const ComputedStyle body_style = resolver.resolve_style(body, &*html_style);
            // CSS Display 3 §2.7: an element with `display: contents` generates
            // no box, and CSS Backgrounds 3 propagates the canvas color from the
            // *body element's* background only when it is a box that paints it.
            // Chromium leaves the canvas white for a boxless body; before this
            // check the resolver had no `contents` value at all, so the body
            // stayed `block` and red leaked onto the canvas (finding 194).
            const bool body_has_bg = !body_style.background_color.is_transparent() ||
                                     body_style.has_background_image;
            // CSS Backgrounds 3 §2.14.2: the body's background reaches the
            // canvas only while neither element is contained. Chromium 158
            // was asked with `contain` set to each of `layout`, `paint`,
            // `size`, `style`, `strict` and `content` on the root and on the
            // body: every one of the twelve leaves the canvas white and paints
            // the body's green in the body's own box, while `contain: none` on
            // either (the initial value) propagates as before. `contain: paint`
            // is the case the two WPT pairs name (`background-color-body-
            // propagation-008` and `-009`); the other keywords are the same
            // rule, and `containment` is the parsed flags, so `none` is zero.
            const bool contained = html_style->containment != 0 || body_style.containment != 0;
            if (!body_style.is_none() && !body_style.is_contents() && body_has_bg && !contained) {
                root_box->canvas_background = body_style.background_color;
                root_box->canvas_layers =
                    std::make_shared<const std::vector<BackgroundImageLayer>>(body_style.background_layers);
                canvas_source = body;
            }
        }
    }
    if (canvas_source) {
        // Usually the body is the root box. An inline body can be split into
        // multiple boxes around blocks; mark each before layout constructs its
        // line fragments so the inline painter can preserve child backgrounds.
        std::vector<LayoutBox*> boxes{root_box.get()};
        while (!boxes.empty()) {
            LayoutBox* box = boxes.back();
            boxes.pop_back();
            if (box->node == canvas_source) box->background_propagated = true;
            for (auto& child : box->children) boxes.push_back(child.get());
        }
    }

    bool document_body_root = false;
    if (document) {
        if (auto body = document->body(); body && root_box->node == body) document_body_root = true;
    }
    // Phase 423: when the html root box exists it is the document root and
    // document_body_root is false (root_box node is html, not body). Html
    // still needs viewport-root placement for its own margins, and the body
    // fallback keeps the legacy root_margin offset for non-html documents.
    const bool has_html_root = html_root_box != nullptr;
    root_box->dimensions.content.x = 0.0f;
    root_box->dimensions.content.y = 0.0f;
    if (document_body_root) {
        prepare_document_body(*root_box);
    } else if (has_html_root) {
        prepare_document_body(*root_box);
    }
    root_box->layout(viewport_width, viewport_height);
    if (document_body_root) {
        // The root's own used margin, for the offset place_document_body adds.
        // Only a root that states one contributes; percentages resolve against
        // the viewport, which is the root's containing block.
        EdgeSizes root_margin{0.0f};
        bool has_root_margin = false;
        if (root_node && root_node->is_document()) {
            auto doc = std::static_pointer_cast<Document>(root_node);
            if (auto html = doc->document_element()) {
                if (html->tag_name() == "html") {
                    const ComputedStyle root_style = resolver.resolve_style(html, nullptr);
                    root_margin.top = root_style.margin_percent.top != kNoPercent
                                          ? root_style.margin_percent.top * viewport_width / 100.0f
                                          : root_style.margin.top;
                    root_margin.left = root_style.margin_percent.left != kNoPercent
                                           ? root_style.margin_percent.left * viewport_width / 100.0f
                                           : root_style.margin.left;
                    has_root_margin = root_margin.top != 0.0f || root_margin.left != 0.0f;
                }
            }
        }
        place_document_body(*root_box, viewport_width, viewport_height,
                            has_root_margin ? &root_margin : nullptr);
    } else if (has_html_root) {
        place_document_body(*root_box, viewport_width, viewport_height, nullptr);
    }
    LayoutBox::resolve_out_of_flow_positions(root_box, viewport_width, viewport_height);
    LayoutBox::resolve_list_markers(root_box);

    // Non-recursive box-to-DOM geometry synchronization.
    // An inline box's fragments grow to their border box one edge at a time
    // (finding 1191): the left padding and border belong to the box's FIRST
    // fragment alone and the right ones to its LAST, so a padded inline broken
    // over two lines is the union [first line's end .. second line's start]
    // with the padding on one side each -- not every fragment wearing the
    // full left AND right edge, which pushed the rectangle a padding's width
    // left of its line and grew it by both edges twice. The horizontal growth
    // is therefore deferred: the entries below are gathered in walk order,
    // then the first and last of each element's list take the edges.
    struct PendingEdgeRect {
        Rect rect;
        float grow_left{0.0f};
        float grow_right{0.0f};
    };
    std::vector<LayoutBox*> rendered_iframe_boxes;
    std::vector<LayoutBox*> stack{root_box.get()};
    while (!stack.empty()) {
        LayoutBox* box = stack.back();
        stack.pop_back();
        if (!box) continue;

        if (box->is_iframe_node()) rendered_iframe_boxes.push_back(box);

        if (box->box_type != BoxType::InlineNode && box->node && box->node->is_element()) {
            Element* el = box->node->as_element();
            BoxDimensions geometry = box->dimensions;
            // On a collapsed-table perimeter the painter stores a whole
            // border so it can paint both halves, but a cell's CSSOM border
            // box reaches only to the grid line. Use its half-edge geometry
            // for DOM measurements; leave the painter's dimensions alone.
            if (box->box_type == BoxType::TableCellNode && box->border_override && box->border_scale == 0.5f) {
                const auto& b = *box->border_override;
                geometry.border = EdgeSizes(b.top * 0.5f, b.right * 0.5f,
                                            b.bottom * 0.5f, b.left * 0.5f);
            }
            if (!el->has_layout_box()) {
                el->set_layout_box(geometry.border_box(), geometry.border, geometry.padding);
            } else {
                el->union_layout_box(geometry.border_box());
            }
            // Whether this box clips its content, which is what stops
            // `scrollWidth`/`scrollHeight` at it: what overflows a scroll
            // container is reachable by scrolling it, not by scrolling an
            // ancestor (Phase 1295).
            el->set_layout_clips(box->style && box->style->overflow != Overflow::Visible);
            // And where the box stands, which decides whose scrollable overflow
            // an out-of-flow descendant is part of (Phase 1295).
            el->set_layout_position(box->style
                                        ? static_cast<uint8_t>(box->style->position)
                                        : static_cast<uint8_t>(Position::Static));
            // A sticky box's used insets, for the shift it takes up as its
            // scrollport scrolls (CSS Position 3 §3.4). Solved here because the
            // box's own size is what a percentage inset is a share of.
            if (box->style && box->style->position == Position::Sticky) {
                uint8_t mask = 0;
                if (box->style->has_top) mask |= 1;
                if (box->style->has_right) mask |= 2;
                if (box->style->has_bottom) mask |= 4;
                if (box->style->has_left) mask |= 8;
                el->set_sticky(box->style->used_insets(box->dimensions.content.width, box->dimensions.content.height),
                               mask);
            } else if (el->sticky_insets() != 0) {
                el->set_sticky(EdgeSizes(), 0);
            }
            // A MouseEvent's layerX is measured from its target's layer, which
            // is this box when it is positioned or transformed (Phase 1074).
            const bool transformed = box->style && box->style->has_transform;
            const bool is_layer = box->style && (box->style->is_positioned() || transformed);
            const TransformMatrix2D layer_matrix = transformed ? box_transform_matrix(*box) : TransformMatrix2D();
            el->set_layout_layer(is_layer, transformed ? layer_matrix.e : 0.0f,
                                 transformed ? layer_matrix.f : 0.0f);
        }

        // Synchronize inline elements (`<span>`, `<a>`, `<b>`, ...) and inline images from IFC fragments.
        if (!box->line_boxes.empty()) {
            std::map<Element*, std::vector<PendingEdgeRect>> pending_edges;
            for (const auto& line : box->line_boxes) {
                for (const auto& frag : line.fragments) {
                    // Text spaces have no border box, but positive edge
                    // spacers from an empty generated inline can be its only
                    // fragments. Keep those in the geometry walk so the real
                    // inline owner unions the generated margin run.
                    const bool generated_inline_edge = frag.is_space && frag.box &&
                        frag.box->box_type == BoxType::InlineNode && !frag.box->node &&
                        frag.rect.width > 0.0f;
                    if (!frag.box || (frag.is_space && !generated_inline_edge)) continue;
                    if (frag.box->box_type == BoxType::ImageNode && frag.box->node && frag.box->node->is_element()) {
                        // An image's fragment is its margin box (the line
                        // advanced over it), and `getBoundingClientRect` is
                        // the union of border boxes (CSSOM View §6): the
                        // element's rectangle is the fragment pushed in by
                        // the margin, which is where its border box stands.
                        const auto& m = frag.box->dimensions.margin;
                        Rect border_rect(frag.rect.x + m.left, frag.rect.y + m.top,
                                         std::max(0.0f, frag.rect.width - m.left - m.right),
                                         std::max(0.0f, frag.rect.height - m.top - m.bottom));
                        frag.box->node->as_element()->set_layout_box(border_rect, frag.box->dimensions.border, frag.box->dimensions.padding);
                    }
                    std::shared_ptr<LayoutBox> cur = frag.box;
                    int hops = 0;
                    // How far the inline boxes already passed on the way up,
                    // which are this one's descendants, moved the fragment:
                    // a box is painted at the place the line gave it plus its
                    // own relative offset and the offsets of the boxes around
                    // it, and the fragment carries the sum of all of them
                    // (finding 1175).
                    float descendant_shift_x = 0.0f;
                    float descendant_shift_y = 0.0f;
                    while (cur && cur.get() != box && hops < 256) {
                        if (cur->box_type == BoxType::InlineNode) {
                            if (cur->node && cur->node->is_element()) {
                                // The fragment is the inline box's *content*,
                                // and its padding and border stand outside
                                // it: CSSOM View §6 makes
                                // `getBoundingClientRect` the union of border
                                // boxes, so the edges are part of it.
                                // `collect_items` pushes a spacer either side
                                // holding the padding and border, but only
                                // when the box paints a background or a
                                // border -- otherwise it is a bare gap kept
                                // out of the geometry. Mirror that condition
                                // here: grow the fragment by the edges the
                                // spacer did not already cover, on each line
                                // the box has a fragment on, rather than
                                // counting a painted spacer twice.
                                const ComputedStyle& is = *cur->style;
                                // The used border (a width under a style that draws nothing is no edge).
                                const EdgeSizes is_bdr = used_border(is.border_width, is.border_style);
                                const bool spacer_painted =
                                    (is.is_visible() && !is.background_color.is_transparent()) ||
                                    (is.is_visible() && (is_bdr.left > 0.0f ||
                                                         is_bdr.top > 0.0f ||
                                                         is_bdr.right > 0.0f ||
                                                         is_bdr.bottom > 0.0f));
                                Rect border_rect = frag.rect;
                                border_rect.x -= descendant_shift_x;
                                border_rect.y -= descendant_shift_y;
                                if (generated_inline_edge && frag.rect.height < line.rect.height) {
                                    // Zero-height margin spacers are vertically
                                    // aligned like spaces in the line, but they
                                    // only extend the owning inline's horizontal
                                    // rectangle. Remove that item alignment
                                    // before deriving the owner's content box,
                                    // or its vertical union can grow by half a
                                    // line (Chromium's owner rect stays tied to
                                    // the text fragment).
                                    const VerticalAlign va = frag.style
                                        ? frag.style->vertical_align : VerticalAlign::Baseline;
                                    switch (va) {
                                        case VerticalAlign::Top:
                                        case VerticalAlign::TextTop:
                                            break;
                                        case VerticalAlign::Bottom:
                                        case VerticalAlign::TextBottom:
                                            border_rect.y -= line.rect.height - frag.rect.height;
                                            break;
                                        default:
                                            border_rect.y -= (line.rect.height - frag.rect.height) * 0.5f;
                                            break;
                                    }
                                }
                                // The fragment stands in the line box, which
                                // is as tall as the line; the inline box's own
                                // rectangle is its content area, the face's
                                // ascent and descent, and is not the line's
                                // (finding 1212).
                                const float content = inline_content_height(is);
                                // CSS 2.1 §10.8.1: half of the leading stands
                                // above the content area, half below it. The
                                // leading belongs to this inline box's own
                                // line-height, not to a taller line made by a
                                // different font beside it; when this box grows
                                // the line, the two heights are the same.
                                // Chromium 158 puts a span in a 30px line at
                                // y=5 within the line, `line-height: 8px` at
                                // y=-6, and `line-height: 12px` at y=-4
                                // (finding 1253), and floors the edge.
                                border_rect.y = std::floor(
                                    border_rect.y + (is.effective_line_height() - content) / 2.0f);
                                border_rect.height = content;
                                // The vertical edges stand outside every
                                // fragment: an inline's top and bottom padding
                                // and border paint on each line the box breaks
                                // over, painted spacer or not. The horizontal
                                // edges are the ones a painted spacer already
                                // carries.
                                border_rect.y -= is_bdr.top + is.padding.top;
                                border_rect.height += is_bdr.top + is_bdr.bottom +
                                                      is.padding.top + is.padding.bottom;
                                if (!spacer_painted) {
                                    // The horizontal edges do not stand
                                    // outside every fragment -- finding 1191:
                                    // the left ones belong to the first
                                    // fragment and the right ones to the last
                                    // -- so they wait for the flush below.
                                    PendingEdgeRect entry;
                                    entry.rect = border_rect;
                                    entry.grow_left = is_bdr.left + is.padding.left;
                                    entry.grow_right = is_bdr.right + is.padding.right;
                                    pending_edges[cur->node->as_element()].push_back(entry);
                                } else {
                                    cur->node->as_element()->union_layout_box(border_rect);
                                }
                                descendant_shift_x += cur->relative_offset_x;
                                descendant_shift_y += cur->relative_offset_y;
                            }
                        }
                        cur = cur->parent.lock();
                        ++hops;
                    }
                }
            }

            // Flush the deferred horizontal edges: each element's first
            // fragment in walk order takes its left edge, its last the right
            // one, and the union is then the fragments' border boxes.
            for (auto& [element, entries] : pending_edges) {
                if (entries.empty()) continue;
                for (std::size_t i = 0; i < entries.size(); ++i) {
                    Rect& r = entries[i].rect;
                    if (i == 0) {
                        r.x -= entries[i].grow_left;
                        r.width += entries[i].grow_left;
                    }
                    if (i + 1 == entries.size()) r.width += entries[i].grow_right;
                    element->union_layout_box(r);
                }
            }
        }

        for (auto it = box->children.rbegin(); it != box->children.rend(); ++it) {
            if (*it) stack.push_back(it->get());
        }
    }

    // Union lifted block rects into any split inline elements (e.g. `<a><div>Card</div></a>`)
    // in reverse order so nested split inlines (`<span><a><div>...</div></a></span>`) propagate bottom-up.
    // The block's own `position: relative` offset is left out: it is a
    // paint-time shift of that block (CSS 2.1 §9.4.3), and Chromium 158 gives
    // `<span><div style="position:relative;top:5px">x</div>host</span>` in a
    // padded block the same rect as without the offset -- the inline box's
    // own fragments decide where its border box starts.
    for (auto it = split_inline_blocks.rbegin(); it != split_inline_blocks.rend(); ++it) {
        if (it->first && it->second) {
            Rect lifted = it->second->dimensions.border_box();
            lifted.x -= it->second->relative_offset_x;
            lifted.y -= it->second->relative_offset_y;
            it->first->union_layout_box(lifted);
        }
    }

    if (root_node && root_node->is_document()) {
        auto doc = std::static_pointer_cast<Document>(root_node);
        if (auto doc_el = doc->document_element()) {
            if ((!html_style || !html_style->is_none()) && !doc_el->has_layout_box() && root_box) {
                const float h = std::max(viewport_height, root_box->dimensions.margin_box().height);
                doc_el->set_layout_box(Rect(0.0f, 0.0f, viewport_width, h));
            }
        }

        // Propagate laid-out content-box viewports (and absence of a box) to
        // nested iframe browsing contexts after out-of-flow and inline placement
        // are final.
        static thread_local int t_iframe_layout_depth = 0;
        std::function<void(Document&, int)> propagate_missing_frame_box =
            [&](Document& d, int depth) {
                d.set_frame_box_missing(true);
                d.set_viewport_size(0.0f, 0.0f);
                if (depth >= 16) return;
                for (const auto& frame_el : d.live_frame_elements()) {
                    if (!frame_el) continue;
                    if (auto child_doc = frame_el->content_document()) {
                        propagate_missing_frame_box(*child_doc, depth + 1);
                    }
                }
            };

        if (doc->frame_box_missing()) {
            for (const auto& frame_el : doc->live_frame_elements()) {
                if (!frame_el) continue;
                if (auto subdoc = frame_el->content_document()) {
                    propagate_missing_frame_box(*subdoc, 0);
                }
            }
        } else {
            std::unordered_set<const Element*> rendered_iframe_elements;
            for (LayoutBox* iframe_box : rendered_iframe_boxes) {
                if (!iframe_box || !iframe_box->node || !iframe_box->node->is_element()) continue;
                auto frame_el = std::static_pointer_cast<Element>(iframe_box->node);
                rendered_iframe_elements.insert(frame_el.get());
                const float cw = std::max(0.0f, iframe_box->dimensions.content.width);
                const float ch = std::max(0.0f, iframe_box->dimensions.content.height);
                auto subdoc = frame_el->content_document();
                if (!subdoc) continue;
                subdoc->set_parent_document(doc);
                doc->register_frame_element(frame_el);
                subdoc->set_frame_box_missing(false);
                subdoc->set_viewport_size(cw, ch);
                if (t_iframe_layout_depth < 8 && !stack_is_exhausted()) {
                    ++t_iframe_layout_depth;
                    struct DepthGuard { ~DepthGuard() { --t_iframe_layout_depth; } } guard;
                    StyleResolver sub_resolver = DocumentStyles::build_resolver(
                        *subdoc, &subdoc->stylesheet_cache(), cw, ch
                    );
                    auto sub_root = LayoutTree::build(subdoc, sub_resolver, cw, ch);
                    if (sub_root) {
                        const int rw = std::clamp(static_cast<int>(std::lround(cw)), 0, 2048);
                        const int rh = std::clamp(static_cast<int>(std::lround(ch)), 0, 2048);
                        if (rw > 0 && rh > 0 && RasterBudget::allows(rw, rh)) {
                            auto img = std::make_shared<ImageData>();
                            if (img->budget.resize(static_cast<std::int64_t>(rw) * static_cast<std::int64_t>(rh))) {
                                DisplayList sub_list = DisplayList::build(sub_root);
                                BitmapRenderer bmp(rw, rh);
                                // A child browsing context is transparent where its
                                // document paints nothing. Flattening it onto white
                                // here hid the embedding page and changed translucent
                                // canvas colors before the iframe was composited.
                                bmp.clear(Color::transparent());
                                bmp.render(sub_list);
                                img->width = rw;
                                img->height = rh;
                                img->pixels.resize(static_cast<std::size_t>(rw) * static_cast<std::size_t>(rh));
                                for (int y = 0; y < rh; ++y) {
                                    for (int x = 0; x < rw; ++x) {
                                        const Color c = bmp.get_pixel(x, y);
                                        img->pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(rw) +
                                                    static_cast<std::size_t>(x)] =
                                            (static_cast<uint32_t>(c.a) << 24) |
                                            (static_cast<uint32_t>(c.r) << 16) |
                                            (static_cast<uint32_t>(c.g) << 8) |
                                            static_cast<uint32_t>(c.b);
                                    }
                                }
                                iframe_box->image = std::move(img);
                            }
                        }
                    }
                }
            }
            for (const auto& frame_el : doc->live_frame_elements()) {
                if (!frame_el || rendered_iframe_elements.count(frame_el.get()) != 0) continue;
                if (auto subdoc = frame_el->content_document()) {
                    propagate_missing_frame_box(*subdoc, 0);
                }
            }
        }

        doc->mark_layout_clean();
    }

    return root_box;
}

} // namespace litebird
