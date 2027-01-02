#include "litebird/layout/LayoutBox.hpp"
#include "litebird/css/Calc.hpp"
#include "litebird/common/StackLimit.hpp"
#include "litebird/dom/Document.hpp"
#include "litebird/common/TerminalText.hpp"
#include "litebird/render/FontRenderer.hpp"
#include "litebird/text/Bidi.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <numeric>
#include <unordered_map>
#include <map>
#include <deque>
#include <limits>
#include <optional>
#include <vector>

namespace litebird {

namespace {

/// CSS 2.1 §9.4.3: the offsets a relatively positioned box is moved by, given
/// its containing block; (0, 0) for any other box. A stated `left` wins over a
/// stated `right`, and `top` over `bottom`, as it does for a block (finding
/// 1175).
std::pair<float, float> relative_insets(const ComputedStyle& cs, float containing_width,
                                        float containing_height) {
    if (cs.position != Position::Relative) return {0.0f, 0.0f};
    const auto inset = cs.used_insets(containing_width, std::max(0.0f, containing_height));
    const float dx = cs.has_left ? inset.left : (cs.has_right ? -inset.right : 0.0f);
    const float dy = cs.has_top ? inset.top : (cs.has_bottom ? -inset.bottom : 0.0f);
    return {dx, dy};
}

/// One fragment's text, decoded, with the byte offset each code point starts
/// at (so a run can be cut back out of the UTF-8 without re-encoding it).
struct DecodedFragment {
    std::vector<uint32_t> codepoints;
    std::vector<std::size_t> byte_at;
};

DecodedFragment decode_utf8_with_offsets(std::string_view text) {
    DecodedFragment out;
    std::size_t i = 0;
    while (i < text.size()) {
        const unsigned char lead = static_cast<unsigned char>(text[i]);
        std::size_t length = 1;
        uint32_t cp = lead;
        if ((lead & 0xE0) == 0xC0) {
            length = 2;
            cp = lead & 0x1Fu;
        } else if ((lead & 0xF0) == 0xE0) {
            length = 3;
            cp = lead & 0x0Fu;
        } else if ((lead & 0xF8) == 0xF0) {
            length = 4;
            cp = lead & 0x07u;
        } else if (lead >= 0x80) {
            out.codepoints.push_back(0xFFFD);
            out.byte_at.push_back(i);
            ++i;
            continue;
        }
        if (i + length > text.size()) length = 1;
        if (length > 1) {
            bool valid = true;
            for (std::size_t k = 1; k < length; ++k) {
                const unsigned char continuation = static_cast<unsigned char>(text[i + k]);
                if ((continuation & 0xC0) != 0x80) {
                    valid = false;
                    break;
                }
                cp = (cp << 6) | (continuation & 0x3Fu);
            }
            if (!valid) {
                out.codepoints.push_back(0xFFFD);
                out.byte_at.push_back(i);
                ++i;
                continue;
            }
        }
        out.codepoints.push_back(cp);
        out.byte_at.push_back(i);
        i += length;
    }
    return out;
}

void append_utf8(std::string& out, uint32_t cp) {
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

/// UAX #9 rule L2 over items whose levels are uniform: from the highest level
/// down to the lowest odd level, reverse every run at or above it.
std::vector<std::size_t> reorder_by_level(const std::vector<int>& levels) {
    std::vector<std::size_t> order(levels.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    if (order.size() < 2) return order;
    int highest = 0;
    int lowest_odd = 1 << 20;
    for (int level : levels) {
        highest = std::max(highest, level);
        if (level % 2 == 1) lowest_odd = std::min(lowest_odd, level);
    }
    for (int level = highest; level >= lowest_odd; --level) {
        for (std::size_t k = 0; k < order.size();) {
            if (levels[order[k]] < level) {
                ++k;
                continue;
            }
            std::size_t end = k;
            while (end + 1 < order.size() && levels[order[end + 1]] >= level) ++end;
            std::reverse(order.begin() + static_cast<std::ptrdiff_t>(k),
                         order.begin() + static_cast<std::ptrdiff_t>(end + 1));
            k = end + 1;
        }
    }
    return order;
}

/// UAX #9 for one laid-out line, rules L2 and L4.
///
/// The inline formatting context places fragments in logical order, left to
/// right, which is right for every line of Latin script and wrong for a Hebrew
/// word (one fragment, drawn mirrored) and for a line that mixes directions
/// (the runs themselves come out in the wrong order). This splits a fragment
/// at a change of level, reorders the pieces by their levels, and mirrors the
/// characters of the odd ones. A line with no right-to-left character in it
/// returns here without touching anything, which is why 99% of pages are
/// unaffected by this pass.
///
/// The paragraph's level comes from the owning block: `unicode-bidi:
/// plaintext` asks rules P2/P3 for the paragraph's first strong character,
/// every other value takes `direction` outright — so `direction: rtl` on a
/// block whose first strong character is Latin still runs the paragraph right
/// to left. Multi-line callers supply levels resolved across their soft-wrapped
/// lines; a forced break starts a new paragraph. Each fragment's own
/// `unicode-bidi` decides whether it is wrapped in
/// the initiator/terminator pair that gives it its own base (or forces its
/// characters' direction) before the levels are computed.
///
/// Phase 1310, CSS UI 4 §3.2: a border paints in whole pixels of the page,
/// so a box carries its width floored to one — `1.5px` is `1px` where a
/// padding of `1.5px` keeps its half, and a border of any positive width
/// that floors to nothing still paints the one pixel it was declared as.
/// The style keeps the value the zoom scaled it to, because a table's
/// border collapse rounds that value its own way (`0.5px` collapsing is a
/// pixel wide where standing alone it paints none).
static EdgeSizes painted_border(const EdgeSizes& border, const EdgeStyles& styles) {
    // The used border (StyleResolver.hpp): the style collapses a none-drawn
    // edge to zero before the hairline floor applies. The style keeps the
    // value the zoom scaled it to, because a table's border collapse rounds
    // that value its own way (`0.5px` collapsing is a pixel wide where
    // standing alone it paints none).
    return used_border(border, styles);
}

struct BidiLineText {
    std::u32string text;
    std::vector<std::size_t> fragment_of;
    std::vector<std::size_t> char_in;
    std::vector<bool> synthetic;
};

// Whether the pass can possibly change anything. Every right-to-left
// script is above U+0080, and the Latin pages that make up almost all of
// what this engine lays out are pure ASCII — but an ASCII line still
// reorders when the paragraph is right-to-left (a trailing space moves to
// the other end of the line) or when a fragment carries an override
// (`bdo` forces its characters' direction) or an isolate/embed at the
// right edge of its own direction, which resolves `!?` as `?!` against
// that direction. One scan of the bytes answers the first question
// without decoding anything; the styles answer the rest.
static bool bidi_line_needs_pass(const LineBox& line, const ComputedStyle& para_style) {
    bool non_ascii = false;
    bool force_pass = para_style.direction == Direction::Rtl;
    for (const InlineFragment& fragment : line.fragments) {
        for (char c : fragment.text) {
            if (static_cast<unsigned char>(c) >= 0x80) {
                non_ascii = true;
                break;
            }
        }
        const ComputedStyle& fs = fragment.style ? *fragment.style : para_style;
        if (fs.unicode_bidi == UnicodeBidi::BidiOverride ||
            fs.unicode_bidi == UnicodeBidi::IsolateOverride ||
            (fs.unicode_bidi != UnicodeBidi::Normal && fs.direction == Direction::Rtl)) {
            force_pass = true;
        }
        if (non_ascii && force_pass) break;
    }
    return non_ascii || force_pass;
}

// The continuous pass also has to account for CSS wraps on inline ancestors
// and for atomic-inline replacement characters. HTML's ordinary LTR isolate
// default is harmless here; the expensive path is needed for an actual RTL,
// override, non-ASCII, or atomic-inline context instead.
static bool bidi_line_needs_continuous_pass(const LineBox& line,
                                            const ComputedStyle& para_style) {
    if (bidi_line_needs_pass(line, para_style) ||
        para_style.unicode_bidi == UnicodeBidi::BidiOverride ||
        para_style.unicode_bidi == UnicodeBidi::IsolateOverride) return true;
    for (const InlineFragment& fragment : line.fragments) {
        const bool atomic_inline = fragment.box && fragment.box->style &&
            (fragment.box->style->is_atomic_inline() ||
             fragment.box->box_type == BoxType::ImageNode);
        if (atomic_inline || (!fragment.is_text && fragment.text.empty())) return true;
        const ComputedStyle& fs = fragment.style ? *fragment.style : para_style;
        if (fs.direction == Direction::Rtl ||
            fs.unicode_bidi == UnicodeBidi::BidiOverride ||
            fs.unicode_bidi == UnicodeBidi::IsolateOverride) return true;
        if (!fragment.box) continue;
        const LayoutBox* cur = (fragment.box->box_type == BoxType::InlineNode)
                                   ? fragment.box.get()
                                   : fragment.box->parent.lock().get();
        while (cur && cur->box_type == BoxType::InlineNode) {
            if (cur->style &&
                (cur->style->direction == Direction::Rtl ||
                 cur->style->unicode_bidi == UnicodeBidi::BidiOverride ||
                 cur->style->unicode_bidi == UnicodeBidi::IsolateOverride)) return true;
            cur = cur->parent.lock().get();
        }
    }
    return false;
}

static void apply_bidi_to_line_impl(LineBox& line, const ComputedStyle& para_style,
                                    bool keep_fragment_width, BidiLineText* collect = nullptr,
                                    const BidiParagraph* supplied_paragraph = nullptr,
                                    const BidiLineText* supplied_text = nullptr) {
    if (line.fragments.empty()) return;

    const bool needs_pass = bidi_line_needs_pass(line, para_style);
    if (!collect && !supplied_text && !needs_pass) return;

    std::vector<DecodedFragment> decoded(line.fragments.size());
    std::u32string text;
    std::vector<std::size_t> fragment_of;
    std::vector<std::size_t> char_in;
    std::vector<bool> synthetic;  // the control characters injected below

    // The wraps form a stack. The paragraph's own wrap — when the block has
    // a `unicode-bidi` other than `normal` or `plaintext` — sits at the
    // bottom and spans the whole line, so everything the block itself holds
    // is inside it; a fragment whose (unicode-bidi, direction) pair differs
    // from what is open nests its own wrap, and a `Normal` fragment rides
    // whatever is open (it belongs to the element whose wrap that is) while
    // closing any nested group a previous fragment left open. The
    // paragraph's wrap alone shifts every level inside it by the same two,
    // which rule L2 cannot see; what it provides is the context the nested
    // wraps resolve against. `plaintext` on the block is answered by the
    // paragraph level (rules P2/P3 over the whole line), so it wraps nothing.
    struct WrapKey {
        UnicodeBidi bidi;
        Direction dir;
        const LayoutBox* owner{nullptr};
        bool operator==(const WrapKey& o) const {
            return bidi == o.bidi && dir == o.dir && owner == o.owner;
        }
    };
    std::vector<WrapKey> open_wraps;
    const bool para_wraps = para_style.unicode_bidi == UnicodeBidi::BidiOverride ||
                            para_style.unicode_bidi == UnicodeBidi::IsolateOverride;
    int page_isolate_depth = 0;
    int page_embed_depth = 0;
    std::vector<int> saved_isolate_depths;
    std::vector<int> saved_embed_depths;

    auto push_synthetic = [&](uint32_t cp, std::size_t f) {
        text.push_back(cp);
        fragment_of.push_back(f);
        char_in.push_back(0);  // never read: synthetic characters are skipped
        synthetic.push_back(true);
    };
    auto close_wrap = [&](std::size_t f) {
        if (open_wraps.empty()) return;
        const WrapKey key = open_wraps.back();
        open_wraps.pop_back();
        switch (key.bidi) {
            case UnicodeBidi::Embed:
            case UnicodeBidi::BidiOverride:
                push_synthetic(0x202C, f);  // PDF
                page_embed_depth = saved_embed_depths.back();
                saved_embed_depths.pop_back();
                break;
            case UnicodeBidi::Isolate:
            case UnicodeBidi::Plaintext:
                push_synthetic(0x2069, f);  // PDI
                page_isolate_depth = saved_isolate_depths.back();
                saved_isolate_depths.pop_back();
                break;
            case UnicodeBidi::IsolateOverride:
                push_synthetic(0x202C, f);  // PDF closes the override...
                push_synthetic(0x2069, f);  // ...PDI closes the isolate
                page_embed_depth = saved_embed_depths.back();
                saved_embed_depths.pop_back();
                page_isolate_depth = saved_isolate_depths.back();
                saved_isolate_depths.pop_back();
                break;
            default:
                break;
        }
    };
    auto open_wrap = [&](const WrapKey& key, std::size_t f) {
        const bool rtl = key.dir == Direction::Rtl;
        switch (key.bidi) {
            case UnicodeBidi::Embed:
                saved_embed_depths.push_back(page_embed_depth);
                page_embed_depth = 0;
                push_synthetic(rtl ? 0x202B : 0x202A, f);  // RLE / LRE
                break;
            case UnicodeBidi::Isolate:
                saved_isolate_depths.push_back(page_isolate_depth);
                page_isolate_depth = 0;
                push_synthetic(rtl ? 0x2067 : 0x2066, f);  // RLI / LRI
                break;
            case UnicodeBidi::BidiOverride:
                saved_embed_depths.push_back(page_embed_depth);
                page_embed_depth = 0;
                push_synthetic(rtl ? 0x202E : 0x202D, f);  // RLO / LRO
                break;
            case UnicodeBidi::IsolateOverride:
                saved_isolate_depths.push_back(page_isolate_depth);
                page_isolate_depth = 0;
                saved_embed_depths.push_back(page_embed_depth);
                page_embed_depth = 0;
                push_synthetic(rtl ? 0x2067 : 0x2066, f);  // RLI / LRI
                push_synthetic(rtl ? 0x202E : 0x202D, f);  // RLO / LRO
                break;
            case UnicodeBidi::Plaintext:
                saved_isolate_depths.push_back(page_isolate_depth);
                page_isolate_depth = 0;
                push_synthetic(0x2068, f);  // FSI
                break;
            default:
                break;
        }
        open_wraps.push_back(key);
    };

    if (para_wraps) {
        open_wrap(WrapKey{para_style.unicode_bidi, para_style.direction, nullptr}, 0);
    }

    auto fragment_is_text_run = [](const InlineFragment& fragment) {
        return fragment.is_text &&
               !(fragment.text.empty() && fragment.box &&
                 (fragment.box->style->is_atomic_inline() ||
                  fragment.box->box_type == BoxType::ImageNode));
    };

    std::vector<const LayoutBox*> inline_ancestors;
    std::vector<WrapKey> target_wraps;
    for (std::size_t f = 0; f < line.fragments.size(); ++f) {
        const InlineFragment& fragment = line.fragments[f];
        if (fragment_is_text_run(fragment)) {
            decoded[f] = decode_utf8_with_offsets(fragment.text);
        } else {
            // CSS 2.1 asks for U+FFFC in place of a non-text inline: it is one
            // neutral character as wide as the box.
            decoded[f].codepoints.push_back(0xFFFC);
            decoded[f].byte_at.push_back(0);
        }
        // An empty fragment has nothing to wrap and nothing to close around;
        // skipping it leaves the group open across the gap, which costs
        // nothing because the group key is the fragments' own style.
        if (decoded[f].codepoints.empty()) continue;
        const ComputedStyle& fs = fragment.style ? *fragment.style : para_style;
        target_wraps.clear();
        if (fragment.box) {
            inline_ancestors.clear();
            const LayoutBox* cur = (fragment.box->box_type == BoxType::InlineNode)
                                       ? fragment.box.get()
                                       : fragment.box->parent.lock().get();
            while (cur && cur->box_type == BoxType::InlineNode) {
                inline_ancestors.push_back(cur);
                cur = cur->parent.lock().get();
            }
            for (std::size_t i = inline_ancestors.size(); i-- > 0;) {
                const LayoutBox* owner = inline_ancestors[i];
                const ComputedStyle& is = *owner->style;
                if (is.unicode_bidi == UnicodeBidi::Normal) continue;
                // An ancestor override seeds `unicode-bidi: bidi-override` onto
                // descendants without creating a second override control.
                if (is.unicode_bidi == UnicodeBidi::BidiOverride) {
                    const bool prev_is_same_override =
                        !target_wraps.empty()
                            ? ((target_wraps.back().bidi == UnicodeBidi::BidiOverride ||
                                target_wraps.back().bidi == UnicodeBidi::IsolateOverride) &&
                               target_wraps.back().dir == is.direction)
                            : (para_wraps && para_style.direction == is.direction);
                    if (prev_is_same_override) continue;
                }
                target_wraps.push_back(WrapKey{is.unicode_bidi, is.direction, owner});
            }
        } else {
            const bool same_as_para_override =
                para_wraps && fs.unicode_bidi == para_style.unicode_bidi &&
                fs.direction == para_style.direction;
            const bool rides_plaintext =
                fs.unicode_bidi == UnicodeBidi::Plaintext &&
                para_style.unicode_bidi == UnicodeBidi::Plaintext;
            if (fs.unicode_bidi != UnicodeBidi::Normal && !same_as_para_override &&
                !rides_plaintext) {
                target_wraps.push_back(WrapKey{fs.unicode_bidi, fs.direction, nullptr});
            }
        }
        const std::size_t para_depth = para_wraps ? 1u : 0u;
        std::size_t common = 0;
        while (para_depth + common < open_wraps.size() && common < target_wraps.size() &&
               open_wraps[para_depth + common] == target_wraps[common]) {
            ++common;
        }
        while (open_wraps.size() > para_depth + common) {
            close_wrap(f);
        }
        for (std::size_t w = common; w < target_wraps.size(); ++w) {
            open_wrap(target_wraps[w], f);
        }
        for (std::size_t k = 0; k < decoded[f].codepoints.size(); ++k) {
            uint32_t cp = decoded[f].codepoints[k];
            // A page's unmatched PDI/PDF must not close a CSS-synthetic
            // isolate/override/embed wrapper pushed around an outer element
            // (such as `<div dir="rtl">A\u2069B</div>`), whereas inside an
            // inline `<bdo>` override Chrome lets `202C` / `2069` exit the
            // override (`<bdo dir="rtl">A\u202CB</bdo>` -> `44px`,
            // `<bdo dir="rtl">\u202CAB</bdo>` -> `32px`).
            const bool inside_inline_override =
                !open_wraps.empty() &&
                (open_wraps.back().bidi == UnicodeBidi::BidiOverride ||
                 open_wraps.back().bidi == UnicodeBidi::IsolateOverride) &&
                !(para_wraps && open_wraps.size() == 1u);
            if (cp == 0x2066 || cp == 0x2067 || cp == 0x2068) {
                ++page_isolate_depth;
            } else if (cp == 0x2069) {
                if (page_isolate_depth > 0) --page_isolate_depth;
                else if (inside_inline_override) {
                    if (open_wraps.back().bidi == UnicodeBidi::BidiOverride) {
                        push_synthetic(0x202C, f);
                    }
                } else cp = 0xFFFC;
            } else if (cp == 0x202A || cp == 0x202B || cp == 0x202D || cp == 0x202E) {
                ++page_embed_depth;
            } else if (cp == 0x202C) {
                if (page_embed_depth > 0) --page_embed_depth;
                else if (!inside_inline_override) cp = 0x200B;
            }
            text.push_back(cp);
            fragment_of.push_back(f);
            char_in.push_back(k);
            synthetic.push_back(false);
        }
    }
    while (!open_wraps.empty()) {
        close_wrap(line.fragments.empty() ? 0 : line.fragments.size() - 1);
    }
    if (supplied_text) {
        // A soft-wrap segment was collected as one logical inline stream. Use
        // that stream's controls and source positions here; synthesizing them
        // again at this physical line's edges would close isolates that are
        // still open on the next line.
        text = supplied_text->text;
        fragment_of = supplied_text->fragment_of;
        char_in = supplied_text->char_in;
        synthetic = supplied_text->synthetic;
    }
    if (text.empty()) return;
    if (collect) {
        collect->text = std::move(text);
        collect->fragment_of = std::move(fragment_of);
        collect->char_in = std::move(char_in);
        collect->synthetic = std::move(synthetic);
        return;
    }

    // The paragraph level: `plaintext` asks P2/P3 for the first strong
    // character of the line (falling back to `direction` when there is none,
    // which is what the paragraph's direction means for P3), everything else
    // takes the direction outright. A caller with several lines supplies the
    // paragraph resolved across those lines; a single line keeps this path.
    const int direction_level = para_style.direction == Direction::Rtl ? 1 : 0;
    BidiParagraph computed_paragraph;
    if (!supplied_paragraph) {
        computed_paragraph = bidi_paragraph(
            text, para_style.unicode_bidi == UnicodeBidi::Plaintext ? -1 : direction_level,
            direction_level);
    }
    const BidiParagraph& paragraph = supplied_paragraph ? *supplied_paragraph : computed_paragraph;

    // What does not belong to any level run: the control characters just
    // injected to wrap the CSS `unicode-bidi` groups, and rule X9's removed
    // characters when deciding paragraph direction or splitting level runs.
    // Non-synthetic X9-removed characters from the page (`U+200B`, `ZWNJ`,
    // `ZWJ`, `U+202C` PDF, etc.) remain attached to their fragment's run so
    // they neither flip `right_to_left` nor split a shaping/ligature run.
    // Synthetic isolate initiators/PDIs (`!paragraph.removed[idx]`) stay as
    // zero-width sentinels during L2 reordering so isolated spans cannot merge
    // or reverse across their outer UAX #9 isolate boundaries.
    auto bidi_skip = [&](std::size_t idx) {
        return synthetic[idx] || paragraph.removed[idx];
    };
    auto is_removed_char = [&](std::size_t idx) {
        return !synthetic[idx] && paragraph.removed[idx];
    };
    bool right_to_left = false;
    std::vector<bool> frag_has_non_removed(line.fragments.size(), false);
    for (std::size_t k = 0; k < text.size(); ++k) {
        if (bidi_skip(k)) continue;
        frag_has_non_removed[fragment_of[k]] = true;
    }

    constexpr std::size_t kNoFragment = std::numeric_limits<std::size_t>::max();
    struct Run {
        std::size_t fragment;
        std::size_t first_char;
        std::size_t last_char;  // exclusive
        int level;
        float width{0.0f};
    };
    std::vector<Run> runs;
    for (std::size_t k = 0; k < text.size();) {
        if (synthetic[k]) {
            if (!paragraph.removed[k]) {
                const int level = paragraph.levels[k];
                if (level % 2 == 1) right_to_left = true;
                runs.push_back(Run{kNoFragment, 0, 0, level, 0.0f});
            }
            ++k;
            continue;
        }
        if (paragraph.removed[k]) {
            // Preserve a fragment consisting solely of non-synthetic X9-removed
            // characters (such as a standalone ZWJ/ZWNJ/CGJ after a sibling span)
            // so its script-context shaping and advance are not silently dropped
            // on RTL lines.
            if (!frag_has_non_removed[fragment_of[k]]) {
                const std::size_t f = fragment_of[k];
                const int raw_level = paragraph.levels[k];
                std::size_t run_first = char_in[k];
                if (runs.empty() || runs.back().fragment != f) {
                    run_first = 0;
                } else if (runs.back().last_char < char_in[k]) {
                    run_first = runs.back().last_char;
                }
                std::size_t end = k + 1;
                while (end < text.size() && fragment_of[end] == f &&
                       is_removed_char(end) && paragraph.levels[end] == raw_level) {
                    ++end;
                }
                int level = raw_level;
                for (std::size_t p = end; p < text.size(); ++p) {
                    if (synthetic[p]) {
                        if (!paragraph.removed[p]) {
                            level = paragraph.levels[p];
                        }
                        break;
                    }
                    if (!paragraph.removed[p]) {
                        level = paragraph.levels[p];
                        break;
                    }
                }
                if (level % 2 == 1) right_to_left = true;
                runs.push_back(Run{f, run_first, char_in[end - 1] + 1, level, 0.0f});
                k = end;
                continue;
            }
            ++k;
            continue;
        }
        const std::size_t f = fragment_of[k];
        const int level = paragraph.levels[k];
        if (level % 2 == 1) right_to_left = true;
        std::size_t run_first = char_in[k];
        if (runs.empty() || runs.back().fragment != f) {
            run_first = 0;
        } else if (runs.back().last_char < char_in[k]) {
            run_first = runs.back().last_char;
        }
        std::size_t end = k + 1;
        while (end < text.size()) {
            if (!bidi_skip(end)) {
                if (fragment_of[end] != f || paragraph.levels[end] != level) break;
                ++end;
                continue;
            }
            std::size_t probe = end;
            while (probe < text.size() && is_removed_char(probe) && fragment_of[probe] == f) {
                ++probe;
            }
            if (probe > end && probe < text.size() && !bidi_skip(probe) &&
                fragment_of[probe] == f && paragraph.levels[probe] == level) {
                end = probe + 1;
                continue;
            }
            break;
        }
        std::size_t tail = end;
        while (tail < text.size() && is_removed_char(tail) && fragment_of[tail] == f) {
            ++tail;
        }
        bool more_non_removed_in_f = false;
        for (std::size_t p = tail; p < text.size() && fragment_of[p] == f; ++p) {
            if (!bidi_skip(p)) {
                more_non_removed_in_f = true;
                break;
            }
        }
        if (!more_non_removed_in_f || (level % 2 == 1)) {
            end = tail;
        }
        runs.push_back(Run{f, run_first, char_in[end - 1] + 1, level, 0.0f});
        k = end;
    }
    if (!right_to_left || runs.empty()) return;

    std::vector<int> levels;
    levels.reserve(runs.size());
    for (const Run& run : runs) levels.push_back(run.level);
    const std::vector<std::size_t> order = reorder_by_level(levels);

    std::vector<Run> ordered_runs;
    ordered_runs.reserve(order.size());
    for (std::size_t index : order) {
        const Run& run = runs[index];
        if (run.fragment == kNoFragment) continue;
        if (!ordered_runs.empty()) {
            Run& prev = ordered_runs.back();
            if (prev.fragment == run.fragment && fragment_is_text_run(line.fragments[prev.fragment]) &&
                (prev.level % 2 == 1) && (run.level % 2 == 1) &&
                run.last_char == prev.first_char) {
                prev.first_char = run.first_char;
                prev.level = std::min(prev.level, run.level);
                continue;
            }
        }
        ordered_runs.push_back(run);
    }
    if (ordered_runs.empty()) return;

    FontRenderer& font_renderer = FontRenderer::instance();
    std::vector<float> measured(line.fragments.size(), 0.0f);
    std::vector<InlineFragment> visual;
    visual.reserve(ordered_runs.size());
    std::vector<FragmentSource> sources;
    if (keep_fragment_width) sources.reserve(ordered_runs.size());
    for (Run& run : ordered_runs) {
        const InlineFragment& source = line.fragments[run.fragment];
        const DecodedFragment& decoded_source = decoded[run.fragment];
        const bool whole = run.first_char == 0 && run.last_char == decoded_source.codepoints.size();
        const bool source_is_text = fragment_is_text_run(source);
        InlineFragment piece = source;
        if (source_is_text) {
            // A run is a slice of its fragment, so the piece must carry just
            // that slice. An even run is copied in logical order; an odd run
            // is written out backwards (that is L2 inside the run) with each
            // character mirrored (that is L4). `is_rtl_visual` lets the
            // OpenType shaper restore logical order before joining/anchoring
            // Arabic/Hebrew glyphs or reverse non-RTL directional override
            // clusters before ligature lookup.
            piece.text.clear();
            if (run.first_char > 0) {
                uint32_t prior_strong = 0u;
                for (std::size_t k = run.first_char; k-- > 0;) {
                    const uint32_t sc = FontRenderer::classify_codepoint_script(
                        decoded_source.codepoints[k]);
                    if (FontRenderer::is_strong_script_tag(sc)) {
                        prior_strong = sc;
                        break;
                    }
                }
                if (prior_strong != 0u) {
                    piece.script_context = prior_strong;
                }
            }
            if (piece.script_context == 0u) {
                bool run_has_strong = false;
                for (std::size_t k = run.first_char; k < run.last_char; ++k) {
                    const uint32_t sc = FontRenderer::classify_codepoint_script(
                        decoded_source.codepoints[k]);
                    if (FontRenderer::is_strong_script_tag(sc)) {
                        run_has_strong = true;
                        break;
                    }
                }
                if (!run_has_strong) {
                    for (std::size_t k = run.last_char; k < decoded_source.codepoints.size(); ++k) {
                        const uint32_t sc = FontRenderer::classify_codepoint_script(
                            decoded_source.codepoints[k]);
                        if (FontRenderer::is_strong_script_tag(sc)) {
                            piece.script_context = sc;
                            break;
                        }
                    }
                }
            }
            if (run.level % 2 == 1) {
                for (std::size_t k = run.last_char; k-- > run.first_char;) {
                    append_utf8(piece.text, bidi_mirror(decoded_source.codepoints[k]));
                }
                piece.is_rtl_visual = true;
            } else {
                for (std::size_t k = run.first_char; k < run.last_char; ++k) {
                    append_utf8(piece.text, decoded_source.codepoints[k]);
                }
                piece.is_rtl_visual = false;
            }
        } else {
            piece.is_rtl_visual = false;
        }
        if (!source_is_text || (whole && !piece.is_rtl_visual)) {
            run.width = source.rect.width;
        } else {
            const auto& style = *source.style;
            run.width = font_renderer.measure_text(
                piece.text,
                style.font_size, style.font_weight, style.font_family,
                style.font_style != FontStyle::Normal, style.kerning_enabled(),
                style.font_width_class(), true, piece.is_rtl_visual, style.ligature_flags(),
                piece.script_context, piece.script_context_danda,
                style.letter_spacing_px, style.word_spacing_px,
                style.caps_flags(), style.lang);
        }
        if (keep_fragment_width) {
            sources.push_back(FragmentSource{source.text, static_cast<uint32_t>(run.fragment),
                                             static_cast<uint32_t>(run.first_char),
                                             static_cast<uint32_t>(run.last_char)});
        }
        measured[run.fragment] += run.width;
        visual.push_back(std::move(piece));
    }
    if (keep_fragment_width) {
        // A fragment cut into runs must still occupy the width the line was broken
        // for, so the pieces share the fragment's own width in proportion.
        for (std::size_t i = 0; i < ordered_runs.size(); ++i) {
            const Run& run = ordered_runs[i];
            const float total = measured[run.fragment];
            if (total <= 0.0f) continue;
            visual[i].rect.width = run.width * (line.fragments[run.fragment].rect.width / total);
        }
    } else {
        for (std::size_t i = 0; i < ordered_runs.size(); ++i) {
            visual[i].rect.width = ordered_runs[i].width;
        }
    }

    float cursor = line.fragments.front().rect.x;
    for (const InlineFragment& fragment : line.fragments) cursor = std::min(cursor, fragment.rect.x);
    for (InlineFragment& piece : visual) {
        piece.rect.x = cursor;
        cursor += piece.rect.width;
    }
    line.fragments = std::move(visual);
    if (keep_fragment_width) line.sources = std::move(sources);
}

struct BidiLineParagraphContext {
    BidiParagraph paragraph;
    std::vector<std::pair<std::size_t, std::size_t>> ranges;
    std::vector<BidiLineText> line_text;
    bool continuous{false};
};

// Collect the logical text of each forced-break segment before any line is
// rewritten. Soft wraps stay in one segment; `<br>` and preserved newlines
// end one. The first pass below is the old, per-line collection. For a
// multi-line segment it is also collected as one continuous inline stream:
// closing and reopening a CSS isolate at a soft wrap would change the neutral
// levels on either side of that wrap. The continuous result is used only when
// every character can be mapped back to its original physical line.
static std::vector<BidiLineParagraphContext> make_bidi_line_paragraph_contexts(
    const std::vector<LineBox>& lines, const ComputedStyle& para_style,
    std::vector<std::size_t>& line_segment, std::vector<std::size_t>& line_within) {
    std::vector<BidiLineParagraphContext> contexts;
    line_segment.clear();
    line_within.clear();
    line_segment.reserve(lines.size());
    line_within.reserve(lines.size());
    const int direction_level = para_style.direction == Direction::Rtl ? 1 : 0;
    const int paragraph_level = para_style.unicode_bidi == UnicodeBidi::Plaintext ? -1 : direction_level;
    std::size_t first_line = 0;
    while (first_line < lines.size()) {
        std::size_t last_line = first_line + 1;
        while (last_line < lines.size() && !lines[last_line - 1].forced_break_after) {
            ++last_line;
        }
        const std::size_t segment = contexts.size();
        const std::size_t line_count = last_line - first_line;
        contexts.emplace_back();
        auto& context = contexts.back();
        context.ranges.reserve(line_count);
        std::u32string text;
        bool segment_needs_pass = false;
        for (std::size_t i = first_line; i < last_line; ++i) {
            const std::size_t within = i - first_line;
            line_segment.push_back(segment);
            line_within.push_back(within);
            if (line_count > 1) {
                segment_needs_pass = segment_needs_pass ||
                                     bidi_line_needs_continuous_pass(lines[i], para_style);
            }
            LineBox copy;
            copy.fragments = lines[i].fragments;
            BidiLineText collected;
            apply_bidi_to_line_impl(copy, para_style, false, &collected);
            const std::size_t first = text.size();
            text += collected.text;
            context.ranges.emplace_back(first, text.size());
        }
        if (line_count > 1 && segment_needs_pass) {
            // Keep the previous paragraph as a fallback for a malformed or
            // unsupported source mapping. If no line needs bidi processing,
            // do not copy every fragment into a second continuous pass.
            context.paragraph = bidi_paragraph(text, paragraph_level, direction_level);

            // There are no line-boundary callbacks in this collection. CSS
            // wraps therefore stay open across a soft wrap and close only at
            // a real style transition or at the forced-break segment's end.
            LineBox whole;
            std::vector<std::size_t> fragment_begin(line_count + 1, 0);
            std::vector<std::size_t> fragment_line;
            for (std::size_t i = 0; i < line_count; ++i) {
                fragment_begin[i] = whole.fragments.size();
                const auto& fragments = lines[first_line + i].fragments;
                fragment_line.insert(fragment_line.end(), fragments.size(), i);
                whole.fragments.insert(whole.fragments.end(), fragments.begin(), fragments.end());
            }
            fragment_begin[line_count] = whole.fragments.size();
            BidiLineText continuous;
            apply_bidi_to_line_impl(whole, para_style, false, &continuous);
            if (!continuous.text.empty() &&
                continuous.fragment_of.size() == continuous.text.size() &&
                continuous.char_in.size() == continuous.text.size() &&
                continuous.synthetic.size() == continuous.text.size()) {
                BidiParagraph whole_paragraph =
                    bidi_paragraph(continuous.text, paragraph_level, direction_level);
                std::vector<std::size_t> line_for_char(continuous.text.size());
                bool valid = true;
                for (std::size_t k = 0; k < continuous.text.size(); ++k) {
                    const std::size_t fragment = continuous.fragment_of[k];
                    if (fragment >= fragment_line.size()) {
                        valid = false;
                        break;
                    }
                    line_for_char[k] = fragment_line[fragment];
                }
                BidiLineParagraphContext continuous_context;
                continuous_context.paragraph = whole_paragraph;
                continuous_context.ranges.resize(line_count);
                continuous_context.line_text.resize(line_count);
                continuous_context.continuous = true;
                std::size_t at = 0;
                for (std::size_t i = 0; i < line_count && valid; ++i) {
                    if (at < line_for_char.size() && line_for_char[at] < i) {
                        valid = false;
                        break;
                    }
                    const std::size_t first = at;
                    while (at < line_for_char.size() && line_for_char[at] == i) ++at;
                    const std::size_t last = at;
                    continuous_context.ranges[i] = {first, last};
                    auto& local = continuous_context.line_text[i];
                    local.text = continuous.text.substr(first, last - first);
                    local.fragment_of.reserve(last - first);
                    local.char_in.reserve(last - first);
                    local.synthetic.reserve(last - first);
                    for (std::size_t k = first; k < last; ++k) {
                        const std::size_t fragment = continuous.fragment_of[k];
                        if (fragment < fragment_begin[i] || fragment >= fragment_begin[i + 1]) {
                            valid = false;
                            break;
                        }
                        local.fragment_of.push_back(fragment - fragment_begin[i]);
                        local.char_in.push_back(continuous.char_in[k]);
                        local.synthetic.push_back(continuous.synthetic[k]);
                    }
                }
                if (at != continuous.text.size()) valid = false;
                if (valid) context = std::move(continuous_context);
            }
        }
        first_line = last_line;
    }
    return contexts;
}

static BidiParagraph bidi_line_paragraph(const BidiParagraph& whole,
                                         std::size_t first, std::size_t last) {
    return bidi_paragraph_line(whole, first, last);
}

static void apply_bidi_to_line_with_paragraph(LineBox& line, const ComputedStyle& para_style,
                                              const BidiParagraph& paragraph,
                                              const BidiLineText* collected_text = nullptr) {
    apply_bidi_to_line_impl(line, para_style, true, nullptr, &paragraph, collected_text);
}

void apply_bidi_to_line(LineBox& line, const ComputedStyle& para_style) {
    apply_bidi_to_line_impl(line, para_style, true);
}

static float measure_text_word_for_bidi(const std::string& word,
                                        const SharedComputedStyle& style,
                                        const ComputedStyle& para_style,
                                        bool kerning,
                                        uint32_t script_context = 0u,
                                        uint32_t script_context_danda = 0u) {
    FontRenderer& font_renderer = FontRenderer::instance();
    const ComputedStyle& es = *style;
    const bool italic = es.font_style != FontStyle::Normal;
    const uint8_t ligs = es.ligature_flags();
    const uint8_t caps = es.caps_flags();
    const float whole_w = font_renderer.measure_text(word, es.font_size, es.font_weight,
                                                     es.font_family, italic, kerning,
                                                     es.font_width_class(), true, false, ligs,
                                                     script_context, script_context_danda,
                                                     es.letter_spacing_px,
                                                     es.word_spacing_px, caps, es.lang);
    bool has_non_ascii = false;
    for (unsigned char c : word) {
        if (c >= 0x80) {
            has_non_ascii = true;
            break;
        }
    }
    const bool may_need_bidi = has_non_ascii ||
        para_style.direction == Direction::Rtl ||
        es.unicode_bidi == UnicodeBidi::BidiOverride ||
        es.unicode_bidi == UnicodeBidi::IsolateOverride ||
        (es.unicode_bidi != UnicodeBidi::Normal && es.direction == Direction::Rtl) ||
        para_style.unicode_bidi == UnicodeBidi::BidiOverride ||
        para_style.unicode_bidi == UnicodeBidi::IsolateOverride;
    if (!may_need_bidi) return whole_w;

    LineBox probe;
    InlineFragment frag;
    frag.text = word;
    frag.style = style;
    frag.is_text = true;
    frag.script_context = script_context;
    frag.script_context_danda = script_context_danda;
    frag.rect.width = whole_w;
    probe.fragments.push_back(std::move(frag));
    apply_bidi_to_line_impl(probe, para_style, false);
    if (probe.fragments.empty()) return whole_w;
    float sum = 0.0f;
    for (const auto& piece : probe.fragments) sum += piece.rect.width;
    return sum;
}

/// Where a float is placed and how much of each side it takes intruded at
/// that position (the running maxima at the placement y, not before it).
struct FloatPlacement {
    float top{0.0f};
    float left_intrusion{0.0f};
    float right_intrusion{0.0f};
};

/// An ordered partition of the vertical axis. Each edge holds the running
/// maximum intrusions up to the next edge; the treap augments every subtree
/// with its largest available width. A placement finds the first fitting edge
/// after y0 without revisiting earlier rows. Adding a band only touches the
/// intervals it actually overlaps (rather than sorting every previous band).
/// The partition is local to one block's layout and does not change the bands
/// exposed to inline layout or the accounting of zero-height floats.
class FloatPlacementIndex {
    struct Edge {
        float y, left = 0.0f, right = 0.0f;
        bool occupied = false;
        float capacity, max_capacity;
        unsigned priority;
        Edge *parent = nullptr, *low = nullptr, *high = nullptr;
    };
    float width_;
    unsigned seed_ = 0x7548a301u;
    std::deque<Edge> storage_;
    std::map<float, Edge*> edges_;
    Edge* root_ = nullptr;

    unsigned next_priority() {
        seed_ ^= seed_ << 13;
        seed_ ^= seed_ >> 17;
        seed_ ^= seed_ << 5;
        return seed_;
    }
    static void refresh(Edge* e) {
        e->max_capacity = e->capacity;
        if (e->low) e->max_capacity = std::max(e->max_capacity, e->low->max_capacity);
        if (e->high) e->max_capacity = std::max(e->max_capacity, e->high->max_capacity);
    }
    static void refresh_up(Edge* e) {
        while (e) { refresh(e); e = e->parent; }
    }
    void rotate(Edge* e) {
        Edge* p = e->parent;
        Edge* g = p->parent;
        if (e == p->low) {
            p->low = e->high;
            if (p->low) p->low->parent = p;
            e->high = p;
        } else {
            p->high = e->low;
            if (p->high) p->high->parent = p;
            e->low = p;
        }
        p->parent = e;
        e->parent = g;
        if (!g) root_ = e;
        else if (g->low == p) g->low = e;
        else g->high = e;
        refresh(p);
        refresh_up(e);
    }
    Edge* edge_at(float y) {
        auto it = edges_.lower_bound(y);
        if (it != edges_.end() && it->first == y) return it->second;
        const Edge* previous = std::prev(it)->second; // lowest() sentinel
        storage_.push_back(Edge{y, previous->left, previous->right, previous->occupied,
                                previous->capacity, previous->capacity, next_priority()});
        Edge* e = &storage_.back();
        edges_.emplace_hint(it, y, e);
        Edge* p = root_;
        while (true) {
            Edge*& slot = y < p->y ? p->low : p->high;
            if (!slot) { slot = e; e->parent = p; break; }
            p = slot;
        }
        refresh_up(p);
        while (e->parent && e->priority < e->parent->priority) rotate(e);
        return e;
    }
    static Edge* first_fit_after(Edge* e, float y, float needed) {
        if (!e || e->max_capacity < needed) return nullptr;
        if (e->y <= y) return first_fit_after(e->high, y, needed);
        if (Edge* candidate = first_fit_after(e->low, y, needed)) return candidate;
        if (e->capacity >= needed) return e;
        return first_fit_after(e->high, y, needed);
    }
public:
    explicit FloatPlacementIndex(float width) : width_(width) {
        const float start = std::numeric_limits<float>::lowest();
        storage_.push_back(Edge{start, 0, 0, false, width, width, next_priority()});
        root_ = &storage_.back();
        edges_.emplace(start, root_);
    }
    FloatPlacement place(float y0, float margin_box_w) const {
        const Edge* at = std::prev(edges_.upper_bound(y0))->second;
        FloatPlacement result{y0, at->left, at->right};
        if (at->capacity >= margin_box_w) return result;
        if (Edge* fit = first_fit_after(root_, y0, margin_box_w)) {
            return {fit->y, fit->left, fit->right};
        }
        // Wider than the containing block: keep y0 and overflow.
        return result;
    }
    void add(const FloatBand& band) {
        if (band.bottom <= band.top) return;
        edge_at(band.top);
        edge_at(band.bottom);
        for (auto it = edges_.lower_bound(band.top); it != edges_.lower_bound(band.bottom); ++it) {
            Edge* e = it->second;
            e->left = e->occupied ? std::max(e->left, band.left) : band.left;
            e->right = e->occupied ? std::max(e->right, band.right) : band.right;
            e->occupied = true;
            e->capacity = width_ - e->left - e->right;
            refresh_up(e);
        }
    }
};

} // namespace

void LayoutBox::apply_style_edges() {
    const ComputedStyle& s = *style;
    dimensions.margin = s.margin;
    if (!s.is_out_of_flow()) {
        if (s.margin_top_auto) dimensions.margin.top = 0.0f;
        if (s.margin_bottom_auto) dimensions.margin.bottom = 0.0f;
    }
    // `s.padding` is the **resolved** padding once `resolve_percentages` has
    // run — it writes the answer back into the style it interns, and a float
    // calls it first (finding 940). A box that has not run it still holds the
    // unresolved share, which is what a later `resolve_percentages` fixes; so
    // this copies whatever the style says, and that is right in both orders.
    dimensions.padding = s.padding;
    dimensions.border = border_override ? *border_override : painted_border(s.border_width, s.border_style);
    if (border_scale != 1.0f) {
        auto scaled = [&](float value) { return value * border_scale; };
        dimensions.border = EdgeSizes(scaled(dimensions.border.top),
                                      scaled(dimensions.border.right),
                                      scaled(dimensions.border.bottom),
                                      scaled(dimensions.border.left));
    }
}

// `layout_image`'s percentage guard, above it: a replaced element whose own
// width is `auto` has no definite size for a percentage padding or margin to
// be a share of, so Chromium 158 leaves them unresolved (`padding: 10%` on an
// image of 40 by 20 in a 200px block is a 40 by 20 box, not 40 by 20 plus 20
// each side). `main` left every percentage on an image unresolved, which is
// why this only showed up once the rest of the percentages started working.
static bool image_has_definite_width(const LayoutBox& box) {
    if (!box.style) return true;
    return box.style->width >= 0.0f || box.style->width_percent >= 0.0f ||
           box.style->min_width >= 0.0f || box.style->max_width >= 0.0f;
}

void LayoutBox::resolve_percentages(float containing_width, float containing_height) {
    if (!style->has_percent_lengths()) {
        return;
    }

    // CSS 2.1: percentage widths, padding and margins resolve against the
    // containing block's *width*; percentage heights need a definite
    // containing height, and fall back to `auto` otherwise (which is what
    // happens for the usual auto-height ancestor).
    const float width_basis = std::max(0.0f, (width_basis_override >= 0.0f)
                                                ? width_basis_override
                                                : containing_width);
    // Zero is a definite height when the caller passed one: a child's
    // `height: 10%` of `height: 0` is 0, which Chromium 158 and `main` both
    // do. This test was `> 0.0f`, so a `height: 0` parent turned a definite
    // zero into an indefinite basis and the picture fell back to its own 20.
    const float height_basis = (containing_height >= 0.0f) ? containing_height : -1.0f;

    ComputedStyle updated = *style;
    // A percentage is a share of the basis; a `calc()` that kept its
    // percentage also carries the length part it knew while the cascade ran
    // (CSS Values 4 §10.1), and the two are added here. A bare percentage
    // contributes nothing to the length, which is what it has always been
    // worth. Adding rather than assigning keeps this idempotent: layout runs
    // more than once over the same box, and the share is recomputed from the
    // style every time, never from the last answer.
    // A negative percentage is a share like any other, and a margin may be
    // negative. A width, a height and a padding are not: a `calc()` whose share
    // is larger than its length comes out below zero, and is clamped to 0 where
    // it is used (CSS Values 4 §10.1), so `non_negative` clamps the result. An
    // unknown basis still answers -1, which is "no size" and not a length.
    auto apply = [](float& pixels, float percent, float calc_static, float basis, bool non_negative) {
        if (percent == kNoPercent) return;
        if (basis < 0.0f) {
            // An **indefinite** basis leaves the declaration as it stands. It
            // must not clear an answer a definite basis already gave: an
            // absolutely positioned picture's `height: 50%` is resolved
            // against its containing block (10, the line) as 5, and a later
            // pass with no height to offer was overwriting that with the
            // picture's own 20.
            if (pixels >= 0.0f) return;
            pixels = -1.0f;
            return;
        }
        pixels = basis * percent / 100.0f + calc_static;
        if (non_negative && pixels < 0.0f) pixels = 0.0f;
    };
    auto apply_edges = [&](EdgeSizes& pixels, const EdgeSizes& percent, const EdgeSizes& calc_static, float basis,
                           bool non_negative) {
        apply(pixels.top, percent.top, calc_static.top, basis, non_negative);
        apply(pixels.right, percent.right, calc_static.right, basis, non_negative);
        apply(pixels.bottom, percent.bottom, calc_static.bottom, basis, non_negative);
        apply(pixels.left, percent.left, calc_static.left, basis, non_negative);
    };

    // A `width` share of an **indefinite** basis computes to `auto` (CSS
    // Sizing §5.2; CSS 2.1 §10.3.3 for a replaced element). A table cell's
    // content width is settled by its own content, so a share of it is
    // indefinite: a 40 by 20 picture with `width: 100%` in a `<td>` is 40 by
    // 20 in Chromium 158, not 400 by 200. The guard for `min-`/`max-` shares
    // is `percentage_floor_holds` in `layout_image`.
    const bool width_share_indefinite =
        parent.lock() && parent.lock()->box_type == BoxType::TableCellNode;

    // A `min()`, `max()` or `clamp()` comparing a percentage against a length
    // was kept whole by the cascade (`CalcParts::deferred`), because the
    // comparison is of magnitudes and a percentage is not one until it has the
    // containing block to be a share of. It is answered here, where the block
    // is named: the expression is evaluated with the basis and its answer is
    // written into the field the way `apply` would have written it, with the
    // percentage left `kNoPercent` so the `apply` calls below leave it alone.
    // An indefinite basis leaves a dimension `auto`, exactly as a bare
    // percentage does (CSS Values 4 §10.1: a min() is indefinite as a whole
    // when its percentage is), and an inset the zero its share has always been
    // worth against no height. A `min-height` is the exception: its
    // percentage against no height is `auto`, which is worth 0, so the
    // comparison is still made and `max(50%, 100px)` is 100 and not `auto`
    // (Chromium 158; CSS 2.1 §10.7).
    if (style->calc_parts.deferred) {
        using Slot = ComputedStyle::CalcParts::Deferred::Slot;
        const auto& expr = style->calc_parts.deferred->expr;
        const auto fill = [&](const std::string& text, float& pixels, float basis, bool non_negative,
                              bool indefinite_zero = false) {
            if (text.empty()) return;
            if (basis < 0.0f) {
                if (!indefinite_zero) { pixels = -1.0f; return; }
                basis = 0.0f;
            }
            litebird::CalcNode node;
            if (!litebird::calc_parse(text, node)) return;
            litebird::CalcContext ctx;
            ctx.percent_basis = basis;
            litebird::CalcTriple triple;
            if (!litebird::calc_eval(node, ctx, triple) || !triple.dimension) return;
            float answer = static_cast<float>(basis * triple.percent / 100.0 + triple.px);
            if (non_negative && answer < 0.0f) answer = 0.0f;
            pixels = answer;
        };
        const float inset_height_basis = std::max(0.0f, height_basis);
        // A `min()`/`max()`/`clamp()` width is answered here even in a table
        // cell, where a plain percentage width is left `auto` for the cell's
        // own content to settle (`width_share_indefinite`): the comparison is
        // of magnitudes and the column width the cell was laid out in is a
        // definite basis, so `min(50%, 400px)` in a 400px column is 200 in
        // Chromium 158 and not the intrinsic width.
        fill(expr[Slot::kWidth], updated.width, width_basis, true);
        fill(expr[Slot::kMinWidth], updated.min_width, width_basis, true);
        fill(expr[Slot::kMaxWidth], updated.max_width, width_basis, true);
        fill(expr[Slot::kHeight], updated.height, height_basis, true);
        fill(expr[Slot::kMinHeight], updated.min_height, height_basis, true, true);
        fill(expr[Slot::kMaxHeight], updated.max_height, height_basis, true);
        fill(expr[Slot::kMarginTop], updated.margin.top, width_basis, false);
        fill(expr[Slot::kMarginRight], updated.margin.right, width_basis, false);
        fill(expr[Slot::kMarginBottom], updated.margin.bottom, width_basis, false);
        fill(expr[Slot::kMarginLeft], updated.margin.left, width_basis, false);
        fill(expr[Slot::kPaddingTop], updated.padding.top, width_basis, true);
        fill(expr[Slot::kPaddingRight], updated.padding.right, width_basis, true);
        fill(expr[Slot::kPaddingBottom], updated.padding.bottom, width_basis, true);
        fill(expr[Slot::kPaddingLeft], updated.padding.left, width_basis, true);
        fill(expr[Slot::kInsetTop], updated.calc_parts.inset.top, inset_height_basis, false);
        fill(expr[Slot::kInsetBottom], updated.calc_parts.inset.bottom, inset_height_basis, false);
        fill(expr[Slot::kInsetRight], updated.calc_parts.inset.right, width_basis, false);
        fill(expr[Slot::kInsetLeft], updated.calc_parts.inset.left, width_basis, false);
    }

    if (!width_share_indefinite) {
        apply(updated.width, updated.width_percent, updated.calc_parts.width, width_basis, true);
    }
    apply(updated.min_width, updated.min_width_percent, updated.calc_parts.min_width, width_basis, true);
    apply(updated.max_width, updated.max_width_percent, updated.calc_parts.max_width, width_basis, true);
    apply(updated.height, updated.height_percent, updated.calc_parts.height, height_basis, true);
    apply(updated.min_height, updated.min_height_percent, updated.calc_parts.min_height, height_basis, true);
    apply(updated.max_height, updated.max_height_percent, updated.calc_parts.max_height, height_basis, true);
    apply_edges(updated.margin, updated.margin_percent, updated.calc_parts.margin, width_basis, false);
    // A percentage padding on a replaced element is a share of the
    // *containing block's* width, not of the picture (CSS 2.1 §8.4), so it
    // resolves like any other box's: `padding: 10%` on a 40 by 20 image in a
    // 200px block is an 80 by 60 box in Chromium 158. An earlier cut of this
    // phase left it unresolved for an image whose width was `auto`, on the
    // evidence of a 96 by 96 picture — 10% of 200 is 20 each side and the
    // picture is 96, so "96 + nothing" and "96 + 20 each side, clamped" both
    // read 96, and the probe could not tell the two rules apart. A 40 by 20
    // picture can: 40 + 20 + 20 is 80.
    apply_edges(updated.padding, updated.padding_percent, updated.calc_parts.padding, width_basis, true);
    // `text-indent` is not resolved here: its share is of the block's own
    // inline-axis inner size (CSS Text 3, `text-indent`), which is not named
    // until the block lays its lines out — `layout_inline_formatting_context`
    // asks for it there.

    if (!(updated == *style)) {
        style = std::make_shared<const ComputedStyle>(std::move(updated));
    }
    // The resolved edges belong in `dimensions` as well: layout reads them
    // there (`h_pb`, `v_pb`, `apply_style_edges`' callers) and a float never
    // runs `layout()`, which is where they are otherwise copied across. A
    // floated picture with `padding: 10%` was 40 by 20 because this answer
    // stayed in the style and `dimensions.padding` kept the unresolved 10%.
    dimensions.padding = style->padding;
    dimensions.margin = style->margin;
    if (!border_override) dimensions.border = painted_border(style->border_width, style->border_style);
}

namespace {

/// Resolve the CSS 2.1 §10.3.3 horizontal block-level margin equation after
/// the box's content width is known. Atomic inline-level boxes compute auto
/// margins to zero per §10.3.9; floats use §10.3.5; out-of-flow boxes solve
/// margins against insets in `resolve_out_of_flow_positions`; and flex/grid
/// items follow their container's algorithm. For an in-flow block-level box,
/// an over-constrained equation adjusts `margin.left` when the containing block
/// is RTL and `margin.right` when it is LTR.
void resolve_in_flow_horizontal_margins(LayoutBox& box, float containing_width) {
    const ComputedStyle& s = *box.style;
    if (s.is_atomic_inline() || s.is_out_of_flow() || s.is_floated()) return;
    // A box *in* a vertical mode has the page's horizontal axis as its block
    // axis whatever its parent's mode (CSS Writing Modes 3 §7.1), so this
    // equation is not about its margins at all: they are the block axis's,
    // and an `auto` pair is resolved in `layout_block` where the box's own
    // block size is known. Chromium 158 keeps `margin: 0 10px` at 10 each for
    // such a box and gives `margin: 0 auto` 380 each in an 800px body.
    if (s.writing_mode == "vertical-rl" || s.writing_mode == "vertical-lr") {
        // An `auto` length of a block-axis margin is 0 (CSS 2.1 §10.3.3), and
        // the used values are what CSSOM answers (row 825, Phase 1291).
        // `layout_block` writes the free space into them again where the
        // containing block is horizontal.
        if (s.margin_left_auto) box.dimensions.margin.left = 0.0f;
        if (s.margin_right_auto) box.dimensions.margin.right = 0.0f;
        if (box.node && box.node->is_element()) {
            box.node->as_element()->set_used_margins(
                box.dimensions.margin.left, box.dimensions.margin.top,
                box.dimensions.margin.right, box.dimensions.margin.bottom);
        }
        return;
    }
    if (auto p = box.parent.lock()) {
        if (p->box_type == BoxType::FlexNode || p->box_type == BoxType::GridNode) return;
        // CSS Writing Modes 3 §7.1: in a box whose parent is in a vertical
        // writing mode the page's horizontal axis is the block axis, so the two
        // margins this equation solves are block-axis margins, which CSS 2.1
        // §10.3.3 does not solve against the containing block: they are the
        // lengths declared (`auto` one is 0) and no leftover goes into the
        // end one. Chromium 158 gives a 40px box inside a 300px `vertical-rl`
        // box `margin-right: 0px` and puts it at 260; the equation gave it 260
        // of margin and the box at 0.
        if (p->style) {
            const std::string& parent_mode = p->style->writing_mode;
            if (parent_mode == "vertical-rl" || parent_mode == "vertical-lr") {
                if (s.margin_left_auto) box.dimensions.margin.left = 0.0f;
                if (s.margin_right_auto) box.dimensions.margin.right = 0.0f;
                if (box.node && box.node->is_element()) {
                    box.node->as_element()->set_used_margins(
                        box.dimensions.margin.left, box.dimensions.margin.top,
                        box.dimensions.margin.right, box.dimensions.margin.bottom);
                }
                return;
            }
        }
    }
    const float h_padding_border =
        box.dimensions.border.left + box.dimensions.border.right +
        box.dimensions.padding.left + box.dimensions.padding.right;
    float fixed_margins = 0.0f;
    if (!s.margin_left_auto) fixed_margins += box.dimensions.margin.left;
    if (!s.margin_right_auto) fixed_margins += box.dimensions.margin.right;
    const float free_space = containing_width -
        (box.dimensions.content.width + h_padding_border + fixed_margins);
    const float remaining_h = std::max(0.0f, free_space);
    if (s.margin_left_auto && s.margin_right_auto) {
        box.dimensions.margin.left = remaining_h / 2.0f;
        box.dimensions.margin.right = remaining_h / 2.0f;
    } else if (s.margin_left_auto) {
        box.dimensions.margin.left = remaining_h;
    } else if (s.margin_right_auto) {
        box.dimensions.margin.right = remaining_h;
    } else if (free_space != 0.0f) {
        const auto containing_block = box.parent.lock();
        const bool containing_block_is_rtl =
            containing_block && containing_block->style->direction == Direction::Rtl;
        if (containing_block_is_rtl) {
            box.dimensions.margin.left += free_space;
        } else {
            box.dimensions.margin.right += free_space;
        }
    }
    // The equation solved `auto` margins into the lengths above; CSSOM's
    // resolved value for a margin is the used one (row 825, Phase 1291).
    if (box.node && box.node->is_element()) {
        box.node->as_element()->set_used_margins(
            box.dimensions.margin.left, box.dimensions.margin.top,
            box.dimensions.margin.right, box.dimensions.margin.bottom);
    }
}

} // namespace

void LayoutBox::layout(float containing_width, float containing_height) {
    (void)containing_height;
    // The width this box is laid out against is measured or definite: a
    // parent sets `width_intrinsic` just before calling in the first case.
    // Read it here, at the one entry every path crosses, so a box re-laid
    // from another direction never sees a stale answer (CSS Sizing 4 §5,
    // row 155).
    const bool cb_intrinsic = width_intrinsic;
    width_intrinsic = false;
    if (!needs_layout && !child_needs_layout) {
        return;
    }
    escaping_bands.clear();

    // Every way layout goes one level deeper passes through here (block, flex,
    // grid, table and inline layout all call layout() on their children), so
    // this is the one place that has to ask whether there is stack left for
    // another level. LayoutTree::build_box asks the same question when it
    // builds the tree, but a level of layout does not cost what a level of
    // tree building costs, so a tree that could be built is not thereby a
    // tree that can be laid out. A box that is too deep keeps its zero size.
    if (stack_is_exhausted()) return;

    resolve_percentages(containing_width, containing_height);
    apply_style_edges();
    collapsed_margin_top = MarginStrut{};
    collapsed_margin_bottom = MarginStrut{};
    has_collapsed_margins = false;
    margin_self_collapsing = false;
    bottom_margin_has_clearance = false;

    switch (box_type) {
        case BoxType::FlexNode:
            layout_flex(containing_width);
            resolve_in_flow_horizontal_margins(*this, containing_width);
            break;
        case BoxType::GridNode:
            layout_grid(containing_width);
            resolve_in_flow_horizontal_margins(*this, containing_width);
            break;
        case BoxType::BlockNode:
        case BoxType::AnonymousBlock:
            layout_block(containing_width, cb_intrinsic, containing_height);
            break;
        case BoxType::InlineNode:
            layout_inline(containing_width);
            break;
        case BoxType::ImageNode:
            layout_image(containing_width);
            break;
        case BoxType::TextNode:
            layout_text(containing_width);
            break;
        case BoxType::TableNode:
            layout_table(containing_width);
            resolve_in_flow_horizontal_margins(*this, containing_width);
            break;
        case BoxType::TableRowNode:
            layout_table_row(containing_width);
            break;
        case BoxType::TableCellNode:
            layout_table_cell(containing_width);
            break;
    }

    if (!has_collapsed_margins) {
        collapsed_margin_top.append(dimensions.margin.top);
        collapsed_margin_bottom.append(dimensions.margin.bottom);
        has_collapsed_margins = true;
    }

    clear_layout_flags();
}

// CSS 2.1 §9.2.1.1: an element whose `display` asks for a block-level box is
// *blockified* when it stands in an inline formatting context. For a replaced
// element that is the difference between joining the line (an atomic
// inline-level box) and the formatting context breaking around it: `display:
// block` on an `<img>` is a block, and each of its siblings is then on a line
// of its own. Before this the image was always an atomic inline, so a block
// image followed a marker at the marker's width (15px) where the browser puts
// it against the row's content edge (5px, its own margin).
static bool image_is_block_level(const LayoutBox& box) {
    if (box.box_type != BoxType::ImageNode || !box.style) return false;
    return box.style->is_block_level();
}

bool LayoutBox::establishes_ifc() const {
    if (box_type != BoxType::BlockNode && box_type != BoxType::AnonymousBlock &&
        box_type != BoxType::TableCellNode) {
        return false;
    }
    if (style->is_table() || style->is_table_row()) return false;
    if (children.empty()) return false;
    bool has_inline_content = false;
    for (const auto& child : children) {
        // Out-of-flow children do not take part in inline flow, and floats are
        // handled by the formatting context itself. An inline-level one still
        // needs the line it would have been in, since that is where its static
        // position comes from (CSS 2.1 §10.3.7), even when it is the only
        // inline child this block has.
        if (child->style->is_out_of_flow()) {
            if (child->style->out_of_flow_was_inline_level) has_inline_content = true;
            continue;
        }
        if (child->style->is_floated()) continue;
        // An atomic inline-level box (inline-block, inline flex, inline grid)
        // participates in its parent's inline formatting context (CSS 2.1
        // §9.2.2.1, CSS Display 3 §2.1).
        if (child->style->is_atomic_inline()) {
            has_inline_content = true;
            continue;
        }
        if (child->box_type == BoxType::BlockNode ||
            child->box_type == BoxType::FlexNode ||
            child->box_type == BoxType::GridNode ||
            child->box_type == BoxType::AnonymousBlock ||
            child->box_type == BoxType::TableNode ||
            child->box_type == BoxType::TableRowNode ||
            child->box_type == BoxType::TableCellNode ||
            (child->is_iframe_node() && child->style->is_block_level() && !child->style->is_inline_block())) {
            return false;
        }
        // A replaced element is blockified when its `display` says block
        // (CSS 2.1 §9.2.1.1): it is a block-level child, so this block lays
        // out as blocks and puts the inline runs around it between it.
        if (child->box_type == BoxType::ImageNode && image_is_block_level(*child)) {
            return false;
        }
        has_inline_content = true;
    }
    // A box holding nothing but out-of-flow or floated children has no inline
    // content to format; it needs the block path so its floats can be placed.
    return has_inline_content;
}


namespace {
// CSS 2.1 §8.3.1 has no quirks case, but the HTML rendering rules do: in a
// quirks-mode document a paragraph's *default* top margin is ignored where it
// would collapse with the top edge of the body, so `<body><p>first</p>` puts the
// paragraph at the body's own 8px margin rather than at their collapsed
// maximum. A margin the page declares is ordinary and does collapse. `main` used
// to get the same answer by accident, from a fixed `8px` that happened to equal
// `body`'s margin (Phase 1070).
// Whether a box is the first thing in its parent, for the margin's collapse:
// no in-flow sibling before it that holds the top of the flow. A float and an
// out-of-flow box leave the flow where it was, an empty block's margins
// collapse through it, and neither breaks the chain; anything with a border
// box above zero, or a closed top edge, stands before it. (Phase 1070; the
// landing session's `dq`.)
bool quirks_box_leads_its_parent(const LayoutBox* box) {
    if (!box) return false;
    std::shared_ptr<LayoutBox> parent = box->parent.lock();
    if (!parent) return false;
    for (const std::shared_ptr<LayoutBox>& sibling : parent->children) {
        if (sibling.get() == box) return true;
        if (!sibling->style) return false;
        const ComputedStyle& ss = *sibling->style;
        if (ss.is_floated() || ss.is_out_of_flow()) continue;
        if (ss.is_table_column() || ss.is_table_column_group()) continue;
        if (sibling->dimensions.border_box().height > 0.0f) return false;
        if (sibling->dimensions.border.top > 0.0f || sibling->dimensions.padding.top > 0.0f)
            return false;
    }
    return false;
}

// The parent chain the quirk's margin would collapse up through, between the
// paragraph and the body: the margin reaches the body's top only when every box
// on the way is open (no border, no padding, and a plain block) and leads its
// parent. A bordered `body` itself is *not* in that chain -- the browser still
// ignores the paragraph's default margin there (`<body style="border:1px solid">`
// puts the paragraph at 9, right inside the border), but a bordered `div`
// between them is: `<div style="border:2px solid"><p>text</p></div>` puts it at
// 18, border plus the 16px margin. And a `div` that does not lead the body is
// not the chain's: `<div>before</div><div><p>x</p></div>` keeps the paragraph's
// margin, for the second div is not the first thing in the body. (Phase 1070;
// the landing session's `cols 2 border`, this page's body border and padding
// cases, which pull opposite ways, and its `dq`.)
bool quirks_chain_to_body_is_open(const LayoutBox* child) {
    if (!child) return false;
    std::shared_ptr<LayoutBox> box = child->parent.lock();
    while (box) {
        auto node = box->node;
        if (node && node->is_element() && node->as_element()->tag_name() == "body") return true;
        if (!quirks_box_leads_its_parent(box.get())) return false;
        if (!box->style) return false;
        const ComputedStyle& ps = *box->style;
        if (box->dimensions.border.top > 0.0f || box->dimensions.padding.top > 0.0f) return false;
        if (ps.column_count >= 1 || ps.column_width > 0.0f) return false;
        if (ps.overflow != Overflow::Visible || ps.is_inline_block() || ps.is_flex() ||
            ps.is_grid() || ps.is_table() || ps.is_table_cell() || ps.is_out_of_flow() ||
            ps.is_floated() || ps.display == Display::FlowRoot ||
            ps.contains_layout() || ps.contains_paint())
            return false;
        box = box->parent.lock();
    }
    return false;
}

bool quirks_box_drops_its_margin(const LayoutBox* child) {
    if (!child || !child->node || !child->node->is_element()) return false;
    const Element* el = child->node->as_element();
    // The tags whose default top margin the browser ignores in a quirks
    // document where the chain reaches the body: the paragraph, and the four
    // neighbours the landing session's fourteen pages lose their block-after
    // lines on -- a `ul`, `ol`, `pre` or `blockquote` first in the body stands
    // at the body's own 8, not at its 16 (Phase 1070; the return of
    // fd7220e9). Each of them has the user-agent default of one em, so the
    // value check below holds for all five.
    const std::string& tag = el->tag_name();
    if (tag != "p" && tag != "ul" && tag != "ol" && tag != "pre" &&
        tag != "blockquote")
        return false;
    auto doc = child->node->owner_document();
    if (!doc || doc->quirks_mode() != QuirksMode::Quirks) return false;
    // Only a margin that collapses all the way to the body's top is ignored.
    if (!quirks_chain_to_body_is_open(child)) return false;
    const ComputedStyle& s = *child->style;
    // In a vertical writing mode the paragraph's block axis is horizontal, so
    // its top margin is not the block-start one and this quirk does not apply.
    const std::string& wm = s.writing_mode;
    if (wm == "vertical-rl" || wm == "vertical-lr" || wm == "sideways-rl" ||
        wm == "sideways-lr" || wm == "tb" || wm == "tb-rl")
        return false;
    // A margin the page declares is ordinary and does collapse; only the
    // user-agent sheet's own default is ignored. The cascade records which
    // origin the surviving top margin came from (Phase 1070): this used to
    // scan the `style` attribute for a literal `margin-top:`, which missed a
    // stylesheet rule, a space before the colon, uppercase, and a nested
    // child -- all of them pages that do declare their own margin, and whose
    // paragraph the rule ignored in error.
    if (!s.margin_top_from_user_agent) return false;
    // The user-agent sheet's value: one em of the paragraph's own font size.
    return s.margin_percent.top == kNoPercent && s.margin.top > 0.0f &&
           s.margin.top == s.font_size;
}
}  // namespace

namespace {
// Whether a flex or grid item lays out at the size its container's
// algorithm gives it, rather than at the shrink-to-fit of CSS 2.1 §10.3.9:
// a grid item whose inline axis resolves to stretch (CSS Grid 1 §6.6 sets
// the box to its area), and a row flex item, whose main size the flex
// algorithm assigns — `layout_flex` places the item's children again at
// that size after it does. A grid item that is not stretched, and a column
// flex item that is not stretched on the cross axis, are sized to
// fit-content (CSS Grid 1 §6.6, CSS Flexbox 1 §9.4): the shrink answers
// against the area, which is what Chromium 158 gives them.
static bool item_lays_out_at_its_area(const LayoutBox& box);
static bool grid_item_fits_content_width(const LayoutBox& box);
}  // namespace

namespace {

// CSS Sizing 4 §5: the preferred aspect ratio a declaration set — `num / den`
// — for a box that has one. `auto` alone (the initial value) gives none; a
// replaced element's own ratio is asked separately, where `auto` keeps it.
bool preferred_ratio(const ComputedStyle& s, float& num, float& den) {
    if (!s.aspect_ratio_set || s.aspect_ratio_num <= 0.0f ||
        s.aspect_ratio_den <= 0.0f) {
        return false;
    }
    num = s.aspect_ratio_num;
    den = s.aspect_ratio_den;
    return true;
}

// The height `aspect-ratio` transfers to a box whose width is settled, in
// content-box terms: the ratio is of the box `box-sizing` names (a
// `border-box` width's share is a border-box height, edges taken out after).
float transferred_content_height(float width_box, float h_padding_border,
                                 float v_padding_border, float num, float den,
                                 BoxSizing sizing) {
    const float ratio_box = (sizing == BoxSizing::BorderBox)
                                ? width_box + h_padding_border
                                : width_box;
    const float ratio_h = ratio_box * den / num;
    return std::max(0.0f, (sizing == BoxSizing::BorderBox) ? ratio_h - v_padding_border
                                                           : ratio_h);
}

// The specified `height` in content-box terms: with `box-sizing:
// border-box` the specification already is the border box, and the ratio
// below answers on it (Chromium 158: `box-sizing: border-box; height:
// 100px; padding: 10px; border: 5px; aspect-ratio: 2/1` is 200 wide, not
// 260 — row 155's `bs_bb_h`).
float content_height_of(float specified, float v_padding_border, BoxSizing sizing) {
    return (sizing == BoxSizing::BorderBox)
               ? std::max(0.0f, specified - v_padding_border)
               : specified;
}

// The width `aspect-ratio` transfers to a box whose height is settled, in
// content-box terms (the mirror of the above).
float transferred_content_width(float height_box, float h_padding_border,
                                float v_padding_border, float num, float den,
                                BoxSizing sizing) {
    const float ratio_box = (sizing == BoxSizing::BorderBox)
                                ? height_box + v_padding_border
                                : height_box;
    const float ratio_w = ratio_box * num / den;
    return std::max(0.0f, (sizing == BoxSizing::BorderBox) ? ratio_w - h_padding_border
                                                           : ratio_w);
}

} // namespace

void LayoutBox::layout_block(float containing_width, bool cb_intrinsic,
                             float containing_height) {
    const ComputedStyle& s = *style;
    const bool parent_is_flex_or_grid = [&]() {
        if (auto p = parent.lock()) {
            return p->box_type == BoxType::FlexNode || p->box_type == BoxType::GridNode;
        }
        return false;
    }();
    // Whether the container's algorithm gives this item the width it lays out
    // at (CSS Display 3 §2.7 blockification; the row-118 guard). Read early
    // because the inline formatting context below sizes boxes too.
    const bool is_flex_or_grid_item =
        parent_is_flex_or_grid && !s.is_out_of_flow() && !s.is_floated() &&
        item_lays_out_at_its_area(*this);
    // A box blocks margin collapse across its own boundary when it establishes
    // an independent formatting context (float, out-of-flow, inline-block,
    // flow-root, non-visible overflow, layout/paint containment, flex/grid/table,
    // or flex/grid item). Note that `<body>` is Litebird's layout root (`!parent`)
    // rather than `<html>`, so `!parent` alone must NOT block body/first-child
    // margin collapse.
    const bool is_html_root = node && node->is_element() && node->as_element()->tag_name() == "html";
    // A multi-column container is its own formatting context, so its
    // children's margins neither collapse with it nor collapse through it
    // (CSS Multi-column 1 §7.1): `<div style="column-count:1"><p
    // style="margin:16px 0">x</p></div>` is 52 high in Chromium 158, both
    // margins inside, like `overflow:hidden`. When it has two columns or more
    // the end of the last column is also a *fragmentation* break, and the last
    // child's bottom margin is truncated there: `column-count:2` is 36, and the
    // margin belongs to nothing after it.
    //
    // A width alone computes the count (CSS Multi-column 1 §6): the count is
    // what fits in the content box, and never less than one, so `columns:400px`
    // in an 800px body is one column and keeps its bottom margin (51), while
    // `columns:200px` is three (36). (Phase 1070; the landing session's
    // `cols width only`, and the widths around it.)
    const int computed_column_count = [&]() {
        if (s.column_count > 0) return s.column_count;
        if (s.column_width <= 0.0f) return 0;
        // Against the width the box will have: its stated width, or the room
        // its containing block gives it. `dimensions.content.width` is still
        // zero here -- this rule is read before the box is sized.
        float available = dimensions.content.width;
        if (!(available > 0.0f)) available = s.width > 0.0f ? s.width : containing_width;
        if (!(available > 0.0f)) return 1;
        const int fits = static_cast<int>((available + 1.0f) / (s.column_width + 1.0f));
        return fits < 1 ? 1 : fits;
    }();
    const bool is_multicol_container = computed_column_count > 0;
    const bool is_fragmentation_context = computed_column_count >= 2;
    const bool blocks_collapse =
        is_html_root || is_multicol_container ||
        (box_type != BoxType::BlockNode && box_type != BoxType::AnonymousBlock) ||
        parent_is_flex_or_grid ||
        s.is_out_of_flow() || s.is_floated() || s.is_inline_block() ||
        s.display == Display::FlowRoot || s.overflow != Overflow::Visible ||
        s.contains_layout() || s.contains_paint() ||
        s.is_flex() || s.is_grid() || s.is_table() || s.is_table_cell();

    // CSS Writing Modes 3 §7.1: in a vertical writing mode `margin-top` and
    // `margin-bottom` are the inline-start and inline-end margins, and margins
    // on the inline axis do not collapse (CSS 2.1 §8.3.1 collapses the
    // block-axis margins only). A box in such a mode keeps its children's top
    // and bottom margins inside it, between its children as well as at its
    // edges; a box whose parent is in one presents its own top and bottom
    // margins as they are. Chromium 158 gives `<div style="writing-mode:
    // vertical-rl"><div style="margin:5px 0">x</div>host</div>` a top of 0,
    // where the collapsed margin moved the host itself down to 5.
    const bool inline_axis_margins = s.writing_mode != "horizontal-tb";
    // The two modes whose block axis is the page's horizontal one (CSS Writing
    // Modes 3 §3.1): `vertical-rl` stacks its block-level children from the
    // right edge, `vertical-lr` from the left. The `sideways-` modes and the
    // SVG spelling leave this false for now.
    const bool block_axis_vertical =
        s.writing_mode == "vertical-rl" || s.writing_mode == "vertical-lr";
    const bool block_start_is_right = s.writing_mode == "vertical-rl";
    // `width` is the block size in the mode, so an `auto` one is not a fill of
    // the containing block but the extent of the content the box holds, which
    // is measured across once its children are laid out (Phase 1648).
    const bool block_size_from_content = block_axis_vertical && s.width < 0.0f;
    const bool parent_inline_axis_margins = [&]() {
        if (auto p = parent.lock()) return p->style && p->style->writing_mode != "horizontal-tb";
        return false;
    }();

    const bool can_self_collapse_base =
        !blocks_collapse && !parent_inline_axis_margins &&
        dimensions.border.top == 0.0f && dimensions.border.bottom == 0.0f &&
        dimensions.padding.top == 0.0f && dimensions.padding.bottom == 0.0f &&
        s.height <= 0.0f && s.min_height <= 0.0f;

    if (establishes_ifc()) {
        layout_inline_formatting_context(containing_width, cb_intrinsic, containing_height);
        // (The height `aspect-ratio` transfers is applied inside this call,
        // in `content_height_from`, before the min/max-height clamps.)
        // An element with only empty inline children that produce no line boxes
        // (e.g. `<div><span></span></div>`) still self-collapses per CSS 2.1 §8.3.1.
        if (can_self_collapse_base && line_boxes.empty() && dimensions.content.height <= 0.0f) {
            collapsed_margin_top = MarginStrut{};
            collapsed_margin_top.append(dimensions.margin.top);
            collapsed_margin_bottom = collapsed_margin_top;
            collapsed_margin_bottom.append(dimensions.margin.bottom);
            has_collapsed_margins = true;
            margin_self_collapsing = true;
            bottom_margin_has_clearance = false;
        }
        return;
    }

    float h_padding_border = dimensions.border.left + dimensions.border.right +
                            dimensions.padding.left + dimensions.padding.right;
    float v_padding_border = dimensions.border.top + dimensions.border.bottom +
                            dimensions.padding.top + dimensions.padding.bottom;
    float total_horizontal_spacing = (s.margin_left_auto ? 0.0f : dimensions.margin.left) +
                                     (s.margin_right_auto ? 0.0f : dimensions.margin.right) + h_padding_border;

    // The `min-width`/`max-width` clamps of CSS 2.1 §10.4, the maximum applied
    // before the minimum so that an over-constrained pair answers the minimum
    // (Chromium 158 gives `min-width: 160px; max-width: 80px` 160). Called
    // twice: where the width is resolved below, and again when a vertical
    // mode's block size comes from the content the box holds, which is only
    // known once the children are laid out (Phase 1648).
    auto apply_width_clamps = [&]() {
        if (s.max_width >= 0.0f) {
            float max_w = (s.box_sizing == BoxSizing::BorderBox) ?
                std::max(0.0f, s.max_width - h_padding_border) : s.max_width;
            dimensions.content.width = std::min(dimensions.content.width, max_w);
        }
        if (s.max_width_keyword != SizeKeyword::None) {
            // A keyword constraint is the content's own size, and is read in
            // content-box terms whatever `box-sizing` says — measured: `width:
            // 800px; max-width: min-content; border: 1px` is 50.17 wide in
            // Chromium 158 (the 48.17 word plus the two borders), where a length
            // under `border-box` would subtract them. It applies beside a length
            // `width`, and the maximum is applied before the minimum, as the
            // lengths do (CSS 2.1 §10.4).
            // `ignore_width` measures the box's own content where a definite
            // `width` would be read back as the size (`min_content_width` gives a
            // definite width's box that width) — the keyword is what the content
            // needs, not what the width says.
            const float keyword = std::max(
                0.0f, s.max_width_keyword == SizeKeyword::MinContent
                          ? min_content_width(*this, 0.0f, true) - h_padding_border
                          : max_content_width(*this, 0.0f, 0.0f, true) - h_padding_border);
            dimensions.content.width = std::min(dimensions.content.width, keyword);
        }
        if (s.min_width >= 0.0f) {
            float min_w = (s.box_sizing == BoxSizing::BorderBox) ?
                std::max(0.0f, s.min_width - h_padding_border) : s.min_width;
            dimensions.content.width = std::max(dimensions.content.width, min_w);
        }
        if (s.min_width_keyword != SizeKeyword::None) {
            const float keyword = std::max(
                0.0f, s.min_width_keyword == SizeKeyword::MinContent
                          ? min_content_width(*this, 0.0f, true) - h_padding_border
                          : max_content_width(*this, 0.0f, 0.0f, true) - h_padding_border);
            dimensions.content.width = std::max(dimensions.content.width, keyword);
        }
    };

    // 1. Calculate Content Width with BoxSizing & Min/Max constraints
    if (s.width >= 0.0f && !ignore_own_width) {
        if (s.box_sizing == BoxSizing::BorderBox) {
            dimensions.content.width = std::max(0.0f, s.width - h_padding_border);
        } else {
            dimensions.content.width = s.width;
        }
    } else if (block_size_from_content) {
        // CSS Writing Modes 3 §7.3, and the other half of Phase 1610's axis:
        // `width` is this box's *block* size in a vertical mode, so an `auto`
        // one is not a fill of the containing block but the extent of what the
        // box holds, measured across the block axis once its children are laid
        // out. Chromium 158 lays a `vertical-rl` div holding one 40px box out
        // 40 wide inside an 800px body, where a fill gives 800.
        dimensions.content.width = 0.0f;
    } else {
        dimensions.content.width = std::max(0.0f, containing_width - total_horizontal_spacing);
    }

    // A flex or grid item is blockified (CSS Display 3 §2.7), so an in-flow
    // item whose raw `display` still says `inline-block` is a block-level box:
    // where the container's algorithm gives it the width it lays out at, it
    // fills that width instead of running §10.3.9's shrink-to-fit, and its
    // children are placed in it — otherwise a grid's stretched inline-block
    // item holding a `width: 40%` block answered 40% of the item's
    // shrink-to-fit width where Chromium 158 answers 40% of the area (task
    // row 118). Where the algorithm does not (a grid item that is not
    // stretched, a column flex item that is not), the shrink answers
    // fit-content against the area, as Chromium gives those. Out-of-flow and
    // floated boxes are no items and keep their shrink-to-fit (CSS 2.1
    // §10.3.7 and §10.3.5); `width: fit-content` keeps its formula.
    // `width: fit-content` (and shrink-to-fit for `inline-block` with `width: auto`,
    // CSS 2.1 §10.3.9) is min(max-content, max(min-content, available)). Measure
    // before placing the children, because this is the width they are placed in.
    // The min/max-width constraints below still win over the keyword.
    // `ignore_own_width` skips the whole branch: an item of a flex container
    // whose second layout (row 106) runs here has its width from the flex
    // algorithm already, and the formula would take it back to its content's
    // shrink-to-fit — a `width: fit-content; flex: 1` item of a 400px row
    // answered 16 where Chromium 158 answers 400 (trial of #1273).
    bool width_from_measure = false;
    if (!ignore_own_width &&
        (s.width_fit_content || s.width_keyword != SizeKeyword::None ||
         (s.is_inline_block() && s.width < 0.0f && !is_flex_or_grid_item) ||
         grid_item_fits_content_width(*this))) {
        width_from_measure = true;
        const float min_content = std::max(
            0.0f, min_content_width(*this, 0.0f) - h_padding_border);
        const float max_content = std::max(
            min_content, max_content_width(*this, 0.0f) - h_padding_border);
        const float available = std::max(0.0f, containing_width - total_horizontal_spacing);
        // A keyword is the size itself, where `fit-content` clamps it against
        // the available width (CSS Sizing 3 §5.1): `width: min-content` is
        // the widest word and `width: max-content` the whole text one line,
        // however wide or narrow the containing block is (measured: the
        // min-content block of "one two three four" with a 1px border is
        // 50.17 wide and four lines tall, the max-content one 175.39 and one).
        dimensions.content.width =
            s.width_keyword == SizeKeyword::MinContent ? min_content
            : s.width_keyword == SizeKeyword::MaxContent ? max_content
            : std::min(max_content, std::max(min_content, available));
    }

    // CSS Sizing 4 §5: a definite height transfers to the width — a block
    // whose `height` is set and whose `width` is auto is as wide as the ratio
    // makes it (Chromium 158: `height: 100px; aspect-ratio: 16/9` is 177.78
    // wide, not the containing block's 800), and an `inline-block` keeps the
    // larger of that and its shrink-to-fit. The min/max-width clamps below
    // still win, and a box whose width would be measured instead — or one
    // inside a measured width — keeps the width it had (row 155).
    if (!ignore_own_width && !s.is_out_of_flow() && !s.is_floated() &&
        s.height >= 0.0f && s.width < 0.0f && !s.width_fit_content &&
        s.width_keyword == SizeKeyword::None &&
        !parent_is_flex_or_grid && !cb_intrinsic) {
        float rn = 0.0f;
        float rd = 1.0f;
        if (preferred_ratio(s, rn, rd)) {
            const float tw = transferred_content_width(
                content_height_of(s.height, v_padding_border, s.box_sizing), h_padding_border, v_padding_border,
                rn, rd, s.box_sizing);
            if (s.is_inline_block()) {
                dimensions.content.width = std::max(dimensions.content.width, tw);
            } else {
                dimensions.content.width = tw;
            }
        }
    }

    // The maximum is applied before the minimum so that an over-constrained
    // pair answers the minimum (CSS 2.1 §10.4), as the height clamps and the
    // flex algorithm's own clamps already do: Chromium 158 gives
    // `min-width: 160px; max-width: 80px` 160, and the second layout of a
    // flex item (row 106) must keep the width the flex algorithm gave it.
    apply_width_clamps();

    // The width this box hands its children: a measured one (shrink-to-fit,
    // `fit-content`) or a fill of a measured width is not definite either, so
    // `aspect-ratio`'s transfer waits one level down (CSS Sizing 4 §5, row
    // 155). A parent sets the flag on the child just before laying it out;
    // `layout()` reads it at the entry every path crosses.
    const bool self_width_intrinsic =
        ignore_own_width ? false
        : width_from_measure
              ? true
              : (s.width >= 0.0f) ? (s.width_percent != kNoPercent && cb_intrinsic)
                                  : cb_intrinsic;

    // CSS Sizing 4 §5: the height the ratio transfers to the width settled
    // above, in content-box terms — `width: 200px; aspect-ratio: 16/9` is
    // 112.5 high where its lines are 20. Taller content keeps its own height
    // (the transfer is a floor, not a clip), and the min/max-height clamps
    // below still win over both. Computed once for the self-collapsing path
    // and section 4, both of which run after the children.
    float ratio_content_height = -1.0f;
    if (!ignore_own_width && !s.is_out_of_flow() && !s.is_floated() &&
        s.height < 0.0f && !s.height_fit_content &&
        s.height_keyword == SizeKeyword::None) {
        float rn = 0.0f;
        float rd = 1.0f;
        if (preferred_ratio(s, rn, rd)) {
            bool width_definite;
            if (s.width >= 0.0f) {
                width_definite = s.width_percent == kNoPercent || !cb_intrinsic;
            } else {
                width_definite = !width_from_measure && !cb_intrinsic;
            }
            if (width_definite) {
                ratio_content_height = transferred_content_height(
                    dimensions.content.width, h_padding_border, v_padding_border,
                    rn, rd, s.box_sizing);
            }
        }
    }

    // Resolve the horizontal block equation for in-flow block-level boxes
    // (CSS 2.1 §10.3.3).
    resolve_in_flow_horizontal_margins(*this, containing_width);

    // A definite height gives descendants a basis for percentage heights.
    const float definite_height =
        (s.height >= 0.0f)
            ? ((s.box_sizing == BoxSizing::BorderBox)
                   ? std::max(0.0f, s.height - v_padding_border)
                   : s.height)
            : -1.0f;

    // 2. Layout Children, placing floats and propagating the float context,
    //    collapsing vertical margins per CSS 2.1 §8.3.1.
    const bool has_positive_min_height =
        s.min_height > 0.0f &&
        ((s.box_sizing == BoxSizing::BorderBox) ? (s.min_height - v_padding_border > 0.0f) : true);
    const bool can_collapse_top =
        !blocks_collapse && !inline_axis_margins &&
        dimensions.border.top == 0.0f && dimensions.padding.top == 0.0f;
    const bool bottom_edge_is_open =
        !blocks_collapse && !inline_axis_margins &&
        dimensions.border.bottom == 0.0f && dimensions.padding.bottom == 0.0f;
    const bool can_collapse_bottom_base =
        bottom_edge_is_open && s.height < 0.0f && !has_positive_min_height;

    float y_cursor = 0.0f;
    bool has_non_empty_child = false;
    bool top_collapse_broken = false;
    bool pending_has_clearance = false;
    MarginStrut pending_margin{};
    MarginStrut top_collapsed_through{};
    float_bands.clear();
    std::optional<FloatPlacementIndex> placement_index;

    // `float_bands` holds the bands that can intrude on something. A band
    // of no height covers no position, so no question about a position is
    // ever answered by it. Before indexing, every float looked at every
    // band: with these kept, 200,000 empty floats took 20 seconds. What
    // such a band is still counted for is noted here as the floats are placed:
    // that this box has floats at all, and where the lowest float of each
    // side ends (for `clear`, and for the height of a box that contains its
    // floats).
    bool has_floats = false;
    float lowest_float = -1.0f;         // bottom of the lowest float; -1 without one, as clearance_y says it
    float lowest_left_float = -1.0f;
    float lowest_right_float = -1.0f;
    // Every band this box placed itself: its own floats, and the floats a block
    // child reached past its bottom (below). Inherited bands are not in it.
    std::vector<FloatBand> placed_here;
    auto add_band = [&](const FloatBand& band) {
        has_floats = true;
        lowest_float = std::max(lowest_float, band.bottom);
        if (band.left > 0.0f) lowest_left_float = std::max(lowest_left_float, band.bottom);
        if (band.right > 0.0f) lowest_right_float = std::max(lowest_right_float, band.bottom);
        if (band.bottom > band.top) {
            float_bands.push_back(band);
            placement_index->add(band);
            placed_here.push_back(band);
        }
    };
    // CSS 2.1 §9.5: a float of a block child that reaches below that child is
    // in this box's formatting context, so the lines after it are shortened by
    // it too. A box with no floats of its own takes its inherited bands in
    // first, as the inline pass does, so that they keep shortening those lines.
    auto add_escaped_band = [&](const FloatBand& band) {
        if (!placement_index) placement_index.emplace(dimensions.content.width);
        if (!has_floats && inherited_bands && !inherited_bands->empty()) {
            for (FloatBand inherited : *inherited_bands) {
                inherited.top += inherited_bands_offset_y;
                inherited.bottom += inherited_bands_offset_y;
                float_bands.push_back(inherited);
            }
        }
        add_band(band);
    };
    // The escaping bands of this box, for its parent (see `escaping_bands`).
    auto export_escapes = [&]() {
        escaping_bands.clear();
        if (establishes_bfc()) return;
        const float border_bottom = dimensions.content.height + dimensions.padding.bottom + dimensions.border.bottom;
        for (const FloatBand& band : placed_here) {
            if (band.bottom > border_bottom) escaping_bands.push_back(band);
        }
    };

    // CSS 2.1 §9.5.1: "The top of a floated box is aligned with the top of the
    // current line box". A float that follows a run of this box's own inline
    // content comes on that run's last line box when it fits there, after the
    // line's content and the floats already on it; the run is laid out around
    // it. The run was laid out before the float was placed, so it is laid out
    // again, once, when the floats placed on it are all placed. A float that
    // does not fit on the line is shifted down to the line box after the run.
    LayoutBox* inline_run = nullptr;   // the last in-flow child, when it is an anonymous block with lines
    float inline_run_top = 0.0f;       // its border-box top, from this box's content origin
    float inline_run_taken = 0.0f;     // width of the floats put on its last line since it was laid out
    bool inline_run_dirty = false;     // a float was placed on it
    auto relayout_inline_run = [&]() {
        if (!inline_run || !inline_run_dirty) return;
        const ComputedStyle& rs = *inline_run->style;
        inline_run->inherited_bands = has_floats ? &float_bands : inherited_bands;
        inline_run->inherited_bands_offset_y =
            (has_floats ? 0.0f : inherited_bands_offset_y) + inline_run_top +
            rs.border_width.top + rs.padding.top;
        inline_run->mark_needs_layout();
        inline_run->layout(dimensions.content.width, definite_height);
        const float run_x = dimensions.content.x + inline_run->dimensions.margin.left +
                            inline_run->dimensions.border.left + inline_run->dimensions.padding.left;
        const float run_y = dimensions.content.y + inline_run_top +
                            inline_run->dimensions.border.top + inline_run->dimensions.padding.top;
        inline_run->shift_position(run_x - inline_run->dimensions.content.x,
                                   run_y - inline_run->dimensions.content.y);
        y_cursor = inline_run_top + inline_run->dimensions.border_box().height;
        pending_margin = inline_run->collapsed_margin_bottom;
        pending_has_clearance = inline_run->bottom_margin_has_clearance;
        inline_run_dirty = false;
        inline_run_taken = 0.0f;
    };

    for (auto& child : children) {
        // Keep the style object of this iteration alive: `child->layout`
        // below may re-resolve the box's percentages and, when the resolved
        // values differ, `resolve_percentages` builds a new style and drops
        // this one — a reference taken here would read freed memory at the
        // clearance read below (the asan suite's heap-use-after-free on a
        // flex item re-laid at a new width).
        const std::shared_ptr<const ComputedStyle> cs_keep_alive = child->style;
        const ComputedStyle& cs = *cs_keep_alive;
        // The marker box of a `list-item` is out of the flow (CSS Lists 3):
        // it neither joins the runs of this block nor ends them, and
        // `resolve_list_markers` places it after the layout.
        if (child->is_marker) continue;
        if (!cs.is_floated()) relayout_inline_run();
        if (cs.is_out_of_flow()) {
            // CSS 2.1 §10.6.4: before handing this box to the out-of-flow pass,
            // record where the flow would have put it. This loop is the only
            // place that knows the cursor while the box is still among its
            // siblings, and the pass runs later, once the document body has
            // been placed. Out-of-flow margins do not collapse (§8.3.1), so the
            // cursor plus the margin still pending from the sibling before it is
            // the whole answer; the box's own margin is added by the pass, which
            // has the resolved dimensions. Stored relative to this box's content
            // origin because a box inside an absolutely positioned box is placed
            // before that box's own children are laid out, so the parent moves
            // after the record is made.
            // No line has given this box a pen: the block-start edge is its
            // static x (`resolve_out_of_flow_positions` answers which edge),
            // and -1 says so.
            child->static_offset_x = -1.0f;
            child->static_offset_y = y_cursor + pending_margin.value();
            continue; // Handled in out-of-flow pass
        }
        if (cs.is_table_column() || cs.is_table_column_group()) {
            child->dimensions.content = Rect(dimensions.content.x, dimensions.content.y, 0.0f, 0.0f);
            continue;
        }

        // --- floated children are taken out of the normal flow -------------
        if (cs.is_floated()) {
            child->layout_float(dimensions.content.width, definite_height);

            const float margin_box_w = child->dimensions.margin_box().width;
            const float margin_box_h = child->dimensions.margin_box().height;
            const float inset_x = child->dimensions.margin.left + child->dimensions.border.left +
                                  child->dimensions.padding.left;

            // Place at the first fitting band edge (CSS 2.1 9.5.1). Between two
            // collapsing margins, the float sits at the hypothetical empty
            // block's top border edge.
            if (!placement_index) placement_index.emplace(dimensions.content.width);
            float float_y0 = (!has_non_empty_child && can_collapse_top && !top_collapse_broken)
                                 ? 0.0f
                                 : (y_cursor + pending_margin.value());
            FloatPlacement placement;
            bool on_run_line = false;
            if (inline_run) {
                // The line box the float comes on is the run's last one, as
                // the run was laid out before any float was placed on it. The
                // float is on that line only if it fits there: after the
                // line's content, and beside the floats already on it.
                const LineBox& line = inline_run->line_boxes.back();
                const float line_top = line.rect.y - dimensions.content.y;
                // A float can be placed at the start of this line even when
                // preceding inline content occupies its width: relayout moves
                // that content beside the float. Subtracting line.rect.width
                // here counted the text as unavailable before the relayout,
                // sending a 40px image below a 10px marker in a 50px
                // inline-block (Chromium instead floats it at y=0 and moves
                // the marker to x=40).
                // A float taller than this block must not displace its line;
                // retain the old available-width test for that case. It is the
                // ordinary float that can reflow the line around itself.
                const bool taller_than_block =
                    definite_height > 0.0f && margin_box_h > definite_height;
                const float room = dimensions.content.width - line.left_intrusion -
                                   line.right_intrusion -
                                   (taller_than_block ? line.rect.width : 0.0f);
                placement = placement_index->place(line_top, margin_box_w);
                // The widths are sums of measured pieces, so a line that is
                // filled to the last hundredth of a pixel by what it holds
                // and the float is not a line the float does not fit on.
                on_run_line = placement.top == line_top &&
                              margin_box_w + inline_run_taken <= room + 0.001f;
                if (on_run_line) {
                    float_y0 = line_top;
                } else {
                    // Shifted down to the line box after the run: the floats
                    // already on the line are laid out around first, for the
                    // run's height is what the float is placed under.
                    relayout_inline_run();
                    float_y0 = y_cursor + pending_margin.value();
                    placement = placement_index->place(float_y0, margin_box_w);
                }
            } else {
                placement = placement_index->place(float_y0, margin_box_w);
            }
            const float float_top = placement.top;
            const float left_intrusion = placement.left_intrusion;
            const float right_intrusion = placement.right_intrusion;

            float float_x;
            if (cs.float_type == FloatType::Left) {
                float_x = dimensions.content.x + left_intrusion + inset_x;
                add_band(FloatBand{float_top, float_top + margin_box_h,
                                   left_intrusion + margin_box_w, 0.0f});
            } else {
                float_x = dimensions.content.x + dimensions.content.width - right_intrusion -
                          margin_box_w + inset_x;
                add_band(FloatBand{float_top, float_top + margin_box_h,
                                   0.0f, right_intrusion + margin_box_w});
            }

            const float float_y = dimensions.content.y + float_top +
                                  child->dimensions.margin.top + child->dimensions.border.top +
                                  child->dimensions.padding.top;
            child->shift_position(float_x - child->dimensions.content.x,
                                  float_y - child->dimensions.content.y);
            // CSS 2.1 §9.4.3: the flow's place is the float's, and its
            // relative insets move what is painted of it from there, as they
            // do a block's (finding 1175).
            if (cs.position == Position::Relative) {
                const auto [rdx, rdy] = relative_insets(cs, dimensions.content.width, definite_height);
                child->shift_position(rdx, rdy);
                child->relative_offset_x = rdx;
                child->relative_offset_y = rdy;
            }
            if (on_run_line && margin_box_h > 0.0f) {
                // A float with no height covers no line: the run stays as it is.
                inline_run_taken += margin_box_w;
                inline_run_dirty = true;
            }
            continue;  // floats never advance the flow cursor
        }

        const bool at_parent_top = !has_non_empty_child && can_collapse_top && !top_collapse_broken;
        const float clear_to = cs.clear_type == ClearType::Both  ? lowest_float
                             : cs.clear_type == ClearType::Left  ? lowest_left_float
                             : cs.clear_type == ClearType::Right ? lowest_right_float
                                                                 : -1.0f;

        // --- inline content wraps around this box's floats ------------------
        const std::vector<FloatBand>* child_bands = has_floats ? &float_bands : inherited_bands;
        child->inherited_bands = child_bands;
        float est_border_top = 0.0f;
        if (!at_parent_top) {
            MarginStrut est = pending_margin;
            est.append(cs.margin_top_auto ? 0.0f : cs.margin.top);
            est_border_top = y_cursor + est.value();
        }
        if (cs.clear_type != ClearType::None && clear_to > est_border_top) {
            est_border_top = clear_to;
        }
        child->inherited_bands_offset_y =
            ((has_floats || s.is_out_of_flow()) ? 0.0f : inherited_bands_offset_y) +
            est_border_top + cs.border_width.top + cs.padding.top;

        // The width this child gets is the one just settled above; hand its
        // own children the same definite-or-measured answer (CSS Sizing 4 §5,
        // row 155).
        child->width_intrinsic = self_width_intrinsic;
        child->layout(dimensions.content.width, definite_height);

        MarginStrut combined = pending_margin;
        // It is the *leading* child the quirk is about, and the parent's own
        // top edge may be closed by a border or padding: the browser still
        // ignores the default margin there (`<body style="padding:1px">` puts
        // the paragraph at 1, not at 17).
        //
        // It is only the chain that reaches the *body's* top: the rules are
        // written for `body` (HTML rendering §2.42), and a margin that does not
        // collapse up to the body -- stopped by a border, a padding, an
        // independent formatting context on the way, which is what
        // `at_parent_top` means -- is an ordinary margin and is kept. A
        // bordered two-column container is exactly that case: the browser puts
        // its paragraph at 26 (8 + 2 + 16), and dropping the margin read 10
        // (Phase 1070, the landing session's `cols 2 border`).
        const bool leading_quirks_box =
            !has_non_empty_child && quirks_box_drops_its_margin(child.get());
        if (!leading_quirks_box)
            combined.append(child->collapsed_margin_top);
        const float hypothetical_border_top = at_parent_top ? 0.0f : (y_cursor + combined.value());
        // The child's own layout may have re-resolved its percentages against
        // the width it was given and replaced its style (`resolve_percentages`,
        // the `updated != *style` branch), which the `cs` this loop bound
        // above the call no longer names: a flex item's second layout (Phase
        // 1273) makes that happen. Read through the box, as the auto margins
        // below do; `clear_type` is not one of the fields the resolution
        // changes, so `clear_to` above still answers it.
        const bool has_clearance =
            (child->style->clear_type != ClearType::None) && (clear_to > hypothetical_border_top);

        float child_border_top = 0.0f;
        if (child->margin_self_collapsing) {
            if (has_clearance) {
                child_border_top = clear_to;
            } else {
                // CSS 2.1 §8.3.1: when a self-collapsing block's margins collapse
                // with its parent's top margin, its top border edge matches the
                // parent's; otherwise it sits where it would if it had a non-zero
                // bottom border (using `collapsed_margin_top`, before merging its
                // own bottom margin into `pending_margin`).
                child_border_top = at_parent_top ? 0.0f : (y_cursor + combined.value());
                // A quirks-mode body also ignores an empty leading box's margin:
                // it stands at the body's margin, at 0 here.
                pending_margin.append(leading_quirks_box
                                          ? MarginStrut{}
                                          : child->collapsed_margin_bottom);
            }
        } else {
            if (has_clearance) {
                child_border_top = clear_to;
            } else if (at_parent_top) {
                top_collapsed_through = combined;
                child_border_top = 0.0f;
            } else {
                child_border_top = y_cursor + combined.value();
            }
        }

        // Auto margins for block-level flex/grid children (html root case): body with display:flex/grid and margin:auto was previously handled as document root via place_document_body. Now inside html, resolve its horizontal auto margins here after its own layout has computed its content width.
        // A block-level **picture** is a block for this too: `margin: 0 auto`
        // on a 40 wide picture in a 300px block centres it at 130, which is
        // what Chromium 158 does. `ImageNode` was not in this list, so the two
        // auto margins stayed 0 and the picture sat at 0.
        // ... and not across a vertical mode's block axis, where `margin-left`
        // and `margin-right` are the block-axis margins and are not solved
        // against this box's inline size (CSS Writing Modes 3 §7.1): Chromium
        // 158 puts a 40px box with `margin-left: auto; margin-right: auto` in a
        // 300px `vertical-rl` box at 260, with both used margins 0.
        if (!block_axis_vertical &&
            (child->box_type == BoxType::FlexNode || child->box_type == BoxType::GridNode ||
             child->box_type == BoxType::BlockNode || child->box_type == BoxType::ImageNode) &&
            (child->style->margin_left_auto || child->style->margin_right_auto ||
             child->style->margin_top_auto || child->style->margin_bottom_auto)) {
            float child_h_pb = child->dimensions.border.left + child->dimensions.border.right + child->dimensions.padding.left + child->dimensions.padding.right;
            float child_fixed = 0.0f;
            if (!child->style->margin_left_auto) child_fixed += child->dimensions.margin.left;
            if (!child->style->margin_right_auto) child_fixed += child->dimensions.margin.right;
            float child_remaining = std::max(0.0f, dimensions.content.width - (child->dimensions.content.width + child_h_pb + child_fixed));
            if (child->style->margin_left_auto && child->style->margin_right_auto) {
                child->dimensions.margin.left = child_remaining / 2.0f;
                child->dimensions.margin.right = child_remaining / 2.0f;
            } else if (child->style->margin_left_auto) {
                child->dimensions.margin.left = child_remaining;
            } else if (child->style->margin_right_auto) {
                child->dimensions.margin.right = child_remaining;
            }
            // The solved margins are the used ones for CSSOM's resolved value
            // (row 825, Phase 1291).
            if (child->node && child->node->is_element()) {
                child->node->as_element()->set_used_margins(
                    child->dimensions.margin.left, child->dimensions.margin.top,
                    child->dimensions.margin.right, child->dimensions.margin.bottom);
            }
        }
        float new_x = dimensions.content.x +
                      child->dimensions.margin.left +
                      child->dimensions.border.left +
                      child->dimensions.padding.left;

        float new_y = dimensions.content.y + child_border_top +
                      child->dimensions.border.top +
                      child->dimensions.padding.top;

        // Relative positioning offset
        const ComputedStyle& post_cs = *child->style;
        child->relative_offset_x = 0.0f;
        child->relative_offset_y = 0.0f;
        if (post_cs.position == Position::Relative) {
            const auto inset = post_cs.used_insets(dimensions.content.width, std::max(0.0f, definite_height));
            if (post_cs.has_left) { new_x += inset.left; child->relative_offset_x = inset.left; }
            else if (post_cs.has_right) { new_x -= inset.right; child->relative_offset_x = -inset.right; }
            if (post_cs.has_top) { new_y += inset.top; child->relative_offset_y = inset.top; }
            else if (post_cs.has_bottom) { new_y -= inset.bottom; child->relative_offset_y = -inset.bottom; }
        }

        float dx = new_x - child->dimensions.content.x;
        float dy = new_y - child->dimensions.content.y;
        child->shift_position(dx, dy);

        if (child->margin_self_collapsing) {
            if (has_clearance) {
                // CSS 2.1 §9.5.2: clearance is placed above the clearing element's
                // top margin, so its self-collapsed margin starts at
                // `clear_to - collapsed_margin_top` rather than `clear_to`.
                y_cursor = child_border_top - child->collapsed_margin_top.value();
                has_non_empty_child = true;
                top_collapse_broken = true;
                pending_margin = child->collapsed_margin_bottom;
                pending_has_clearance = true;
            }
        } else {
            if (has_clearance) top_collapse_broken = true;
            y_cursor = child_border_top + child->dimensions.border_box().height;
            has_non_empty_child = true;
            pending_margin = child->collapsed_margin_bottom;
            pending_has_clearance = child->bottom_margin_has_clearance;
        }

        // A block child's floats that reach below it are in this box's
        // formatting context: the child is where it is now, so they are moved
        // from its coordinates to this box's (the child's content origin, and
        // the right edge, which is measured from this box's right edge).
        if (!child->escaping_bands.empty() && !child->style->is_out_of_flow()) {
            const float dx = child->dimensions.content.x - dimensions.content.x;
            const float dy = child->dimensions.content.y - dimensions.content.y;
            const float right_gap = (dimensions.content.x + dimensions.content.width) -
                                    (child->dimensions.content.x + child->dimensions.content.width);
            for (FloatBand band : child->escaping_bands) {
                band.top += dy;
                band.bottom += dy;
                if (band.left > 0.0f) band.left += dx;
                if (band.right > 0.0f) band.right += right_gap;
                add_escaped_band(band);
            }
        }

        // A float that follows comes on this run's last line box when it fits
        // there (CSS 2.1 §9.5.1); any other child ends the run.
        if (child->box_type == BoxType::AnonymousBlock && !child->line_boxes.empty()) {
            inline_run = child.get();
            inline_run_top = child_border_top;
        } else {
            inline_run = nullptr;
        }
        inline_run_dirty = false;
        inline_run_taken = 0.0f;
    }
    relayout_inline_run();

    // 3. Self-collapsing block check (CSS 2.1 §8.3.1): top and bottom margins
    //    are adjoining when the block establishes no BFC, has no vertical
    //    border/padding, height is auto or 0, min-height is 0, and every
    //    in-flow child is itself self-collapsing with no clearance.
    //    `collapsed_margin_top` holds the top-only strut (as if a non-zero
    //    bottom border existed) for CSS 2.1 §8.3.1 border-edge placement;
    //    `collapsed_margin_bottom` holds the full self-collapsed strut.
    // An empty box whose `aspect-ratio` transfers a height to its settled
    // width does **not** collapse through: Chromium 158 gives `<div
    // style="width:200px; aspect-ratio:16/9"></div>` a112.5 height that its
    // next sibling sits under, not the 0 a collapsing auto-height box has —
    // so the ratio case falls into the normal flow below (row 155).
    if (!has_non_empty_child && can_self_collapse_base && ratio_content_height < 0.0f) {
        dimensions.content.height = 0.0f;
        MarginStrut top_only{};
        top_only.append(dimensions.margin.top);
        top_only.append(pending_margin);
        MarginStrut full_strut = top_only;
        full_strut.append(dimensions.margin.bottom);
        collapsed_margin_top = top_only;
        collapsed_margin_bottom = full_strut;
        has_collapsed_margins = true;
        margin_self_collapsing = true;
        bottom_margin_has_clearance = false;
        export_escapes();
        return;
    }

    margin_self_collapsing = false;
    collapsed_margin_top = MarginStrut{};
    collapsed_margin_top.append(dimensions.margin.top);
    if (can_collapse_top && !top_collapse_broken) {
        if (has_non_empty_child) {
            collapsed_margin_top.append(top_collapsed_through);
        } else {
            collapsed_margin_top.append(pending_margin);
        }
    }

    // Phase 1648: the two sizes a box in a vertical mode takes from what it
    // holds. The block size is the children's margin boxes added across the
    // page -- the box is not as wide as its containing block -- and the inline
    // size is the tallest of them, since lines of the mode stack right to left
    // rather than down the page. Chromium 158: a `vertical-rl` div holding a
    // 40 by 20 box and a 30 by 10 one is 70 by 20, with children 5px of margin
    // 50 by 30 and 30 by 10 apiece. Out-of-flow boxes, floats and the marker
    // boxes of list items are not in that flow and are not counted.
    float vertical_block_extent = 0.0f;
    float vertical_inline_extent = 0.0f;
    if (block_axis_vertical) {
        for (auto& child : children) {
            if (!child->style) continue;
            const ComputedStyle& ccs = *child->style;
            if (child->is_marker || ccs.is_out_of_flow() || ccs.is_floated() ||
                ccs.is_table_column() || ccs.is_table_column_group()) {
                continue;
            }
            const Rect child_margin_box = child->dimensions.margin_box();
            vertical_block_extent += child_margin_box.width;
            vertical_inline_extent = std::max(vertical_inline_extent, child_margin_box.height);
        }
        if (block_size_from_content) {
            dimensions.content.width = vertical_block_extent;
            apply_width_clamps();
        }
        // CSS 2.1 §10.3.3's `auto` rule, and only that rule: where the
        // containing block is horizontal, the box's horizontal margins are on
        // its inline axis, so an `auto` one takes the free space -- but the
        // leftover of a pair both stated belongs to no margin, as on a block
        // axis. Chromium 158 gives `margin: 0 auto` on a 40px box in an 800px
        // body 380 each and `margin: 0 10px` 10 each, where the equation gave
        // the second pair 750 on the end margin. The width has to be settled
        // first, which is why this is here and not in the equation.
        if (!parent_inline_axis_margins &&
            (s.margin_left_auto || s.margin_right_auto)) {
            const float border_width = dimensions.content.width + h_padding_border;
            float fixed_margins = 0.0f;
            if (!s.margin_left_auto) fixed_margins += dimensions.margin.left;
            if (!s.margin_right_auto) fixed_margins += dimensions.margin.right;
            const float free_space =
                std::max(0.0f, containing_width - (border_width + fixed_margins));
            if (s.margin_left_auto && s.margin_right_auto) {
                dimensions.margin.left = free_space / 2.0f;
                dimensions.margin.right = free_space / 2.0f;
            } else if (s.margin_left_auto) {
                dimensions.margin.left = free_space;
            } else {
                dimensions.margin.right = free_space;
            }
            if (node && node->is_element()) {
                node->as_element()->set_used_margins(
                    dimensions.margin.left, dimensions.margin.top,
                    dimensions.margin.right, dimensions.margin.bottom);
            }
        }
    }

    bool bottom_collapses_with_child = false;
    if (can_collapse_bottom_base && !pending_has_clearance) {
        if (has_non_empty_child) {
            bool max_h_clamps = false;
            if (s.max_height >= 0.0f) {
                float max_h = (s.box_sizing == BoxSizing::BorderBox)
                                  ? std::max(0.0f, s.max_height - v_padding_border)
                                  : s.max_height;
                max_h_clamps = (y_cursor > max_h);
            }
            bottom_collapses_with_child = !max_h_clamps;
        } else if (!can_collapse_top || top_collapse_broken) {
            bottom_collapses_with_child = true;
        }
    }

    // CSS 2.1 §10.6.3: when the bottom edge is open (non-BFC, zero bottom
    // border/padding, no trailing clearance), auto height ends at the last
    // child's bottom border edge (`y_cursor`) even if `min-height`/`max-height`
    // later clamps the box or stops bottom margin collapse.
    // A fragmentation context ends its last fragment at the content's edge, so
    // the last child's bottom margin is not part of the height (CSS Multi-column
    // 1 §7.1). With the collapse stopped above, this is what makes
    // `<div style="columns:2">` around one paragraph of `margin:16px 0` 35 high
    // -- the top margin inside, the bottom one outside. (Phase 1070)
    const bool include_bottom_margin_in_auto_height =
        (!bottom_edge_is_open || pending_has_clearance) && !is_fragmentation_context;
    float auto_height = 0.0f;
    if (has_non_empty_child) {
        auto_height = include_bottom_margin_in_auto_height
                          ? (y_cursor + pending_margin.value())
                          : y_cursor;
    } else if ((can_collapse_top && !top_collapse_broken) || !include_bottom_margin_in_auto_height) {
        auto_height = 0.0f;
    } else {
        auto_height = pending_margin.value();
    }
    auto_height = std::max(0.0f, auto_height);
    // In a vertical mode the inline size is the content's extent across the
    // axis the lines stack on, not the height the horizontal stacking above
    // found: `vertical-rl` over a 60-tall box and a 25-tall one is 60 tall
    // (Chromium 158), and neither is it as tall as the containing block.
    if (block_axis_vertical && s.height < 0.0f) {
        auto_height = vertical_inline_extent;
    }

    collapsed_margin_bottom = MarginStrut{};
    collapsed_margin_bottom.append(dimensions.margin.bottom);
    if (bottom_collapses_with_child) {
        collapsed_margin_bottom.append(pending_margin);
    }
    has_collapsed_margins = true;
    bottom_margin_has_clearance = false;

    // 4. Content Height with BoxSizing & Min/Max constraints
    if (s.height >= 0.0f) {
        if (s.box_sizing == BoxSizing::BorderBox) {
            dimensions.content.height = std::max(0.0f, s.height - v_padding_border);
        } else {
            dimensions.content.height = s.height;
        }
    } else {
        dimensions.content.height = auto_height;
        // CSS Sizing 4 §5: the ratio's transfer is a floor under the content
        // — `width: 200px; aspect-ratio: 16/9` around one 20px line is 112.5
        // high, and around a 300px child still 300 (row 155).
        if (ratio_content_height >= 0.0f) {
            dimensions.content.height =
                std::max(dimensions.content.height, ratio_content_height);
        }
    }

    // A block formatting context contains its floats: an *auto* height grows
    // to the lowest one. A box whose height is not `auto` is that high and the
    // float inside it overflows: CSS 2.1 10.6.3 and 10.6.5 give the box the
    // height its style says, and 10.6.6 contains the float only so far as the
    // height is auto (Chromium 158: 10, not 30, for `height:10px` over a 30px
    // float, for a float, an `overflow` box and an inline-block alike).
    if (has_floats && establishes_bfc() && s.height < 0.0f) {
        dimensions.content.height = std::max(dimensions.content.height, std::max(0.0f, lowest_float));
    }

    // The maximum is applied before the minimum so that an over-constrained
    // pair answers the minimum (CSS 2.1 §10.4): `min-height: 40px;
    // max-height: 20px` is 40 in Chromium 158, and was 20 here.
    if (s.max_height >= 0.0f) {
        float max_h = (s.box_sizing == BoxSizing::BorderBox) ?
            std::max(0.0f, s.max_height - v_padding_border) : s.max_height;
        dimensions.content.height = std::min(dimensions.content.height, max_h);
    }
    if (s.min_height >= 0.0f) {
        float min_h = (s.box_sizing == BoxSizing::BorderBox) ?
            std::max(0.0f, s.min_height - v_padding_border) : s.min_height;
        dimensions.content.height = std::max(dimensions.content.height, min_h);
    }

    // CSS Writing Modes 3 §3.1 and §6.5: in a vertical writing mode the block
    // axis runs across the page, so the block-level boxes in this box's flow
    // are stacked from its block-start edge -- the right edge for `vertical-rl`,
    // the left one for `vertical-lr` -- and each one sits at this box's inline
    // start, which is the top. Chromium 158 lays
    // `<div style="width:300px;height:100px;writing-mode:vertical-rl">
    // <div style="width:40px;height:20px"></div><div style="width:30px;
    // height:10px"></div></div>` out with the children's left edges at 260 and
    // 230, both at the top; this engine had them at 0 and 0, 0 and 20, one
    // under the other, because the loop above stacks every box down the page.
    //
    // Everything above resolved this box's own sizes and the block stacking
    // that the horizontal axis would give the children, so the placement is
    // done again here, over the same children, along the other axis: each
    // child's block-start margin is the physical one on its block-start side
    // (§7.1 -- `margin-right` in `vertical-rl`), and the cursor advances by the
    // child's margin box across.
    //
    // What this covers, and what it does not: a box that holds no float of its
    // own. Its two sizes are settled by now -- stated, or taken from the
    // content (Phase 1648) -- so the cursor starts at the edge the box really
    // has. A float inside the mode, the lines of a box that holds text (the
    // inline formatting context still sets them along the horizontal axis, and
    // the painter still draws every run to the right), and the `sideways-`
    // modes are row 990's next phases.
    if (block_axis_vertical && !has_floats) {
        const float block_start = block_start_is_right
                                      ? dimensions.content.x + dimensions.content.width
                                      : dimensions.content.x;
        float block_cursor = block_start;
        for (auto& child : children) {
            if (!child->style) continue;
            const ComputedStyle& ccs = *child->style;
            if (child->is_marker || ccs.is_out_of_flow() || ccs.is_floated() ||
                ccs.is_table_column() || ccs.is_table_column_group()) {
                continue;  // not in this box's flow; placed by their own pass
            }
            const Rect child_border = child->dimensions.border_box();
            const float border_x =
                block_start_is_right
                    ? block_cursor - child->dimensions.margin.right - child_border.width
                    : block_cursor + child->dimensions.margin.left;
            const float inline_start =
                dimensions.content.y + child->dimensions.margin.top;
            const float content_x = border_x + child->dimensions.border.left +
                                    child->dimensions.padding.left;
            const float content_y = inline_start + child->dimensions.border.top +
                                    child->dimensions.padding.top;
            child->shift_position(content_x - child->dimensions.content.x,
                                  content_y - child->dimensions.content.y);
            block_cursor += (block_start_is_right ? -1.0f : 1.0f) *
                            child->dimensions.margin_box().width;
        }
    }
    export_escapes();
}

namespace {

AlignItems resolve_item_align(AlignSelf self, AlignItems container_default) {
    switch (self) {
        case AlignSelf::Stretch:   return AlignItems::Stretch;
        case AlignSelf::FlexStart: return AlignItems::FlexStart;
        case AlignSelf::FlexEnd:   return AlignItems::FlexEnd;
        case AlignSelf::Center:    return AlignItems::Center;
        case AlignSelf::Auto:
        default:                   return container_default;
    }
}

// A grid item whose `width` is `auto` and whose alignment in its track is not
// `stretch` is as wide as its content, not as wide as the track: the
// alignment then places that box in the track (CSS Box Alignment 3 §6; CSS
// Grid 1 §6.6). A replaced element and an iframe keep their own sizing,
// which `item_lays_out_at_its_area` already leaves alone.
// The first line box in flow under `box`, with the relative offsets of
// the boxes between them accumulated -- the walk
// `layout_inline_formatting_context` makes for an inline-block's own
// baseline, needed here where no line layout is running.
static std::optional<std::pair<const LineBox*, float>>
grid_first_line_in_flow(const LayoutBox& box) {
    if (!box.line_boxes.empty()) return std::pair<const LineBox*, float>{&box.line_boxes.front(), 0.0f};
    for (const auto& ch : box.children) {
        if (!ch || !ch->style) continue;
        if (ch->style->is_out_of_flow() || ch->style->is_floated()) continue;
        if (auto found = grid_first_line_in_flow(*ch)) {
            found->second += ch->relative_offset_y;
            return found;
        }
    }
    return std::nullopt;
}

// A grid item's first baseline, as an offset from its top margin edge:
// the first line's baseline when it has a line, and for a box with
// none (an empty block, a replaced element) its bottom margin edge,
// the synthesized baseline (CSS Align 3 §8.1). Read after the item's
// pass-1 layout, so the line boxes are where that layout put them.
static float grid_item_baseline_offset(const LayoutBox& box) {
    const auto& d = box.dimensions;
    if (const auto found = grid_first_line_in_flow(box)) {
        const float within =
            (found->first->rect.y - d.content.y - found->second) + found->first->baseline;
        return d.margin.top + d.border.top + d.padding.top + within;
    }
    return d.margin_box().height;
}

static bool grid_item_fits_content_width(const LayoutBox& box) {
    auto p = box.parent.lock();
    if (!p || !p->style || !box.style || p->box_type != BoxType::GridNode) return false;
    const ComputedStyle& s = *box.style;
    if (s.is_out_of_flow() || s.is_floated()) return false;
    if (box.box_type == BoxType::ImageNode || box.is_iframe_node()) return false;
    if (s.width >= 0.0f || s.width_percent >= 0.0f || s.width_keyword != SizeKeyword::None) return false;
    return resolve_item_align(s.justify_self, p->style->justify_items) != AlignItems::Stretch;
}

static bool item_lays_out_at_its_area(const LayoutBox& box) {
    auto p = box.parent.lock();
    if (!p || !box.style || !p->style) return false;
    if (p->box_type == BoxType::GridNode) {
        // A keyword `width` is a size of its own and is not stretched over
        // (CSS Grid 1 §6.6, the same `width` beats `stretch` a length is):
        // Chromium 158 lays a grid item with `width: max-content` holding
        // "one two three" out 127.23px wide inside an 800px area.
        if (box.style->width_keyword != SizeKeyword::None) return false;
        return resolve_item_align(box.style->justify_self, p->style->justify_items) ==
               AlignItems::Stretch;
    }
    if (p->box_type == BoxType::FlexNode) {
        const FlexDirection direction = p->style->flex_direction;
        if (direction == FlexDirection::Row || direction == FlexDirection::RowReverse) {
            // The main size: the flex algorithm assigns it, and `layout_flex`
            // places the item's children again at that size.
            return true;
        }
        return resolve_item_align(box.style->align_self, p->style->align_items) ==
               AlignItems::Stretch;
    }
    return false;
}

struct AxisDistribution {
    float start{0.0f};
    float gap{0.0f};
};

AxisDistribution distribute_justify(JustifyContent mode, float remaining,
                                    size_t count, float base_gap) {
    AxisDistribution dist{0.0f, base_gap};
    if (count == 0) return dist;
    float free_space = std::max(0.0f, remaining);
    switch (mode) {
        case JustifyContent::FlexEnd:
            dist.start = free_space;
            break;
        case JustifyContent::Center:
            dist.start = free_space / 2.0f;
            break;
        case JustifyContent::SpaceBetween:
            if (count > 1) {
                dist.gap = base_gap + free_space / static_cast<float>(count - 1);
            }
            break;
        case JustifyContent::SpaceAround: {
            float space = free_space / static_cast<float>(count);
            dist.start = space / 2.0f;
            dist.gap = base_gap + space;
            break;
        }
        case JustifyContent::SpaceEvenly: {
            float space = free_space / static_cast<float>(count + 1);
            dist.start = space;
            dist.gap = base_gap + space;
            break;
        }
        case JustifyContent::FlexStart:
        case JustifyContent::Normal:
        default:
            break;
    }
    return dist;
}

AxisDistribution distribute_align_content(AlignContent mode, float remaining,
                                          size_t count, float base_gap) {
    switch (mode) {
        case AlignContent::FlexStart:
            return distribute_justify(JustifyContent::FlexStart, remaining, count, base_gap);
        case AlignContent::FlexEnd:
            return distribute_justify(JustifyContent::FlexEnd, remaining, count, base_gap);
        case AlignContent::Center:
            return distribute_justify(JustifyContent::Center, remaining, count, base_gap);
        case AlignContent::SpaceBetween:
            return distribute_justify(JustifyContent::SpaceBetween, remaining, count, base_gap);
        case AlignContent::SpaceAround:
            return distribute_justify(JustifyContent::SpaceAround, remaining, count, base_gap);
        case AlignContent::SpaceEvenly:
            return distribute_justify(JustifyContent::SpaceEvenly, remaining, count, base_gap);
        case AlignContent::Stretch:
        default:
            return AxisDistribution{0.0f, base_gap};
    }
}

JustifyContent flip_justify_for_reverse(JustifyContent mode) {
    if (mode == JustifyContent::FlexStart || mode == JustifyContent::Normal) return JustifyContent::FlexEnd;
    if (mode == JustifyContent::FlexEnd) return JustifyContent::FlexStart;
    return mode;
}

// The cross size a flex parent stretched its item to, carried to the one
// re-layout that follows the stretch (row 89's nested container): a single
// slot, set immediately before the child's `layout()` call, consumed at
// `layout_flex`'s entry, and cleared again afterwards in case that call
// returned before reaching it. Thread-local because a worker lays out its
// own document on its own thread.
thread_local float g_stretched_cross = -1.0f;

// An item of a flex container is laid out once at the probe width of pass 1
// (so that its margins, borders, padding and heights are known) and has to be
// laid out again at the size the flex algorithm gives it: `layout()` asks each
// box it reaches whether it is dirty, and the probe pass left every box under
// the item clean, so a block child of the item would keep the container's
// width it was given then (row 106). The whole subtree under the item is
// marked before that second layout runs over it.
void mark_subtree_needs_layout(const std::shared_ptr<LayoutBox>& box) {
    // A worklist, not call-stack recursion: a subtree can be as deep as the
    // parser let the tree be, and Phase 1226's marking of the same shape is
    // iterative for that reason (Virel's trial note on #1273).
    std::vector<std::shared_ptr<LayoutBox>> work{box};
    while (!work.empty()) {
        auto current = std::move(work.back());
        work.pop_back();
        if (!current) continue;
        current->needs_layout = true;
        work.insert(work.end(), current->children.begin(), current->children.end());
    }
}

} // namespace

void LayoutBox::layout_flex(float containing_width) {
    const ComputedStyle& s = *style;
    // The cross size our flex parent stretched us to, recorded for this one
    // pass (row 89): an auto height is then definite for the line sizing
    // below, so our own items stretch to it too. Consumed on entry.
    const float stretched_cross = g_stretched_cross;
    g_stretched_cross = -1.0f;
    float h_padding_border = dimensions.border.left + dimensions.border.right +
                            dimensions.padding.left + dimensions.padding.right;
    float v_padding_border = dimensions.border.top + dimensions.border.bottom +
                            dimensions.padding.top + dimensions.padding.bottom;
    float total_h_spacing = dimensions.margin.left + dimensions.margin.right + h_padding_border;

    // `ignore_own_width` is the box outside saying what its width is: a
    // table's cell in fixed layout, and an item of a flex container whose
    // own `width` the flex algorithm has settled (row 106's second layout).
    // The used width wins over the declared one there, as it does in
    // `layout_block`.
    if (s.width >= 0.0f && !ignore_own_width) {
        if (s.box_sizing == BoxSizing::BorderBox) {
            dimensions.content.width = std::max(0.0f, s.width - h_padding_border);
        } else {
            dimensions.content.width = s.width;
        }
    } else {
        dimensions.content.width = std::max(0.0f, containing_width - total_h_spacing);
    }

    // An inline-level flex container with an auto width is shrink-to-fit
    // (CSS 2.1 §10.3.9): min(max-content, max(min-content, available)). It
    // sits on its parent's line as an atomic box, so it is as wide as its
    // content when that fits and no wider than the space beside it. A
    // block-level flex container (or a width that is declared) keeps the
    // block equation above, and so does one that is itself a flex or grid
    // item: the container's algorithm gives items their main size (CSS
    // Display 3 §2.7 blockifies them).
    const bool is_item_of_a_container = [&]() {
        if (auto p = parent.lock()) {
            return p->box_type == BoxType::FlexNode || p->box_type == BoxType::GridNode;
        }
        return false;
    }();
    if (s.is_atomic_inline() && s.width < 0.0f && !is_item_of_a_container) {
        const float min_content = std::max(
            0.0f, min_content_width(*this, 0.0f) - h_padding_border);
        const float max_content = std::max(
            min_content, max_content_width(*this, 0.0f) - h_padding_border);
        const float available = std::max(0.0f, containing_width - total_h_spacing);
        dimensions.content.width = std::min(max_content, std::max(min_content, available));
    }

    // The maximum is applied before the minimum so that an over-constrained
    // pair answers the minimum (CSS 2.1 §10.4), as the height clamps and the
    // flex algorithm's own clamps already do: Chromium 158 gives
    // `min-width: 160px; max-width: 80px` 160, and the second layout of a
    // flex item (row 106) must keep the width the flex algorithm gave it.
    if (s.max_width >= 0.0f) {
        float max_w = (s.box_sizing == BoxSizing::BorderBox) ?
            std::max(0.0f, s.max_width - h_padding_border) : s.max_width;
        dimensions.content.width = std::min(dimensions.content.width, max_w);
    }
    if (s.max_width_keyword != SizeKeyword::None) {
        // A keyword constraint is the content's own size, and is read in
        // content-box terms whatever `box-sizing` says — measured: `width:
        // 800px; max-width: min-content; border: 1px` is 50.17 wide in
        // Chromium 158 (the 48.17 word plus the two borders), where a length
        // under `border-box` would subtract them. It applies beside a length
        // `width`, and the maximum is applied before the minimum, as the
        // lengths do (CSS 2.1 §10.4).
        // `ignore_width` measures the box's own content where a definite
        // `width` would be read back as the size (`min_content_width` gives a
        // definite width's box that width) — the keyword is what the content
        // needs, not what the width says.
        const float keyword = std::max(
            0.0f, s.max_width_keyword == SizeKeyword::MinContent
                      ? min_content_width(*this, 0.0f, true) - h_padding_border
                      : max_content_width(*this, 0.0f, 0.0f, true) - h_padding_border);
        dimensions.content.width = std::min(dimensions.content.width, keyword);
    }
    if (s.min_width >= 0.0f) {
        float min_w = (s.box_sizing == BoxSizing::BorderBox) ?
            std::max(0.0f, s.min_width - h_padding_border) : s.min_width;
        dimensions.content.width = std::max(dimensions.content.width, min_w);
    }
    if (s.min_width_keyword != SizeKeyword::None) {
        const float keyword = std::max(
            0.0f, s.min_width_keyword == SizeKeyword::MinContent
                      ? min_content_width(*this, 0.0f, true) - h_padding_border
                      : max_content_width(*this, 0.0f, 0.0f, true) - h_padding_border);
        dimensions.content.width = std::max(dimensions.content.width, keyword);
    }

    // Filter in-flow children
    std::vector<std::shared_ptr<LayoutBox>> in_flow;
    for (const auto& child : children) {
        if (child->style->is_out_of_flow()) {
            if (child->static_offset_y < 0.0f) child->static_offset_y = 0.0f;
            continue;
        }
        in_flow.push_back(child);
    }
    // CSS Flexbox 1 §5.4: the items are placed in `order`-modified document
    // order. The sort is stable, so items with equal `order` keep their
    // document order.
    std::stable_sort(in_flow.begin(), in_flow.end(), [](const auto& a, const auto& b) {
        return a->style->flex_order < b->style->flex_order;
    });

    if (in_flow.empty()) {
        float h = (s.height >= 0.0f) ? s.height : std::max(0.0f, stretched_cross);
        if (s.box_sizing == BoxSizing::BorderBox && s.height >= 0.0f) {
            h = std::max(0.0f, h - v_padding_border);
        }
        dimensions.content.height = h;
        return;
    }

    bool is_row = (s.flex_direction == FlexDirection::Row || s.flex_direction == FlexDirection::RowReverse);
    bool is_reverse = (s.flex_direction == FlexDirection::RowReverse || s.flex_direction == FlexDirection::ColumnReverse);
    bool is_multi_line = (s.flex_wrap == FlexWrap::Wrap || s.flex_wrap == FlexWrap::WrapReverse);
    bool is_wrap_reverse = (s.flex_wrap == FlexWrap::WrapReverse);

    float col_gap = s.grid_column_gap > 0.0f ? s.grid_column_gap : s.gap;
    float row_gap = s.grid_row_gap > 0.0f ? s.grid_row_gap : s.gap;

    float container_inner_h = -1.0f;
    if (s.height >= 0.0f) {
        container_inner_h = (s.box_sizing == BoxSizing::BorderBox)
                                ? std::max(0.0f, s.height - v_padding_border)
                                : s.height;
    } else if (stretched_cross >= 0.0f) {
        // Our flex parent stretched our cross size; the auto height is then
        // definite for this pass (row 89's nested container).
        container_inner_h = stretched_cross;
    }

    // Box Alignment 3 §8.3: a percentage gap is a share of the content box
    // in the gap's own axis — `gap: 5%` of a 400px container is 20px, not
    // the raw number `parse_length` had to leave behind (row 89).
    if (s.grid_column_gap_percent != kNoPercent) {
        col_gap = dimensions.content.width * s.grid_column_gap_percent / 100.0f;
    }
    if (s.grid_row_gap_percent != kNoPercent && container_inner_h >= 0.0f) {
        row_gap = container_inner_h * s.grid_row_gap_percent / 100.0f;
    }

    if (is_row) {
        // The flex base size and the hypothetical main size of every item
        // (CSS Flexbox §9.2.3): `flex-basis` when it is a length, `width` behind
        // it when that is set, and the content size (max-content) behind both —
        // clamped by `min-width`/`max-width` with the box-sizing convention
        // layout() applies to `width`. The sizes come first, before anything
        // is laid out: the pass below lays each item at its hypothetical
        // margin-box width, so an item the algorithm does not move is laid
        // once, at the width it keeps — a nest of `display:flex` divs laid
        // every level's item at the split heuristic first and re-laid the
        // whole subtree under it when the algorithm answered differently
        // (Phase 1226's first head timed out the deep pages that way). The
        // item's own percentages are resolved against the container's inner
        // size first (CSS Flexbox 1 §4.2), which is the basis layout() will
        // use for them again behind `width_basis_override`.
        struct FlexItemSize {
            float base{0.0f};     // the flex base size, content-box terms
            float hypo{0.0f};     // the hypothetical main size, content-box terms
            float outer{0.0f};    // the hypothetical margin-box width
            float min_size{0.0f}; // the shrink floor: min-width, content-box terms
            float max_size{-1.0f}; // negative means no maximum
        };
        std::vector<FlexItemSize> sizes(in_flow.size());
        for (size_t i = 0; i < in_flow.size(); ++i) {
            const auto& child = in_flow[i];
            child->resolve_percentages(dimensions.content.width, -1.0f);
            const ComputedStyle& cs = *child->style;
            float h_pb = cs.border_width.left + cs.border_width.right +
                         cs.padding.left + cs.padding.right;
            float h_marg = cs.margin.left + cs.margin.right;
            float base;
            if (cs.flex_basis >= 0.0f || cs.width >= 0.0f) {
                float declared = (cs.flex_basis >= 0.0f) ? cs.flex_basis : cs.width;
                base = (cs.box_sizing == BoxSizing::BorderBox) ? std::max(0.0f, declared - h_pb) : declared;
            } else if (cs.width_keyword != SizeKeyword::None) {
                // A keyword width is the item's base size (CSS Flexbox 1 §4.1
                // takes the `width` for it): `min-content` is the widest word
                // and `max-content` the one line, as the flex container's own
                // auto width reads them.
                base = std::max(0.0f, (cs.width_keyword == SizeKeyword::MinContent
                                           ? min_content_width(*child, 0.0f)
                                           : max_content_width(*child, 0.0f)) -
                                          h_pb);
            } else {
                base = std::max(0.0f, max_content_width(*child, 0.0f) - h_pb);
            }
            float min_size = 0.0f;
            float max_size = -1.0f;
            bool image_auto_min = false;
            if (cs.min_width >= 0.0f) {
                min_size = (cs.box_sizing == BoxSizing::BorderBox) ? std::max(0.0f, cs.min_width - h_pb)
                                                                   : cs.min_width;
            } else if (child->box_type == BoxType::ImageNode &&
                       (child->is_iframe_node() || (child->image && child->image->width > 0))) {
                // The automatic minimum of a replaced flex item is its
                // min-content width (the intrinsic width), capped by a
                // definite preferred width. Eight 50%-wide pictures in a
                // 300px row therefore remain 40px each; a declared 30px width
                // still wins over a 40px intrinsic size. An iframe's image is
                // rasterized after layout, so read its intrinsic width here.
                if (child->is_iframe_node()) {
                    const float intrinsic = child->iframe_intrinsic_width();
                    const float preferred = (cs.width >= 0.0f)
                                                ? ((cs.box_sizing == BoxSizing::BorderBox)
                                                       ? std::max(0.0f, cs.width - h_pb)
                                                       : cs.width)
                                                : intrinsic;
                    min_size = std::min(intrinsic, preferred);
                } else {
                    const float intrinsic = static_cast<float>(child->image->width);
                    const float preferred = cs.width >= 0.0f ? cs.width : intrinsic;
                    min_size = std::max(0.0f, std::min(intrinsic, preferred) - h_pb);
                }
                image_auto_min = true;
            }
            if (cs.max_width >= 0.0f) {
                max_size = (cs.box_sizing == BoxSizing::BorderBox) ? std::max(0.0f, cs.max_width - h_pb)
                                                                   : cs.max_width;
            }
            if (max_size >= 0.0f) {
                if (image_auto_min) min_size = std::min(min_size, max_size);
                max_size = std::max(max_size, min_size);
            }
            float hypo = std::max(base, min_size);
            if (max_size >= 0.0f) hypo = std::min(hypo, max_size);
            sizes[i] = FlexItemSize{base, hypo, hypo + h_pb + h_marg, min_size, max_size};
        }

        // One layout() pass over every in-flow item, at the hypothetical
        // margin-box width the sizing above answered (a declared width where
        // there is one), so margins, borders, padding and heights are
        // resolved — and so an item the algorithm does not move keeps this
        // pass's children, with no second pass over the subtree.
        for (size_t i = 0; i < in_flow.size(); ++i) {
            auto& child = in_flow[i];
            const ComputedStyle& cs = *child->style;
            float child_avail_w = (cs.width >= 0.0f) ? cs.width : sizes[i].outer;
            // CSS Flexbox 1 §4.2: a flex item's own percentage margins,
            // paddings, and widths resolve against the flex container's inner
            // inline size, not against the item's own width. Descendants
            // still resolve against the item's own content width because
            // `width_basis_override` is not inherited.
            const float saved_width_basis = child->width_basis_override;
            child->width_basis_override = dimensions.content.width;
            // The width this item gets is its flex base/hypothetical size —
            // content unless the style declared a width or a basis — so its
            // own children learn whether that width was measured (CSS Sizing
            // 4 §5, row 155).
            child->width_intrinsic = cs.width < 0.0f && cs.flex_basis < 0.0f;
            child->layout(child_avail_w, container_inner_h >= 0.0f ? container_inner_h : -1.0f);
            child->width_basis_override = saved_width_basis;
        }

        struct FlexLine {
            std::vector<std::shared_ptr<LayoutBox>> items;
            std::vector<FlexItemSize> item_sizes; // parallel to items
            float line_items_width{0.0f};         // the hypothetical outer widths summed
            float total_grow{0.0f};               // the clamped grow factors summed
            float max_height{0.0f};
        };

        std::vector<FlexLine> lines;
        if (is_multi_line) {
            // Lines are collected by the hypothetical main size (§8.1), which is
            // the size the item asks for, not the one the equal split gave it.
            FlexLine cur_line;
            for (size_t i = 0; i < in_flow.size(); ++i) {
                const auto& child = in_flow[i];
                const FlexItemSize& size = sizes[i];
                float item_w = size.outer;
                float item_h = child->dimensions.margin_box().height;

                float test_w = cur_line.items.empty()
                                   ? item_w
                                   : (cur_line.line_items_width + (cur_line.items.size() * col_gap) + item_w);

                if (!cur_line.items.empty() && test_w > dimensions.content.width) {
                    lines.push_back(std::move(cur_line));
                    cur_line = FlexLine();
                }

                cur_line.items.push_back(child);
                cur_line.item_sizes.push_back(size);
                cur_line.line_items_width += item_w;
                cur_line.total_grow += std::max(0.0f, child->style->flex_grow);
                cur_line.max_height = std::max(cur_line.max_height, item_h);
            }
            if (!cur_line.items.empty()) {
                lines.push_back(std::move(cur_line));
            }
        } else {
            FlexLine single;
            for (size_t i = 0; i < in_flow.size(); ++i) {
                single.items.push_back(in_flow[i]);
                single.item_sizes.push_back(sizes[i]);
                single.line_items_width += sizes[i].outer;
                single.total_grow += std::max(0.0f, in_flow[i]->style->flex_grow);
                single.max_height = std::max(single.max_height, in_flow[i]->dimensions.margin_box().height);
            }
            lines.push_back(std::move(single));
        }

        // Resolve the flexible lengths of every line (CSS Flexbox §9.7): the
        // gaps come out of the container before any share is computed, positive
        // free space is shared by the grow factors, and negative free space is
        // given up by the shrink factors weighted by the base size, floored at
        // each item's min size, with a floored item's excess redistributed to
        // the rest. This settles the line's cross size before `align-content`
        // distributes cross-axis space across lines (CSS Flexbox §9.3–§9.4).
        std::vector<float> line_cross(lines.size(), 0.0f);
        std::vector<float> line_remaining_w(lines.size(), 0.0f);
        for (size_t li = 0; li < lines.size(); ++li) {
            auto& line = lines[li];
            const size_t n = line.items.size();
            float total_gaps = (n > 1) ? (n - 1) * col_gap : 0.0f;
            float free_space = dimensions.content.width - (line.line_items_width + total_gaps);

            std::vector<float> final_w(n, 0.0f);
            if (free_space > 0.0f && line.total_grow > 0.0f) {
                // Flexbox §9.7: freeze inflexible items, distribute from the
                // flex bases, clamp violations, and repeat with the remaining
                // free space. Factor sums below one intentionally leave space
                // unused; do not normalize those factors up to one.
                std::vector<bool> frozen(n, false);
                float fixed_outer = total_gaps;
                for (size_t i = 0; i < n; ++i) {
                    const auto& size = line.item_sizes[i];
                    fixed_outer += size.outer - size.hypo;
                    final_w[i] = size.base;
                    if (line.items[i]->style->flex_grow <= 0.0f || size.base > size.hypo) {
                        frozen[i] = true;
                        final_w[i] = size.hypo;
                    }
                }
                float initial_free = dimensions.content.width - fixed_outer;
                for (float width : final_w) initial_free -= width;
                for (size_t round = 0; round <= n; ++round) {
                    float remaining = dimensions.content.width - fixed_outer;
                    float factors = 0.0f;
                    for (size_t i = 0; i < n; ++i) {
                        remaining -= frozen[i] ? final_w[i] : line.item_sizes[i].base;
                        if (!frozen[i]) factors += std::max(0.0f, line.items[i]->style->flex_grow);
                    }
                    if (factors <= 0.0f) break;
                    if (factors < 1.0f && std::abs(initial_free * factors) < std::abs(remaining))
                        remaining = initial_free * factors;
                    float violation = 0.0f;
                    std::vector<float> corrections(n, 0.0f);
                    for (size_t i = 0; i < n; ++i) {
                        if (frozen[i]) continue;
                        const auto& size = line.item_sizes[i];
                        const float candidate = size.base + remaining *
                            std::max(0.0f, line.items[i]->style->flex_grow) / factors;
                        float clamped = std::max(candidate, size.min_size);
                        if (size.max_size >= 0.0f) clamped = std::min(clamped, size.max_size);
                        final_w[i] = clamped;
                        corrections[i] = clamped - candidate;
                        violation += corrections[i];
                    }
                    if (std::abs(violation) < 1e-5f) break;
                    bool froze = false;
                    for (size_t i = 0; i < n; ++i) {
                        if (!frozen[i] && ((violation > 0.0f && corrections[i] > 0.0f) ||
                                           (violation < 0.0f && corrections[i] < 0.0f))) {
                            frozen[i] = true;
                            froze = true;
                        }
                    }
                    if (!froze) break;
                }
            } else if (free_space < 0.0f) {
                float unmet = -free_space;
                std::vector<float> given(n, 0.0f);
                std::vector<bool> frozen(n, false);
                for (int round = 0; round <= static_cast<int>(n) && unmet > 1e-4f; ++round) {
                    float weight = 0.0f;
                    for (size_t i = 0; i < n; ++i) {
                        if (!frozen[i]) {
                            weight += std::max(0.0f, line.items[i]->style->flex_shrink) * line.item_sizes[i].base;
                        }
                    }
                    if (weight <= 0.0f) break;
                    float round_deficit = unmet;
                    bool gave = false;
                    for (size_t i = 0; i < n; ++i) {
                        if (frozen[i]) continue;
                        float share = (std::max(0.0f, line.items[i]->style->flex_shrink) * line.item_sizes[i].base) /
                                      weight * round_deficit;
                        float room = std::max(0.0f, line.item_sizes[i].hypo - line.item_sizes[i].min_size - given[i]);
                        float took = std::min(share, room);
                        if (took > 0.0f) {
                            given[i] += took;
                            unmet -= took;
                            gave = true;
                        }
                        if (given[i] >= room - 1e-6f) frozen[i] = true;
                    }
                    if (!gave) break;
                }
                for (size_t i = 0; i < n; ++i) {
                    final_w[i] = std::max(0.0f, line.item_sizes[i].hypo - given[i]);
                }
            } else {
                for (size_t i = 0; i < n; ++i) final_w[i] = line.item_sizes[i].hypo;
            }

            for (size_t i = 0; i < n; ++i) {
                auto& child = line.items[i];
                const float probe_w = child->dimensions.content.width;
                child->dimensions.content.width = final_w[i];
                // Pass 1 laid this item out at a probe width, so everything
                // under it is still laid out for that width: a block child of
                // the item took the flex container's width, and a percentage
                // inside the item resolved against it (row 106). At the final
                // main size the item's contents are laid out again, and the
                // line's cross size under this loop reads the heights that
                // gives. An image item keeps the ratio answer below — its
                // height is its own picture's — and a table computes its width
                // from its columns, so for those two the width set above is
                // the whole answer, as it was before.
                const bool relayout = std::fabs(final_w[i] - probe_w) > 0.01f &&
                                      child->box_type != BoxType::ImageNode &&
                                      child->box_type != BoxType::TableNode;
                if (relayout) {
                    mark_subtree_needs_layout(child);
                    const float saved_width_basis = child->width_basis_override;
                    const bool saved_ignore_own_width = child->ignore_own_width;
                    // `layout()` reads `containing_width` as the space the
                    // margin box may take (the stretch re-flow of row 89 does
                    // the same), so the item's own edges come back onto the
                    // content width the flex algorithm gave it. Its own
                    // percentage margins, paddings and widths keep resolving
                    // against the flex container's inner width, as pass 1
                    // resolved them (Flexbox §4.1, Box Alignment 3 §8.3).
                    child->width_basis_override = dimensions.content.width;
                    // And the flex algorithm has settled this item's width:
                    // a `width: 150px` item shrunk to 116.67 lays its
                    // contents out at 116.67, where its own declared width
                    // would take the box back to 150.
                    child->ignore_own_width = true;
                    child->layout(final_w[i] +
                                      child->dimensions.margin.left +
                                      child->dimensions.margin.right +
                                      child->dimensions.border.left +
                                      child->dimensions.border.right +
                                      child->dimensions.padding.left +
                                      child->dimensions.padding.right,
                                  container_inner_h >= 0.0f ? container_inner_h : -1.0f);
                    child->ignore_own_width = saved_ignore_own_width;
                    child->width_basis_override = saved_width_basis;
                }
                // `layout_image` ran at the flex base size before shrink was
                // resolved. Recompute a ratio-answered height from the final
                // content width before this item's contribution sizes the
                // line's cross axis (the auto minimum above may have frozen it
                // at intrinsic width).
                if (child->box_type == BoxType::ImageNode && child->image &&
                    child->image->width > 0 && child->image->height > 0 &&
                    child->style->height < 0.0f &&
                    (child->style->width >= 0.0f || child->style->width_percent >= 0.0f)) {
                    child->dimensions.content.height =
                        final_w[i] * static_cast<float>(child->image->height) /
                        static_cast<float>(child->image->width);
                }
            }

            float total_used_w = 0.0f;
            float cur_line_max_h = 0.0f;
            for (const auto& child : line.items) {
                total_used_w += child->dimensions.margin_box().width;
                cur_line_max_h = std::max(cur_line_max_h, child->dimensions.margin_box().height);
            }
            line_cross[li] = cur_line_max_h;
            line_remaining_w[li] = dimensions.content.width - (total_used_w + total_gaps);
        }

        // Cross-axis line sizing and `align-content` (CSS Flexbox §9.4 & §9.6).
        // Single-line containers (`flex-wrap: nowrap`) fill a definite cross
        // size and ignore `align-content`; multi-line containers (`wrap` /
        // `wrap-reverse`) stretch each line equally for `align-content: stretch`
        // or distribute remaining cross space between/around lines otherwise.
        float y_line_cursor = 0.0f;
        float eff_row_gap = row_gap;
        if (!is_multi_line) {
            if (!line_cross.empty() && container_inner_h >= 0.0f) {
                line_cross[0] = std::max(line_cross[0], container_inner_h);
            }
        } else if (!line_cross.empty() && container_inner_h >= 0.0f) {
            float total_lines_h = 0.0f;
            for (float h : line_cross) total_lines_h += h;
            float total_row_gaps = (line_cross.size() > 1) ? (line_cross.size() - 1) * row_gap : 0.0f;
            float remaining_cross = container_inner_h - (total_lines_h + total_row_gaps);
            if (s.align_content == AlignContent::Stretch && remaining_cross > 0.0f) {
                float extra = remaining_cross / static_cast<float>(line_cross.size());
                for (float& h : line_cross) h += extra;
            } else {
                AxisDistribution cross_dist = distribute_align_content(
                    s.align_content, remaining_cross, line_cross.size(), row_gap);
                y_line_cursor = cross_dist.start;
                eff_row_gap = cross_dist.gap;
            }
        }

        // In CSS Flexbox §9, an RTL flex row reverses the visual main axis
        // relative to `flex-direction` (`row` becomes right-to-left and
        // `row-reverse` becomes left-to-right).
        const bool is_row_visual_reverse = (is_reverse != (s.direction == Direction::Rtl));
        JustifyContent eff_justify = is_row_visual_reverse
            ? flip_justify_for_reverse(s.justify_content)
            : s.justify_content;
        float max_y_extent = 0.0f;

        for (size_t idx = 0; idx < lines.size(); ++idx) {
            size_t li = is_wrap_reverse ? (lines.size() - 1 - idx) : idx;
            auto& line = lines[li];
            float lh = line_cross[li];

            // CSS Flexbox §9.5: when free space is positive and the line's
            // items have auto main margins, the free space goes to those
            // margins and `justify-content` is ignored (row 825, Phase 1291:
            // a flex item with `margin: 0 auto` was laid out at x=0 where the
            // browser centres it). Each auto margin takes an equal share.
            const float main_free = line_remaining_w[li];
            int auto_margins = 0;
            for (const auto& item : line.items) {
                if (item->style->margin_left_auto) ++auto_margins;
                if (item->style->margin_right_auto) ++auto_margins;
            }
            const bool margins_absorb = main_free > 0.0f && auto_margins > 0;
            if (margins_absorb) {
                const float share = main_free / static_cast<float>(auto_margins);
                for (const auto& item : line.items) {
                    if (item->style->margin_left_auto) item->dimensions.margin.left = share;
                    if (item->style->margin_right_auto) item->dimensions.margin.right = share;
                }
            }
            // Free space that was zero or negative leaves an auto margin at 0
            // (it absorbs only a positive remainder), and every item's
            // resolution is the used margin CSSOM reads back (row 825).
            for (const auto& item : line.items) {
                if (!margins_absorb) {
                    if (item->style->margin_left_auto) item->dimensions.margin.left = 0.0f;
                    if (item->style->margin_right_auto) item->dimensions.margin.right = 0.0f;
                }
                if (item->node && item->node->is_element()) {
                    item->node->as_element()->set_used_margins(
                        item->dimensions.margin.left, item->dimensions.margin.top,
                        item->dimensions.margin.right, item->dimensions.margin.bottom);
                }
            }
            AxisDistribution main_dist = distribute_justify(
                margins_absorb ? JustifyContent::FlexStart : eff_justify,
                margins_absorb ? 0.0f : main_free, line.items.size(), col_gap);
            float x_cursor = main_dist.start;
            float gap_spacing = main_dist.gap;

            for (size_t j = 0; j < line.items.size(); ++j) {
                size_t ii = is_row_visual_reverse ? (line.items.size() - 1 - j) : j;
                auto& child = line.items[ii];
                const ComputedStyle& cs = *child->style;
                float y_offset = 0.0f;
                float child_h = child->dimensions.margin_box().height;
                AlignItems eff_align = resolve_item_align(cs.align_self, s.align_items);

                // Box Alignment 3 §3.1: positive free space in the cross axis
                // goes to the item's auto cross margins first, and
                // `align-self` — stretch included — is then ignored in that
                // axis: a picture with `margin: 0 auto` in a column is
                // centred beside the line, not stretched across it (row 825).
                const int cross_auto =
                    (cs.margin_top_auto ? 1 : 0) + (cs.margin_bottom_auto ? 1 : 0);
                const float cross_free =
                    std::max(0.0f, lh - child->dimensions.margin_box().height);
                if (cross_auto > 0 && cross_free > 0.0f) {
                    const float share = cross_free / static_cast<float>(cross_auto);
                    if (cs.margin_top_auto) child->dimensions.margin.top = share;
                    if (cs.margin_bottom_auto) child->dimensions.margin.bottom = share;
                } else if (cross_auto > 0) {
                    if (cs.margin_top_auto) child->dimensions.margin.top = 0.0f;
                    if (cs.margin_bottom_auto) child->dimensions.margin.bottom = 0.0f;
                }
                if (child->node && child->node->is_element()) {
                    child->node->as_element()->set_used_margins(
                        child->dimensions.margin.left, child->dimensions.margin.top,
                        child->dimensions.margin.right, child->dimensions.margin.bottom);
                }

                switch (cross_auto > 0 ? AlignItems::FlexStart : eff_align) {
                    case AlignItems::Stretch:
                        if (cs.height < 0.0f && lh > 0.0f) {
                            float child_v_extra = child->dimensions.margin.top + child->dimensions.margin.bottom +
                                                  child->dimensions.border.top + child->dimensions.border.bottom +
                                                  child->dimensions.padding.top + child->dimensions.padding.bottom;
                            float stretched = std::max(0.0f, lh - child_v_extra);
                            if (child->box_type == BoxType::FlexNode &&
                                stretched != child->dimensions.content.height) {
                                // A flex item that is itself a flex container
                                // was laid out at its hypothetical size;
                                // re-flow it at the stretched size, which its
                                // own line sizing then reads as definite, so
                                // its items stretch to it too (row 89's
                                // nested item, which read 0 without this).
                                child->dimensions.content.height = stretched;
                                // The width is the one placement already gave
                                // the box: an auto-width item must keep it
                                // (the equal-split probe width of pass 1 is
                                // overwritten by placement there, but nothing
                                // overwrites it here — an item of a 300px row
                                // would come back 100 wide), and
                                // `layout_flex` reads its `containing_width`
                                // as the border box — passing the content
                                // width would subtract the padding and border
                                // a second time. The override keeps the
                                // child's own percentage margins resolving
                                // against the container's inner width, as
                                // pass 1 resolved them (Box Alignment 3 §8.3
                                // via Flexbox §921).
                                float child_avail_w =
                                    child->dimensions.content.width +
                                    child->dimensions.padding.left +
                                    child->dimensions.padding.right +
                                    child->dimensions.border.left +
                                    child->dimensions.border.right;
                                const float saved_width_basis = child->width_basis_override;
                                child->width_basis_override = dimensions.content.width;
                                child->needs_layout = true;
                                g_stretched_cross = stretched;
                                child->layout(child_avail_w);
                                g_stretched_cross = -1.0f;
                                child->width_basis_override = saved_width_basis;
                            } else {
                                child->dimensions.content.height = stretched;
                            }
                        }
                        break;
                    case AlignItems::FlexEnd:
                        y_offset = lh - child_h;
                        break;
                    case AlignItems::Center:
                        y_offset = (lh - child_h) / 2.0f;
                        break;
                    case AlignItems::FlexStart:
                    default:
                        y_offset = 0.0f;
                        break;
                }

                float new_x = dimensions.content.x + x_cursor +
                              child->dimensions.margin.left + child->dimensions.border.left + child->dimensions.padding.left;
                float new_y = dimensions.content.y + y_line_cursor + y_offset +
                              child->dimensions.margin.top + child->dimensions.border.top + child->dimensions.padding.top;

                child->relative_offset_x = 0.0f;
                child->relative_offset_y = 0.0f;
                if (cs.position == Position::Relative) {
                    const auto inset = cs.used_insets(dimensions.content.width, std::max(0.0f, s.height));
                    if (cs.has_left) { new_x += inset.left; child->relative_offset_x = inset.left; }
                    else if (cs.has_right) { new_x -= inset.right; child->relative_offset_x = -inset.right; }
                    if (cs.has_top) { new_y += inset.top; child->relative_offset_y = inset.top; }
                    else if (cs.has_bottom) { new_y -= inset.bottom; child->relative_offset_y = -inset.bottom; }
                }

                float dx = new_x - child->dimensions.content.x;
                float dy = new_y - child->dimensions.content.y;
                child->shift_position(dx, dy);

                x_cursor += child->dimensions.margin_box().width + gap_spacing;
            }

            max_y_extent = std::max(max_y_extent, y_line_cursor + lh);
            y_line_cursor += lh + eff_row_gap;
        }

        dimensions.content.height = (container_inner_h >= 0.0f) ? container_inner_h : max_y_extent;
    } else {
        // Column layout: main axis is vertical (Y), cross axis is horizontal (X).
        struct ColumnFlexLine {
            std::vector<std::shared_ptr<LayoutBox>> items;
            float line_items_height{0.0f};
            float total_grow{0.0f};
            float max_width{0.0f};
        };

        float container_cross = dimensions.content.width;
        std::vector<ColumnFlexLine> lines;
        if (is_multi_line && container_inner_h >= 0.0f) {
            ColumnFlexLine cur_line;
            for (auto& child : in_flow) {
                child->layout(container_cross);
                const ComputedStyle& cs = *child->style;
                if (cs.flex_basis >= 0.0f && cs.height < 0.0f) {
                    child->dimensions.content.height = cs.flex_basis;
                }
                float item_h = child->dimensions.margin_box().height;
                float item_w = child->dimensions.margin_box().width;

                float test_h = cur_line.items.empty()
                                   ? item_h
                                   : (cur_line.line_items_height + (cur_line.items.size() * row_gap) + item_h);

                if (!cur_line.items.empty() && test_h > container_inner_h) {
                    lines.push_back(std::move(cur_line));
                    cur_line = ColumnFlexLine();
                }

                cur_line.items.push_back(child);
                cur_line.line_items_height += item_h;
                cur_line.total_grow += cs.flex_grow;
                cur_line.max_width = std::max(cur_line.max_width, item_w);
            }
            if (!cur_line.items.empty()) {
                lines.push_back(std::move(cur_line));
            }
        } else {
            ColumnFlexLine single;
            for (auto& child : in_flow) {
                child->layout(container_cross);
                const ComputedStyle& cs = *child->style;
                if (cs.flex_basis >= 0.0f && cs.height < 0.0f) {
                    child->dimensions.content.height = cs.flex_basis;
                }
                single.items.push_back(child);
                single.line_items_height += child->dimensions.margin_box().height;
                single.total_grow += cs.flex_grow;
                single.max_width = std::max(single.max_width, child->dimensions.margin_box().width);
            }
            lines.push_back(std::move(single));
        }

        // Resolve vertical flex-grow per column line and compute main-axis
        // remaining height and hypothetical cross widths.
        std::vector<float> line_cross(lines.size(), 0.0f);
        std::vector<float> line_remaining_h(lines.size(), 0.0f);
        for (size_t li = 0; li < lines.size(); ++li) {
            auto& line = lines[li];
            float total_gaps = (line.items.size() > 1) ? (line.items.size() - 1) * row_gap : 0.0f;
            if (container_inner_h >= 0.0f && line.total_grow > 0.0f) {
                float free_h = container_inner_h - (line.line_items_height + total_gaps);
                if (free_h > 0.0f) {
                    for (auto& child : line.items) {
                        if (child->style->flex_grow > 0.0f) {
                            float extra = (child->style->flex_grow / line.total_grow) * free_h;
                            child->dimensions.content.height += extra;
                        }
                    }
                }
            }

            float total_used_h = 0.0f;
            float cur_line_max_w = 0.0f;
            for (const auto& child : line.items) {
                total_used_h += child->dimensions.margin_box().height;
                cur_line_max_w = std::max(cur_line_max_w, child->dimensions.margin_box().width);
            }
            line_cross[li] = cur_line_max_w;
            line_remaining_h[li] = (container_inner_h >= 0.0f)
                                       ? (container_inner_h - (total_used_h + total_gaps))
                                       : 0.0f;
        }

        // Cross-axis (horizontal) line sizing and `align-content`.
        const bool is_rtl_cross = (s.direction == Direction::Rtl);
        const bool is_cross_reverse = (is_rtl_cross != is_wrap_reverse);
        float x_line_cursor = 0.0f;
        float eff_col_gap = col_gap;
        if (!is_multi_line) {
            if (!line_cross.empty()) {
                line_cross[0] = std::max(line_cross[0], container_cross);
            }
        } else if (!line_cross.empty()) {
            float total_lines_w = 0.0f;
            for (float w : line_cross) total_lines_w += w;
            float total_col_gaps = (line_cross.size() > 1) ? (line_cross.size() - 1) * col_gap : 0.0f;
            float remaining_cross = container_cross - (total_lines_w + total_col_gaps);
            if (s.align_content == AlignContent::Stretch && remaining_cross > 0.0f) {
                float extra = remaining_cross / static_cast<float>(line_cross.size());
                for (float& w : line_cross) w += extra;
            } else {
                AlignContent eff_align_content = s.align_content;
                if (is_cross_reverse) {
                    if (eff_align_content == AlignContent::FlexStart) eff_align_content = AlignContent::FlexEnd;
                    else if (eff_align_content == AlignContent::FlexEnd) eff_align_content = AlignContent::FlexStart;
                }
                AxisDistribution cross_dist = distribute_align_content(
                    eff_align_content, remaining_cross, line_cross.size(), col_gap);
                x_line_cursor = cross_dist.start;
                eff_col_gap = cross_dist.gap;
            }
        }

        JustifyContent eff_justify = is_reverse ? flip_justify_for_reverse(s.justify_content) : s.justify_content;
        float max_y_extent = 0.0f;

        for (size_t idx = 0; idx < lines.size(); ++idx) {
            size_t li = is_cross_reverse ? (lines.size() - 1 - idx) : idx;
            auto& line = lines[li];
            float lw = line_cross[li];

            // CSS Flexbox §9.5 for the column axis: auto main margins take the
            // positive free space (row 825, Phase 1291).
            const float main_free = line_remaining_h[li];
            int auto_margins = 0;
            for (const auto& item : line.items) {
                if (item->style->margin_top_auto) ++auto_margins;
                if (item->style->margin_bottom_auto) ++auto_margins;
            }
            const bool margins_absorb = main_free > 0.0f && auto_margins > 0;
            if (margins_absorb) {
                const float share = main_free / static_cast<float>(auto_margins);
                for (const auto& item : line.items) {
                    if (item->style->margin_top_auto) item->dimensions.margin.top = share;
                    if (item->style->margin_bottom_auto) item->dimensions.margin.bottom = share;
                }
            }
            for (const auto& item : line.items) {
                if (!margins_absorb) {
                    if (item->style->margin_top_auto) item->dimensions.margin.top = 0.0f;
                    if (item->style->margin_bottom_auto) item->dimensions.margin.bottom = 0.0f;
                }
                if (item->node && item->node->is_element()) {
                    item->node->as_element()->set_used_margins(
                        item->dimensions.margin.left, item->dimensions.margin.top,
                        item->dimensions.margin.right, item->dimensions.margin.bottom);
                }
            }
            AxisDistribution main_dist = distribute_justify(
                margins_absorb ? JustifyContent::FlexStart : eff_justify,
                margins_absorb ? 0.0f : main_free, line.items.size(), row_gap);
            float y_cursor = main_dist.start;
            float gap_spacing = main_dist.gap;

            for (size_t j = 0; j < line.items.size(); ++j) {
                size_t ii = is_reverse ? (line.items.size() - 1 - j) : j;
                auto& child = line.items[ii];
                // Held across `child->layout` below (the stretch re-lay): the
                // call may replace `child->style` when percentages re-resolve
                // differently, so keep this iteration's style alive — the
                // relative-inset read after the call would otherwise touch a
                // freed object.
                const std::shared_ptr<const ComputedStyle> cs_keep_alive = child->style;
                const ComputedStyle& cs = *cs_keep_alive;
                AlignItems eff_align = resolve_item_align(cs.align_self, s.align_items);

                // Box Alignment 3 §3.1 for the column's cross axis: auto
                // margins take the positive free space and `align-self` is
                // ignored beside them (row 825).
                const int cross_auto =
                    (cs.margin_left_auto ? 1 : 0) + (cs.margin_right_auto ? 1 : 0);
                const float cross_free =
                    std::max(0.0f, lw - child->dimensions.margin_box().width);
                if (cross_auto > 0 && cross_free > 0.0f) {
                    const float share = cross_free / static_cast<float>(cross_auto);
                    if (cs.margin_left_auto) child->dimensions.margin.left = share;
                    if (cs.margin_right_auto) child->dimensions.margin.right = share;
                } else if (cross_auto > 0) {
                    if (cs.margin_left_auto) child->dimensions.margin.left = 0.0f;
                    if (cs.margin_right_auto) child->dimensions.margin.right = 0.0f;
                }
                if (child->node && child->node->is_element()) {
                    child->node->as_element()->set_used_margins(
                        child->dimensions.margin.left, child->dimensions.margin.top,
                        child->dimensions.margin.right, child->dimensions.margin.bottom);
                }

                // `align-self` (falling back to `align-items`) on a column
                // container places the item across the line's horizontal cross
                // size. Stretch fills an auto width; an explicit width keeps it.
                if (eff_align == AlignItems::Stretch && cs.width < 0.0f && cross_auto == 0) {
                    float child_h_extra = child->dimensions.margin.left + child->dimensions.margin.right +
                                          child->dimensions.border.left + child->dimensions.border.right +
                                          child->dimensions.padding.left + child->dimensions.padding.right;
                    child->dimensions.content.width = std::max(0.0f, lw - child_h_extra);
                }

                float x_offset = 0.0f;
                switch (cross_auto > 0 ? AlignItems::FlexStart : eff_align) {
                    case AlignItems::Center:
                        x_offset = (lw - child->dimensions.margin_box().width) / 2.0f;
                        break;
                    case AlignItems::FlexEnd:
                        x_offset = is_rtl_cross ? 0.0f : (lw - child->dimensions.margin_box().width);
                        break;
                    case AlignItems::Stretch:
                    case AlignItems::FlexStart:
                    default:
                        x_offset = is_rtl_cross ? (lw - child->dimensions.margin_box().width) : 0.0f;
                        break;
                }

                float new_x = dimensions.content.x + x_line_cursor + x_offset +
                              child->dimensions.margin.left + child->dimensions.border.left + child->dimensions.padding.left;
                float new_y = dimensions.content.y + y_cursor +
                              child->dimensions.margin.top + child->dimensions.border.top + child->dimensions.padding.top;

                child->relative_offset_x = 0.0f;
                child->relative_offset_y = 0.0f;
                if (cs.position == Position::Relative) {
                    const auto inset = cs.used_insets(dimensions.content.width, std::max(0.0f, s.height));
                    if (cs.has_left) { new_x += inset.left; child->relative_offset_x = inset.left; }
                    else if (cs.has_right) { new_x -= inset.right; child->relative_offset_x = -inset.right; }
                    if (cs.has_top) { new_y += inset.top; child->relative_offset_y = inset.top; }
                    else if (cs.has_bottom) { new_y -= inset.bottom; child->relative_offset_y = -inset.bottom; }
                }

                float dx = new_x - child->dimensions.content.x;
                float dy = new_y - child->dimensions.content.y;
                child->shift_position(dx, dy);

                float item_bottom = y_cursor + child->dimensions.margin_box().height;
                max_y_extent = std::max(max_y_extent, item_bottom);
                y_cursor += child->dimensions.margin_box().height + gap_spacing;
            }

            x_line_cursor += lw + eff_col_gap;
        }

        dimensions.content.height = (container_inner_h >= 0.0f) ? container_inner_h : max_y_extent;
    }
}

void LayoutBox::layout_grid(float containing_width) {
    const ComputedStyle& s = *style;
    float h_padding_border = dimensions.border.left + dimensions.border.right +
                            dimensions.padding.left + dimensions.padding.right;
    float v_padding_border = dimensions.border.top + dimensions.border.bottom +
                            dimensions.padding.top + dimensions.padding.bottom;
    float total_h_spacing = dimensions.margin.left + dimensions.margin.right + h_padding_border;

    // `ignore_own_width`: the box outside has settled this box's width (a
    // grid item whose `width` the grid algorithm gave it, in the second
    // layout of row 106's flex items). The used width wins over the declared
    // one, as it does in `layout_block`.
    if (s.width >= 0.0f && !ignore_own_width) {
        if (s.box_sizing == BoxSizing::BorderBox) {
            dimensions.content.width = std::max(0.0f, s.width - h_padding_border);
        } else {
            dimensions.content.width = s.width;
        }
    } else {
        dimensions.content.width = std::max(0.0f, containing_width - total_h_spacing);
    }

    // An inline-level grid container with an auto width is shrink-to-fit
    // (CSS 2.1 §10.3.9), the same as `inline flex` in `layout_flex`: an
    // atomic inline-level box (CSS Display 3 §2.1) is as wide as its
    // content when that fits -- unless it is itself a flex or grid item,
    // whose main size the container's algorithm gives it.
    const bool is_item_of_a_container = [&]() {
        if (auto p = parent.lock()) {
            return p->box_type == BoxType::FlexNode || p->box_type == BoxType::GridNode;
        }
        return false;
    }();
    if (s.is_atomic_inline() && s.width < 0.0f && !is_item_of_a_container) {
        const float min_content = std::max(
            0.0f, min_content_width(*this, 0.0f) - h_padding_border);
        const float max_content = std::max(
            min_content, max_content_width(*this, 0.0f) - h_padding_border);
        const float available = std::max(0.0f, containing_width - total_h_spacing);
        dimensions.content.width = std::min(max_content, std::max(min_content, available));
    }

    // The maximum is applied before the minimum so that an over-constrained
    // pair answers the minimum (CSS 2.1 §10.4), as the height clamps and the
    // flex algorithm's own clamps already do: Chromium 158 gives
    // `min-width: 160px; max-width: 80px` 160, and the second layout of a
    // flex item (row 106) must keep the width the flex algorithm gave it.
    if (s.max_width >= 0.0f) {
        float max_w = (s.box_sizing == BoxSizing::BorderBox) ?
            std::max(0.0f, s.max_width - h_padding_border) : s.max_width;
        dimensions.content.width = std::min(dimensions.content.width, max_w);
    }
    if (s.max_width_keyword != SizeKeyword::None) {
        // A keyword constraint is the content's own size, and is read in
        // content-box terms whatever `box-sizing` says — measured: `width:
        // 800px; max-width: min-content; border: 1px` is 50.17 wide in
        // Chromium 158 (the 48.17 word plus the two borders), where a length
        // under `border-box` would subtract them. It applies beside a length
        // `width`, and the maximum is applied before the minimum, as the
        // lengths do (CSS 2.1 §10.4).
        // `ignore_width` measures the box's own content where a definite
        // `width` would be read back as the size (`min_content_width` gives a
        // definite width's box that width) — the keyword is what the content
        // needs, not what the width says.
        const float keyword = std::max(
            0.0f, s.max_width_keyword == SizeKeyword::MinContent
                      ? min_content_width(*this, 0.0f, true) - h_padding_border
                      : max_content_width(*this, 0.0f, 0.0f, true) - h_padding_border);
        dimensions.content.width = std::min(dimensions.content.width, keyword);
    }
    if (s.min_width >= 0.0f) {
        float min_w = (s.box_sizing == BoxSizing::BorderBox) ?
            std::max(0.0f, s.min_width - h_padding_border) : s.min_width;
        dimensions.content.width = std::max(dimensions.content.width, min_w);
    }
    if (s.min_width_keyword != SizeKeyword::None) {
        const float keyword = std::max(
            0.0f, s.min_width_keyword == SizeKeyword::MinContent
                      ? min_content_width(*this, 0.0f, true) - h_padding_border
                      : max_content_width(*this, 0.0f, 0.0f, true) - h_padding_border);
        dimensions.content.width = std::max(dimensions.content.width, keyword);
    }

    // Filter in-flow children
    std::vector<std::shared_ptr<LayoutBox>> in_flow;
    for (const auto& child : children) {
        if (child->style->is_out_of_flow()) {
            if (child->static_offset_y < 0.0f) child->static_offset_y = 0.0f;
            continue;
        }
        in_flow.push_back(child);
    }

    if (in_flow.empty()) {
        float h = (s.height >= 0.0f) ? s.height : 0.0f;
        if (s.height < 0.0f && !s.grid_template_rows.empty()) {
            // With nothing placed, the explicit tracks still make the grid: each
            // fixed track is its length, and the gaps sit between the tracks
            // (CSS Grid §7.2). A track that is auto or fr is empty here.
            float tracks = 0.0f;
            for (float r : s.grid_template_rows) tracks += std::max(0.0f, r);
            const float gap = s.grid_row_gap > 0.0f ? s.grid_row_gap : s.gap;
            tracks += gap * static_cast<float>(s.grid_template_rows.size() - 1);
            h = tracks;
        }
        if (s.box_sizing == BoxSizing::BorderBox && s.height >= 0.0f) {
            h = std::max(0.0f, h - v_padding_border);
        }
        dimensions.content.height = h;
        return;
    }

    // Compute column track widths
    float col_gap = s.grid_column_gap > 0.0f ? s.grid_column_gap : s.gap;
    float row_gap = s.grid_row_gap > 0.0f ? s.grid_row_gap : s.gap;

    std::vector<ComputedStyle::GridTrackDef> tracks = s.grid_col_track_defs;
    if (s.grid_auto_fit_columns) {
        float min_track = s.grid_auto_fit_def.min_px > 0.0f ? s.grid_auto_fit_def.min_px : 100.0f;
        int num_fit = std::max(1, static_cast<int>(std::floor((dimensions.content.width + col_gap) / (min_track + col_gap))));
        tracks.clear();
        for (int k = 0; k < num_fit; ++k) {
            tracks.push_back(s.grid_auto_fit_def);
        }
    } else if (tracks.empty()) {
        if (!s.grid_template_columns.empty()) {
            for (float t : s.grid_template_columns) {
                ComputedStyle::GridTrackDef d;
                if (t < 0.0f) d.max_fr = -t;
                else { d.min_px = t; d.max_px = t; }
                tracks.push_back(d);
            }
        }
    }

    int max_area_col = 0;
    int max_area_row = 0;
    for (const auto& [name, rect] : s.grid_named_areas) {
        max_area_col = std::max(max_area_col, rect.col_end - 1);
        max_area_row = std::max(max_area_row, rect.row_end - 1);
    }
    while (tracks.size() < static_cast<size_t>(max_area_col)) {
        ComputedStyle::GridTrackDef d;
        d.max_fr = 1.0f;
        tracks.push_back(d);
    }

    // A cell an item sits in, counted in tracks from the grid's first column
    // line: [c_start, c_end) on the columns and [r_start, r_end) on the rows.
    struct ItemPlacement {
        size_t c_start{0};
        size_t c_end{1};
        size_t r_start{0};
        size_t r_end{1};
    };
    std::vector<ItemPlacement> placements(in_flow.size());
    // The spec's order: items with both lines named are placed first and mark
    // their cells; then items fixed to a row take the first free column in it;
    // then items fixed to a column take the first free row; then the rest fill
    // the remaining cells in source order. A spanning item therefore keeps its
    // tracks, and the items after it fall in the cells it leaves.
    enum class Lock { None, Column, Row, Both };
    std::vector<Lock> lock(in_flow.size(), Lock::None);
    std::vector<std::vector<bool>> occupied;
    auto occupy = [&](size_t r, size_t c) {
        if (occupied.size() <= r) occupied.resize(r + 1);
        if (occupied[r].size() <= c) occupied[r].resize(c + 1, false);
        occupied[r][c] = true;
    };
    auto is_occupied = [&](size_t r, size_t c) {
        return r < occupied.size() && c < occupied[r].size() && occupied[r][c];
    };
    // Whether the cells [r0, r0+rows) x [c0, c0+cols) hold any placed item.
    auto overlaps = [&](size_t r0, size_t rows, size_t c0, size_t cols) {
        for (size_t r = r0; r < r0 + rows; ++r)
            for (size_t c = c0; c < c0 + cols; ++c)
                if (is_occupied(r, c)) return true;
        return false;
    };

    // One axis of an item. A start line gives a definite start (0-based); an
    // end line with no start places the item so it ends there. Otherwise the
    // start is automatic and the passes below find it. CSS Grid §8.3-§8.5.
    struct GridAxis {
        bool definite;
        size_t start;
        size_t span;
    };
    auto grid_axis = [](int start, int start_span, int end, int end_span) -> GridAxis {
        if (start > 0 && end > 0) {
            int a = std::min(start, end);
            int b = std::max(start, end);
            return {true, static_cast<size_t>(a - 1), static_cast<size_t>(std::max(1, b - a))};
        }
        if (start > 0) {
            return {true, static_cast<size_t>(start - 1), static_cast<size_t>(end_span > 0 ? end_span : 1)};
        }
        if (end > 0) {
            // The span counts back from the end line, and cannot go before line 1.
            const size_t span = static_cast<size_t>(start_span > 0 ? start_span : 1);
            const long first = static_cast<long>(end) - static_cast<long>(span);
            if (first < 1) return {true, 0, static_cast<size_t>(std::max<long>(1, end - 1))};
            return {true, static_cast<size_t>(first - 1), span};
        }
        return {false, 0, static_cast<size_t>(start_span > 0 ? start_span : (end_span > 0 ? end_span : 1))};
    };

    // CSS Grid permits a UA-defined limit (§5.4); keep an authored huge line
    // or span from allocating an unbounded number of implicit columns.
    constexpr size_t max_grid_columns = 1000;
    auto column_axis = [&](int start, int start_span, int end, int end_span) {
        GridAxis axis = grid_axis(start, start_span, end, end_span);
        axis.start = std::min(axis.start, max_grid_columns - 1);
        axis.span = std::min(axis.span, max_grid_columns - axis.start);
        return axis;
    };

    // How many tracks each item covers on each axis. Only a side with a line
    // is fixed; the passes place the rest.
    std::vector<size_t> col_span(in_flow.size(), 1);
    std::vector<size_t> row_span(in_flow.size(), 1);
    for (size_t i = 0; i < in_flow.size(); ++i) {
        const ComputedStyle& cs = *in_flow[i]->style;
        if (!cs.grid_area_name.empty() && s.grid_named_areas.count(cs.grid_area_name)) continue;
        col_span[i] = column_axis(cs.grid_column_start, cs.grid_column_start_span,
                                cs.grid_column_end, cs.grid_column_end_span).span;
        row_span[i] = grid_axis(cs.grid_row_start, cs.grid_row_start_span,
                                cs.grid_row_end, cs.grid_row_end_span).span;
    }

    // §8.5 step 3, the implicit columns. The explicit template comes first, and
    // a column is made for every definite column line an item reaches, so
    // `grid-column: 3` in a two-column grid makes a third. A column no item
    // reaches is still a track of the grid (§7.2); a grid with no items has no
    // implicit column at all, and one item in an unstyled grid is one cell (§8.1).
    // Named areas and auto-fit also create explicit tracks.
    const size_t explicit_cols = tracks.size();
    size_t max_definite_col = (max_area_col > 0) ? static_cast<size_t>(max_area_col) : size_t(0);
    for (size_t i = 0; i < in_flow.size(); ++i) {
        const ComputedStyle& cs = *in_flow[i]->style;
        if (!cs.grid_area_name.empty() && s.grid_named_areas.count(cs.grid_area_name)) continue;
        const GridAxis col = column_axis(cs.grid_column_start, cs.grid_column_start_span,
                                       cs.grid_column_end, cs.grid_column_end_span);
        if (!col.definite) continue;
        max_definite_col = std::max(max_definite_col, col.start + col.span);
    }
    size_t num_cols = explicit_cols;
    if (!in_flow.empty()) {
        num_cols = std::max({num_cols, max_definite_col, size_t(1)});
        // A span wider than the grid makes columns to hold it, so an automatic
        // item that needs three tracks in a two-column grid is given them.
        for (size_t i = 0; i < in_flow.size(); ++i) {
            if (lock[i] != Lock::None) continue;
            if (col_span[i] > num_cols) num_cols += col_span[i] - num_cols;
        }
    }

    // Implicit columns take the grid-auto-columns pattern (§7.6).
    auto append_implicit_tracks = [&](size_t target) {
        while (tracks.size() < target) {
            const size_t c = tracks.size();
            ComputedStyle::GridTrackDef d;
            if (s.grid_auto_columns.empty()) {
                d.max_px = -1.0f;
            } else {
                const auto& a = s.grid_auto_columns[(c - explicit_cols) % s.grid_auto_columns.size()];
                d.min_px = std::max(0.0f, a.min_px);
                d.max_px = a.max_px < 0.0f ? -1.0f : std::max(a.max_px, a.min_px);
            }
            tracks.push_back(d);
        }
    };
    append_implicit_tracks(num_cols);

    size_t max_placed_row = static_cast<size_t>(std::max(0, max_area_row));
    size_t auto_c = 0;
    size_t auto_r = 0;
    // `grid-auto-flow` (CSS Grid §8.5 step 4): `column` fills a column of the
    // explicit rows top to bottom before the next column opens, and `dense`
    // lets an item back-fill an earlier hole, so the cursor starts again at the
    // first cell each time.
    const bool column_flow = (s.grid_auto_flow & ComputedStyle::kGridFlowColumn) != 0;
    const bool dense_flow = (s.grid_auto_flow & ComputedStyle::kGridFlowDense) != 0;

    for (size_t i = 0; i < in_flow.size(); ++i) {
        const ComputedStyle& cs = *in_flow[i]->style;
        ItemPlacement& p = placements[i];
        bool named = false;
        if (!cs.grid_area_name.empty()) {
            auto it = s.grid_named_areas.find(cs.grid_area_name);
            if (it != s.grid_named_areas.end()) {
                p.c_start = static_cast<size_t>(std::max(0, it->second.col_start - 1));
                p.c_end = std::max(p.c_start + 1, static_cast<size_t>(it->second.col_end - 1));
                p.r_start = static_cast<size_t>(std::max(0, it->second.row_start - 1));
                p.r_end = std::max(p.r_start + 1, static_cast<size_t>(it->second.row_end - 1));
                named = true;
                lock[i] = Lock::Both;
            }
        }
        if (!named) {
            const GridAxis col = column_axis(cs.grid_column_start, cs.grid_column_start_span,
                                           cs.grid_column_end, cs.grid_column_end_span);
            const GridAxis row = grid_axis(cs.grid_row_start, cs.grid_row_start_span,
                                           cs.grid_row_end, cs.grid_row_end_span);
            col_span[i] = col.span;
            row_span[i] = row.span;
            if (col.definite || row.definite) {
                p = {col.start, col.start + col.span, row.start, row.start + row.span};
                lock[i] = col.definite && row.definite ? Lock::Both : (col.definite ? Lock::Column : Lock::Row);
            }
        }
        if (lock[i] == Lock::Both) {
            for (size_t r = p.r_start; r < p.r_end; ++r)
                for (size_t c = p.c_start; c < std::min(p.c_end, num_cols); ++c)
                    occupy(r, c);
            max_placed_row = std::max(max_placed_row, p.r_end);
        }
    }

    // §8.5 step 2: row-locked items advance their own row's sparse cursor,
    // adding columns when the first available run is beyond the current grid.
    // They do not advance the separate auto-placement cursor in step 4.
    std::vector<size_t> row_cursors;
    for (size_t i = 0; i < in_flow.size(); ++i) {
        if (lock[i] != Lock::Row) continue;
        ItemPlacement& p = placements[i];
        const size_t rows = p.r_end - p.r_start;
        const size_t cols = col_span[i];
        if (row_cursors.size() <= p.r_start) row_cursors.resize(p.r_start + 1, 0);
        size_t c = row_cursors[p.r_start];
        while (c + cols < max_grid_columns && overlaps(p.r_start, rows, c, cols)) ++c;
        c = std::min(c, max_grid_columns - cols);
        p = {c, c + cols, p.r_start, p.r_start + rows};
        num_cols = std::max(num_cols, p.c_end);
        append_implicit_tracks(num_cols);
        row_cursors[p.r_start] = p.c_end;
        for (size_t r = p.r_start; r < p.r_end; ++r)
            for (size_t cc = c; cc < c + cols; ++cc) occupy(r, cc);
        max_placed_row = std::max(max_placed_row, p.r_end);
    }

    // The rest, in source order, on the one cursor (CSS Grid §8.5, step 4).
    // An item fixed to a column moves the cursor to that column, down a row
    // when the column is behind it, and on to the first row where its tracks
    // are free. An automatic item takes the first run of its span after the
    // cursor.
    for (size_t i = 0; i < in_flow.size(); ++i) {
        if (lock[i] == Lock::Column) {
            ItemPlacement& p = placements[i];
            const size_t c0 = std::min(p.c_start, num_cols - 1);
            const size_t cols = std::max<size_t>(1, std::min(p.c_end, num_cols) - c0);
            const size_t rows = row_span[i];
            if (c0 < auto_c) auto_r++;
            size_t r = auto_r;
            while (overlaps(r, rows, c0, cols)) ++r;
            p = {c0, c0 + cols, r, r + rows};
            for (size_t rr = r; rr < r + rows; ++rr)
                for (size_t c = c0; c < c0 + cols; ++c) occupy(rr, c);
            max_placed_row = std::max(max_placed_row, r + rows);
            auto_r = r;
            auto_c = c0;
            continue;
        }
        if (lock[i] != Lock::None) continue;
        if (dense_flow) {
            auto_c = 0;
            auto_r = 0;
        }
        if (column_flow) {
            // The columns of the explicit rows (a grid with none has one band),
            // and the implicit columns made as the items need them (Chromium 158:
            // with `column` and rows of 2, five items make a 2, 2, 1 column run
            // with a third implicit column).
            const size_t rows = row_span[i];
            const size_t cols = col_span[i];
            const size_t band = std::max<size_t>({size_t(1), s.grid_template_rows.size(), rows});
            while (true) {
                if (auto_r + rows > band) {
                    auto_r = 0;
                    auto_c++;
                    continue;
                }
                if (auto_c + cols > num_cols) {
                    num_cols = auto_c + cols;
                    append_implicit_tracks(num_cols);
                }
                if (overlaps(auto_r, rows, auto_c, cols)) {
                    auto_r++;
                    continue;
                }
                break;
            }
            placements[i] = {auto_c, auto_c + cols, auto_r, auto_r + rows};
            for (size_t rr = auto_r; rr < auto_r + rows; ++rr)
                for (size_t c = auto_c; c < auto_c + cols; ++c) occupy(rr, c);
            max_placed_row = std::max(max_placed_row, auto_r + rows);
            auto_r += rows;
            continue;
        }
        const size_t cols = std::min(col_span[i], num_cols);
        const size_t rows = row_span[i];
        while (true) {
            if (auto_c + cols > num_cols) {
                auto_c = 0;
                auto_r++;
            } else if (overlaps(auto_r, rows, auto_c, cols)) {
                auto_c++;
            } else {
                break;
            }
        }
        placements[i] = {auto_c, auto_c + cols, auto_r, auto_r + rows};
        for (size_t rr = auto_r; rr < auto_r + rows; ++rr)
            for (size_t c = auto_c; c < auto_c + cols; ++c) occupy(rr, c);
        max_placed_row = std::max(max_placed_row, auto_r + rows);
    }

    // Size columns after placement so each item's contribution goes to the
    // track it occupies. This handles single-track intrinsic contributions;
    // sizing contributions from spanning items remain an approximation.
    std::vector<float> col_widths(num_cols, 0.0f);
    float total_fr = 0.0f;
    for (size_t c = 0; c < num_cols; ++c) {
        col_widths[c] = tracks[c].min_px;
        total_fr += tracks[c].max_fr;
    }
    for (size_t i = 0; i < in_flow.size(); ++i) {
        const size_t c = placements[i].c_start;
        if (c >= num_cols || placements[i].c_end != c + 1) continue;
        if (tracks[c].max_px >= 0.0f || tracks[c].max_fr > 0.0f) continue;
        col_widths[c] = std::max(col_widths[c], min_content_width(*in_flow[i], 0.0f));
    }

    const float total_gaps = (num_cols > 1) ? (num_cols - 1) * col_gap : 0.0f;
    const float available = std::max(0.0f, dimensions.content.width - total_gaps);

    // Maximize bounded tracks, retaining the engine's existing treatment of
    // minmax lengths. Fixed tracks remain at their specified size.
    float base_sum = 0.0f;
    for (float w : col_widths) base_sum += w;
    const float initial_free = std::max(0.0f, available - base_sum);
    for (size_t c = 0; c < num_cols; ++c) {
        if (tracks[c].max_fr <= 0.0f && tracks[c].max_px > col_widths[c])
            col_widths[c] = std::min(tracks[c].max_px, col_widths[c] + initial_free);
    }

    // CSS Grid §12.5: find the flex fraction, freezing tracks whose base
    // exceeds their hypothetical share and retrying with the remaining tracks.
    if (total_fr > 0.0f) {
        std::vector<bool> frozen(num_cols, false);
        float fixed = 0.0f;
        float flex = total_fr;
        for (size_t c = 0; c < num_cols; ++c)
            if (tracks[c].max_fr <= 0.0f) fixed += col_widths[c];
        float fraction = 0.0f;
        while (true) {
            fraction = std::max(0.0f, available - fixed) / std::max(1.0f, flex);
            bool changed = false;
            for (size_t c = 0; c < num_cols; ++c) {
                if (tracks[c].max_fr > 0.0f && !frozen[c] &&
                    fraction * tracks[c].max_fr < col_widths[c]) {
                    frozen[c] = true;
                    fixed += col_widths[c];
                    flex -= tracks[c].max_fr;
                    changed = true;
                }
            }
            if (!changed) break;
        }
        for (size_t c = 0; c < num_cols; ++c)
            if (tracks[c].max_fr > 0.0f && !frozen[c])
                col_widths[c] = std::max(col_widths[c], fraction * tracks[c].max_fr);
    }

    // CSS Grid §12.6: stretch auto maxima using the free space left after
    // flexible tracks -- under justify-content: normal only (Align 3 §10:
    // start leaves auto tracks at their content width).
    float used = 0.0f;
    size_t auto_count = 0;
    for (size_t c = 0; c < num_cols; ++c) {
        used += col_widths[c];
        if (tracks[c].max_px < 0.0f && tracks[c].max_fr <= 0.0f) ++auto_count;
    }
    if (auto_count && s.justify_content == JustifyContent::Normal) {
        const float extra = std::max(0.0f, available - used) / static_cast<float>(auto_count);
        for (size_t c = 0; c < num_cols; ++c)
            if (tracks[c].max_px < 0.0f && tracks[c].max_fr <= 0.0f) col_widths[c] += extra;
    }
    const bool rtl = (s.direction == Direction::Rtl);
    const JustifyContent eff_col_justify = rtl ? flip_justify_for_reverse(s.justify_content) : s.justify_content;
    float total_cols_w = 0.0f;
    for (float w : col_widths) total_cols_w += w;
    AxisDistribution col_dist = distribute_justify(
        eff_col_justify, dimensions.content.width - (total_cols_w + total_gaps), num_cols, col_gap);
    std::vector<float> col_x(num_cols, 0.0f);
    float cur_x = col_dist.start;
    for (size_t idx = 0; idx < num_cols; ++idx) {
        const size_t c = rtl ? (num_cols - 1 - idx) : idx;
        col_x[c] = cur_x;
        cur_x += col_widths[c] + col_dist.gap;
    }

    // The explicit template is always there, even the rows no item reaches: an
    // empty `grid-template-rows` track is still a track of the grid (CSS Grid §7.2),
    // so it counts in the grid's height and in the gaps between tracks.
    size_t num_rows = std::max({size_t(1), max_placed_row, s.grid_template_rows.size()});
    std::vector<float> row_heights(num_rows, 0.0f);

    for (size_t i = 0; i < in_flow.size(); ++i) {
        size_t cs = std::min(placements[i].c_start, num_cols - 1);
        size_t ce = std::min(placements[i].c_end, num_cols);
        float item_w = (ce > cs)
            ? (rtl ? (col_x[cs] + col_widths[cs] - col_x[ce - 1])
                   : (col_x[ce - 1] + col_widths[ce - 1] - col_x[cs]))
            : col_widths[cs];

        // A share of **height** on a grid item is a share of the item's grid
        // **area**, and the area is not known until the rows are — so the
        // share is `auto` in this pass and the row is sized from what the item
        // contributes without it, which is how the loop between row and item
        // is broken (Chromium does the same). The share is answered below,
        // against the finished `area_h`, in the block-axis stretch case.
        // An iframe with definite fixed template rows takes that track height
        // immediately so its 150px intrinsic height does not expand a fixed
        // row (e.g. `grid-template-rows: 120px` with `height: 100%`).
        float item_avail_h = -1.0f;
        if (in_flow[i]->is_iframe_node() && placements[i].r_end <= s.grid_template_rows.size()) {
            float sum = 0.0f;
            bool all_fixed = true;
            for (size_t r = placements[i].r_start; r < placements[i].r_end; ++r) {
                if (s.grid_template_rows[r] < 0.0f) {
                    all_fixed = false;
                    break;
                }
                sum += s.grid_template_rows[r];
            }
            if (all_fixed) {
                if (placements[i].r_end > placements[i].r_start + 1) {
                    sum += row_gap * static_cast<float>(placements[i].r_end - placements[i].r_start - 1);
                }
                item_avail_h = sum;
            }
        }
        in_flow[i]->layout(item_w, item_avail_h);
        float item_h = in_flow[i]->dimensions.margin_box().height;
        size_t rs = std::min(placements[i].r_start, num_rows - 1);
        size_t span = std::max(size_t(1), placements[i].r_end - rs);
        float per_row_h = item_h / span;
        for (size_t r = rs; r < std::min(placements[i].r_end, num_rows); ++r) {
            row_heights[r] = std::max(row_heights[r], per_row_h);
        }
    }

    for (size_t r = 0; r < num_rows && r < s.grid_template_rows.size(); ++r) {
        float explicit_h = s.grid_template_rows[r];
        if (explicit_h >= 0.0f) {
            row_heights[r] = std::max(row_heights[r], explicit_h);
        }
    }

    // Implicit rows (CSS Grid §7.6) take grid-auto-rows, cycled over the rows
    // the explicit template does not name. A track is at least its minimum,
    // and at most its maximum when it has one; a fixed track is its length.
    // Its content may overflow it, as an explicit track's can.
    const size_t explicit_rows = s.grid_template_rows.size();
    for (size_t r = explicit_rows; r < num_rows && !s.grid_auto_rows.empty(); ++r) {
        const ComputedStyle::GridAutoRowDef& track =
            s.grid_auto_rows[(r - explicit_rows) % s.grid_auto_rows.size()];
        float h = std::max(row_heights[r], track.min_px);
        if (track.max_px >= 0.0f) h = std::min(h, std::max(track.max_px, track.min_px));
        row_heights[r] = h;
    }

    // Items aligned by their baseline (`align-self: baseline`, the
    // flag Phase 1546 keeps for it) share the row's baseline: the
    // largest above-baseline extent sets where that baseline sits,
    // and the row grows until the largest below-baseline extent fits
    // under it (CSS Align 3 §8.1, Grid §11.5). Only single-row items
    // take part; a baseline item spanning rows falls back to the
    // start edge. Offsets are read from the pass-1 layout above.
    std::vector<float> row_baseline(num_rows, 0.0f);
    std::vector<float> row_below_baseline(num_rows, 0.0f);
    std::vector<char> row_has_baseline(num_rows, 0);
    for (size_t i = 0; i < in_flow.size(); ++i) {
        if (!in_flow[i]->style || !in_flow[i]->style->align_self_baseline) continue;
        const size_t rs = std::min(placements[i].r_start, num_rows - 1);
        const size_t re = std::min(placements[i].r_end, num_rows);
        if (re - rs != 1) continue;
        const float above = grid_item_baseline_offset(*in_flow[i]);
        const float below = in_flow[i]->dimensions.margin_box().height - above;
        row_baseline[rs] = std::max(row_baseline[rs], above);
        row_below_baseline[rs] = std::max(row_below_baseline[rs], below);
        row_has_baseline[rs] = 1;
    }
    for (size_t r = 0; r < num_rows; ++r) {
        if (row_has_baseline[r])
            row_heights[r] = std::max(row_heights[r], row_baseline[r] + row_below_baseline[r]);
    }

    float container_inner_h = -1.0f;
    if (s.height >= 0.0f) {
        container_inner_h = (s.box_sizing == BoxSizing::BorderBox)
                                ? std::max(0.0f, s.height - v_padding_border)
                                : s.height;
    }

    float total_rows_h = 0.0f;
    for (float h : row_heights) total_rows_h += h;
    float total_row_gaps = (num_rows > 1) ? (num_rows - 1) * row_gap : 0.0f;

    float cur_y = 0.0f;
    float eff_row_gap = row_gap;
    if (container_inner_h >= 0.0f) {
        float remaining_row = container_inner_h - (total_rows_h + total_row_gaps);
        if (s.align_content == AlignContent::Stretch && remaining_row > 0.0f) {
            // CSS Grid §11.8: `align-content: stretch` expands auto-sized rows
            // equally while leaving fixed-size row tracks unchanged.
            // An implicit row stretches only when grid-auto-rows leaves it auto
            // (a fixed or minmax-bounded track does not grow).
            auto row_is_auto = [&](size_t r) {
                if (r < s.grid_template_rows.size()) return s.grid_template_rows[r] < 0.0f;
                if (s.grid_auto_rows.empty()) return true;
                return s.grid_auto_rows[(r - s.grid_template_rows.size()) % s.grid_auto_rows.size()].max_px < 0.0f;
            };
            size_t auto_rows = 0;
            for (size_t r = 0; r < num_rows; ++r) {
                if (row_is_auto(r)) ++auto_rows;
            }
            if (auto_rows > 0) {
                float extra = remaining_row / static_cast<float>(auto_rows);
                for (size_t r = 0; r < num_rows; ++r) {
                    if (row_is_auto(r)) row_heights[r] += extra;
                }
            }
        } else {
            AxisDistribution row_dist = distribute_align_content(
                s.align_content, remaining_row, num_rows, row_gap);
            cur_y = row_dist.start;
            eff_row_gap = row_dist.gap;
        }
    }

    std::vector<float> row_y(num_rows, 0.0f);
    for (size_t r = 0; r < num_rows; ++r) {
        row_y[r] = cur_y;
        cur_y += row_heights[r] + eff_row_gap;
    }

    for (size_t i = 0; i < in_flow.size(); ++i) {
        size_t cs = std::min(placements[i].c_start, num_cols - 1);
        size_t ce = std::min(placements[i].c_end, num_cols);
        size_t rs = std::min(placements[i].r_start, num_rows - 1);
        size_t re = std::min(placements[i].r_end, num_rows);

        auto& child = in_flow[i];
        const ComputedStyle& item_cs = *child->style;

        float area_x = (ce > cs && rtl) ? col_x[ce - 1] : col_x[cs];
        float area_w = (ce > cs)
            ? (rtl ? (col_x[cs] + col_widths[cs] - col_x[ce - 1])
                   : (col_x[ce - 1] + col_widths[ce - 1] - col_x[cs]))
            : col_widths[cs];
        float area_h = (re > rs) ? (row_y[re - 1] + row_heights[re - 1] - row_y[rs]) : row_heights[rs];

        // Inline-axis alignment: `justify-self` overrides `justify-items`.
        AlignItems eff_h = resolve_item_align(item_cs.justify_self, s.justify_items);
        float x_offset = 0.0f;
        switch (eff_h) {
            case AlignItems::Stretch:
                // A replaced element is not stretched: CSS Grid §6.6 and
                // §10.2 leave it at its intrinsic size, and stretching it to
                // the area made an `<img>` in a 200px grid 200 wide where
                // Chromium 158 and `main` both say 40. Its `width` is `auto`
                // here because the intrinsic size is no longer written into
                // the style (see `populate_special_element_box`), which is what
                // this test used to rely on.
                if (item_cs.width < 0.0f && item_cs.width_keyword == SizeKeyword::None &&
                    (child->box_type != BoxType::ImageNode ||
                     (child->is_iframe_node() && item_cs.justify_self == AlignSelf::Stretch))) {
                    float item_h_extra = child->dimensions.margin.left + child->dimensions.margin.right +
                                         child->dimensions.border.left + child->dimensions.border.right +
                                         child->dimensions.padding.left + child->dimensions.padding.right;
                    child->dimensions.content.width = std::max(0.0f, area_w - item_h_extra);
                }
                break;
            case AlignItems::Center:
                x_offset = (area_w - child->dimensions.margin_box().width) / 2.0f;
                break;
            case AlignItems::FlexEnd:
                x_offset = rtl ? 0.0f : (area_w - child->dimensions.margin_box().width);
                break;
            case AlignItems::FlexStart:
            default:
                x_offset = rtl ? (area_w - child->dimensions.margin_box().width) : 0.0f;
                break;
        }

        // A share of **height** on an item is a share of its grid **area**
        // (CSS Grid §6.6, §10.2), and the area is settled now: the row was
        // sized in the pass above from what the item contributes with the
        // share left `auto`, which is how the loop between row and item is
        // broken (Chromium does the same). So the item is laid out once more
        // with the area's height as the basis its share resolves against.
        // A 40 by 20 picture with `width: 50%; height: 50%` in a `200` by
        // `80` grid: rows 6 / 50 / 6 stretched to 200 by 80 leave the
        // picture's area 56 high, and 50% of it is 28 — the browser's answer
        // at every grid height, where the single pass left it at the row's
        // 50. It is laid out again whatever the alignment, because the share
        // is resolved against the area even when the item is not stretched
        // into it (`align-items: start` answers 28 too), and the layout is
        // asked for again because `resolve_percentages` writes into the
        // interned style while this box's own flags were cleared by its first
        // pass, which would otherwise return at the top of `layout()`.
        if (item_cs.height_percent >= 0.0f || item_cs.min_height_percent >= 0.0f ||
            item_cs.max_height_percent >= 0.0f) {
            child->needs_layout = true;
            child->layout(area_w, area_h);
        }

        // Block-axis alignment: `align-self` overrides `align-items`.
        // A baseline item keeps its content height (the stretch case
        // below must not take it) and sits on the row's shared
        // baseline, computed in the row-sizing pass above.
        AlignItems eff_v = resolve_item_align(item_cs.align_self, s.align_items);
        float y_offset = 0.0f;
        if (item_cs.align_self_baseline && re - rs == 1 && row_has_baseline[rs]) {
            y_offset = row_baseline[rs] - grid_item_baseline_offset(*child);
        } else switch (eff_v) {
            case AlignItems::Stretch: {
                // A replaced element whose **width** the page declared is not
                // stretched on the block axis either: the ratio has already
                // answered its height. A 40 by 20 picture with `width: 50%` in
                // a grid of `width: 200px` is 100 by **50** in Chromium 158 at
                // every grid height; stretching it to the row made it 50 at 40,
                // 53.33 at 80 and 80 at 160. A replaced element with `width:
                // auto` is left alone by the inline-axis case above and still
                // takes the row here, which is what the rest of the page wants.
                const bool ratio_answers_height =
                    child->box_type == BoxType::ImageNode && !child->is_iframe_node() &&
                    (item_cs.width >= 0.0f || item_cs.width_percent >= 0.0f);
                if (item_cs.height < 0.0f && !ratio_answers_height &&
                    (!child->is_iframe_node() || item_cs.align_self == AlignSelf::Stretch)) {
                    float item_v_extra = child->dimensions.margin.top + child->dimensions.margin.bottom +
                                         child->dimensions.border.top + child->dimensions.border.bottom +
                                         child->dimensions.padding.top + child->dimensions.padding.bottom;
                    child->dimensions.content.height = std::max(0.0f, area_h - item_v_extra);
                }
                break;
            }
            case AlignItems::Center:
                y_offset = (area_h - child->dimensions.margin_box().height) / 2.0f;
                break;
            case AlignItems::FlexEnd:
                y_offset = area_h - child->dimensions.margin_box().height;
                break;
            case AlignItems::FlexStart:
            default:
                y_offset = 0.0f;
                break;
        }

        float new_x = dimensions.content.x + area_x + x_offset +
                      child->dimensions.margin.left + child->dimensions.border.left + child->dimensions.padding.left;
        float new_y = dimensions.content.y + row_y[rs] + y_offset +
                      child->dimensions.margin.top + child->dimensions.border.top + child->dimensions.padding.top;

        const ComputedStyle& post_cs = *child->style;
        child->relative_offset_x = 0.0f;
        child->relative_offset_y = 0.0f;
        if (post_cs.position == Position::Relative) {
            const auto inset = post_cs.used_insets(area_w, area_h);
            if (post_cs.has_left) { new_x += inset.left; child->relative_offset_x = inset.left; }
            else if (post_cs.has_right) { new_x -= inset.right; child->relative_offset_x = -inset.right; }
            if (post_cs.has_top) { new_y += inset.top; child->relative_offset_y = inset.top; }
            else if (post_cs.has_bottom) { new_y -= inset.bottom; child->relative_offset_y = -inset.bottom; }
        }

        float dx = new_x - child->dimensions.content.x;
        float dy = new_y - child->dimensions.content.y;
        child->shift_position(dx, dy);
    }

    float total_grid_h = cur_y > 0.0f ? (cur_y - eff_row_gap) : 0.0f;
    dimensions.content.height = (container_inner_h >= 0.0f) ? container_inner_h : total_grid_h;
}

void LayoutBox::layout_inline(float containing_width) {
    float x_cursor = 0.0f;
    float max_child_height = 0.0f;

    for (auto& child : children) {
        child->layout(containing_width);
        child->dimensions.content.x = dimensions.content.x + x_cursor + child->dimensions.margin.left;
        child->dimensions.content.y = dimensions.content.y + child->dimensions.margin.top;

        x_cursor += child->dimensions.margin_box().width;
        max_child_height = std::max(max_child_height, child->dimensions.margin_box().height);
    }

    dimensions.content.width = x_cursor;
    dimensions.content.height = max_child_height;
}

void LayoutBox::layout_text(float containing_width) {
    lines.clear();
    const ComputedStyle& s = *style;
    FontRenderer& font_renderer = FontRenderer::instance();
    const bool italic = s.font_style != FontStyle::Normal;
    // `font-kerning: none` has to reach the pen, or the property is a word in a
    // stylesheet and nothing else: the box would be measured with the pairs and
    // its text drawn without them, which is the drift findings 84 and 97 are
    // both about. Measured and painted with the same flag, from the same style.
    const bool kerning = s.kerning_enabled();
    const uint8_t ligs = s.ligature_flags();
    // `font-variant-caps` is the same contract: the face's own small capitals
    // are asked for here, and the pen that draws the line asks with the same
    // bits, so a measured width and a painted line are one decision.
    const uint8_t caps = s.caps_flags();
    // A space takes both separations: the letter spacing every character
    // gets and the word spacing a space gets on top of it.
    const float space_advance = font_renderer.measure_text(
        " ", s.font_size, s.font_weight, s.font_family, italic, kerning,
        s.font_width_class(), true, false, ligs, 0u, /*script_context_danda=*/0u,
        s.letter_spacing_px, s.word_spacing_px, caps);
    float line_h = s.effective_line_height();

    if (containing_width <= 0.0f) containing_width = 800.0f;

    // Word wrap
    std::stringstream ss(text);
    std::string word;
    std::string current_line;
    float current_w = 0.0f;
    float max_w = 0.0f;

    while (ss >> word) {
        const float word_w = font_renderer.measure_text(
            word, s.font_size, s.font_weight, s.font_family, italic, kerning,
            s.font_width_class(), true, false, ligs, 0u, /*script_context_danda=*/0u,
            s.letter_spacing_px, s.word_spacing_px, caps);
        const float space_w = current_line.empty() ? 0.0f : space_advance;

        if (!current_line.empty() && (current_w + space_w + word_w) > containing_width) {
            lines.push_back(current_line);
            max_w = std::max(max_w, current_w);
            current_line = word;
            current_w = word_w;
        } else {
            if (!current_line.empty()) {
                current_line += " ";
                current_w += space_w;
            }
            current_line += word;
            current_w += word_w;
        }
    }

    if (!current_line.empty()) {
        lines.push_back(current_line);
        max_w = std::max(max_w, current_w);
    }

    if (lines.empty()) {
        lines.push_back(text);
        max_w = font_renderer.measure_text(
            text, s.font_size, s.font_weight, s.font_family, italic, kerning,
            s.font_width_class(), true, false, ligs, 0u, /*script_context_danda=*/0u,
            s.letter_spacing_px, s.word_spacing_px, caps);
    }

    dimensions.content.width = max_w;
    dimensions.content.height = lines.size() * line_h;
}

struct InlineItem {
    enum class Type { Text, Space, LineBreak, Float, OutOfFlow, BlockOutOfFlow };
    Type type{Type::Text};
    std::string text;
    float width{0.0f};
    float height{0.0f};
    /// What the pen advances by. The same as `width` except for a replaced
    /// element, whose margin stands outside the rectangle the painter draws
    /// the image in but inside the room the line gives it (CSS 2.1 §10.3.2).
    float advance{0.0f};
    bool preserve_space{false};
    // The word that follows a float standing inside an inline box. A float is
    // not a break opportunity (CSS 2.1 §9.5: it is placed in the block
    // formatting context, out of the inline flow), so a word on either side of
    // it is one word and stays on its line beside the float.
    bool glue{false};
    /// A piece the emergency break of `overflow-wrap: anywhere` or
    /// `break-word` made (Phase 1216's per-code-point split, CSS Text 4
    /// §5.5): the style it carries says the word is not breakable, but the
    /// break it came from is a soft wrap opportunity, so the piece wraps
    /// like a word of its own and is no unbroken run.
    bool emergency_breakable{false};
    uint32_t script_context{0};
    /// The danda context plan of the paragraph around this word (Phase 1650):
    /// the plan an unbounded danda takes when this word is shaped on its own.
    /// Resolved from the paragraph's strong script endpoints in step 2a; `0`
    /// only for items that are not text.
    uint32_t script_context_danda{0};
    SharedComputedStyle style;
    std::shared_ptr<LayoutBox> source_box;
    // The enclosing inline box whose background this item's (merged) style
    // carries, set by `collect_items`' fold where the fold applies the box's
    // background: the painter reads the box's element's decoded `url()` images
    // through it, which is the path a real inline element's picture lacked.
    // Non-owning: the named box owns the item's subtree and outlives it.
    const LayoutBox* background_box{nullptr};
    std::vector<Color> ancestor_backgrounds;
};

// Phase 1216: one item per code point, so a breaker that breaks between items
// has the opportunities CSS Text gives inside a word. `glue_counts` keeps the
// no-break characters (U+00A0, U+202F, U+2060, U+FEFF) joined to their
// neighbours, which is what `word-break: break-all` does and what the
// emergency break of `overflow-wrap: anywhere` does not.
static void split_text_at_code_points(std::vector<InlineItem>& out, const InlineItem& item,
                                      const ComputedStyle& para_style, bool glue_counts) {
    const std::string& word = item.text;
    const ComputedStyle& es = *item.style;
    auto code_point_at = [&](std::size_t at, std::size_t& len) {
        const unsigned char b0 = static_cast<unsigned char>(word[at]);
        uint32_t cp = b0;
        len = 1;
        if (b0 >= 0x80u) {
            if ((b0 & 0xe0u) == 0xc0u) { len = 2; cp = b0 & 0x1fu; }
            else if ((b0 & 0xf0u) == 0xe0u) { len = 3; cp = b0 & 0x0fu; }
            else if ((b0 & 0xf8u) == 0xf0u) { len = 4; cp = b0 & 0x07u; }
            for (std::size_t k = 1; k < len && at + k < word.size(); ++k) {
                cp = (cp << 6) | (static_cast<unsigned char>(word[at + k]) & 0x3fu);
            }
        }
        return cp;
    };
    auto is_glue = [](uint32_t cp) {
        return cp == 0x00a0u || cp == 0x202fu || cp == 0x2060u || cp == 0xfeffu;
    };
    // The same code point has the same room every time it comes round, and a
    // long unbroken string repeats a few of them many times, so each distinct
    // fragment is measured once for this item.
    std::map<std::string, float> measured;
    auto push_fragment = [&](std::size_t from, std::size_t to) {
        InlineItem piece = item;
        piece.text = word.substr(from, to - from);
        piece.glue = false;
        auto seen = measured.find(piece.text);
        if (seen == measured.end()) {
            seen = measured.emplace(piece.text,
                                    measure_text_word_for_bidi(piece.text, piece.style,
                                                               para_style, es.kerning_enabled(),
                                                               piece.script_context,
                                                               piece.script_context_danda))
                       .first;
        }
        piece.width = seen->second;
        piece.advance = 0.0f;
        out.push_back(std::move(piece));
    };
    std::size_t fragment_start = 0;
    std::size_t at = 0;
    uint32_t previous = 0;
    bool first = true;
    while (at < word.size()) {
        std::size_t len = 1;
        const uint32_t cp = code_point_at(at, len);
        if (!first && (!glue_counts || (!is_glue(previous) && !is_glue(cp)))) {
            push_fragment(fragment_start, at);
            fragment_start = at;
        }
        previous = cp;
        first = false;
        at += len;
    }
    push_fragment(fragment_start, word.size());
}

using InlineOverrideCache = std::unordered_map<
    const ComputedStyle*,
    std::unordered_map<const ComputedStyle*, SharedComputedStyle>>;

static void collect_items(
    const std::shared_ptr<LayoutBox>& box,
    std::vector<InlineItem>& items,
    InlineOverrideCache& override_cache,
    float available_width,
    const ComputedStyle& para_style,
    bool inside_inline = false,
    float containing_height = -1.0f
) {
    if (!box) return;
    if (stack_is_exhausted()) return;   // inline boxes nested too deeply to follow
    if (box->style->is_out_of_flow()) {
        // An out-of-flow box contributes nothing to line breaking, but the pen
        // where it stands is its static position when neither inset is
        // specified (CSS 2.1 §10.3.7, §10.6.4). Keep a zero-width marker in
        // source order; the line pass consumes it without making a fragment,
        // changing line metrics or painting the box in this context. A box
        // that was block-level keeps its hypothetical block position instead
        // of the line's pen.
        InlineItem marker;
        marker.type = box->style->out_of_flow_was_inline_level
                          ? InlineItem::Type::OutOfFlow
                          : InlineItem::Type::BlockOutOfFlow;
        marker.source_box = box;
        items.push_back(std::move(marker));
        return;
    }
    // A `list-item`'s marker box is outside the principal box (CSS Lists 3):
    // it is no part of any line its parent lays out, wherever this collection
    // runs. `resolve_list_markers` gives it its place after the layout.
    if (box->is_marker) return;
    if (box->style->is_floated()) {
        // A float of the box that has the lines is placed by step 2b, which
        // walks that box's own children. A float inside an inline box is in the
        // same block formatting context and beside the same lines (CSS 2.1
        // §9.5), so it is marked here, in the order the inline content comes
        // in, and placed when the line it is on is known.
        if (!inside_inline) return;
        InlineItem item;
        item.type = InlineItem::Type::Float;
        item.style = box->style;
        item.source_box = box;
        items.push_back(std::move(item));
        return;
    }

    if (box->box_type == BoxType::TextNode) {
        const SharedComputedStyle& effective_style = box->style;
        const ComputedStyle& es = *effective_style;
        FontRenderer& font_renderer = FontRenderer::instance();
        const bool kerning = es.kerning_enabled();
        const float space_w = font_renderer.measure_text(
            " ", es.font_size, es.font_weight, es.font_family,
            es.font_style != FontStyle::Normal, kerning, es.font_width_class(),
            true, false, es.ligature_flags(),
            0u, /*script_context_danda=*/0u, es.letter_spacing_px, es.word_spacing_px,
            es.caps_flags());
        const float line_h = es.effective_line_height();
        const WhiteSpace ws = es.white_space;
        const bool preserve_newlines = (ws == WhiteSpace::Pre || ws == WhiteSpace::PreWrap ||
                                        ws == WhiteSpace::PreLine || ws == WhiteSpace::BreakSpaces);
        const bool preserve_spaces = (ws == WhiteSpace::Pre || ws == WhiteSpace::PreWrap ||
                                      ws == WhiteSpace::BreakSpaces);

        size_t i = 0;
        const std::string& str = box->text;
        while (i < str.length()) {
            if (preserve_newlines && (str[i] == '\n' || str[i] == '\r')) {
                if (str[i] == '\r' && i + 1 < str.length() && str[i + 1] == '\n') i += 2;
                else ++i;
                InlineItem br;
                br.type = InlineItem::Type::LineBreak;
                br.height = line_h;
                br.style = effective_style;
                br.source_box = box;
                items.push_back(std::move(br));
            } else if (std::isspace(static_cast<unsigned char>(str[i]))) {
                if (preserve_spaces) {
                    size_t start = i;
                    while (i < str.length() && std::isspace(static_cast<unsigned char>(str[i])) &&
                           str[i] != '\n' && str[i] != '\r') {
                        ++i;
                    }
                    std::string run = str.substr(start, i - start);
                    InlineItem item;
                    item.type = InlineItem::Type::Space;
                    item.preserve_space = true;
                    item.width = space_w * static_cast<float>(run.size());
                    item.text = std::move(run);
                    item.height = line_h;
                    item.style = effective_style;
                    item.source_box = box;
                    items.push_back(std::move(item));
                } else {
                    while (i < str.length() && std::isspace(static_cast<unsigned char>(str[i])) &&
                           (!preserve_newlines || (str[i] != '\n' && str[i] != '\r'))) {
                        ++i;
                    }
                    const auto previous_in_flow = std::find_if(
                        items.rbegin(), items.rend(), [](const InlineItem& candidate) {
                            return candidate.type != InlineItem::Type::OutOfFlow;
                        });
                    if (previous_in_flow != items.rend() &&
                        previous_in_flow->type == InlineItem::Type::Space &&
                        !previous_in_flow->preserve_space) {
                        continue;
                    }
                    InlineItem item;
                    item.type = InlineItem::Type::Space;
                    item.text = " ";
                    item.width = space_w;
                    item.height = line_h;
                    item.style = effective_style;
                    item.source_box = box;
                    items.push_back(std::move(item));
                }
            } else {
                size_t start = i;
                while (i < str.length() && !std::isspace(static_cast<unsigned char>(str[i]))) {
                    ++i;
                }
                std::string word = str.substr(start, i - start);
                InlineItem item;
                item.type = InlineItem::Type::Text;
                item.text = std::move(word);
                item.height = line_h;
                item.style = effective_style;
                item.source_box = box;
                // Two words with nothing breakable between them are one
                // word (CSS Text 3 §5.1: an inline box's end is not a soft
                // wrap opportunity; finding 1240). The end of a generated
                // run or of an inline element used to stand as a break
                // between its last word and the text after it, so `ghxy`
                // broke to `gh` / `xy`. The word that continues the
                // previous one is `glue`d to it, and `break_lines` wraps
                // the run as a whole from its first word.
                if (!items.empty() && items.back().type == InlineItem::Type::Text &&
                    !items.back().text.empty() && items.back().source_box &&
                    items.back().source_box->box_type == BoxType::TextNode) {
                    item.glue = true;
                }
                items.push_back(std::move(item));
            }
        }
    } else if (box->box_type == BoxType::InlineNode) {
        const ComputedStyle& bs = *box->style;
        if (box->node && box->node->is_element() && !box->node->as_element()->is_foreign() &&
            box->node->as_element()->tag_name() == "br") {
            InlineItem br;
            br.type = InlineItem::Type::LineBreak;
            br.height = bs.effective_line_height();
            br.style = box->style;
            br.source_box = box;
            items.push_back(std::move(br));
            return;
        }
        const bool has_bg = bs.is_visible() && (!bs.background_color.is_transparent() || bs.has_background_image);
        const bool has_rad = bs.border_radius > 0.0f;
        const bool has_dec = bs.is_visible() && bs.has_text_decoration();
        // The used border, as on a block (`used_border`): a width under a style that draws nothing
        // takes no room, so the initial `medium` (3px) under a styleless edge is zero here.
        const EdgeSizes bdr = used_border(bs.border_width, bs.border_style);
        const bool has_bdr = bs.is_visible() && (bdr.left > 0.0f || bdr.top > 0.0f ||
                             bdr.right > 0.0f || bdr.bottom > 0.0f);

        const float margin_left = bs.margin.left;
        const float pad_bdr_left = bs.padding.left + bdr.left;
        const float pad_bdr_right = bs.padding.right + bdr.right;
        const float margin_right = bs.margin.right;

        auto push_spacer = [&](float w, bool paint_box) {
            // A margin may be negative (CSS 2.1 §8.3): it pulls the pen back
            // rather than adding a gap, which is how a label is pulled over an
            // icon. Only the spacers that paint a box (padding and border,
            // both non-negative) require a positive width.
            if (w == 0.0f) return;
            if (paint_box && w < 0.0f) return;
            InlineItem sp;
            sp.type = paint_box ? InlineItem::Type::Text : InlineItem::Type::Space;
            sp.preserve_space = true;
            sp.width = w;
            sp.height = paint_box ? bs.effective_line_height() : 0.0f;
            sp.style = box->style;
            sp.source_box = box;
            items.push_back(std::move(sp));
        };

        const size_t before_left = items.size();
        push_spacer(margin_left, false);
        push_spacer(pad_bdr_left, has_bg || has_bdr);

        const size_t initial_count = items.size();
        for (const auto& ch : box->children) {
            collect_items(ch, items, override_cache, available_width, para_style, true,
                          containing_height);
        }
        const auto first_new_item = items.begin() + initial_count;
        const bool has_in_flow_content = std::any_of(
            first_new_item, items.end(), [](const InlineItem& item) {
                return item.type != InlineItem::Type::OutOfFlow;
            });
        const bool has_out_of_flow_markers = std::any_of(
            first_new_item, items.end(), [](const InlineItem& item) {
                return item.type == InlineItem::Type::OutOfFlow;
            });

        if (has_in_flow_content) {
            // An enclosing inline box (including an inline `<body>`, whose
            // background Chromium paints on its line fragments in addition to
            // propagating it to the canvas) paints BEHIND any descendant inline
            // box's own background. When a descendant already carries a
            // translucent background, record this ancestor's background in
            // `ancestor_backgrounds` so the painter composites every layer
            // outermost-to-innermost instead of dropping or overwriting layers.
            if (has_bg || has_rad || has_dec || has_bdr) {
                const ComputedStyle* inline_key = box->style.get();
                auto& inner_cache = override_cache[inline_key];
                for (size_t idx = initial_count; idx < items.size(); ++idx) {
                    if (items[idx].type == InlineItem::Type::OutOfFlow) continue;
                    // Do not paint the outer inline span's background/border over
                    // an atomic inline child (its own paint_atom handles it).
                    if (items[idx].source_box && items[idx].source_box->style->is_atomic_inline()) {
                        continue;
                    }
                    // A float's mark is not a fragment and takes no style of
                    // this box: the float is laid out with its own.
                    if (items[idx].type == InlineItem::Type::Float) {
                        continue;
                    }
                    const ComputedStyle* item_key = items[idx].style.get();
                    const ComputedStyle& cur = *item_key;
                    // A descendant that carries its own background image (a
                    // `url()` layer, with a transparent colour) still "has a
                    // background": the enclosing inline's background must be
                    // composited behind it via `ancestor_backgrounds`, not
                    // painted over it. Treating only an opaque colour as a
                    // background let an outer span's colour overwrite a nested
                    // span's `url()` layers and `background_box`.
                    const bool cur_has_bg =
                        !cur.background_color.is_transparent() || cur.has_background_image;
                    if (has_bg && cur_has_bg) {
                        if (cur.background_color.a < 255) {
                            items[idx].ancestor_backgrounds.push_back(bs.background_color);
                        }
                    }
                    const bool apply_bg = has_bg && !cur_has_bg;
                    const bool already_matches =
                        (!apply_bg || (cur.background_color == bs.background_color &&
                                       cur.background_layers == bs.background_layers &&
                                       cur.background_image_layers == bs.background_image_layers &&
                                       cur.has_background_image == bs.has_background_image)) &&
                        (!has_rad || cur.border_radius == bs.border_radius) &&
                        (!has_dec || cur.same_text_decoration(bs)) &&
                        (!has_bdr || (cur.border_width == bs.border_width && cur.border_color == bs.border_color));
                    if (already_matches) {
                        continue;
                    }
                    auto it = inner_cache.find(item_key);
                    if (it != inner_cache.end()) {
                        items[idx].style = it->second;
                        if (apply_bg) items[idx].background_box = box.get();
                    } else {
                        ComputedStyle merged = cur;
                        if (apply_bg) {
                            merged.background_color = bs.background_color;
                            // The layers ride with the colour: an inline box's
                            // background-image layers have to reach the text
                            // fragments they paint over, or a gradient (or a
                            // `url()`) on a real `<span>` never reaches the
                            // line painter at all — the fragment's style was
                            // the text's, which carries no background of its
                            // own (task row: the inline box's colour was its
                            // line box, and its gradient painted nothing).
                            merged.background_layers = bs.background_layers;
                            merged.background_image_layers = bs.background_image_layers;
                            merged.has_background_image = bs.has_background_image;
                            // The tiler reads the layer's position, size,
                            // repeat and attachment off the style it is
                            // handed: the pictures of a positioned span would
                            // land at the default phase without these.
                            merged.background_position_x_layers = bs.background_position_x_layers;
                            merged.background_position_y_layers = bs.background_position_y_layers;
                            merged.background_size_layers = bs.background_size_layers;
                            merged.background_repeat_layers = bs.background_repeat_layers;
                            // The tiler prefers the per-axis fold of the same
                            // pair when the style carries one: every style
                            // does (the field defaults to one `repeat repeat`
                            // entry), so a `no-repeat` that copied only the
                            // pair above would still tile — the text's own
                            // default axes would win over the box's pair.
                            merged.background_repeat_axes_layers = bs.background_repeat_axes_layers;
                            merged.background_attachment_layers = bs.background_attachment_layers;
                        }
                        if (has_rad) merged.border_radius = bs.border_radius;
                        if (has_dec) merged.copy_text_decoration_from(bs);
                        if (has_bdr) {
                            merged.border_width = bs.border_width;
                            merged.border_color = bs.border_color;
                        }
                        auto shared = std::make_shared<const ComputedStyle>(std::move(merged));
                        inner_cache.emplace(item_key, shared);
                        items[idx].style = std::move(shared);
                        // The pictures read the element through the box: the
                        // fold that carries the layers also names the box they
                        // came from, or the painter would hold layers with no
                        // decoded pixels to paint them with.
                        if (apply_bg) items[idx].background_box = box.get();
                    }
                }
            }
            push_spacer(pad_bdr_right, has_bg || has_bdr);
            push_spacer(margin_right, false);
        } else if (margin_left <= 0.0f && pad_bdr_left <= 0.0f &&
                   pad_bdr_right <= 0.0f && margin_right <= 0.0f) {
            if (has_out_of_flow_markers) {
                std::vector<InlineItem> markers;
                markers.reserve(items.size() - initial_count);
                for (size_t idx = initial_count; idx < items.size(); ++idx) {
                    if (items[idx].type == InlineItem::Type::OutOfFlow) {
                        markers.push_back(std::move(items[idx]));
                    }
                }
                items.resize(before_left);
                for (auto& marker : markers) items.push_back(std::move(marker));
            } else {
                items.resize(before_left);
            }
        } else {
            push_spacer(pad_bdr_right, has_bg || has_bdr);
            push_spacer(margin_right, false);
        }
    } else if (box->box_type == BoxType::ImageNode) {
        // A replaced element in a line is an atomic inline-level box: its
        // margin box is what the line advances over, and its percentages are
        // shares of the containing block's width (CSS 2.1 §10.3.2). `layout()`
        // would lay it out, but the containing width is the one this
        // formatting context has, and there is no second pass here — so both
        // happen on this box directly.
        box->layout_as_inline_item(available_width, containing_height);
        // The item is the image's **margin** box, as an `inline-block`'s is:
        // CSS 2.1 §10.3.2 gives a replaced element the same box, and it is what
        // the line advances over. The painter draws the image at the box's own
        // content rectangle rather than at the fragment (see `emit_contents`),
        // because the fragment is the margin box.
        InlineItem item;
        item.type = InlineItem::Type::Text;
        item.width = box->dimensions.margin_box().width;
        item.height = box->dimensions.margin_box().height;
        item.advance = item.width;
        item.style = box->style;
        item.source_box = box;
        items.push_back(std::move(item));
    } else if (box->style->is_atomic_inline()) {
        // An atomic inline-level box -- inline-block, inline flex, inline
        // grid -- lays out with the width it is offered and takes one
        // unbreakable item on the line (CSS 2.1 §9.2.2.1). The flex/grid
        // box's own layout() dispatches to `layout_flex`/`layout_grid`,
        // which shrink it to fit when its width is auto. The height this
        // formatting context was laid out against goes with the width: it
        // is the containing block's, which is what a percentage height on
        // the item is a share of (CSS 2.1 §10.5). Without it the share
        // resolved against no height and became `auto`, so an
        // `inline-block` of `height: 50%` in a 300px block was 19px tall
        // here and 150 in Chromium 158 (row 111).
        box->layout(available_width, containing_height);
        InlineItem item;
        item.type = InlineItem::Type::Text;
        item.width = box->dimensions.margin_box().width;
        item.height = box->dimensions.margin_box().height;
        item.style = box->style;
        item.source_box = box;
        items.push_back(std::move(item));
    }
}

// Whether an `inline-block` must be measured **before** its children are laid
// out. Only children that cannot answer their own size without the block's
// measured width need it: a **share** (`width`/`height`/margins in percent) is
// resolved against this box, and a **float** is out of the line but still
// counts toward the shrink-to-fit width. Every other inline-block is better
// answered by the lines themselves (step 3 of `layout_inline_formatting_context`),
// which reorder bidi text; the intrinsic walk here does not, and measuring a
// `dir="rtl"` override here gave 54 for the 44 Chromium, `main` and suite 1035
// all have.
bool LayoutBox::needs_measure_before_children() const {
    for (const auto& child : children) {
        if (!child || !child->style) continue;
        if (child->style->is_out_of_flow()) continue;
        if (child->style->is_floated()) return true;
        if (child->style->width_percent >= 0.0f || child->style->max_width_percent >= 0.0f ||
            child->style->min_width_percent >= 0.0f) {
            return true;
        }
    }
    return false;
}

void LayoutBox::layout_inline_formatting_context(float containing_width,
                                                 bool cb_intrinsic,
                                                 float containing_height) {
    line_boxes.clear();
    const ComputedStyle& s = *style;

    // The two modes whose inline axis is the page's vertical one (CSS Writing
    // Modes 3 §2.1): a line in them runs down the page and each glyph a quarter
    // turn clockwise, so the lines are columns and a run's advance along its
    // line is the page's height (Phase 1733). The `sideways-` modes and the SVG
    // spelling leave this false, as they do the block cursor.
    const bool vertical_lines =
        s.writing_mode == "vertical-rl" || s.writing_mode == "vertical-lr";
    const bool line_start_is_right = s.writing_mode == "vertical-rl";
    // The length the lines are broken at when the box's inline size is `auto`:
    // longer than any page, so the walk below never wraps and the box takes the
    // extent the runs ask for.
    constexpr float kUnboundedInlineSize = 1.0e6f;

    // 1. Calculate Content Width
    float h_padding_border = dimensions.border.left + dimensions.border.right +
                            dimensions.padding.left + dimensions.padding.right;
    float v_padding_border = dimensions.border.top + dimensions.border.bottom +
                            dimensions.padding.top + dimensions.padding.bottom;
    float total_horizontal_spacing = dimensions.margin.left + dimensions.margin.right + h_padding_border;

    // CSS 2.1 §10.6.3 and §10.7, CSS Sizing 3 §2.1 and §5.2: the declared
    // height is a content-box height unless `box-sizing` says otherwise, and
    // the used height is then clamped by `min-height` and `max-height`.
    // `layout_block`'s step 4 does this for a block whose children are blocks;
    // this path took `s.height` as it stood and never clamped, so every box
    // with text in it ignored all three — `min-height: 20px` on a one-line
    // box was its content height of 12, `max-height` stopped nothing, and
    // `box-sizing: border-box` let the padding add to the height.
    // The maximum is applied before the minimum so that an over-constrained
    // pair — `min-height` greater than `max-height` — answers the minimum,
    // which is what CSS 2.1 §10.4 requires of the pair and what Chromium 158
    // gives (`min-height: 40px; max-height: 20px` is 40, not 20).
    auto content_height_from = [&](float auto_height) -> float {
        float height = auto_height;
        if (s.height >= 0.0f) {
            height = (s.box_sizing == BoxSizing::BorderBox)
                         ? std::max(0.0f, s.height - v_padding_border)
                         : s.height;
        } else if (!ignore_own_width && !s.is_out_of_flow() && !s.is_floated()) {
            // CSS Sizing 4 §5: an auto height takes the ratio's transfer as a
            // floor when the width is settled — before the clamps below, so
            // `max-height` still wins over it (row 155). A width that would
            // be measured (shrink-to-fit, `fit-content`) or a fill of a
            // measured width is not settled, and waits for step 3 to place
            // the box's own size (the same read `layout_block` makes).
            float rn = 0.0f;
            float rd = 1.0f;
            if (preferred_ratio(s, rn, rd)) {
                const bool pflex = [&] {
                    auto p = parent.lock();
                    return p && (p->box_type == BoxType::FlexNode ||
                                 p->box_type == BoxType::GridNode);
                }();
                const bool item = pflex && !s.is_out_of_flow() && !s.is_floated() &&
                                  item_lays_out_at_its_area(*this);
                const bool own_fit =
                    s.width_fit_content || s.width_keyword != SizeKeyword::None ||
                    (s.is_inline_block() && s.width < 0.0f && !ignore_own_width && !item);
                const bool width_definite =
                    s.width >= 0.0f ? (s.width_percent == kNoPercent || !cb_intrinsic)
                                    : (!own_fit && !cb_intrinsic);
                if (width_definite) {
                    height = std::max(
                        height, transferred_content_height(
                                    dimensions.content.width, h_padding_border,
                                    v_padding_border, rn, rd, s.box_sizing));
                }
            }
        }
        if (s.max_height >= 0.0f) {
            const float max_h = (s.box_sizing == BoxSizing::BorderBox)
                                    ? std::max(0.0f, s.max_height - v_padding_border)
                                    : s.max_height;
            height = std::min(height, max_h);
        }
        if (s.min_height >= 0.0f) {
            const float min_h = (s.box_sizing == BoxSizing::BorderBox)
                                    ? std::max(0.0f, s.min_height - v_padding_border)
                                    : s.min_height;
            height = std::max(height, min_h);
        }
        return height;
    };

    // A flex or grid item is blockified (CSS Display 3 §2.7): an in-flow item
    // lays out at the size its container's algorithm gives it, so the §10.3.9
    // measure below does not run where the algorithm stretches the item —
    // the block path skips it the same way in `layout_block`. Out-of-flow and
    // floated boxes are no items and keep their shrink-to-fit (CSS 2.1
    // §10.3.7 and §10.3.5); an item the algorithm does not stretch keeps the
    // measure, which answers fit-content against the area.
    const bool is_flex_or_grid_item = [&]() {
        if (auto p = parent.lock()) {
            if (p->box_type != BoxType::FlexNode && p->box_type != BoxType::GridNode) {
                return false;
            }
        } else {
            return false;
        }
        return !s.is_out_of_flow() && !s.is_floated() && item_lays_out_at_its_area(*this);
    }();
    if (s.width >= 0.0f && !ignore_own_width) {
        dimensions.content.width = (s.box_sizing == BoxSizing::BorderBox)
                                       ? std::max(0.0f, s.width - h_padding_border)
                                       : s.width;
    } else if (!ignore_own_width && grid_item_fits_content_width(*this)) {
        // The same measure `layout_block` makes for a grid item that fits its
        // content: this box's inline content is laid out here, so it is
        // measured here, and the alignment places the box in its track.
        const float min_content = std::max(
            0.0f, min_content_width(*this, 0.0f) - h_padding_border);
        const float max_content = std::max(
            min_content, max_content_width(*this, 0.0f) - h_padding_border);
        const float available = std::max(0.0f, containing_width - total_horizontal_spacing);
        dimensions.content.width = std::min(max_content, std::max(min_content, available));
    } else if (s.is_inline_block() && !ignore_own_width && needs_measure_before_children() &&
               !is_flex_or_grid_item) {
        // §10.3.9: an `inline-block` with `width: auto` is shrink-to-fit, and
        // the measure has to happen **before** its children are laid out, or a
        // child's share is resolved against the block that encloses this one:
        // a 40 by 20 picture with `width: 50%` in an inline-block in a 300px
        // row was 150 by 75, where Chromium 158 shrinks the box to the
        // picture's own 40 and makes the picture 20.
        //
        // Only a box whose children need the measure **first** — a share, or
        // a float, which does not join the line — is measured here. For an
        // ordinary inline-block the line is the better answer and step 3 has
        // it: measuring a `dir="rtl"` override here over-measured its text
        // (54 for 44) because the intrinsic walk does not reorder bidi.
        const float min_content = std::max(
            0.0f, min_content_width(*this, 0.0f) - h_padding_border);
        const float max_content = std::max(
            min_content, max_content_width(*this, 0.0f) - h_padding_border);
        const float available = std::max(0.0f, containing_width - total_horizontal_spacing);
        dimensions.content.width = std::min(max_content, std::max(min_content, available));
    } else {
        dimensions.content.width = std::max(0.0f, containing_width - total_horizontal_spacing);
    }
    // This is the inline-content counterpart to the fit-content sizing in
    // `layout_block`; both use CSS Sizing's min(max-content,
    // max(min-content, available)) formula before laying out their children.
    // Skipped when `ignore_own_width` says the width is the outside's answer
    // (a flex item's second layout, row 106): the `else` above has already
    // taken the width it was given, and the formula would take it back.
    if ((s.width_fit_content || s.width_keyword != SizeKeyword::None) && !ignore_own_width) {
        const float min_content = std::max(
            0.0f, min_content_width(*this, 0.0f) - h_padding_border);
        const float max_content = std::max(
            min_content, max_content_width(*this, 0.0f) - h_padding_border);
        const float available = std::max(0.0f, containing_width - total_horizontal_spacing);
        // A keyword is the size itself, not a clamp against the available
        // width — the measured-width path above records why.
        dimensions.content.width =
            s.width_keyword == SizeKeyword::MinContent ? min_content
            : s.width_keyword == SizeKeyword::MaxContent ? max_content
            : std::min(max_content, std::max(min_content, available));
    }
    // CSS Sizing 4 §5: a definite height transfers to the width, so a box
    // whose `height` is set and whose `width` is auto is as wide as the ratio
    // makes it before the lines are placed in it (Chromium 158: `height:
    // 100px; aspect-ratio: 16/9` around one line is 177.78 wide, not the
    // containing block's 800); an `inline-block` keeps the larger of that
    // and its shrink-to-fit. The min/max-width clamps below still win, and a
    // flex or grid item keeps the width its container's algorithm gave it
    // (row 155).
    if (!ignore_own_width && !s.is_out_of_flow() && !s.is_floated() &&
        s.height >= 0.0f && s.width < 0.0f && !s.width_fit_content &&
        !cb_intrinsic) {
        const bool pflex = [&] {
            auto p = parent.lock();
            return p && (p->box_type == BoxType::FlexNode ||
                         p->box_type == BoxType::GridNode);
        }();
        if (!pflex) {
            float rn = 0.0f;
            float rd = 1.0f;
            if (preferred_ratio(s, rn, rd)) {
                const float tw = transferred_content_width(
                    content_height_of(s.height, v_padding_border, s.box_sizing), h_padding_border, v_padding_border,
                    rn, rd, s.box_sizing);
                if (s.is_inline_block()) {
                    // The fill above is a placeholder for an `inline-block`
                    // the line sizes (§10.3.9): measure it here the way the
                    // `needs_measure_before_children` branch does, and keep
                    // the larger of that and the transfer — `height: 100px;
                    // aspect-ratio: 16/9` is 177.78 wide around a short line
                    // and stays its own width around a long one (row 155).
                    const float min_content = std::max(
                        0.0f, min_content_width(*this, 0.0f) - h_padding_border);
                    const float max_content = std::max(
                        min_content, max_content_width(*this, 0.0f) - h_padding_border);
                    const float available =
                        std::max(0.0f, containing_width - total_horizontal_spacing);
                    const float fit =
                        std::min(max_content, std::max(min_content, available));
                    dimensions.content.width = std::max(fit, tw);
                } else {
                    dimensions.content.width = tw;
                }
            }
        }
    }
    // The maximum is applied before the minimum so that an over-constrained
    // pair answers the minimum (CSS 2.1 §10.4), as the height clamps and the
    // flex algorithm's own clamps already do: Chromium 158 gives
    // `min-width: 160px; max-width: 80px` 160, and the second layout of a
    // flex item (row 106) must keep the width the flex algorithm gave it.
    if (s.max_width >= 0.0f) {
        float max_w = (s.box_sizing == BoxSizing::BorderBox)
                          ? std::max(0.0f, s.max_width - h_padding_border)
                          : s.max_width;
        dimensions.content.width = std::min(dimensions.content.width, max_w);
    }
    if (s.max_width_keyword != SizeKeyword::None) {
        // `ignore_width` measures the box's own content where a definite
        // `width` would be read back as the size (`min_content_width` gives a
        // definite width's box that width) — the keyword is what the content
        // needs, not what the width says.
        const float keyword = std::max(
            0.0f, s.max_width_keyword == SizeKeyword::MinContent
                      ? min_content_width(*this, 0.0f, true) - h_padding_border
                      : max_content_width(*this, 0.0f, 0.0f, true) - h_padding_border);
        dimensions.content.width = std::min(dimensions.content.width, keyword);
    }
    if (s.min_width >= 0.0f) {
        float min_w = (s.box_sizing == BoxSizing::BorderBox)
                          ? std::max(0.0f, s.min_width - h_padding_border)
                          : s.min_width;
        dimensions.content.width = std::max(dimensions.content.width, min_w);
    }
    if (s.min_width_keyword != SizeKeyword::None) {
        const float keyword = std::max(
            0.0f, s.min_width_keyword == SizeKeyword::MinContent
                      ? min_content_width(*this, 0.0f, true) - h_padding_border
                      : max_content_width(*this, 0.0f, 0.0f, true) - h_padding_border);
        dimensions.content.width = std::max(dimensions.content.width, keyword);
    }

    float available_width = dimensions.content.width;
    if (available_width <= 0.0f) available_width = 800.0f;
    // In a vertical writing mode the lines break along the page's vertical
    // axis, so the room they are broken at is the box's inline size and not its
    // width (CSS Writing Modes 3 §5.1). An `auto` one is unbounded: the text
    // runs as far down the page as it needs and the box takes that length,
    // which is what Chromium 158.0.8127.0 does with `abc` in
    // `vertical-rl` — no wrap, a 20 by 28.91 box. A stated `height` is the
    // length, and the text wraps into further columns inside it.
    if (vertical_lines) {
        available_width =
            (s.height >= 0.0f)
                ? std::max(0.0f, (s.box_sizing == BoxSizing::BorderBox)
                                      ? std::max(0.0f, s.height - v_padding_border)
                                      : s.height)
                : kUnboundedInlineSize;
    }

    // 2. Collect Inline Items
    //
    // A percentage margin or padding on an inline box is a share of the
    // containing block's width (CSS 2.1 §8.3, §8.4), and `collect_items`
    // reads an inline box's edges without `layout()` having run on it: the
    // block path clears percentages with `resolve_percentages` on each child
    // it lays out, but this one walks the children itself and reads their
    // styles. So `margin-left: 5%` in a 400px block stayed the cascade's -1
    // ("no percentage") and was dropped, where the same declaration on a
    // `<div>` (laid out by `layout()`) was 20. `available_width` is this
    // formatting context's content width, the basis a block child gets too:
    // an inline box is not a containing block for another inline box.
    std::function<void(const std::shared_ptr<LayoutBox>&)> resolve_inline_percentages =
        [&](const std::shared_ptr<LayoutBox>& b) {
            if (!b) return;
            if (stack_is_exhausted()) return;
            if (b->style->is_out_of_flow() || b->style->is_floated()) return;
            if (b->box_type != BoxType::InlineNode) return;
            if (b->style->is_inline_block()) return;   // laid out by `layout()`, which resolves its own
            b->resolve_percentages(available_width, -1.0f);
            for (const auto& ch : b->children) resolve_inline_percentages(ch);
        };
    for (const auto& ch : children) resolve_inline_percentages(ch);

    std::vector<InlineItem> items;
    InlineOverrideCache override_cache;
    for (const auto& ch : children) {
        // The containing height an atomic inline's percentage height is a
        // share of: a declared height on this block is definite (a `height: 0`
        // is a definite zero), and no declared height is unknown -- except
        // in an anonymous block the inline/block split made
        // (`split_from_inline`): that box's height is its content's and was
        // never declared, and Chromium 158 keeps the children's share of
        // the height *it* was laid out against, so a block of height 300
        // with `<img style="height:50%">` and a following block sibling
        // gives the picture 150 and not the ratio's 100 (row 111).
        const float item_containing_height =
            (s.height >= 0.0f)
                ? ((s.box_sizing == BoxSizing::BorderBox)
                       ? std::max(0.0f, s.height - h_padding_border)
                       : s.height)
                : ((split_from_inline && containing_height >= 0.0f)
                       ? containing_height
                       : -1.0f);
        collect_items(ch, items, override_cache, available_width, s, false,
                      item_containing_height);
    }

    // A float inside an inline box is not a break opportunity: it is out of the
    // inline flow (CSS 2.1 §9.5), and the words on either side of it are one
    // word. `glue` marks the word after such a float when no space and no
    // break stand between them, so that the line breaker keeps it on the
    // float's line instead of wrapping it.
    bool has_inline_floats = false;
    // An out-of-flow box is no break opportunity either (CSS 2.1 §9.5, §9.7):
    // `abcd <span style="position:absolute">X</span>efgh` is the one word
    // `abcdefgh` with X out of the flow, so the marker is looked past.
    auto is_flow_marker = [](const InlineItem& it) {
        return it.type == InlineItem::Type::Float ||
               it.type == InlineItem::Type::OutOfFlow ||
               it.type == InlineItem::Type::BlockOutOfFlow;
    };
    for (size_t i = 0; i < items.size(); ++i) {
        if (items[i].type != InlineItem::Type::Float) continue;
        has_inline_floats = true;
        size_t after = i + 1;
        while (after < items.size() && is_flow_marker(items[after])) ++after;
        if (after >= items.size() || items[after].type != InlineItem::Type::Text) continue;
        size_t before = i;
        while (before > 0 && is_flow_marker(items[before - 1])) --before;
        if (before == 0 || items[before - 1].type != InlineItem::Type::Text) continue;
        items[after].glue = true;
    }

    if (items.empty()) {
        if (s.is_inline_block() && s.width < 0.0f) {
            dimensions.content.width = 0.0f;
        }
        dimensions.content.height = content_height_from(0.0f);
        return;
    }

    // 2a. Propagate OpenType strong script context across the flat logical
    //     inline stream of this formatting context (`<span>`, `<bdi>`, spaces,
    //     `<br>`, and atomic `U+FFFC` inline-blocks/images are transparent),
    //     then measure each word item with its resolved context before line breaking.
    {
        std::vector<std::pair<uint32_t, uint32_t>> item_strong(items.size(), {0u, 0u});
        for (std::size_t i = 0; i < items.size(); ++i) {
            if (items[i].type == InlineItem::Type::Text && !items[i].text.empty()) {
                item_strong[i] = FontRenderer::strong_script_endpoints(items[i].text);
            }
        }
        std::vector<uint32_t> next_strong(items.size(), 0u);
        uint32_t following = 0u;
        for (std::size_t i = items.size(); i-- > 0;) {
            next_strong[i] = following;
            if (item_strong[i].first != 0u) following = item_strong[i].first;
        }
        uint32_t prev_strong = 0u;
        for (std::size_t i = 0; i < items.size(); ++i) {
            InlineItem& item = items[i];
            if (item.type == InlineItem::Type::Text && !item.text.empty()) {
                uint32_t ctx = 0u;
                if (prev_strong != 0u) {
                    ctx = prev_strong;
                } else if (item_strong[i].first == 0u) {
                    ctx = next_strong[i] != 0u ? next_strong[i] : FontRenderer::kDfltScriptTag;
                }
                item.script_context = ctx;
                // The danda plan of the paragraph around this word: the plan an
                // unbounded danda takes when the word is shaped on its own,
                // resolved from the paragraph's strong endpoints on either side
                // (Phase 1650).
                item.script_context_danda = FontRenderer::danda_context_plan(prev_strong, next_strong[i]);
                if (item_strong[i].second != 0u) prev_strong = item_strong[i].second;
                const ComputedStyle& es = *item.style;
                item.width = measure_text_word_for_bidi(
                    item.text, item.style, s, es.kerning_enabled(), item.script_context,
                    item.script_context_danda);
            }
        }
    }

    // 2a-bis. A soft wrap opportunity inside a word.
    //
    // CSS Text 3 §5.5 gives `word-break: break-all` a soft wrap opportunity
    // between every typographic character unit, so a word longer than its line
    // breaks between its characters instead of overflowing the box. The
    // engine's breaker breaks between items and nothing else, so an item
    // becomes one item per code point and the opportunities are there.
    // `overflow-wrap: anywhere` gives the same opportunities but only as an
    // emergency, where the line has none that will do, so those items are left
    // whole here and split in the breaker where a word does not fit a line of
    // its own (finding 1216).
    //
    // A character measured alone is not exactly its share of a shaped word --
    // kerning and ligatures across the boundary are lost -- which is the same
    // approximation `longest_word_width` makes for the min-content width of a
    // word that may break inside itself.
    {
        std::vector<InlineItem> split;
        for (auto& item : items) {
            const bool eager =
                item.type == InlineItem::Type::Text && !item.text.empty() &&
                item.style != nullptr && item.source_box != nullptr && item.style->word_break_all &&
                item.style->white_space != WhiteSpace::Nowrap &&
                item.style->white_space != WhiteSpace::Pre;
            if (!eager) {
                split.push_back(std::move(item));
                continue;
            }
            split_text_at_code_points(split, item, s, /*glue_counts=*/true);
        }
        items = std::move(split);
    }

    // 2b. Floats that share this formatting context are placed first, so the
    //     line boxes can wrap around them.
    //
    //     They all start at the top, so how far the floats before this one
    //     reach in from each side is a running maximum; asking the bands
    //     each time made n floats in a paragraph cost n * n. A float of no
    //     height covers no line and leaves no band (see layout_block).
    float_bands.clear();
    bool has_floats = false;
    float lowest_own_float = -1.0f;   // bottom of the lowest float of this box, from its content origin
    float left_reach = 0.0f;
    float right_reach = 0.0f;
    // Whether a line of in-flow content will be laid out here at all. A box
    // whose only inline content is an out-of-flow marker makes none: the rule
    // below keeps a float taller than the block off the block's *lines*, and
    // with no line to keep it off, the float still stands where it stands, so
    // an out-of-flow box beside it takes the intruded line's start. Chromium
    // 158 puts a positioned span after a 60 by 80 left float in a block 60
    // high at 60, 0, not at 0, 0.
    const bool has_in_flow_inline_content = std::any_of(
        children.begin(), children.end(), [](const std::shared_ptr<LayoutBox>& child) {
            if (!child || !child->style) return false;
            return !child->style->is_out_of_flow() && !child->style->is_floated() &&
                   !child->is_marker;
        });
    // The containing height a float's percentage height resolves against: a
    // declared height is definite (a `height: 0` is a definite zero), and no
    // declared height is unknown.
    const float float_height_basis = (s.height >= 0.0f)
                                         ? ((s.box_sizing == BoxSizing::BorderBox)
                                                ? std::max(0.0f, s.height - h_padding_border)
                                                : s.height)
                                         : -1.0f;
    for (auto& child : children) {
        if (!child->style->is_floated()) continue;

        child->layout_float(dimensions.content.width, float_height_basis);

        const float margin_box_w = child->dimensions.margin_box().width;
        const float margin_box_h = child->dimensions.margin_box().height;
        const float inset_x = child->dimensions.margin.left + child->dimensions.border.left +
                              child->dimensions.padding.left;

        const float left_intrusion = left_reach;
        const float right_intrusion = right_reach;

        float float_x;
        FloatBand band;
        if (child->style->float_type == FloatType::Left) {
            float_x = dimensions.content.x + left_intrusion + inset_x;
            band = FloatBand{0.0f, margin_box_h, left_intrusion + margin_box_w, 0.0f};
        } else {
            float_x = dimensions.content.x + dimensions.content.width - right_intrusion -
                      margin_box_w + inset_x;
            band = FloatBand{0.0f, margin_box_h, 0.0f, right_intrusion + margin_box_w};
        }
        has_floats = true;
        lowest_own_float = std::max(lowest_own_float, band.bottom);
        // A float **taller than the block's declared height** does not band
        // that block's lines: Chromium 158 leaves the line at the top and lets
        // the float overflow it (a picture 200 wide and 100 high floated into
        // a block of `height: 80px` sits with the marks at `0 0` and `10 0`).
        // Banding it moved the marks to the float's own width, `200 0` and
        // `200 10`, because no line can get past a float that wide — and
        // `measure_band` floors its answer at 1, which turned "no room" into
        // "one pixel of room" rather than moving the line down.
        const float declared_h =
            (s.height >= 0.0f)
                ? ((s.box_sizing == BoxSizing::BorderBox)
                       ? std::max(0.0f, s.height - dimensions.border.top -
                                            dimensions.border.bottom -
                                            dimensions.padding.top -
                                            dimensions.padding.bottom)
                       : s.height)
                : -1.0f;
        const bool taller_than_block = declared_h > 0.0f && band.bottom > declared_h &&
                                       has_in_flow_inline_content;
        if (band.bottom > band.top && !taller_than_block) {
            // What band_at(float_bands, 0, ...) would add to its answer.
            left_reach = std::max(left_reach, band.left);
            right_reach = std::max(right_reach, band.right);
            float_bands.push_back(band);
        }

        child->shift_position(float_x - child->dimensions.content.x,
                              dimensions.content.y - child->dimensions.content.y +
                                  child->dimensions.margin.top + child->dimensions.border.top +
                                  child->dimensions.padding.top);
        // CSS 2.1 §9.4.3: the float keeps the band it was given, and its
        // relative insets move what is painted of it from there (finding
        // 1175). The height a percentage `top` resolves against is not known
        // here -- the lines are not measured yet -- so it resolves to 0, as
        // the block path does for an indefinite one.
        if (child->style->position == Position::Relative) {
            const auto [rdx, rdy] = relative_insets(*child->style, dimensions.content.width, 0.0f);
            child->shift_position(rdx, rdy);
            child->relative_offset_x = rdx;
            child->relative_offset_y = rdy;
        }
    }

    // 3. Line Breaking, wrapping around any floats in scope
    const std::vector<FloatBand>* bands = has_floats ? &float_bands : inherited_bands;
    // An out-of-flow box never inherits float bands, and its `static_offset_x`
    // shares this slot (see `LayoutBox::static_offset_x`), so the band offset
    // is zero for it whatever an ancestor's floats do.
    float bands_offset = (has_floats || s.is_out_of_flow())
                             ? 0.0f
                             : inherited_bands_offset_y;
    auto measure_band = [&](float y, float& left, float& right) -> float {
        if (!bands) {
            left = 0.0f;
            right = 0.0f;
            return available_width;
        }
        LayoutBox::band_at(*bands, bands_offset + y, left, right);
        return std::max(1.0f, available_width - left - right);
    };

    // The first line starts at the block's `text-indent` (CSS Text 3 §2.1);
    // every later line starts at the content edge again, which is what the
    // two `current_x = 0.0f` resets below are for. A negative indent hangs
    // the line out, so this start may be below zero and the wrap check
    // `current_x + item.width > line_capacity` gives the first line the
    // room a negative indent lends it.
    //
    // A share is of *this* block's own inline-axis inner size — the content
    // width step 1 just settled — and not of the containing block's width,
    // so it is resolved here and not in `resolve_percentages` (Chromium 158
    // lays `text-indent: 10%` of a 400px block in an 800px body as 40).
    float text_indent = s.text_indent;
    if (s.text_indent_percent != kNoPercent) {
        text_indent = dimensions.content.width * s.text_indent_percent / 100.0f +
                      s.text_indent_calc;
    } else if (s.calc_parts.deferred &&
               !s.calc_parts.deferred->expr[ComputedStyle::CalcParts::Deferred::kTextIndent]
                    .empty()) {
        // `text-indent: min(50%, 400px)`: the comparison is of magnitudes, so
        // the cascade kept the expression whole and this block's own content
        // width is the basis it was waiting for (CSS Values 4 §10.1).
        const std::string& text =
            s.calc_parts.deferred->expr[ComputedStyle::CalcParts::Deferred::kTextIndent];
        litebird::CalcNode node;
        litebird::CalcTriple triple;
        if (litebird::calc_parse(text, node)) {
            litebird::CalcContext ctx;
            ctx.percent_basis = dimensions.content.width;
            if (litebird::calc_eval(node, ctx, triple) && triple.dimension) {
                text_indent = static_cast<float>(dimensions.content.width * triple.percent / 100.0 +
                                                 triple.px);
            }
        }
    }
    // CSS 2.1 §16.1: the indentation is the element's first line box, so an
    // anonymous block carries the inherited indent only when it is its
    // parent's first child — `<div style="text-indent:40px">aaa<div>…</div>
    // after</div>` indents `aaa` and starts `after` at the edge, as Chromium
    // does. The element's own box (a block with inline content) is never
    // anonymous and always takes the indent.
    if (box_type == BoxType::AnonymousBlock) {
        const auto p = parent.lock();
        bool earlier_in_flow = !p;
        if (p) {
            for (const auto& sibling : p->children) {
                if (sibling.get() == this) break;
                if (sibling && sibling->style && !sibling->style->is_floated() &&
                    !sibling->style->is_out_of_flow()) {
                    earlier_in_flow = true;
                    break;
                }
            }
        }
        if (earlier_in_flow) text_indent = 0.0f;
    }

    const float estimated_line_height = s.effective_line_height();
    // Line breaking can skip empty vertical space to the bottom of a float.
    // Keep those starts for the placement pass: no empty line box is created.
    std::vector<float> line_starts;
    std::vector<float> band_bottoms;
    if (bands) {
        for (const auto& band : *bands) {
            if (band.bottom > band.top && band.bottom > bands_offset)
                band_bottoms.push_back(band.bottom - bands_offset);
        }
        std::sort(band_bottoms.begin(), band_bottoms.end());
        band_bottoms.erase(std::unique(band_bottoms.begin(), band_bottoms.end()), band_bottoms.end());
    }
    // The running y the band queries are made at. `finish_line` reads it (the
    // start of the line it finishes, which 1195's placement pass uses), and
    // every pass of `break_lines` starts it again at the top.
    float line_top = 0.0f;

    auto text_baseline = [](const ComputedStyle& text_style) {
        const float font_size = text_style.font_size > 0.0f ? text_style.font_size : 16.0f;
        // CSS 2.1 section 10.8.1: the baseline sits `ascent + leading / 2`
        // below the inline box's top, the leading taken from the box's own
        // used line-height. The fragment's top is moved during line placement
        // and the painter is handed the same offset, so layout and paint
        // agree about where the baseline is.
        return FontRenderer::instance().css_baseline_offset(
            font_size, text_style.font_weight, text_style.font_family,
            text_style.font_style != FontStyle::Normal, text_style.font_width_class(),
            text_style.effective_line_height());
    };

    // CSS 2.1 §10.8.1: the baseline of an inline-block is the baseline of its
    // last line box in the normal flow, unless it has no in-flow line box or
    // its `overflow` is not `visible`, in which case the baseline is the
    // bottom margin edge. The line boxes are not always its own: inline
    // content that sits beside a float or a block child is wrapped in an
    // anonymous block, and the lines are there.
    //
    // A relative offset is a paint-time shift (CSS 2.1 §9.4.3): it moves the
    // box and everything in it, the line boxes included, but the flow keeps
    // the places it had given them. The line found is therefore reported with
    // the offsets of the boxes between `box` and the one that owns the line
    // (that one included, `box` itself not), so the baseline can be read from
    // where the normal flow put the line.
    struct FlowLine {
        const LineBox* line{nullptr};
        float shift_y{0.0f};
    };
    auto last_line_in_flow = [](const LayoutBox& box, auto& self) -> std::optional<FlowLine> {
        if (!box.line_boxes.empty()) return FlowLine{&box.line_boxes.back(), 0.0f};
        if (stack_is_exhausted()) return std::nullopt;
        for (auto it = box.children.rbegin(); it != box.children.rend(); ++it) {
            const auto& ch = *it;
            if (!ch || !ch->style) continue;
            if (ch->style->is_out_of_flow() || ch->style->is_floated()) continue;
            if (auto found = self(*ch, self)) {
                found->shift_y += ch->relative_offset_y;
                return found;
            }
        }
        return std::nullopt;
    };
    // The first line of a box, in the same terms as `last_line_in_flow`.
    auto first_line_in_flow = [](const LayoutBox& box, auto& self) -> std::optional<FlowLine> {
        if (!box.line_boxes.empty()) return FlowLine{&box.line_boxes.front(), 0.0f};
        if (stack_is_exhausted()) return std::nullopt;
        for (const auto& ch : box.children) {
            if (!ch || !ch->style) continue;
            if (ch->style->is_out_of_flow() || ch->style->is_floated()) continue;
            if (auto found = self(*ch, self)) {
                found->shift_y += ch->relative_offset_y;
                return found;
            }
        }
        return std::nullopt;
    };
    auto inline_block_baseline = [&](const LayoutBox& box) {
        const auto& d = box.dimensions;
        // An `inline-flex` box is aligned by the baseline of its FIRST in-flow
        // item (CSS Flexbox 1 §8.5, the first main-axis baseline set): not its
        // last, which is what the `inline-block` rule below would read. The
        // first item is taken as it is, even when it has no line, so that an
        // empty first item does not hand the baseline to a later one; then the
        // box's own font decides, as it does for a box with no line at all.
        // (Phase 1546; the item's own line is the one `first_line_in_flow`
        // finds in it.)
        if (box.style->is_inline_flex()) {
            // The items in order-modified order (`order`, then document order),
            // reversed for `row-reverse` (Phase 1546; CSS Flexbox 1 §8.5 and the
            // browser's answer on that direction). The baseline is that of the
            // first item participating in baseline alignment (`align-self:
            // baseline`) when one has a baseline, and otherwise of the first item
            // that has one: its first line, or an image's bottom edge. A block
            // with no line has no baseline and is passed over.
            std::vector<const LayoutBox*> items;
            for (const auto& ch : box.children) {
                if (!ch || !ch->style) continue;
                if (ch->style->is_out_of_flow() || ch->style->is_floated()) continue;
                items.push_back(ch.get());
            }
            std::stable_sort(items.begin(), items.end(), [](const LayoutBox* a, const LayoutBox* b) {
                return a->style->flex_order < b->style->flex_order;
            });
            if (box.style->flex_direction == FlexDirection::RowReverse) {
                std::reverse(items.begin(), items.end());
            }
            auto baseline_of_item = [&](const LayoutBox* ch) -> std::optional<float> {
                if (const auto found = first_line_in_flow(*ch, first_line_in_flow)) {
                    const float shift = found->shift_y + ch->relative_offset_y;
                    return (found->line->rect.y - d.content.y - shift) + found->line->baseline;
                }
                if (ch->box_type == BoxType::ImageNode) {
                    const auto border = ch->dimensions.border_box();
                    // The box's relative offset moves its dimensions as painted; the
                    // baseline is read from where the normal flow put it.
                    return (border.y + border.height - ch->relative_offset_y - d.content.y);
                }
                return std::nullopt;
            };
            for (const LayoutBox* ch : items) {
                if (!ch->style->align_self_baseline) continue;
                if (const auto at = baseline_of_item(ch)) {
                    return d.margin.top + d.border.top + d.padding.top + *at;
                }
            }
            for (const LayoutBox* ch : items) {
                if (const auto at = baseline_of_item(ch)) {
                    return d.margin.top + d.border.top + d.padding.top + *at;
                }
            }
            return d.margin.top + d.border.top + d.padding.top + text_baseline(*box.style);
        }
        // The bottom edge is the baseline of an `inline-block` whose overflow is
        // not visible. A flex or grid container (an `inline-flex` or
        // `inline-grid`, Phase 1158) keeps its baseline whatever its overflow.
        if (box.style->overflow == Overflow::Visible || box.style->display != Display::InlineBlock) {
            if (const auto found = last_line_in_flow(box, last_line_in_flow)) {
                return d.margin.top + d.border.top + d.padding.top +
                       (found->line->rect.y - d.content.y - found->shift_y) +
                       found->line->baseline;
            }
        }
        // A flex or grid box with no line of its own in flow is aligned by the
        // baseline of its own first line of text (CSS Flexbox §8.5, synthesized
        // from the box's own font when no item has a baseline), not its bottom
        // edge: an empty one sits as the browser has it (Phase 1158). An
        // `inline-table` with no line keeps its bottom margin edge (CSS 2.1
        // §10.8.1), like `inline-block`.
        if (box.style->is_inline_flex() || box.style->is_inline_grid()) {
            return d.margin.top + d.border.top + d.padding.top + text_baseline(*box.style);
        }
        return d.margin_box().height;
    };

    auto replaced_inline_needs_baseline = [](const LayoutBox& box) {
        if (box.box_type != BoxType::ImageNode || !box.style || image_is_block_level(box)) return false;
        const bool centered_negative_margin =
            box.style->text_align == TextAlign::Center &&
            (box.style->margin.top < 0.0f || box.style->margin.bottom < 0.0f);
        if (centered_negative_margin) return true;
        auto parent = box.parent.lock();
        return box.style->width_percent >= 0.0f && parent &&
               parent->box_type == BoxType::InlineNode && parent->style &&
               (parent->style->padding.left != 0.0f || parent->style->padding.right != 0.0f ||
                parent->style->border_width.left != 0.0f || parent->style->border_width.right != 0.0f);
    };
    auto inline_edge_has_adjusted_image = [&](const LayoutBox& box) {
        if (box.box_type != BoxType::InlineNode) return false;
        return std::any_of(box.children.begin(), box.children.end(), [&](const auto& child) {
            return child && replaced_inline_needs_baseline(*child);
        });
    };
    auto fragment_baseline = [&](const InlineFragment& fragment) -> std::optional<float> {
        if (fragment.style && fragment.style->vertical_align != VerticalAlign::Baseline) {
            return std::nullopt;
        }
        if (fragment.box && fragment.box->style && fragment.box->style->is_atomic_inline()) {
            return inline_block_baseline(*fragment.box);
        }
        // A replaced inline-level box has no internal baseline; CSS 2.1 §10.8.1
        // aligns its bottom margin edge with the line baseline. `collect_items`
        // stores the margin box as the fragment, so its height is the baseline
        // offset. This matters for negative vertical margins: centering that
        // margin box instead placed the image five pixels above its browser
        // position in a centred line.
        if (fragment.box && replaced_inline_needs_baseline(*fragment.box)) {
            return fragment.rect.height;
        }
        // Task 1386: a plain inline picture on the baseline is a line's box
        // too. Its bottom margin edge is on the baseline, so the line reaches
        // up by its height and the strut keeps its descent under it (a 20px
        // picture in a 16px/20px line is 25px high in Chromium 158, not 20).
        if (fragment.box && fragment.box->box_type == BoxType::ImageNode && fragment.box->style &&
            !image_is_block_level(*fragment.box)) {
            return fragment.rect.height;
        }
        // The padded span in the paired case contributes its leading and
        // trailing edge spacers, not text; neither spacer adds its font
        // baseline on top of the replaced child's baseline.
        if (fragment.box && fragment.box->box_type == BoxType::InlineNode &&
            fragment.text.empty() && inline_edge_has_adjusted_image(*fragment.box)) {
            return std::nullopt;
        }
        if (fragment.is_text && fragment.style) {
            // A `font-size: 0` text fragment has no ink and no baseline of its
            // own: substituting a 16px face for it gave a line holding a 7.5
            // high picture an ascent of 15.54, which put the picture at the
            // top of a 15.54 line where Chromium makes the line 10 high.
            if (fragment.style->font_size <= 0.0f) return std::nullopt;
            return text_baseline(*fragment.style);
        }
        return std::nullopt;
    };

    // Task 1425: a plain picture with `vertical-align: middle` or `text-bottom`
    // is a box of the line, placed by its extent above the baseline `A`, and
    // the line reaches down by the rest of its height. CSS 2.1 §10.8.1 puts
    // `middle`'s midpoint half an x-height above the baseline, and
    // `text-bottom`'s bottom edge on the font's descent below it. The font is
    // the parent box's (see below). Chromium 158 gives these
    // lines (suite 1425): an x-height of 9 at 16px and 6 at 10px, and a
    // descent of 4 and 2; `decoration_lines` measures the x-height on the
    // same raster the glyphs are drawn from, and `em_ascent_descent` the
    // descent, which is rounded as Chromium rounds it.
    auto replaced_image_ascent = [&](const InlineFragment& fragment) -> std::optional<float> {
        if (!fragment.style || !fragment.box || !fragment.box->style) return std::nullopt;
        if (fragment.box->box_type != BoxType::ImageNode || image_is_block_level(*fragment.box)) {
            return std::nullopt;
        }
        // The font is the parent box's (CSS 2.1 10.8.1: the x-height and the
        // descent are the parent's), not the picture's own: a picture with its
        // own `font-size` in a 16px line is still placed by the 16px font.
        const auto parent = fragment.box->parent.lock();
        const ComputedStyle& fs = (parent && parent->style) ? *parent->style : *fragment.style;
        const VerticalAlign va = fragment.style->vertical_align;
        const float font_size = fs.font_size > 0.0f ? fs.font_size : 16.0f;
        const bool italic = fs.font_style != FontStyle::Normal;
        const float h = fragment.rect.height;
        if (va == VerticalAlign::Middle) {
            const float x_height =
                FontRenderer::instance()
                    .decoration_lines(font_size, fs.font_weight, fs.font_family, italic, fs.font_width_class())
                    .first;
            return h * 0.5f + x_height * 0.5f;
        }
        if (va == VerticalAlign::TextBottom) {
            const float descent = FontRenderer::instance()
                                      .em_ascent_descent(font_size, fs.font_weight, fs.font_family, italic,
                                                         fs.font_width_class())
                                      .second;
            return h - std::round(descent);
        }
        return std::nullopt;
    };

    // Where an out-of-flow box's line put it, held until every line has its
    // final place: text alignment, float intrusion and bidi all move a line
    // after it is finished (CSS 2.1 §10.3.7, §10.6.4).
    struct PendingStaticPosition {
        std::shared_ptr<LayoutBox> box;
        size_t line_index{0};
        float inline_x{0.0f};
        float line_top{0.0f};
        float line_left{0.0f};
        bool block_level{false};
        bool has_in_flow_before{false};
        /// The pen is read from the line's right edge, not its left one: the
        /// direction of the strong characters the box stands among, or the
        /// paragraph's own when it stands among none (UAX #9 P2/P3).
        bool from_right{false};
    };
    std::vector<PendingStaticPosition> pending_static_positions;

    // Which side of the line the pen is read from, for a box standing at
    // `at` in the item stream. CSS 2.1 §10.3.7 makes the *right* margin edge
    // the static one in `rtl`, but a box standing among left-to-right text
    // keeps the line's own left-to-right order whatever the paragraph says:
    // Chromium 158 reads `abc <span abs> def` in a `dir="rtl"` block from the
    // left and `אבג <span abs> דה` from the right, and an atomic inline or an
    // empty line from the paragraph's edge. So the nearest strong character
    // decides (UAX #9 P2/P3), and the paragraph's direction when there is
    // none.
    auto strong_side = [](const std::vector<InlineItem>& items, size_t at) -> int {   // 1 left-to-right, -1 right-to-left, 0 none
        auto of_item = [](const InlineItem& item) -> int {
            if (item.type != InlineItem::Type::Text && item.type != InlineItem::Type::Space) return 0;
            int side = 0;
            for (const uint32_t cp : decode_utf8_with_offsets(item.text).codepoints) {
                const BidiClass cls = bidi_class(cp);
                if (cls == BidiClass::L) side = 1;
                else if (cls == BidiClass::R) side = -1;
                else if (cls == BidiClass::AL) side = -1;
            }
            return side;
        };
        for (size_t i = at; i-- > 0;) {
            if (const int side = of_item(items[i])) return side;
        }
        for (size_t i = at + 1; i < items.size(); ++i) {
            if (const int side = of_item(items[i])) return side;
        }
        return 0;
    };

    auto finish_line = [&](LineBox& line, float width) -> float {
        const float width_before_trim = width;
        while (!line.fragments.empty() && line.fragments.back().is_space &&
               !line.fragments.back().preserve_space) {
            width -= line.fragments.back().rect.width;
            line.fragments.pop_back();
        }
        // A marker recorded at the end of the line had the pen *before* that
        // trailing collapsible space was dropped. Chromium 158 puts the static
        // position where the text ends, not a space further on (`abcd ` then a
        // box is 31, not 36).
        if (width < width_before_trim) {
            const float trimmed_width = width_before_trim - width;
            const size_t finishing_line_index = line_boxes.size();
            for (PendingStaticPosition& pending : pending_static_positions) {
                if (pending.line_index == finishing_line_index &&
                    pending.inline_x >= width_before_trim - 0.001f) {
                    pending.inline_x -= trimmed_width;
                }
            }
        }
        float finished_height = 0.0f;
        if (!line.fragments.empty()) {
            line.rect.width = width;
            float max_h = s.effective_line_height();
            float strut_baseline = text_baseline(s);
            const bool has_replaced_inline = std::any_of(
                line.fragments.begin(), line.fragments.end(), [&](const InlineFragment& fragment) {
                    return fragment.box && replaced_inline_needs_baseline(*fragment.box);
                });
            if (has_replaced_inline) {
                // The reference's strut baseline for a 16px/20px monospace
                // line is 15px; FontRenderer's face metrics return 15.54px.
                // When an atomic replaced box has no internal baseline, using
                // that fractional face metric put its bottom margin edge half
                // a pixel below Chromium's baseline (including negative-margin
                // pictures and a 100%-wide image in a padded inline span).
                strut_baseline = std::floor(strut_baseline);
            }
            // The strut's ascent is its baseline, but never more than its own
            // line height: `line-height: 0` over a face whose baseline sits
            // 12.4 into the em still has a **zero**-tall strut, and letting the
            // 12.4 stand made every line holding a `width="30"` picture 0.54
            // tall for the strut's sake (Chromium makes it 15 — the picture's
            // own height — where this made 15.54, and put the picture 0.54
            // down).
            float ascent = std::min(strut_baseline, std::max(0.0f, s.effective_line_height()));
            float descent = std::max(0.0f, s.effective_line_height() - strut_baseline);
            // The same two numbers, but with each box's ascent taken from
            // inside the box. A line-height smaller than the face's content
            // area gives negative half-leading, so the box's baseline sits
            // below its own bottom edge; the box is still as tall as its
            // line-height, and the ink that overflows is the ink's, not the
            // line's (Phase 1386). The line's own baseline keeps the unclamped
            // value, which is where the text really is.
            float height_ascent = ascent;
            // Keep the actual top and bottom offsets beside the clamped
            // ascent/descent pair. With negative half-leading, the strut and
            // a smaller inline font can put opposite edges outside their own
            // line-height boxes; taking the largest ascent and descent
            // separately loses that extent (Phase 1422).
            float extent_top = -strut_baseline;
            float extent_bottom = s.effective_line_height() - strut_baseline;
            float line_baseline = strut_baseline;
            bool baseline_only = true;
            // Whether a picture (or another replaced box) stands on the line:
            // the reach below is that box's, and a line of text keeps exactly
            // the arithmetic it had.
            bool line_has_replaced = false;
            bool has_text_baseline = false;
            for (const auto& f : line.fragments) {
                // CSS 2.1, 10.8.1: the line box's height is at least the
                // largest of the inline boxes on it, strut included.
                max_h = std::max(max_h, f.style->effective_line_height());
                max_h = std::max(max_h, f.rect.height);
                if (const auto baseline = fragment_baseline(f)) {
                    ascent = std::max(ascent, *baseline);
                    height_ascent = std::max(height_ascent,
                                             std::clamp(*baseline, 0.0f, f.rect.height));
                    descent = std::max(descent, std::max(0.0f, f.rect.height - *baseline));
                    extent_top = std::min(extent_top, -*baseline);
                    extent_bottom = std::max(extent_bottom, f.rect.height - *baseline);
                    line_baseline = std::max(line_baseline, *baseline);
                    if (f.is_text) has_text_baseline = true;
                    // A replaced inline uses its margin box's bottom edge as
                    // the baseline. Keep the existing replaced-inline placement
                    // arithmetic (Phase 1386), rather than moving it with the
                    // text-extent path beside a sibling's font.
                    if (f.box && f.box->box_type == BoxType::ImageNode) {
                        baseline_only = false;
                        line_has_replaced = true;
                    }
                } else if (const auto above = replaced_image_ascent(f)) {
                    // Task 1425: the picture's part above the baseline, and
                    // the part below it, which the line must reach down to.
                    extent_top = std::min(extent_top, -*above);
                    extent_bottom = std::max(extent_bottom, f.rect.height - *above);
                    ascent = std::max(ascent, *above);
                    height_ascent = std::max(height_ascent, std::clamp(*above, 0.0f, f.rect.height));
                    descent = std::max(descent, std::max(0.0f, f.rect.height - *above));
                    baseline_only = false;
                } else if (!(f.is_text && f.style && f.style->font_size <= 0.0f &&
                             f.style->vertical_align == VerticalAlign::Baseline)) {
                    // A non-baseline vertical-align fragment keeps the older
                    // placement path; a zero-font text run has no baseline.
                    baseline_only = false;
                }
            }
            if (baseline_only && has_text_baseline) {
                // Align the floored baselines, then measure from the highest
                // inline-box top to the lowest bottom. This is the line box's
                // extent, not the sum of two independently clamped metrics.
                line.baseline = line_baseline;
                line.rect.height = std::max(max_h, extent_bottom - extent_top);
            } else {
                // The line's baseline is where the highest box on it put it: a
                // strut whose baseline lies below its own line-height box is
                // still the baseline that the boxes on the line sit on, and
                // the clamped `ascent` alone put them a pixel high (the 20x4
                // picture in a `16px/8px` line: the line was 9 tall and the
                // picture's bottom at 8).
                // A zero `line-height` is a strut that reaches nowhere: its box
                // is no box, and `body{line-height:0}` pages with a picture in
                // them are what the animated-GIF oracle is made of. The reach
                // is a replaced inline's only, so a line of text keeps exactly
                // the arithmetic it had.
                const bool replaced_reach =
                    line_has_replaced && s.effective_line_height() > 0.0f;
                line.baseline = replaced_reach ? std::max(ascent, -extent_top) : ascent;
                // The line reaches from the highest edge above its baseline to
                // the lowest below it, and a strut whose own line-height box
                // sits entirely above the baseline still reaches there: with
                // `font: 16px/8px monospace` the strut is the box -9..-1 and a
                // 20x4 picture is -4..0, so the line is 9 tall where adding a
                // clamped ascent to a descent gave 8 (Chromium 158 answers 9,
                // and the picture's own top is 4.8 in both once the line is
                // right). Phase 1402's clamp still bounds what a fragment
                // claims as its own ascent; it no longer bounds what the line
                // reaches for a strut's sake.
                // The sum stays a floor: a picture taller than the strut decides
                // the line by its own box plus the descent below the baseline (a
                // 20px picture in a 12px line is 21, not 20), while a picture
                // shorter than the strut's reach is decided by the union above.
                line.rect.height = std::max({max_h, height_ascent + descent,
                                             replaced_reach ? extent_bottom - extent_top : 0.0f});
            }
            finished_height = line.rect.height;
            line_starts.push_back(line_top);
            line_boxes.push_back(std::move(line));
        }
        line = LineBox();
        return finished_height;
    };

    // The floats that stand inside inline boxes, each with the line it comes on
    // and the width of the content before it on that line: what a first pass
    // over the items finds, and what the placement after it uses.
    struct InlineFloatPlace {
        std::shared_ptr<LayoutBox> box;
        float top;        // top of the line it comes on, from the content origin
        float before;     // width of the content before it on that line
        size_t line;      // that line's index among the lines of the first pass
    };
    std::vector<InlineFloatPlace> inline_float_places;
    std::vector<float> first_pass_tops;   // top of each line of the first pass
    float first_pass_bottom = 0.0f;       // the y under the last line of the first pass
    struct PlacedInlineFloat {
        std::shared_ptr<LayoutBox> box;
        float top;            // its band's top, from the content origin
        float margin_box_w;
        float inset_x;
        float right_reach;    // what the bands before it reached in from the right
    };
    std::vector<PlacedInlineFloat> placed_inline_floats;

    // The line breaker, as a step of its own so that it can run twice when a
    // float stands inside an inline box: once to find the line each such float
    // comes on, and once more with the bands of those floats, which the lines
    // then wrap around. A float does not change where the lines break before
    // it, so the second pass leaves every line up to the float's own as it was.
    //
    // With such a float the bands are asked at the y the lines really have (the
    // heights of the lines finished so far) and not at the estimate, so that a
    // line taller than the estimate — one holding a tall atomic inline — does
    // not put the float's band off the line it was placed on.
    auto break_lines = [&](std::vector<InlineItem>& line_items, bool record) {
        line_boxes.clear();
        line_starts.clear();
        LineBox current_line;
        float current_x = text_indent;
        line_top = 0.0f;                    // running y used for band queries
        float line_left = 0.0f;
        float line_right = 0.0f;
        float line_capacity = measure_band(line_top, line_left, line_right);
        bool seen_inline_float = false;   // a float of an inline box precedes the item
        bool has_soft_wrap_opportunity = false;
        // Inline edges are not line-break opportunities: a word remains one
        // unbroken run across a generated/real inline box and its padding,
        // border and margins. Measure that run before deciding whether it can
        // stay beside a float or a preceding word. Atomic inlines and soft
        // whitespace delimit it. The suffix table keeps this linear in item count.
        auto is_inline_edge_item = [](const InlineItem& item) {
            return item.source_box && item.source_box->box_type == BoxType::InlineNode &&
                   item.text.empty() && item.preserve_space &&
                   (item.type == InlineItem::Type::Text || item.type == InlineItem::Type::Space);
        };
        auto is_unbroken_run_item = [&](const InlineItem& item) {
            const bool text = item.type == InlineItem::Type::Text && !item.text.empty() &&
                              item.source_box && item.source_box->box_type == BoxType::TextNode &&
                              !item.emergency_breakable &&
                              (!item.style || (!item.style->word_break_all &&
                                               !item.style->overflow_wrap_anywhere));
            return text || is_inline_edge_item(item);
        };
        auto is_soft_wrap_space = [](const InlineItem& item) {
            return item.type == InlineItem::Type::Space &&
                   (!item.preserve_space || !item.text.empty());
        };
        auto is_atomic_inline_item = [](const InlineItem& item) {
            return item.source_box && item.source_box->style &&
                   (item.source_box->box_type == BoxType::ImageNode ||
                    item.source_box->style->is_atomic_inline());
        };
        std::vector<float> unbroken_width;
        auto rebuild_unbroken_width = [&] {
            unbroken_width.assign(line_items.size(), 0.0f);
            for (std::size_t i = line_items.size(); i-- > 0;) {
                const auto& item = line_items[i];
                if (!is_unbroken_run_item(item)) continue;
                unbroken_width[i] = item.width;
                // Text fragments only continue one another when the newer
                // collector marks the next word as glued. Inline edge items
                // themselves are not break opportunities, so include their
                // advances while carrying the run across the edge.
                if (i + 1 < line_items.size() && is_unbroken_run_item(line_items[i + 1]) &&
                    (line_items[i + 1].glue || is_inline_edge_item(item) ||
                     is_inline_edge_item(line_items[i + 1]))) {
                    unbroken_width[i] += unbroken_width[i + 1];
                }
            }
        };
        rebuild_unbroken_width();
        auto next_line_top = [&](float finished_height, bool pushed) {
            if (record && pushed) first_pass_tops.push_back(line_top);
            line_top += has_inline_floats
                            ? finished_height
                            : (line_boxes.empty() ? estimated_line_height
                                                  : line_boxes.back().rect.height);
        };

        for (std::size_t item_index = 0; item_index < line_items.size(); ++item_index) {
            auto& item = line_items[item_index];
            if (item.type == InlineItem::Type::OutOfFlow ||
                item.type == InlineItem::Type::BlockOutOfFlow) {
                // The marker makes no fragment and takes no width; the line
                // pass remembers only where the box would have stood. The
                // final pass is the one that is placed, so only it records.
                if (!record) {
                    const int side = strong_side(line_items, item_index);
                    pending_static_positions.push_back(PendingStaticPosition{
                        item.source_box, line_boxes.size(), current_x, line_top, line_left,
                        item.type == InlineItem::Type::BlockOutOfFlow,
                        !current_line.fragments.empty(),
                        side ? side < 0 : s.direction == Direction::Rtl});
                }
                continue;
            }
            if (item.type == InlineItem::Type::Float) {
                if (record) {
                    inline_float_places.push_back(
                        InlineFloatPlace{item.source_box, line_top, current_x, line_boxes.size()});
                }
                seen_inline_float = true;
                continue;
            }
            if (item.type == InlineItem::Type::LineBreak) {
                if (!current_line.fragments.empty()) {
                    current_line.forced_break_after = true;
                    const float finished = finish_line(current_line, current_x);
                    next_line_top(finished, finished > 0.0f);
                } else {
                    // Empty line created by consecutive `<br><br>`
                    LineBox empty_line;
                    empty_line.forced_break_after = true;
                    empty_line.rect.width = 0.0f;
                    empty_line.rect.height = std::max(estimated_line_height, item.height);
                    empty_line.left_intrusion = line_left;
                    empty_line.right_intrusion = line_right;
                    line_starts.push_back(line_top);
                    const float finished = empty_line.rect.height;
                    line_boxes.push_back(std::move(empty_line));
                    next_line_top(finished, true);
                }
                current_x = 0.0f;
                line_capacity = measure_band(line_top, line_left, line_right);
                has_soft_wrap_opportunity = false;
                continue;
            }

            if (current_line.fragments.empty() && item.type == InlineItem::Type::Space &&
                !item.preserve_space) {
                // Drop leading collapsible space at line start
                continue;
            }

            const WhiteSpace item_ws = item.style ? item.style->white_space : s.white_space;
            const bool allow_wrap = (item_ws != WhiteSpace::Nowrap && item_ws != WhiteSpace::Pre);

            const float item_advance = item.advance > 0.0f ? item.advance : item.width;
            // Padding at the start of an inline box is not a break opportunity
            // before its only atomic child. In particular, a 100%-wide replaced
            // child in a padded span begins after that padding and overflows the
            // line, rather than being pushed to the next line.
            auto is_inline_edge = [](const InlineFragment& fragment) {
                return fragment.text.empty() && fragment.box &&
                       fragment.box->box_type == BoxType::InlineNode;
            };
            auto is_atomic_image = [](const InlineFragment& fragment) {
                return fragment.box && fragment.box->box_type == BoxType::ImageNode;
            };
            const bool inline_edge_before_atomic =
                item.source_box && item.source_box->box_type == BoxType::ImageNode &&
                !image_is_block_level(*item.source_box) && !current_line.fragments.empty() &&
                std::all_of(current_line.fragments.begin(), current_line.fragments.end(), is_inline_edge);
            const bool inline_edge_after_atomic =
                item.source_box && item.source_box->box_type == BoxType::InlineNode &&
                item.text.empty() && !current_line.fragments.empty() &&
                std::any_of(current_line.fragments.begin(), current_line.fragments.end(), is_atomic_image) &&
                std::all_of(current_line.fragments.begin(), current_line.fragments.end(),
                    [&](const InlineFragment& fragment) {
                        return is_inline_edge(fragment) || is_atomic_image(fragment);
                    });
            const bool item_breakable = is_soft_wrap_space(item) || is_atomic_inline_item(item) ||
                                        item.emergency_breakable ||
                                        (item.style && (item.style->word_break_all ||
                                                        item.style->overflow_wrap_anywhere));
            const float run_advance = is_unbroken_run_item(item)
                                          ? std::max(item_advance, unbroken_width[item_index])
                                          : item_advance;
            const bool wrap_before_item = item_breakable || has_soft_wrap_opportunity;
            if (allow_wrap && !item.glue && !inline_edge_before_atomic && !inline_edge_after_atomic &&
                !current_line.fragments.empty() && wrap_before_item &&
                (current_x + run_advance > line_capacity)) {
                // Break only at whitespace, around atomic inlines, or at
                // explicit character opportunities. Inline box edges do not
                // introduce a soft wrap point into an unspaced text run.
                const float finished = finish_line(current_line, current_x);
                next_line_top(finished, finished > 0.0f);
                current_x = 0.0f;
                line_capacity = measure_band(line_top, line_left, line_right);
                has_soft_wrap_opportunity = false;

                if (item.type == InlineItem::Type::Space && !item.preserve_space) {
                    continue;
                }
            }
            const bool creates_soft_wrap_opportunity =
                is_soft_wrap_space(item) || is_atomic_inline_item(item) ||
                (item.style && item.style->word_break_all);

            // A first item that cannot fit beside floats moves to the earliest
            // lower band where it can fit (CSS 2.1 §9.5). Once no float intrudes,
            // allow an oversized unbreakable item to overflow rather than loop.
            // A nowrap/pre item stays on its line, and text-indent is retained.
            // The bands this asks are the block path's: where a float stands
            // inside an inline box the bands are that float's own (below), and
            // a box that comes before it in the source stays on its line.
            if (!has_inline_floats && allow_wrap && current_line.fragments.empty() && bands) {
                const float required_width = std::max(item.width, unbroken_width[item_index]);
                while (current_x + required_width > line_capacity && (line_left > 0.0f || line_right > 0.0f)) {
                    const auto next = std::upper_bound(band_bottoms.begin(), band_bottoms.end(), line_top);
                    if (next == band_bottoms.end()) break;
                    line_top = *next;
                    line_capacity = measure_band(line_top, line_left, line_right);
                }
            }

            // A box that comes after the float in the source is not laid over
            // it. When the first box of a line does not fit beside the floats
            // that are in its way, the line moves down to the next place where
            // it fits, or under them when it fits nowhere: Chromium 158 puts
            // the word of `<span><i style="float:left;width:20px;height:10px">
            // </i>one</span>` in a 28.91px box at y=10, under the float, and
            // not at x=20 beside it. A box that comes before the float stays
            // on its line and is shifted by the float. Only the second pass
            // does this: the first has no band of these floats to ask.
            if (has_inline_floats && !record && seen_inline_float &&
                current_line.fragments.empty() &&
                (line_left > 0.0f || line_right > 0.0f) &&
                current_x + item_advance > line_capacity + 0.01f) {
                float y = line_top;
                for (int guard = 0; guard < 256 && bands; ++guard) {
                    float next_y = -1.0f;
                    for (const FloatBand& band : *bands) {
                        const float top = band.top - bands_offset;
                        const float bottom = band.bottom - bands_offset;
                        if (top > y + 0.01f && (next_y < 0.0f || top < next_y)) next_y = top;
                        if (bottom > y + 0.01f && (next_y < 0.0f || bottom < next_y)) next_y = bottom;
                    }
                    if (next_y < 0.0f) break;
                    y = next_y;
                    const float capacity = measure_band(y, line_left, line_right);
                    if (current_x + item_advance <= capacity + 0.01f ||
                        (line_left <= 0.0f && line_right <= 0.0f)) break;
                }
                if (y > line_top) {
                    current_line.push_down = y - line_top;
                    line_top = y;
                    line_capacity = measure_band(line_top, line_left, line_right);
                }
            }

            // An emergency break inside a word. `overflow-wrap: anywhere`
            // gives every character unit a soft wrap opportunity, but only
            // where the line has none that will do (CSS Text 4 §5.5): a break
            // at a space or an existing opportunity always comes first, so the
            // word stays one item through the ordinary pass -- a word that
            // fits its line is never split, and one that would fit after a
            // break at the last space is moved whole to the next line. Here it
            // is the first thing on a line and still does not fit, which is the
            // case the emergency is for: the word becomes one item per
            // character unit and the breaker's own arithmetic does the rest.
            // Chromium 158 fills a line that way -- `hello world` at 80px is
            // two lines and breaks at the space, while `hi` and a twelve-letter
            // word at 80px is three, the word beginning its own line.
            if (allow_wrap && current_line.fragments.empty() &&
                current_x + item_advance > line_capacity && item.style &&
                (item.style->overflow_wrap_anywhere ||
                 item.style->overflow_wrap_break_word) &&
                item.type == InlineItem::Type::Text && !item.text.empty() &&
                item.source_box) {
                std::vector<InlineItem> pieces;
                split_text_at_code_points(pieces, item, s, /*glue_counts=*/false);
                if (pieces.size() > 1) {
                    // The break the emergency made is a soft wrap
                    // opportunity, and the word may need it again on the
                    // next line (`abcd efgh` in a 19.27px box is ab|cd|ef|gh,
                    // four lines in Chromium 158): each piece wraps like a
                    // word of its own.
                    for (auto& piece : pieces) piece.emergency_breakable = true;
                    line_items.erase(line_items.begin() +
                                     static_cast<std::ptrdiff_t>(item_index));
                    line_items.insert(line_items.begin() +
                                          static_cast<std::ptrdiff_t>(item_index),
                                      std::make_move_iterator(pieces.begin()),
                                      std::make_move_iterator(pieces.end()));
                    rebuild_unbroken_width();
                    // The loop's step lands on the word's first character
                    // unit, which is where this word's line begins.
                    item_index = item_index == 0 ? static_cast<std::size_t>(-1)
                                                 : item_index - 1;
                    continue;
                }
            }

            InlineFragment frag;
            frag.rect.x = current_x;
            frag.rect.y = 0.0f;
            frag.rect.width = item.width;
            frag.rect.height = item.height;
            frag.text = std::move(item.text);
            frag.style = std::move(item.style);
            frag.box = std::move(item.source_box);
            frag.ancestor_backgrounds = std::move(item.ancestor_backgrounds);
            frag.background_box = item.background_box;
            frag.is_text = (item.type == InlineItem::Type::Text);
            frag.is_space = (item.type == InlineItem::Type::Space);
            frag.preserve_space = item.preserve_space;
            frag.script_context = item.script_context;
            frag.script_context_danda = item.script_context_danda;

            current_line.fragments.push_back(std::move(frag));
            current_line.left_intrusion = line_left;
            current_line.right_intrusion = line_right;
            current_x += item_advance;
            has_soft_wrap_opportunity = creates_soft_wrap_opportunity;
        }

        if (!current_line.fragments.empty()) {
            const float finished = finish_line(current_line, current_x);
            if (record && finished > 0.0f) {
                first_pass_tops.push_back(line_top);
                first_pass_bottom = line_top + finished;
            }
        } else if (record) {
            first_pass_bottom = line_top;
        }
    };

    if (has_inline_floats) {
        // The first pass reads where the floats come and leaves `items` whole
        // for the second.
        std::vector<InlineItem> first_pass = items;
        break_lines(first_pass, true);

        // From here on this box's own bands answer the queries: the inherited
        // ones are taken in with it, at the y they have in this box, so that a
        // float of an ancestor still keeps the lines off it.
        if (!has_floats && inherited_bands && !inherited_bands->empty()) {
            for (FloatBand band : *inherited_bands) {
                band.top += inherited_bands_offset_y;
                band.bottom += inherited_bands_offset_y;
                float_bands.push_back(band);
            }
        }
        if (!has_floats) {
            has_floats = true;
            bands = &float_bands;
            bands_offset = 0.0f;
        }

        // Every float is laid out first: a float wider than the line fits
        // nowhere and stays on the line it comes on, and the line's width for
        // that question is this box's content width — but an `inline-block` of
        // an automatic width is never narrower than its min-content width,
        // which the lines here were not broken at. That width is the widest run
        // of items with no break between them and the widest float, which is a
        // floor of its own (Chromium 158 gives a 60px float beside a 57.81px
        // word 60px). Measured from the items, as the lines are.
        struct InlineFloatSize {
            float margin_box_w{0.0f};
            float margin_box_h{0.0f};
            float inset_x{0.0f};
        };
        std::vector<InlineFloatSize> inline_float_sizes;
        inline_float_sizes.reserve(inline_float_places.size());
        float widest_inline_float = 0.0f;
        for (const InlineFloatPlace& place : inline_float_places) {
            InlineFloatSize size;
            if (place.box) {
                place.box->layout_float(dimensions.content.width);
                size.margin_box_w = place.box->dimensions.margin_box().width;
                size.margin_box_h = place.box->dimensions.margin_box().height;
                size.inset_x = place.box->dimensions.margin.left + place.box->dimensions.border.left +
                               place.box->dimensions.padding.left;
                widest_inline_float = std::max(widest_inline_float, size.margin_box_w);
            }
            inline_float_sizes.push_back(size);
        }

        float fit_width = available_width;
        if (s.is_inline_block() && s.width < 0.0f) {
            float unbreakable = 0.0f;
            float run = 0.0f;
            for (const auto& item : items) {
                if (item.type == InlineItem::Type::LineBreak) {
                    unbreakable = std::max(unbreakable, run);
                    run = 0.0f;
                    continue;
                }
                if (item.type == InlineItem::Type::Space) {
                    const WhiteSpace ws = item.style ? item.style->white_space : s.white_space;
                    if (ws != WhiteSpace::Nowrap && ws != WhiteSpace::Pre) {
                        unbreakable = std::max(unbreakable, run);
                        run = 0.0f;
                        continue;
                    }
                }
                run += item.width;
            }
            unbreakable = std::max(unbreakable, run);
            fit_width = std::max(fit_width, std::max(unbreakable, widest_inline_float));
        }

        for (size_t index = 0; index < inline_float_places.size(); ++index) {
            const InlineFloatPlace& place = inline_float_places[index];
            const std::shared_ptr<LayoutBox>& child = place.box;
            if (!child) continue;

            const float margin_box_w = inline_float_sizes[index].margin_box_w;
            const float margin_box_h = inline_float_sizes[index].margin_box_h;
            const float inset_x = inline_float_sizes[index].inset_x;

            // CSS 2.1 §9.5.1: the outer top of a floating box may not be higher
            // than the top of a line box that holds a box earlier in the source,
            // so the float starts at the top of the line it comes on; it is
            // shifted down a line at a time while it does not fit beside what
            // is already on that line, and beside the floats already there. A
            // float wider than the line fits nowhere and stays where it is, and
            // so does one that is alone on a line with no float beside it: the
            // lines below are no wider.
            float float_top = place.top;
            float before = place.before;
            float left_intrusion = 0.0f;
            float right_intrusion = 0.0f;
            size_t next_line = place.line + 1;
            for (;;) {
                measure_band(float_top, left_intrusion, right_intrusion);
                const float line_width = fit_width - left_intrusion - right_intrusion;
                if (before + margin_box_w <= line_width + 0.01f) break;
                if (margin_box_w > fit_width + 0.01f) break;
                if (before == 0.0f && left_intrusion <= 0.0f && right_intrusion <= 0.0f) break;
                if (next_line < first_pass_tops.size() && first_pass_tops[next_line] > float_top + 0.01f) {
                    float_top = first_pass_tops[next_line];
                    ++next_line;
                    before = 0.0f;
                    continue;
                }
                // No line of the first pass is below: the line box after the
                // last one is the next place, as Chromium 158 has it for a
                // float that does not fit beside the float on its line.
                if (first_pass_bottom > float_top + 0.01f) {
                    float_top = first_pass_bottom;
                    before = 0.0f;
                    continue;
                }
                // Under that: below the bands that are in the way.
                float blocking = float_top;
                if (bands) {
                    for (const FloatBand& band : *bands) {
                        if (band.left <= 0.0f && band.right <= 0.0f) continue;
                        const float top = band.top + bands_offset;
                        const float bottom = band.bottom + bands_offset;
                        if (top <= float_top + 0.01f && bottom > float_top + 0.01f) {
                            blocking = std::max(blocking, bottom);
                        }
                    }
                }
                if (blocking > float_top + 0.01f) {
                    float_top = blocking;
                    before = 0.0f;
                    continue;
                }
                break;
            }

            float float_x;
            FloatBand band;
            if (child->style->float_type == FloatType::Left) {
                float_x = dimensions.content.x + left_intrusion + inset_x;
                band = FloatBand{float_top, float_top + margin_box_h, left_intrusion + margin_box_w, 0.0f};
            } else {
                float_x = dimensions.content.x + dimensions.content.width - right_intrusion -
                          margin_box_w + inset_x;
                band = FloatBand{float_top, float_top + margin_box_h, 0.0f, right_intrusion + margin_box_w};
            }
            lowest_own_float = std::max(lowest_own_float, band.bottom);
            if (band.bottom > band.top) float_bands.push_back(band);
            placed_inline_floats.push_back(
                PlacedInlineFloat{child, float_top, margin_box_w, inset_x, right_intrusion});

            child->shift_position(float_x - child->dimensions.content.x,
                                  dimensions.content.y + float_top - child->dimensions.content.y +
                                      child->dimensions.margin.top + child->dimensions.border.top +
                                      child->dimensions.padding.top);
            // CSS 2.1 §9.4.3, as in step 2b: the relative insets move what is
            // painted of the float from the band it was given.
            if (child->style->position == Position::Relative) {
                const auto [rdx, rdy] = relative_insets(*child->style, dimensions.content.width, 0.0f);
                child->shift_position(rdx, rdy);
                child->relative_offset_x = rdx;
                child->relative_offset_y = rdy;
            }
        }
    }
    break_lines(items, false);

    // The same blockification guard as step 1 applies after breaking lines:
    // a flex row or stretched grid/column item already has its assigned width.
    // Shrinking it again would give `text-align:center` the wrong available
    // width (the Rust Book's `h1.menu-title`), even when its parent later
    // restores the outer box width. `ignore_own_width` also protects the
    // flex algorithm's second pass, when it has settled a width of its own.
    if (s.is_inline_block() && s.width < 0.0f && !ignore_own_width &&
        !is_flex_or_grid_item) {
        // CSS 2.1 §10.3.9: the shrink-to-fit width is
        // min(max-content, max(min-content, available)). The lines were
        // wrapped at the available width, so the widest of them is the
        // max-content width when nothing wrapped and less than the available
        // width when the content did; then the box is as wide as the available
        // width and not as the widest line. Chromium 158 gives an
        // `inline-block` of six `xxxxxxxx` words in a 300px block 300px (the
        // word `host` after it wraps to a second line, and the block is 60px
        // high), where the widest line made the box 250.45px and `host` fitted
        // beside it.
        //
        // Neither intrinsic width is measured the way the lines are. The
        // ceiling, `max_content_width`, measures a word as one string, where
        // `collect_items` measures the runs a word is split into: `A` + U+200F
        // + `B` is 32px as one string and 44px as two bidi runs, which is what
        // the line holds. The widest line is the max-content width when nothing
        // wrapped, and never more than it when the content did, so it is a
        // floor for the ceiling. The floor, `min_content_width`, is for text an
        // estimate: the widest word at 0.55em a byte (`longest_word_width`),
        // which is wider than the measured width for a word of narrow letters
        // or of more than one byte a letter. A min-content width is never more
        // than a max-content width, so it is held under the ceiling. An
        // `inline-block` of `A` + U+200D + `B` in a font that ligates them is
        // then 32px wide, as Chromium 158 and `main` have it, and not the 55px
        // of five bytes at 0.55em (suite 1035).
        float widest_line = 0.0f;
        for (const auto& line : line_boxes) {
            widest_line = std::max(widest_line, line.rect.width);
        }
        // A line does not carry a **float**: `widest_line` is the widest run
        // of inline content only, and step 1 has already made the shrink-to-fit
        // width that counts the float. Taking the line as the width left an
        // inline-block around a floated picture 20 wide where the measure and
        // Chromium 158 both have it 70, with the second mark wrapped onto a
        // line of its own. The measure is asked here and the two are clamped
        // together, so text that overflows its measure does not widen the box
        // (suite 1035's ligature) and a float's width is not lost.
        const float max_content = std::max(
            widest_line, std::max(0.0f, max_content_width(*this, 0.0f) - h_padding_border));
        const float min_content = std::min(
            max_content, std::max(0.0f, min_content_width(*this, 0.0f) - h_padding_border));
        dimensions.content.width =
            std::min(max_content, std::max(min_content, available_width));
        // CSS Sizing 4 §5: the shrink-to-fit is a ceiling the ratio's
        // transfer floors — `height: 100px; aspect-ratio: 16/9` on an
        // `inline-block` around one line is 177.78 wide in Chromium 158,
        // not the line's own 9.47 — and the min/max-width clamps below
        // still win over the floor (row 155). A box whose height is not
        // settled, or one inside a measured width, keeps the shrink-to-fit.
        if (!ignore_own_width && !s.is_out_of_flow() && !s.is_floated() &&
            s.height >= 0.0f && !cb_intrinsic) {
            float rn = 0.0f;
            float rd = 1.0f;
            if (preferred_ratio(s, rn, rd)) {
                const bool pflex = [&] {
                    auto p = parent.lock();
                    return p && (p->box_type == BoxType::FlexNode ||
                                 p->box_type == BoxType::GridNode);
                }();
                if (!pflex) {
                    const float tw = transferred_content_width(
                        content_height_of(s.height, v_padding_border, s.box_sizing), h_padding_border,
                        v_padding_border, rn, rd, s.box_sizing);
                    dimensions.content.width =
                        std::max(dimensions.content.width, tw);
                }
            }
        }
        // The maximum is applied before the minimum so that an over-constrained
        // pair answers the minimum (CSS 2.1 §10.4), as the height clamps and the
        // flex algorithm's own clamps already do: Chromium 158 gives
        // `min-width: 160px; max-width: 80px` 160, and the second layout of a
        // flex item (row 106) must keep the width the flex algorithm gave it.
        if (s.max_width >= 0.0f) {
            float max_w = (s.box_sizing == BoxSizing::BorderBox)
                              ? std::max(0.0f, s.max_width - h_padding_border)
                              : s.max_width;
            dimensions.content.width = std::min(dimensions.content.width, max_w);
        }
        if (s.min_width >= 0.0f) {
            float min_w = (s.box_sizing == BoxSizing::BorderBox)
                              ? std::max(0.0f, s.min_width - h_padding_border)
                              : s.min_width;
            dimensions.content.width = std::max(dimensions.content.width, min_w);
        }
        available_width = dimensions.content.width;

        // A right float inside an inline box was put at the right edge of the
        // width the lines were broken at, which this box may not keep: it is
        // moved to the right edge of the width the box has now.
        for (const PlacedInlineFloat& placed : placed_inline_floats) {
            if (!placed.box || placed.box->style->float_type != FloatType::Right) continue;
            const float float_x = dimensions.content.x + dimensions.content.width -
                                  placed.right_reach - placed.margin_box_w + placed.inset_x;
            placed.box->shift_position(float_x - placed.box->dimensions.content.x, 0.0f);
        }
    }

    // 4. Vertical Placement, text-align and float offsets
    // Neutral and embedding levels can depend on strong text on another
    // line. Resolve the logical paragraph once before rewriting any line;
    // each line then applies L1 to its own trailing whitespace and reorders
    // only its own range.
    std::vector<BidiLineParagraphContext> bidi_contexts;
    std::vector<std::size_t> bidi_line_segment;
    std::vector<std::size_t> bidi_line_within;
    if (line_boxes.size() > 1) {
        bidi_contexts = make_bidi_line_paragraph_contexts(
            line_boxes, s, bidi_line_segment, bidi_line_within);
    }
    float y_cursor = 0.0f;
    std::size_t line_index = 0;
    // In a vertical writing mode every line is a column: it meets the
    // block-start edge — the right in `vertical-rl`, the left in `vertical-lr` —
    // each later one stands beside it, and the runs inside it advance down the
    // page. A fragment's advance along its line is therefore its height here
    // and the line's own thickness its width, and the box's two sizes come from
    // the columns: its inline size (height) is the longest of them and its
    // block size (width) the thickness of all of them (CSS Writing Modes 3
    // §5.1, §2.1, §7.3). Chromium 158.0.8127.0 makes `abc` in
    // `font: 16px/20px monospace` 20 by 28.91 and a long string under
    // `height: 60px` 160 by 60, eight columns of one line's thickness; this
    // engine laid both out across the page, 800 wide.
    const bool lines_are_columns = vertical_lines;
    if (lines_are_columns) {
        float thickness = 0.0f;
        float longest = 0.0f;
        for (const auto& line : line_boxes) {
            thickness = std::max(thickness, line.rect.height);
            longest = std::max(longest, line.rect.width);
        }
        if (s.width < 0.0f && !ignore_own_width) {
            dimensions.content.width = thickness * static_cast<float>(line_boxes.size());
            // The pair of clamps the fill path applies, in the same order: a
            // column the content asked for answers to `min-width` and
            // `max-width` like any other size (CSS 2.1 §10.4).
            if (s.max_width >= 0.0f) {
                const float max_w = (s.box_sizing == BoxSizing::BorderBox)
                                        ? std::max(0.0f, s.max_width - h_padding_border)
                                        : s.max_width;
                dimensions.content.width = std::min(dimensions.content.width, max_w);
            }
            if (s.min_width >= 0.0f) {
                const float min_w = (s.box_sizing == BoxSizing::BorderBox)
                                        ? std::max(0.0f, s.min_width - h_padding_border)
                                        : s.min_width;
                dimensions.content.width = std::max(dimensions.content.width, min_w);
            }
        }
        float column_cursor = 0.0f;
        for (auto& line : line_boxes) {
            const float line_thickness = line.rect.height;
            const float advance = line.rect.width;
            const float x = line_start_is_right
                                ? dimensions.content.x + dimensions.content.width -
                                      column_cursor - line_thickness
                                : dimensions.content.x + column_cursor;
            // The clock runs down the column: a fragment's old x is how far
            // along the line it starts, and its old width how much of the line
            // it takes.
            for (auto& frag : line.fragments) {
                const float along = frag.rect.x;
                const float reach = frag.rect.width;
                if (frag.box && frag.box->style->is_atomic_inline()) {
                    // An atomic inline-level box keeps its own size and its own
                    // place across the column: only where it stands along the
                    // line is new. Its own inline size in the mode, and the
                    // line thickness it asks for, are a phase of their own.
                    // (A text fragment has a box too — its `TextBox` — and it
                    // is the one the turn is for, so it takes the swap below.)
                    frag.rect.x = x;
                    frag.rect.y = dimensions.content.y + along;
                    continue;
                }
                frag.rect.x = x;
                frag.rect.y = dimensions.content.y + along;
                frag.rect.width = line_thickness;
                frag.rect.height = reach;
            }
            line.rect.x = x;
            line.rect.y = dimensions.content.y;
            line.rect.width = line_thickness;
            line.rect.height = advance;
            column_cursor += line_thickness;
        }
        // The inline size the lines ask for: the walk below reads `y_cursor`
        // as the box's own extent down the page, so it is the longest column
        // and not the sum of the lines.
        y_cursor = longest;
    }
    for (auto& line : line_boxes) {
        if (lines_are_columns) break;
        const std::size_t current_line = line_index;
        y_cursor += line.push_down;
        y_cursor = std::max(y_cursor, line_starts[line_index++]);
        float left = 0.0f;
        float right = 0.0f;
        const float capacity = measure_band(y_cursor, left, right);

        float free_space = std::max(0.0f, capacity - line.rect.width);
        float x_offset = left;

        // `start` and `end` follow `direction`; `left` and `right` are
        // physical and never do. `justify` has no distribution pass yet and
        // stays at the left edge, as it always has.
        const bool rtl_align = s.direction == Direction::Rtl;
        if (s.text_align == TextAlign::Center) {
            x_offset = left + free_space / 2.0f;
        } else if (s.text_align == TextAlign::Right ||
                   (s.text_align == TextAlign::End && !rtl_align) ||
                   (s.text_align == TextAlign::Start && rtl_align)) {
            x_offset = left + free_space;
        }

        line.rect.x = dimensions.content.x + x_offset;
        line.rect.y = dimensions.content.y + y_cursor;
        line.left_intrusion = left;
        line.right_intrusion = right;

        for (auto& frag : line.fragments) {
            frag.rect.x = dimensions.content.x + x_offset + frag.rect.x;
            frag.rect.y = dimensions.content.y + y_cursor;
            if (const auto baseline = fragment_baseline(frag)) {
                // A taller inline-block can move the line baseline away from
                // its old centered position. Recompute the sink from the final
                // line metrics, including the inline-block's own top padding.
                frag.rect.y += line.baseline - *baseline;
            } else if (const auto above = replaced_image_ascent(frag)) {
                // Task 1425: the picture's top is its extent above the baseline
                // up from the line's baseline.
                frag.rect.y += line.baseline - *above;
            } else if (frag.rect.height < line.rect.height) {
                const VerticalAlign va = frag.style ? frag.style->vertical_align : VerticalAlign::Baseline;
                switch (va) {
                    case VerticalAlign::Top:
                    case VerticalAlign::TextTop:
                        // Top of fragment aligns with top of line box.
                        break;
                    case VerticalAlign::Bottom:
                    case VerticalAlign::TextBottom:
                        frag.rect.y += (line.rect.height - frag.rect.height);
                        break;
                    case VerticalAlign::Middle:
                    case VerticalAlign::Baseline:
                    case VerticalAlign::Sub:
                    case VerticalAlign::Super:
                    default:
                        // Vertically center inside line if smaller than line height.
                        frag.rect.y += (line.rect.height - frag.rect.height) * 0.5f;
                        break;
                }
            }
        }
        const std::size_t segment = current_line < bidi_line_segment.size()
                                        ? bidi_line_segment[current_line]
                                        : std::numeric_limits<std::size_t>::max();
        if (segment < bidi_contexts.size() && bidi_contexts[segment].ranges.size() > 1) {
            const std::size_t within = bidi_line_within[current_line];
            const auto [first, last] = bidi_contexts[segment].ranges[within];
            const BidiParagraph line_paragraph =
                bidi_line_paragraph(bidi_contexts[segment].paragraph, first, last);
            const BidiLineText* collected_text = nullptr;
            if (bidi_contexts[segment].continuous && within < bidi_contexts[segment].line_text.size()) {
                const BidiLineText& candidate = bidi_contexts[segment].line_text[within];
                if (candidate.text.size() == line_paragraph.size()) collected_text = &candidate;
            }
            apply_bidi_to_line_with_paragraph(line, s, line_paragraph, collected_text);
        } else {
            apply_bidi_to_line(line, s);
        }

        // CSS 2.1 §9.4.3: a relatively positioned inline box keeps the place
        // the line gives it and is painted moved by its insets, and the
        // fragments it is made of move with it -- a block's offset is applied
        // where the block is placed, but an inline box has no place of its own
        // apart from its fragments. The offset is summed over the inline
        // ancestors of each fragment, up to this box, so a span inside a moved
        // span moves twice. It is applied here, after the line's own alignment
        // and bidi rewriting have put every fragment where it paints, and
        // before the inline-blocks below take their place from those fragments
        // so that they move with the box around them (finding 1175).
        for (auto& frag : line.fragments) {
            if (!frag.box) continue;
            float dx = 0.0f, dy = 0.0f;
            int hops = 0;
            for (auto cur = frag.box; cur && cur.get() != this && hops < 256;
                 cur = cur->parent.lock(), ++hops) {
                if (!cur->style || cur->box_type != BoxType::InlineNode) continue;
                if (cur->style->position != Position::Relative) continue;
                const auto [ox, oy] = relative_insets(*cur->style, dimensions.content.width, 0.0f);
                cur->relative_offset_x = ox;
                cur->relative_offset_y = oy;
                dx += ox;
                dy += oy;
            }
            if (dx == 0.0f && dy == 0.0f) continue;
            frag.rect.x += dx;
            frag.rect.y += dy;
        }

        // An atomic inline-level box's fragment is its **margin** box (the
        // item `collect_items` pushed is `margin_box().width` wide), so the
        // box's content edge is that rectangle pushed in by its own margin,
        // border and padding. A replaced element is here too: CSS 2.1
        // §10.3.2 gives it the same box, and before this phase its fragment
        // was its content, which is why `margin-left: 20px` on an `<img>`
        // moved nothing.
        for (auto& frag : line.fragments) {
            if (!frag.box) continue;
            const bool atomic_inline = frag.box->style->is_atomic_inline() ||
                                       (frag.box->box_type == BoxType::ImageNode &&
                                        !image_is_block_level(*frag.box));
            if (!atomic_inline) continue;
            // An atomic inline-level box's fragment is its **margin** box, so
            // its content edge is the rectangle pushed in by the margin,
            // border and padding (CSS 2.1 §10.3.2, §10.3.9).
            const float target_x = frag.rect.x +
                frag.box->dimensions.margin.left +
                frag.box->dimensions.border.left +
                frag.box->dimensions.padding.left;
            const float target_y = frag.rect.y +
                frag.box->dimensions.margin.top +
                frag.box->dimensions.border.top +
                frag.box->dimensions.padding.top;
            frag.box->shift_position(target_x - frag.box->dimensions.content.x,
                                     target_y - frag.box->dimensions.content.y);
            // CSS 2.1 §9.4.3, as the float and the inline box have it: an
            // atomic inline-level box keeps the place the line gives it and is
            // moved by its own insets. Its place is set here, and the loop
            // above moves only the spans the fragment sits in, so without
            // this an `inline-block` with `position: relative; left: 50px`
            // read 0 where Chromium 158 reads 50 (finding 148).
            if (frag.box->style->position == Position::Relative) {
                const auto [rdx, rdy] = relative_insets(*frag.box->style, dimensions.content.width, 0.0f);
                frag.box->shift_position(rdx, rdy);
                frag.box->relative_offset_x = rdx;
                frag.box->relative_offset_y = rdy;
            }
        }

        y_cursor += line.rect.height;
    }

    // CSS 2.1 §10.6.7: the auto height of a box that establishes a block
    // formatting context is the distance to the bottom of its lowest float, so
    // that it holds the floats inside it. A box that is not one — a block in
    // flow — is as high as its lines and its floats overflow it. A declared
    // height wins over both inside `content_height_from`.
    float auto_height = y_cursor;
    if (lowest_own_float > 0.0f && establishes_bfc()) {
        auto_height = std::max(auto_height, lowest_own_float);
    }
    dimensions.content.height = content_height_from(auto_height);

    // Where each out-of-flow box would have stood (CSS 2.1 §10.3.7, §10.6.4).
    // Read now, once every line has its final place, and kept relative to the
    // static parent's content origin: an ancestor may move afterwards.
    for (const PendingStaticPosition& pending : pending_static_positions) {
        if (!pending.box) continue;
        auto static_parent = pending.box->parent.lock();
        if (!static_parent) continue;

        float static_x = dimensions.content.x;
        float static_y = dimensions.content.y;
        if (pending.block_level) {
            // A block-level positioned child has no pen to take its x from:
            // it uses the block-start edge, which `resolve_out_of_flow_positions`
            // answers (a right edge in `rtl` and in `vertical-rl`). Its
            // hypothetical block position is this line's start, unless in-flow
            // inline content precedes it, in which case that line would have
            // finished above it.
            const size_t completed = std::min(pending.line_index, line_boxes.size());
            for (size_t i = 0; i < completed; ++i) {
                static_y += line_boxes[i].rect.height;
            }
            // In a vertical writing mode the block axis runs across the line, so
            // the line's own thickness is the block position, not an inline one:
            // the box's inline start is the line's start, at its top, and its
            // block-start edge is the line's far side (CSS Writing Modes 3 §7.1).
            const std::string& static_wm = static_parent->style->writing_mode;
            const bool static_vertical = static_wm == "vertical-rl" || static_wm == "vertical-lr";
            if (pending.line_index < line_boxes.size()) {
                const LineBox& line = line_boxes[pending.line_index];
                static_y = static_vertical ? line.rect.y
                                           : line.rect.y + (pending.has_in_flow_before ? line.rect.height : 0.0f);
            }
            pending.box->static_offset_x = -1.0f;   // no line pen: block-start edge
            if (static_vertical && pending.has_in_flow_before && pending.line_index < line_boxes.size()) {
                const LineBox& line = line_boxes[pending.line_index];
                const float block_edge = static_wm == "vertical-rl" ? line.rect.x
                                                                    : line.rect.x + line.rect.width;
                pending.box->static_offset_x = block_edge - static_parent->dimensions.content.x;
            }
        } else if (pending.line_index < line_boxes.size()) {
            const LineBox& line = line_boxes[pending.line_index];
            // `inline_x` is the pen in the line's logical item stream; the
            // line's final origin carries alignment and float intrusion. A
            // `rtl` line starts at its right edge and its pen runs leftwards
            // (CSS 2.1 §10.3.7: there `right` takes the static position), so
            // the logical advance is read back from that edge.
            static_x = pending.from_right ? line.rect.x + line.rect.width - pending.inline_x
                                          : line.rect.x + pending.inline_x;
            static_y = line.rect.y;
        } else {
            // An out-of-flow child alone does not create a line box. Its y is
            // the sum of the finished lines before it (`line_top` is only the
            // estimate the float bands were asked with); Chromium 158 puts it
            // below a taller line ended by `<br>`.
            static_x = pending.from_right
                           ? dimensions.content.x + dimensions.content.width - pending.line_left -
                                 pending.inline_x
                           : dimensions.content.x + pending.line_left + pending.inline_x;
            static_y = dimensions.content.y;
            for (size_t i = 0; i < pending.line_index && i < line_boxes.size(); ++i) {
                static_y += line_boxes[i].rect.height;
            }
        }

        // Inline boxes have no single fragment origin. Give this one the IFC
        // owner's origin so the offset stays relative when an ancestor moves;
        // the static point itself retains the fragment's actual line position.
        if (static_parent->box_type == BoxType::InlineNode) {
            static_parent->dimensions.content.x = dimensions.content.x;
            static_parent->dimensions.content.y = dimensions.content.y;
        }
        if (!pending.block_level) {
            pending.box->static_offset_x = static_x - static_parent->dimensions.content.x;
            pending.box->static_from_right = pending.from_right;
        }
        pending.box->static_offset_y = static_y - static_parent->dimensions.content.y;
    }

    // 5. Populate child TextNodes for backward-compatibility & inspection
    //
    // One pass over the fragments notes, for each box, what it has on each
    // line; the children then pick up their own. Each child used to search
    // every fragment of every line for itself, so a paragraph of n images,
    // or of n short runs of text between <br> tags, cost n * n: 50,000
    // images took 6.7 seconds to lay out, 200,000 two minutes.
    struct OnLines {
        std::vector<std::string> text;          // the box's text on each line it has text on
        Rect image;                             // its first fragment on the last line it is on
        size_t last_text_line{static_cast<size_t>(-1)};
        size_t last_line{static_cast<size_t>(-1)};
        bool placed{false};
    };
    std::unordered_map<const LayoutBox*, OnLines> on_lines;
    for (size_t line_index = 0; line_index < line_boxes.size(); ++line_index) {
        for (const auto& frag : line_boxes[line_index].fragments) {
            if (!frag.box) continue;
            if (frag.box->box_type == BoxType::TextNode) {
                if (frag.text.empty()) continue;
                OnLines& on = on_lines[frag.box.get()];
                if (on.last_text_line != line_index) {
                    on.text.emplace_back();
                    on.last_text_line = line_index;
                }
                on.text.back() += frag.text;
            } else if (frag.box->box_type == BoxType::ImageNode) {
                OnLines& on = on_lines[frag.box.get()];
                if (on.last_line != line_index) {
                    on.image = frag.rect;
                    on.last_line = line_index;
                    on.placed = true;
                }
            }
        }
    }
    for (auto& child : children) {
        if (child->box_type == BoxType::TextNode) {
            child->lines.clear();
            if (auto found = on_lines.find(child.get()); found != on_lines.end()) {
                child->lines = std::move(found->second.text);
            }
            if (child->lines.empty() && !child->text.empty()) {
                child->lines.push_back(child->text);
            }
            child->dimensions = dimensions;
        } else if (child->box_type == BoxType::ImageNode) {
            // The fragment is the image's margin box; the content box the
            // painter draws in is that rectangle pushed in by the margin,
            // border and padding, which is where the shift above put it.
            (void)on_lines;
        }
    }
}

void LayoutBox::resolve_out_of_flow_positions(const std::shared_ptr<LayoutBox>& root, float viewport_w, float viewport_h) {
    if (!root) return;

    std::function<void(const std::shared_ptr<LayoutBox>&, const std::shared_ptr<LayoutBox>&)> pass =
        [&](const std::shared_ptr<LayoutBox>& box, const std::shared_ptr<LayoutBox>& positioned_ancestor) {
        if (!box) return;
        if (stack_is_exhausted()) return;

        if (box->style->is_out_of_flow()) {
            Rect cb;
            // Without a positioned ancestor, absolute offsets and sizes use the
            // initial containing block, not the height of in-flow body content.
            if (box->style->position == Position::Fixed || !positioned_ancestor) {
                cb = Rect(0.0f, 0.0f, viewport_w, viewport_h);
            } else {
                const auto& cb_box = positioned_ancestor;
                cb.x = cb_box->dimensions.content.x - cb_box->dimensions.padding.left;
                cb.y = cb_box->dimensions.content.y - cb_box->dimensions.padding.top;
                cb.width = cb_box->dimensions.padding_box().width;
                cb.height = cb_box->dimensions.padding_box().height;
            }

            // In-flow passes skip out-of-flow boxes, so until `layout()` ran
            // here the box's used padding, border and margin were still zero
            // and a percentage width was still `auto` in the computed style.
            // Resolve both against the containing block first. Keeping
            // `width_basis_override` at `cb.width` across the `layout()` call
            // below means the box's own `padding: 5%` stays a share of the
            // containing block even when `layout()` receives a narrower
            // shrink-to-fit width; its children's percentages still resolve
            // against the content width they are laid out in.
            const float saved_width_basis = box->width_basis_override;
            box->width_basis_override = cb.width;
            box->resolve_percentages(cb.width, cb.height);
            box->apply_style_edges();

            const ComputedStyle& bs = *box->style;
            const auto inset = bs.used_insets(cb.width, cb.height);
            const float h_edges = box->dimensions.border.left + box->dimensions.border.right +
                                  box->dimensions.padding.left + box->dimensions.padding.right;
            const float v_edges = box->dimensions.border.top + box->dimensions.border.bottom +
                                  box->dimensions.padding.top + box->dimensions.padding.bottom;

            // CSS 2.1 §10.3.7/§10.6.4. Stated insets reduce the room available
            // on that axis. With `width: auto` (and not `fit-content`):
            // - `left` and `right` both stated solve the width from the
            //   equation (auto margins become 0);
            // - otherwise the width is shrink-to-fit: min(max-content,
            //   max(min-content, available)), floored by unbreakable content
            //   and bounded by the room beside a stated inset, with auto
            //   margins set to 0.
            // Handing that width *into* `layout()` — instead of laying out at
            // `cb.width` and overwriting the width afterwards — makes text wrap
            // and percentage-width children size against the box they are in.
            // `width: fit-content` runs the same clamp inside layout against
            // this reduced available width.
            float layout_width = std::max(0.0f, cb.width - (bs.has_left ? inset.left : 0.0f) -
                                                         (bs.has_right ? inset.right : 0.0f));
            // CSS 2.1 §10.3.8: an absolutely positioned replaced element
            // resolves `width` to its intrinsic/ratio/declared size first rather
            // than solving `cb.width - left - right`, so `margin: auto`
            // absorbs remaining horizontal space between `left` and `right`.
            const bool is_replaced = box->box_type == BoxType::ImageNode;
            const bool width_is_auto = !is_replaced && bs.width < 0.0f && !bs.width_fit_content;
            if (width_is_auto && !(bs.has_left && bs.has_right)) {
                const float ml = bs.margin_left_auto ? 0.0f : box->dimensions.margin.left;
                const float mr = bs.margin_right_auto ? 0.0f : box->dimensions.margin.right;
                const float available = std::max(0.0f, layout_width - ml - mr - h_edges);
                const float min_content = std::max(0.0f, min_content_width(*box, 0.0f) - h_edges);
                const float max_content = std::max(min_content, max_content_width(*box, 0.0f) - h_edges);
                // A keyword width on an absolutely positioned box is the size
                // itself, not a shrink-to-fit against what is left over (CSS
                // Sizing 3 §5.1), as in `layout_block`'s measured-width path.
                const float content_width =
                    bs.width_keyword == SizeKeyword::MinContent ? min_content
                    : bs.width_keyword == SizeKeyword::MaxContent ? max_content
                    : std::min(max_content, std::max(min_content, available));
                layout_width = content_width + ml + mr + h_edges;
            }

            // CSS 2.1 §10.6.5 Step 1: a replaced element's auto height resolves
            // via §10.3.2 (`layout_image`), never by stretching to
            // `cb.height - top - bottom`.
            bool solved_height = false;
            if (!is_replaced && bs.has_top && bs.has_bottom && bs.height < 0.0f && !bs.height_fit_content) {
                box->dimensions.content.height = std::max(0.0f, cb.height - inset.top - inset.bottom - v_edges);
                solved_height = true;
            }
            const float solved_height_value = box->dimensions.content.height;

            box->layout(layout_width, cb.height);
            box->width_basis_override = saved_width_basis;

            // `layout()` replaces the height with the one the content needs.
            // A height solved from `top` and `bottom` is not the content's, so
            // it survives the call: the content may overflow it.
            if (solved_height) box->dimensions.content.height = solved_height_value;

            // Now that the box has a size, the auto margins can be solved
            // against it. This has to happen *after* `layout()`: before it the
            // content width is still zero, and a box centred by `margin: auto`
            // was being centred as if it were nothing wide. CSS 2.1 §10.3.7
            // (horizontal) and §10.6.4 (vertical).
            const auto& d = box->dimensions;
            const float outer_w = d.content.width + d.border.left + d.border.right +
                                  d.padding.left + d.padding.right;
            const float outer_h = d.content.height + d.border.top + d.border.bottom +
                                  d.padding.top + d.padding.bottom;
            float margin_left = d.margin.left;
            float margin_right = d.margin.right;
            float y = cb.y + d.margin.top + d.border.top + d.padding.top;
            // CSS 2.1 §10.6.4 and §10.3.7: a box that states no offset on an
            // axis is placed at its *static position*, where the flow would have
            // put it, not at the corner of its containing block. `layout_block`
            // recorded that position while the box was still among its siblings;
            // the parent's content origin is read back here because the parent
            // may have moved since — a box inside an absolutely positioned box
            // is placed before that box's own children are laid out. Horizontally
            // the parent's content edge is the answer even when the containing
            // block is not the parent: `padding-left: 20px` on a positioned
            // parent puts the static position 20px in, while the containing
            // block's padding box starts at the parent's border edge.
            const auto static_parent = box->parent.lock();
            const bool at_static = static_parent && box->static_offset_y >= 0.0f;
            // §10.3.7: when `left`, `right` and the width all have values, auto
            // margins absorb what is left of the containing block. With an
            // auto width the width itself absorbed it and auto margins are 0;
            // with an unstated inset auto margins are 0 as well.
            if (bs.has_left && bs.has_right && !width_is_auto) {
                const float space = cb.width - inset.left - inset.right;
                if (bs.margin_left_auto && bs.margin_right_auto) {
                    margin_left = margin_right = std::max(0.0f, (space - outer_w) / 2.0f);
                } else if (bs.margin_left_auto) {
                    margin_left = space - outer_w - margin_right;
                } else if (bs.margin_right_auto) {
                    margin_right = space - outer_w - margin_left;
                }
            }
            // The solved margins are the used ones — CSSOM's resolved value
            // for a margin (row 825, Phase 1291) — and `measured_left` below
            // must read back the same numbers the placement used.
            box->dimensions.margin.left = margin_left;
            box->dimensions.margin.right = margin_right;
            float margin_top = d.margin.top;
            float margin_bottom = d.margin.bottom;
            if (bs.has_top && bs.has_bottom && bs.margin_top_auto && bs.margin_bottom_auto &&
                !solved_height) {
                const float space = cb.height - inset.top - inset.bottom;
                margin_top = margin_bottom = std::max(0.0f, (space - outer_h) / 2.0f);
                y = cb.y + inset.top + margin_top + d.border.top + d.padding.top;
            } else if (bs.has_top) {
                y = cb.y + d.margin.top + d.border.top + d.padding.top + inset.top;
            } else if (bs.has_bottom) {
                y = (cb.y + cb.height) - inset.bottom - d.margin.bottom - d.border.bottom -
                    d.padding.bottom - d.content.height;
            } else if (at_static) {
                y = static_parent->dimensions.content.y + box->static_offset_y +
                    d.margin.top + d.border.top + d.padding.top;
            }
            float x = cb.x + margin_left + d.border.left + d.padding.left;
            if (bs.has_left) x += inset.left;
            else if (bs.has_right) x = (cb.x + cb.width) - inset.right - margin_right -
                                       d.border.right - d.padding.right - d.content.width;
            else if (at_static) {
                // The static position of an out-of-flow box is its block-start
                // edge. Across a vertical writing mode the block axis runs
                // horizontally, so that edge is the right one for
                // `vertical-rl` and the left one for `vertical-lr`; the line
                // start of a horizontal block is the left one, as before.
                // An inline-level box that stood in a line is different: the
                // line's pen is its static x, and it already carries the
                // alignment, the float intrusion and the box's own place in
                // the line (CSS 2.1 §10.3.7).
                const std::string& writing_mode = static_parent->style->writing_mode;
                const bool horizontal = writing_mode != "vertical-rl" && writing_mode != "vertical-lr";
                if (box->static_offset_x >= 0.0f && horizontal && box->static_from_right) {
                    // In `rtl` the static position is the box's right margin
                    // edge, not its left one (§10.3.7), and `static_offset_x`
                    // holds the pen read from the line's right edge.
                    x = static_parent->dimensions.content.x + box->static_offset_x -
                        margin_right - d.border.right - d.padding.right - d.content.width;
                } else if (box->static_offset_x >= 0.0f && writing_mode == "vertical-rl") {
                    // A block-level box in `vertical-rl` whose static position
                    // came from a line: its block-start edge is the right one,
                    // and the offset is the line's left edge, where that
                    // edge stands.
                    x = static_parent->dimensions.content.x + box->static_offset_x -
                        margin_right - d.border.right - d.padding.right - d.content.width;
                } else if (box->static_offset_x >= 0.0f) {
                    x = static_parent->dimensions.content.x + box->static_offset_x +
                        margin_left + d.border.left + d.padding.left;
                } else if (writing_mode == "vertical-rl") {
                    x = (cb.x + cb.width) - margin_right - d.border.right - d.padding.right -
                        d.content.width;
                } else if (writing_mode == "vertical-lr") {
                    x = cb.x + margin_left + d.border.left + d.padding.left;
                } else if (static_parent->style->direction == Direction::Rtl) {
                    x = (static_parent->dimensions.content.x + static_parent->dimensions.content.width) -
                        margin_right - d.border.right - d.padding.right - d.content.width;
                } else {
                    x = static_parent->dimensions.content.x + margin_left +
                        d.border.left + d.padding.left;
                }
            }
            box->shift_position(x - box->dimensions.content.x, y - box->dimensions.content.y);

            // The inset each edge *used*, for CSSOM's resolved value. **A
            // declared inset is answered as declared** -- the length, or the
            // percentage resolved against the containing block -- and only an
            // `auto` one is answered from where the box lies. So of two
            // opposite insets that are both declared, the second does *not*
            // become the distance that is left: `top:10px; bottom:20px` on a
            // box 20 high in a block 220 high reports `bottom: 20px`, not
            // `190px`, because the page wrote it. A box over-constrained in
            // both axes therefore reports both of its declarations, and the
            // layout's own resolution is not what CSSOM asks for here.
            const BoxDimensions& used = box->dimensions;
            const float measured_left =
                box->dimensions.content.x - used.padding.left - used.border.left - cb.x - used.margin.left;
            const float measured_top =
                box->dimensions.content.y - used.padding.top - used.border.top - cb.y - used.margin.top;
            const float used_left = bs.has_left ? inset.left : measured_left;
            const float used_top = bs.has_top ? inset.top : measured_top;
            // A declared `right`/`bottom` keeps its declaration even though the
            // box was placed from the opposite edge; only an `auto` one is the
            // containing block's remainder.
            const float measured_right = cb.width - used_left -
                (used.content.width + used.padding.left + used.padding.right +
                 used.border.left + used.border.right);
            const float measured_bottom = cb.height - used_top -
                (used.content.height + used.padding.top + used.padding.bottom +
                 used.border.top + used.border.bottom);
            const float used_right = bs.has_right ? inset.right : measured_right;
            const float used_bottom = bs.has_bottom ? inset.bottom : measured_bottom;
            if (box->node && box->node->is_element()) {
                box->node->as_element()->set_used_insets(used_left, used_top, used_right, used_bottom);
                box->node->as_element()->set_used_margins(margin_left, margin_top, margin_right,
                                                          margin_bottom);
            }
        }

        std::shared_ptr<LayoutBox> next_positioned = positioned_ancestor;
        if (box->style->is_positioned()) {
            next_positioned = box;
        }

        for (const auto& child : box->children) {
            pass(child, next_positioned);
        }
    };

    std::shared_ptr<LayoutBox> root_pos = root->style->is_positioned() ? root : nullptr;
    for (const auto& child : root->children) {
        pass(child, root_pos);
    }
}

void LayoutBox::resolve_list_markers(const std::shared_ptr<LayoutBox>& root) {
    if (!root) return;
    // The list-item counter: reset by an `ol`, incremented by an `li`
    // (CSS Lists 3 §4; the numbering Chromium's own sheet reaches the
    // same way). The box tree is walked in the order the boxes were built,
    // which is document order, so a counter here is the number the item
    // shows. `display: none` items make no box and take no number, the way
    // a box tree that is only what renders has always counted.
    std::vector<int> counters;
    std::function<void(const std::shared_ptr<LayoutBox>&)> pass =
        [&](const std::shared_ptr<LayoutBox>& box) {
        if (!box) return;
        if (stack_is_exhausted()) return;
        bool pushed = false;
        if (box->node && box->node->is_element() &&
            box->node->as_element()->tag_name() == "ol") {
            counters.push_back(0);
            pushed = true;
        }
        if (box->node && box->node->is_element() &&
            box->node->as_element()->tag_name() == "li" && !counters.empty()) {
            counters.back()++;
        }
        for (auto& child : box->children) {
            if (!child->is_marker) continue;
            // The principal box is this box; the marker hangs outside its
            // border edge, on its first line box (CSS Lists 3 §6.2). Chromium
            // 158, `body { margin: 0; font: 16px/20px monospace }` and a
            // `ul` with the sheet's 40px padding: the bullet's advance box
            // ends where the `li`'s border box begins, at x = 40, and the
            // text of the item starts where the `li`'s content box begins;
            // an `li` with its own `padding-left` moves its text and not
            // the bullet.
            LayoutBox& marker = *child;
            const ComputedStyle& ms = *marker.style;
            std::string shown;
            switch (ms.list_style_type) {
                case ListStyleType::Disc:   shown = "\u2022 "; break;
                case ListStyleType::Circle: shown = "\u25E6 "; break;
                case ListStyleType::Square: shown = "\u25AA "; break;
                case ListStyleType::Decimal:
                    shown = counters.empty() ? "1. "
                                             : std::to_string(counters.back()) + ". ";
                    break;
                default:
                    // `none` made no box; an unrecognised keyword is not this
                    // change's to draw.
                    continue;
            }
            marker.text = shown;
            const float marker_w = FontRenderer::instance().measure_text(
                shown, ms.font_size, ms.font_weight, ms.font_family,
                ms.font_style != FontStyle::Normal, ms.kerning_enabled(),
                ms.font_width_class(), true, false, ms.ligature_flags(), 0u,
                /*script_context_danda=*/0u, ms.letter_spacing_px, ms.word_spacing_px,
                ms.caps_flags());
            // The first line box of the principal box: its own, or the first
            // in-flow line of its first block descendants (an `li` whose
            // content is a `<p>` puts the marker on that paragraph's first
            // line). No line box at all -- an empty item -- puts it at the
            // item's content top, at the item's own line height.
            const LayoutBox* line_holder = box.get();
            const LineBox* line = nullptr;
            std::function<const LineBox*(const LayoutBox&)> first_line =
                [&](const LayoutBox& b) -> const LineBox* {
                if (!b.line_boxes.empty()) return &b.line_boxes.front();
                if (stack_is_exhausted()) return nullptr;
                for (const auto& ch : b.children) {
                    if (!ch || ch->is_marker || !ch->style) continue;
                    if (ch->style->is_out_of_flow() || ch->style->is_floated()) continue;
                    if (auto found = first_line(*ch)) return found;
                }
                return nullptr;
            };
            line = first_line(*box.get());
            const float line_h = ms.effective_line_height();
            const float marker_y = line ? line->rect.y
                                        : box->dimensions.content.y;
            const float marker_h = line ? line->rect.height : line_h;
            const float marker_x =
                box->dimensions.border_box().x - marker_w;
            marker.dimensions.content = Rect(marker_x, marker_y, marker_w, marker_h);
        }
        for (auto& child : box->children) {
            if (child->is_marker) continue;
            pass(child);
        }
        if (pushed) counters.pop_back();
    };
    pass(root);
}

namespace {
std::unordered_map<const LayoutBox*,
                   std::shared_ptr<std::vector<LayoutBox::CollapsedBand>>>&
band_registry() {
    static std::unordered_map<
        const LayoutBox*, std::shared_ptr<std::vector<LayoutBox::CollapsedBand>>>
        registry;
    return registry;
}
}  // namespace

std::shared_ptr<std::vector<LayoutBox::CollapsedBand>>
LayoutBox::collapsed_bands_of(const LayoutBox* box) {
    auto& registry = band_registry();
    auto it = registry.find(box);
    return it == registry.end() ? nullptr : it->second;
}

void LayoutBox::set_collapsed_bands(const LayoutBox* box,
                                    std::vector<CollapsedBand> bands) {
    auto& registry = band_registry();
    if (bands.empty()) {
        registry.erase(box);
        return;
    }
    registry[box] =
        std::make_shared<std::vector<CollapsedBand>>(std::move(bands));
}

void LayoutBox::clear_collapsed_bands() { band_registry().clear(); }

void LayoutBox::shift_position(float dx, float dy) {
    if (dx == 0.0f && dy == 0.0f) return;
    if (stack_is_exhausted()) return;
    dimensions.content.x += dx;
    dimensions.content.y += dy;
    for (auto& line : line_boxes) {
        line.rect.x += dx;
        line.rect.y += dy;
        for (auto& frag : line.fragments) {
            frag.rect.x += dx;
            frag.rect.y += dy;
        }
    }
    // Collapsed-table border bands carry absolute rectangles laid out against
    // the table's content origin; when the parent re-places the table the
    // bands must travel with it or they stay at the pre-placement origin.
    if (auto bands = collapsed_bands_of(this)) {
        for (auto& band : *bands) {
            band.rect.x += dx;
            band.rect.y += dy;
        }
    }
    for (auto& child : children) {
        if (!child->style->is_out_of_flow()) {
            child->shift_position(dx, dy);
        }
    }
}

namespace {

float parse_iframe_attr_dim(const Element& el, const char* name, float fallback) {
    const std::string* raw = el.attribute(name);
    if (!raw) return fallback;
    std::size_t start = 0;
    while (start < raw->size() && std::isspace(static_cast<unsigned char>((*raw)[start]))) ++start;
    std::size_t end_ws = raw->size();
    while (end_ws > start && std::isspace(static_cast<unsigned char>((*raw)[end_ws - 1]))) --end_ws;
    if (start >= end_ws) return fallback;
    const std::string trimmed = raw->substr(start, end_ws - start);
    char* end = nullptr;
    const float val = std::strtof(trimmed.c_str(), &end);
    if (end == trimmed.c_str() || !std::isfinite(val) || val < 0.0f) return fallback;
    std::string unit = trimmed.substr(static_cast<std::size_t>(end - trimmed.c_str()));
    for (char& c : unit) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    if (unit.empty() || unit == "px") return val;
    return fallback;
}

} // namespace

bool LayoutBox::is_iframe_node() const {
    return box_type == BoxType::ImageNode && node && node->is_element() &&
           !node->as_element()->is_foreign() && node->as_element()->tag_name() == "iframe";
}

float LayoutBox::iframe_intrinsic_width() const {
    if (!node || !node->is_element()) return 300.0f;
    return parse_iframe_attr_dim(*node->as_element(), "width", 300.0f);
}

float LayoutBox::iframe_intrinsic_height() const {
    if (!node || !node->is_element()) return 150.0f;
    return parse_iframe_attr_dim(*node->as_element(), "height", 150.0f);
}

// A replaced element's used size: CSS 2.1 §10.3.2 (inline, in a line) and
// §10.4 (block-level). The specified width is the first of `width`, the
// intrinsic size and 300px that applies; a percentage width is a share of the
// containing block, which `resolve_percentages` has already written into
// `s.width` by the time this runs. `min-width` and `max-width` then clamp the
// content width (§10.4), in the box-sizing the declaration asked for.
void LayoutBox::layout_image(float containing_width) {
    resolve_percentages(containing_width, -1.0f);
    // `resolve_percentages` answers into the **style**, not into
    // `dimensions`, so the edges have to be taken from the resolved style or
    // they are the unresolved share: `padding: 10%` read as 10 and a floated
    // 40 by 20 picture came out 40 wide where Chromium makes it 80.
    dimensions.padding = style->padding;
    dimensions.border = border_override ? *border_override : painted_border(style->border_width, style->border_style);
    const ComputedStyle& s = *style;
    float h_pb = dimensions.border.left + dimensions.border.right +
                 dimensions.padding.left + dimensions.padding.right;
    float v_pb = dimensions.border.top + dimensions.border.bottom +
                 dimensions.padding.top + dimensions.padding.bottom;

    if (is_iframe_node()) {
        float w = (s.width >= 0.0f)
                      ? ((s.box_sizing == BoxSizing::BorderBox) ? std::max(0.0f, s.width - h_pb) : s.width)
                      : iframe_intrinsic_width();
        float h = (s.height >= 0.0f)
                      ? ((s.box_sizing == BoxSizing::BorderBox) ? std::max(0.0f, s.height - v_pb) : s.height)
                      : iframe_intrinsic_height();
        if (s.max_width >= 0.0f) {
            const float max_w = (s.box_sizing == BoxSizing::BorderBox) ? std::max(0.0f, s.max_width - h_pb) : s.max_width;
            w = std::min(w, max_w);
        }
        if (s.min_width >= 0.0f) {
            const float min_w = (s.box_sizing == BoxSizing::BorderBox) ? std::max(0.0f, s.min_width - h_pb) : s.min_width;
            w = std::max(w, min_w);
        }
        if (s.max_height >= 0.0f) {
            const float max_h = (s.box_sizing == BoxSizing::BorderBox) ? std::max(0.0f, s.max_height - v_pb) : s.max_height;
            h = std::min(h, max_h);
        }
        if (s.min_height >= 0.0f) {
            const float min_h = (s.box_sizing == BoxSizing::BorderBox) ? std::max(0.0f, s.min_height - v_pb) : s.min_height;
            h = std::max(h, min_h);
        }
        if (s.is_block_level() && !s.is_inline_block() && !s.is_out_of_flow() && !s.is_floated()) {
            const float outer_w = w + h_pb;
            if (s.margin_left_auto && s.margin_right_auto) {
                const float rem = std::max(0.0f, containing_width - outer_w);
                dimensions.margin.left = rem * 0.5f;
                dimensions.margin.right = rem * 0.5f;
            } else if (s.margin_left_auto) {
                dimensions.margin.left = std::max(0.0f, containing_width - outer_w - dimensions.margin.right);
            } else if (s.margin_right_auto) {
                dimensions.margin.right = std::max(0.0f, containing_width - outer_w - dimensions.margin.left);
            }
        }
        dimensions.content.width = w;
        dimensions.content.height = h;
        return;
    }

    // The **declared** numbers, before `box-sizing` takes any edge out of
    // them: the ratio of a replaced element is taken from what the page wrote
    // (Chromium 158: `width="30"`, 5px padding and a 2px border each side,
    // `box-sizing: border-box`, on a 40 by 20 picture, is 30 by 20 — the ratio
    // of 30, not of the 20 left after the edges).
    const float declared_w = (s.width >= 0.0f) ? s.width : -1.0f;
    const float declared_h = (s.height >= 0.0f) ? s.height : -1.0f;
    float w = (s.width >= 0.0f) ? s.width : (image ? static_cast<float>(image->width) : 0.0f);
    float h = (s.height >= 0.0f) ? s.height : (image ? static_cast<float>(image->height) : 0.0f);

    // CSS 2.1 §10.4 and CSS 2 §5.10: a replaced element given *one* dimension
    // takes the other from the picture's intrinsic ratio. Without this an
    // image is stretched — `width="0"` on a 40 by 20 picture stayed 20 high and
    // made the row after it 40, where the browser makes it 0 high and the row
    // 20 — and a float with `width: 10px` on a 40 by 20 picture was 10 by 20
    // where the browser says 10 by 5. A declared height wins over the ratio.
    // A `box-sizing: border-box` declaration is the **outer** size; the ratio
    // takes the edges out first and Chromium's answer follows the number the
    // declaration wrote (30 with 10 of edges on a 40 by 20 picture is 20 high,
    // the ratio of 30, not of 20). So the ratio is computed from the
    // declaration and the edges are applied after it, below.
    // A percentage `min-width` or `max-width` is a share of a **definite**
    // containing block size; against an indefinite one it computes to `none`
    // (CSS Sizing §5.2). A table cell's content width is settled by its own
    // content, so it is indefinite here, and Chromium 158 answers `min-width:
    // 75%` on a 40px picture in a table cell as 40 — not 75% of the viewport,
    // which is what the basis this box is handed would make it.
    const bool percentage_floor_holds =
        !(parent.lock() && parent.lock()->box_type == BoxType::TableCellNode);
    const float min_width = percentage_floor_holds ? s.min_width : -1.0f;
    const float max_width_c = percentage_floor_holds ? s.max_width : -1.0f;
    const bool width_from_style = s.width >= 0.0f || s.width_percent >= 0.0f;
    // A **share** that resolved to `auto` is not a declared height: the
    // percentage field keeps its number after `resolve_percentages` has
    // answered `-1` because the basis was indefinite (`height: 50%` of a block
    // with no definite height), and reading the field alone said a height had
    // been declared. There is then no height to ask the ratio of, so the
    // picture keeps its own: 40 by 20, and 50 by 30 with 5 of edges, which is
    // what Chromium 158 answers.
    const bool height_from_style = s.height >= 0.0f;
    // For a replaced element, `box-sizing: border-box` does **not** make the
    // ratio's answer smaller than the picture's: Chromium 158 answers
    // `30 x 20` (and computed `30px x 20px`) for `width="30"` with 3px of
    // padding and a 2px border each side on a 40 by 20 picture, so the ratio is
    // taken of the content the edges leave and the edges are added back. The
    // rule for a replaced element is that `width` is the content size; the
    // `box-sizing` step below therefore does not apply to it.
    // A declared `min-width`/`max-width` length is a width the page asked for,
    // so a picture with neither `width` nor `height` declared but one of those
    // still takes its height from the width the constraint leaves: Chromium
    // 158 makes `min-width: 100px` on a 40 by 20 picture 100 by **50**, not
    // 100 by 20.
    // The constraints count only where they are lengths: a percentage share
    // against an indefinite basis (a table cell) is `none`, which is what
    // `percentage_floor_holds` above is about — without that, `min-width: 75%`
    // on a picture in a cell asked for a height of 150 from the viewport's
    // width and got one.
    const bool width_asked = width_from_style ||
                             (percentage_floor_holds && (s.min_width >= 0.0f || s.max_width >= 0.0f));
    // CSS Sizing 4 §5 (row 155): the ratio this replaced box is laid at. A
    // written `<ratio>` without `auto` overrides the picture's own — `width:
    // 200px; aspect-ratio: 3/1` on a 40 by 20 picture is 200 by 66.66 in
    // Chromium 158; `auto <ratio>` keeps the picture's own when there is one
    // (`width: 200px; aspect-ratio: auto 3/1` on that picture is still 200
    // by 200) and falls back to the written ratio when there is none —
    // `aspect-ratio: 3/1` alone on a 96-wide square is 96 by 32.
    float eff_num = 0.0f;
    float eff_den = 1.0f;
    bool eff_has_ratio = false;
    const bool intrinsic_ratio = image && image->width > 0 && image->height > 0;
    if (s.aspect_ratio_set && !s.aspect_ratio_auto) {
        eff_num = s.aspect_ratio_num;
        eff_den = s.aspect_ratio_den;
        eff_has_ratio = eff_num > 0.0f && eff_den > 0.0f;
    } else if (intrinsic_ratio) {
        eff_num = static_cast<float>(image->width);
        eff_den = static_cast<float>(image->height);
        eff_has_ratio = true;
    } else if (s.aspect_ratio_set) {
        eff_num = s.aspect_ratio_num;
        eff_den = s.aspect_ratio_den;
        eff_has_ratio = eff_num > 0.0f && eff_den > 0.0f;
    }
    const bool ratio_applies = width_asked != height_from_style && eff_has_ratio;
    // Whether the height below came from the picture's ratio rather than from
    // a declaration: `box-sizing` has nothing to say about a ratio's answer.
    bool height_is_content = false;
    if (ratio_applies) {
        // The effective ratio in the picture's own orientation: `eff_num` is
        // the width side, `eff_den` the height side (see above).
        const float intrinsic_w = eff_num;
        const float intrinsic_h = eff_den;
        // The ratio is applied to the declared **number**, before
        // `box-sizing: border-box` takes the edges out of it: `width="30"` with
        // 5px of padding and a border each side on a 40 by 20 picture is 30 by
        // 20 in Chromium 158, not 30 by 10 — the 20 comes from 30's share of
        // 40 by 20. (Checked against Chromium, not reasoned about: the other
        // reading is defensible and wrong.)
        if (width_from_style) {
            // The width is left exactly as the page declared it — whatever
            // `box-sizing` does with it afterwards is the existing behaviour
            // and `main` gets it right. Only the **height** is derived, from
            // the declared number: `width="30"` on a 40 by 20 picture is 20
            // high, which is `main`'s answer and Chromium 158's.
            // `width: N` is the content width; the ratio's height is the
            // content height. With `box-sizing: border-box` the declaration
            // was a border-box number, and Chromium 158's border box is the
            // ratio's content height **plus** the edges — so the ratio is
            // taken of the content the edges leave, and the edges are added
            // here and taken out again in the `box-sizing` step below.
            float content_w = (declared_w >= 0.0f) ? declared_w : w;
            if (s.box_sizing == BoxSizing::BorderBox) {
                content_w = std::max(0.0f, content_w - h_pb);
                // The edges are added here and taken out again in the
                // `box-sizing` step, so that the ratio is taken of the content
                // the declaration left — a content-box declaration gets the
                // ratio's height and nothing else.
                h = content_w * intrinsic_h / intrinsic_w + v_pb;
                height_is_content = false;
            } else {
                h = content_w * intrinsic_h / intrinsic_w;
                height_is_content = true;
            }
        } else if (height_from_style) {
            // `box-sizing: border-box` makes the declared height the **border
            // box**, and the ratio is asked of the **content** height: a 40 by
            // 20 picture with `height: 50%` of 200 and 3px padding and 2px
            // border is 100 border-box, 90 content, and 180 by 90 content —
            // 190 by 100 for the box. Reading the border-box number here made
            // it 200 by 90, and Chromium 158 says 190 by 100.
            float content_h = (declared_h >= 0.0f) ? declared_h : h;
            if (s.box_sizing == BoxSizing::BorderBox && declared_h >= 0.0f) {
                content_h = std::max(0.0f, content_h - v_pb);
            }
            w = content_h * intrinsic_w / intrinsic_h;
        } else {
            // Neither declared: a `min-width`/`max-width` length is what asks
            // for the ratio, and it is applied to the width below, so the
            // height follows from wherever the constraints leave the width.
            // `min-width: 100px` on a 40 by 20 picture is 100 by 50.
            const float floored =
                (s.min_width >= 0.0f) ? std::max(w, s.min_width) : w;
            {
                const float capped = (s.max_width >= 0.0f)
                                         ? std::min(floored, s.max_width) : floored;
                h = capped * intrinsic_h / intrinsic_w;
                height_is_content = true;
            }
        }
    }

    // Nothing declared and no constraint asking for the ratio: the picture's
    // own width stands and the effective ratio gives the height from it —
    // `aspect-ratio: 3/1` alone on a 96-wide square is 96 by 32 (CSS Sizing
    // 4 §5, row 155). With no written ratio the effective one *is* the
    // picture's, so this reproduces the intrinsic answer for a plain image.
    if (!ratio_applies && eff_has_ratio && !width_from_style && !height_from_style &&
        intrinsic_ratio) {
        w = static_cast<float>(image->width);
        h = w * eff_den / eff_num;
        height_is_content = true;
    }

    // The constraints are content widths, or border-box widths when
    // `box-sizing: border-box` says so, as the width itself is (§10.4). The
    // maximum is applied first and the minimum last, because when the minimum
    // is the larger of the two, **the minimum wins** — applying them the other
    // way round let a `max-width` below the `min-width` shrink the box under
    // the floor the page asked for.
    if (max_width_c >= 0.0f) {
        // A **length** under `border-box` is an outer number and its edges come
        // off here (Chromium 158: `min-width: 100px` with 5px of padding and a
        // border each side is a 100px outer box). A **share** has already been
        // resolved against the content width by `resolve_percentages`, so it
        // is a content number and taking edges off it subtracted them twice —
        // `max-width: 100%` on a floated picture came out 180 wide where
        // Chromium makes it 190.
        const bool max_is_share = s.max_width_percent >= 0.0f;
        const float max_w = (s.box_sizing == BoxSizing::BorderBox && !max_is_share)
                                ? std::max(0.0f, max_width_c - h_pb)
                                : max_width_c;
        const float before_max = w;
        w = std::min(w, max_w);
        // A ceiling that moves the width takes the height with it, the same
        // way the floor below does: `width: 300px; max-width: 100%` on a 40 by
        // 20 picture in a 200px block is 200 wide and **100** high in Chromium
        // 158, not the 150 the ratio of the declared 300 gives. A ratio answer
        // is the height of the used width, and the used width is this one.
        if (ratio_applies && w != before_max && eff_has_ratio) {
            // The ratio is of the **content** width. A `border-box`
            // declaration's height carries its edges too, and the `box-sizing`
            // step below takes them out again — which is what the ratio branch
            // above did when it set `height_is_content`.
            const float ratio_w = height_is_content ? w : std::max(0.0f, w - h_pb);
            h = ratio_w * eff_den / eff_num;
            if (!height_is_content) h += v_pb;
        }
    }
    if (min_width >= 0.0f) {
        // A length is an outer number under `border-box`; a share is not (see
        // the maximum above).
        const bool min_is_share = s.min_width_percent >= 0.0f;
        const float min_w = (s.box_sizing == BoxSizing::BorderBox && !min_is_share)
                                ? std::max(0.0f, min_width - h_pb)
                                : min_width;
        const float before_min = w;
        w = std::max(w, min_w);
        // A floor that moves the width takes the height with it: §10.4 gives
        // the height from the ratio of the **used** width, not the declared
        // one. `width: 10px; min-width: 50%` on a 40 by 20 picture in a 30px
        // float is 15 wide and 7.5 high in Chromium 158; taking the ratio
        // before the floor gave 15 by 5, and `min-width: 50px;
        // max-width: 20px` on a plain picture is 50 by 25, not 50 by 20.
        if (ratio_applies && height_is_content && w != before_min && eff_has_ratio) {
            h = w * eff_den / eff_num;
        }
    }
    if (s.max_height >= 0.0f) {
        const float max_h = (s.box_sizing == BoxSizing::BorderBox)
                                ? std::max(0.0f, s.max_height - v_pb)
                                : s.max_height;
        h = std::min(h, max_h);
    }
    if (s.min_height >= 0.0f) {
        const float min_h = (s.box_sizing == BoxSizing::BorderBox)
                                ? std::max(0.0f, s.min_height - v_pb)
                                : s.min_height;
        h = std::max(h, min_h);
    }

    if (s.box_sizing == BoxSizing::BorderBox) {
        // A picture with no declared size keeps its intrinsic size as the
        // **content** size whatever `box-sizing` says: Chromium 158 makes a 40
        // by 20 picture with 5px of padding and a 2px border each side 54 by
        // 34, not the 26 by 6 that taking the edges off the intrinsic size
        // gives. `box-sizing` has a declaration to reinterpret and there is
        // none here.
        if (width_from_style) w = std::max(0.0f, w - h_pb);
        // A height still carrying its edges is a border-box number; the ratio
        // block above has already answered a content height where that is
        // what the declaration meant. A picture with nothing declared keeps
        // its intrinsic height as content too, so the subtraction needs a
        // declaration behind it.
        if (!height_is_content && (height_from_style || width_from_style)) h = std::max(0.0f, h - v_pb);
    }
    dimensions.content.width = w;
    dimensions.content.height = h;
}

void LayoutBox::dump(std::ostream& os, int indent) const {
    std::string spaces(indent * 2, ' ');
    if (stack_is_exhausted()) {
        os << spaces << "... (nested too deeply to print)\n";
        return;
    }
    os << spaces;

    switch (box_type) {
        case BoxType::FlexNode: os << "FlexBox"; break;
        case BoxType::GridNode: os << "GridBox"; break;
        case BoxType::BlockNode: os << "BlockBox"; break;
        case BoxType::InlineNode: os << "InlineBox"; break;
        case BoxType::ImageNode: os << "ImageBox"; break;
        case BoxType::AnonymousBlock: os << "AnonymousBlock"; break;
        case BoxType::TextNode: os << "TextBox"; break;
        case BoxType::TableNode: os << "TableBox"; break;
        case BoxType::TableRowNode: os << "TableRowBox"; break;
        case BoxType::TableCellNode: os << "TableCellBox"; break;
    }

    // This is a human-readable dump: page data is filtered only as it is
    // written, never in the DOM or layout tree. Redirected dumps use the
    // same policy as terminal output, and a person reads it a line at a time,
    // so a tab or a newline the page put in an id or a text run is written as
    // the two characters `\t`/`\n` (Phase 1370's rule, 23 December 2026).
    if (node && node->is_element() && !node->as_element()->id().empty()) {
        os << " #" << terminal_safe_line(node->as_element()->id());
    }

    os << " [x=" << dimensions.content.x
       << " y=" << dimensions.content.y
       << " w=" << dimensions.content.width
       << " h=" << dimensions.content.height << "]";

    if (!line_boxes.empty()) {
        os << " IFC lines=" << line_boxes.size()
           << " first_line=(" << line_boxes.front().rect.x << "," << line_boxes.front().rect.y
           << " w=" << line_boxes.front().rect.width
           << " intrude=" << line_boxes.front().left_intrusion << ")";
    } else if (!lines.empty()) {
        os << " lines=" << lines.size() << " text=\"" << terminal_safe_line(lines[0]) << (lines.size() > 1 ? "...\"" : "\"");
    } else if (!text.empty()) {
        os << " text=\"" << terminal_safe_line(text) << "\"";
    }

    os << "\n";
    for (const auto& ch : children) {
        ch->dump(os, indent + 1);
    }
}

} // namespace litebird
