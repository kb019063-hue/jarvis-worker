// UAX #29 word boundaries, for Intl.Segmenter's `granularity: "word"`.
#include "litebird/render/WordBounds.hpp"

#include "litebird/render/WordBreakTables.hpp"
#include "litebird/js/RegExpUnicodeTables.hpp"

#include <cstdint>
#include <vector>

namespace litebird {
namespace {

using word_break::kClasses;
using word_break::kClassCount;
using word_break::kExtendedPictographic;
using word_break::kExtendedPictographicCount;

WordClass class_of(uint32_t cp) {
    std::size_t lo = 0, hi = kClassCount;
    while (lo < hi) {
        const std::size_t mid = lo + (hi - lo) / 2;
        if (cp < kClasses[mid].lo) hi = mid;
        else if (cp > kClasses[mid].hi) lo = mid + 1;
        else return kClasses[mid].cls;
    }
    return WordClass::Other;
}

bool is_extended_pictographic(uint32_t cp) {
    std::size_t lo = 0, hi = kExtendedPictographicCount;
    while (lo < hi) {
        const std::size_t mid = lo + (hi - lo) / 2;
        if (cp < kExtendedPictographic[mid].lo) hi = mid;
        else if (cp > kExtendedPictographic[mid].hi) lo = mid + 1;
        else return true;
    }
    return false;
}

bool ah_letter(WordClass c) {
    return c == WordClass::ALetter || c == WordClass::HebrewLetter;
}

bool mid_letter_q(WordClass c) {
    return c == WordClass::MidLetter || c == WordClass::MidNumLet || c == WordClass::SingleQuote;
}

bool mid_num_q(WordClass c) {
    return c == WordClass::MidNum || c == WordClass::MidNumLet || c == WordClass::SingleQuote;
}

bool ignored(WordClass c) {
    return c == WordClass::Ignore || c == WordClass::ZWJ;
}

} // namespace

void word_bounds(const std::u16string& s, std::vector<std::size_t>& out) {
    out.clear();
    out.push_back(0);
    if (s.empty()) return;

    // One entry per code point: its class, its Extended_Pictographic bit and
    // the UTF-16 offset it starts at.
    std::vector<uint32_t> cp;
    std::vector<WordClass> cls;
    std::vector<std::size_t> offset;
    for (std::size_t i = 0; i < s.size();) {
        const char16_t c = s[i];
        uint32_t point = c;
        std::size_t width = 1;
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < s.size() && s[i + 1] >= 0xDC00 && s[i + 1] <= 0xDFFF) {
            point = 0x10000u + ((static_cast<uint32_t>(c) - 0xD800u) << 10) + (s[i + 1] - 0xDC00);
            width = 2;
        }
        cp.push_back(point);
        offset.push_back(i);
        cls.push_back(class_of(point));
        i += width;
    }
    offset.push_back(s.size());

    const std::size_t n = cp.size();
    for (std::size_t i = 0; i + 1 < n; ++i) {
        const WordClass a = cls[i];
        const WordClass b = cls[i + 1];
        bool brk = true;
        if (a == WordClass::CR && b == WordClass::LF) {
            brk = false;                                                     // WB3
        } else if (a == WordClass::CR || a == WordClass::LF || a == WordClass::Newline) {
            brk = true;                                                      // WB3a
        } else if (b == WordClass::CR || b == WordClass::LF || b == WordClass::Newline) {
            brk = true;                                                      // WB3b
        } else if (a == WordClass::ZWJ && is_extended_pictographic(cp[i + 1])) {
            brk = false;                                                     // WB3c
        } else if (a == WordClass::WSegSpace && b == WordClass::WSegSpace) {
            brk = false;                                                     // WB3d
        } else if (ignored(b)) {
            brk = false;                                                     // WB4
        } else {
            // WB4 reads `X (Extend|Format|ZWJ)*` as `X`, so the rules below ask
            // about the last character that is not one of the three.
            std::size_t previous = i;
            while (previous + 1 > 0 && ignored(cls[previous])) {
                if (previous == 0) {
                    previous = n; // nothing before the ignores
                    break;
                }
                --previous;
            }
            const bool has_previous = previous != n;
            const WordClass p = has_previous ? cls[previous] : WordClass::Other;
            std::size_t earlier = previous;
            bool has_earlier = false;
            if (has_previous) {
                while (earlier > 0) {
                    --earlier;
                    if (!ignored(cls[earlier])) {
                        has_earlier = true;
                        break;
                    }
                }
            }
            const WordClass pp = has_earlier ? cls[earlier] : WordClass::Other;
            bool has_next = false;
            WordClass next = WordClass::Other;
            for (std::size_t j = i + 2; j < n; ++j) {
                if (!ignored(cls[j])) {
                    has_next = true;
                    next = cls[j];
                    break;
                }
            }
            if (ah_letter(p) && ah_letter(b)) {
                brk = false;                                                 // WB5
            } else if (ah_letter(p) && mid_letter_q(b) && has_next && ah_letter(next)) {
                brk = false;                                                 // WB6
            } else if (has_earlier && ah_letter(pp) && mid_letter_q(p) && ah_letter(b)) {
                brk = false;                                                 // WB7
            } else if (p == WordClass::HebrewLetter && b == WordClass::SingleQuote) {
                brk = false;                                                 // WB7a
            } else if (p == WordClass::HebrewLetter && b == WordClass::DoubleQuote && has_next &&
                       next == WordClass::HebrewLetter) {
                brk = false;                                                 // WB7b
            } else if (has_earlier && pp == WordClass::HebrewLetter && p == WordClass::DoubleQuote &&
                       b == WordClass::HebrewLetter) {
                brk = false;                                                 // WB7c
            } else if (p == WordClass::Numeric && b == WordClass::Numeric) {
                brk = false;                                                 // WB8
            } else if (ah_letter(p) && b == WordClass::Numeric) {
                brk = false;                                                 // WB9
            } else if (p == WordClass::Numeric && ah_letter(b)) {
                brk = false;                                                 // WB10
            } else if (has_earlier && pp == WordClass::Numeric && mid_num_q(p) &&
                       b == WordClass::Numeric) {
                brk = false;                                                 // WB11
            } else if (p == WordClass::Numeric && mid_num_q(b) && has_next &&
                       next == WordClass::Numeric) {
                brk = false;                                                 // WB12
            } else if (p == WordClass::Katakana && b == WordClass::Katakana) {
                brk = false;                                                 // WB13
            } else if ((ah_letter(p) || p == WordClass::Numeric || p == WordClass::Katakana ||
                        p == WordClass::ExtendNumLet) &&
                       b == WordClass::ExtendNumLet) {
                brk = false;                                                 // WB13a
            } else if (p == WordClass::ExtendNumLet &&
                       (ah_letter(b) || b == WordClass::Numeric || b == WordClass::Katakana)) {
                brk = false;                                                 // WB13b
            } else if (p == WordClass::RegionalIndicator && b == WordClass::RegionalIndicator) {
                // WB15/WB16: regional indicators pair, and an odd count before
                // this one is what joins it.
                std::size_t run = 0;
                for (std::size_t j = 0; j <= previous; ++j) {
                    if (cls[j] == WordClass::RegionalIndicator) ++run;
                    else run = 0;
                }
                brk = run % 2 == 0;                                          // WB15/WB16
            }
        }
        if (brk) out.push_back(offset[i + 1]);
    }
    out.push_back(s.size());
}

} // namespace litebird
