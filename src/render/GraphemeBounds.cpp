// UAX #29 grapheme cluster boundaries, shared by the caret walk in the DOM
// bindings and by Intl.Segmenter.
#include "litebird/render/GraphemeBounds.hpp"

#include "litebird/render/IndicConjunctTables.hpp"
#include "litebird/render/TerminalGraphemeTables.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace litebird {

// UAX #29 grapheme cluster boundaries over one text node's UTF-16 units,
// on the terminal renderer's tables (they were generated against ICU via
// Intl.Segmenter, so they carry Extend, emoji modifiers, ZWJ sequences and
// regional-indicator pairing).
namespace {

// Hangul classes for GB6-GB8: 1 L, 2 V, 3 T, 4 LV, 5 LVT (0: not Hangul).
// LV and LVT syllables are algorithmic, so they are not in the jamo table.
int hangul_class(uint32_t cp) {
    if (cp >= 0xAC00 && cp <= 0xD7A3) return (cp - 0xAC00) % 28 == 0 ? 4 : 5;
    return terminal_hangul_class(cp);
}

} // namespace

void grapheme_bounds(const std::u16string& s, std::vector<std::size_t>& out) {
    out.clear();
    out.push_back(0);
    if (s.empty()) return;
    auto cp_at = [&](std::size_t i) -> uint32_t {
        const char16_t c = s[i];
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < s.size() && s[i + 1] >= 0xDC00 && s[i + 1] <= 0xDFFF) {
            return 0x10000u + (static_cast<uint32_t>(c - 0xD800) << 10) + (s[i + 1] - 0xDC00);
        }
        return c;
    };
    std::size_t i = 0;
    while (i < s.size()) {
        uint32_t cp = cp_at(i);
        std::size_t j = i + (cp > 0xFFFF ? 2 : 1);
        // State the extension rules need for the cluster being built.
        bool cluster_pict_zwj = false;   // cluster ends ...ExtPict Extend* ZWJ
        bool cluster_single_ri = false;  // cluster is exactly one regional indicator
        bool cluster_has_pict = false;   // cluster contains an Extended_Pictographic
        bool cluster_only_extends_since_pict = true;
        // GB9c: 0 none, 1 Consonant seen, 2 Consonant then a Linker (only
        // Extend and Linker since the consonant).
        int incb_state = terminal_incb_class(cp) == 1 ? 1 : 0;
        if (terminal_zwj_follows(cp)) {
            cluster_has_pict = true;
            cluster_single_ri = false;
        } else if (terminal_is_regional_indicator(cp)) {
            cluster_single_ri = true;
        }
        for (;;) {
            if (j >= s.size()) break;
            const uint32_t next = cp_at(j);
            const std::size_t m = next > 0xFFFF ? 2 : 1;
            bool brk = true;
            const bool cp_ctrl = terminal_gcb_control(cp) || cp == 0x000D || cp == 0x000A;
            const bool next_ctrl = terminal_gcb_control(next) || next == 0x000D || next == 0x000A;
            if (cp == 0x000D && next == 0x000A) {
                brk = false;                                     // GB3
            } else if (cp_ctrl || next_ctrl) {
                brk = true;                                      // GB4/GB5
            } else if (terminal_gcb_extend(next)) {
                brk = false;                                     // GB9 (ZWJ included)
            } else if (terminal_gcb_prepend(cp)) {
                brk = false;                                     // GB9b
            } else {
                const int c1 = hangul_class(cp);
                const int c2 = hangul_class(next);
                if (c1 == 1 && (c2 == 1 || c2 == 2 || c2 == 4 || c2 == 5)) brk = false; // GB6
                else if ((c1 == 2 || c1 == 4) && (c2 == 2 || c2 == 3)) brk = false;     // GB7
                else if ((c1 == 3 || c1 == 5) && c2 == 3) brk = false;                  // GB8
                else if (cluster_pict_zwj && terminal_zwj_follows(next)) brk = false;   // GB11
                else if (cluster_single_ri && terminal_is_regional_indicator(next)) brk = false; // GB12/GB13
                else if (incb_state == 2 && terminal_incb_class(next) == 1) brk = false; // GB9c
                else brk = true;                                                        // GB999
            }
            if (brk) break;
            const int next_incb = terminal_incb_class(next);
            if (next_incb == 1) incb_state = 1;
            else if (next_incb == 2) incb_state = incb_state ? 2 : 0;
            else if (next_incb != 3) incb_state = 0;
            if (terminal_zwj_follows(next)) {
                cluster_has_pict = true;
                cluster_only_extends_since_pict = true;
                cluster_single_ri = false;
            } else if (terminal_gcb_extend(next)) {
                cluster_single_ri = false;
                // Extend keeps the pict-zwj window open.
            } else {
                cluster_single_ri = terminal_is_regional_indicator(next) && !cluster_single_ri;
                cluster_has_pict = false;
                cluster_only_extends_since_pict = false;
            }
            cluster_pict_zwj = cluster_has_pict && cluster_only_extends_since_pict && (next == 0x200D || cp == 0x200D);
            if (next == 0x200D && cluster_has_pict) cluster_pict_zwj = true;
            cp = next;
            j += m;
        }
        if (j == i) j = i + (cp > 0xFFFF ? 2 : 1); // never stall
        out.push_back(j);
        i = j;
    }
}

} // namespace litebird
