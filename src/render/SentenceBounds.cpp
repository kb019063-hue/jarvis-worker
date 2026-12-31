// UAX #29 sentence boundaries, for Intl.Segmenter's `granularity: "sentence"`.
#include "litebird/render/SentenceBounds.hpp"

#include "litebird/render/SentenceBreakTables.hpp"

#include <cstdint>
#include <vector>

namespace litebird {
namespace {

using sentence_break::kClasses;
using sentence_break::kClassCount;

constexpr std::size_t npos = static_cast<std::size_t>(-1);

SentenceClass class_of(uint32_t cp) {
    std::size_t lo = 0, hi = kClassCount;
    while (lo < hi) {
        const std::size_t mid = lo + (hi - lo) / 2;
        if (cp < kClasses[mid].lo) hi = mid;
        else if (cp > kClasses[mid].hi) lo = mid + 1;
        else return kClasses[mid].cls;
    }
    return SentenceClass::Other;
}

bool is_para_sep(SentenceClass c) {
    return c == SentenceClass::Sep || c == SentenceClass::CR || c == SentenceClass::LF;
}

bool is_sat_erm(SentenceClass c) {
    return c == SentenceClass::STerm || c == SentenceClass::ATerm;
}

// SB8's "¬(OLetter | Upper | Lower | ParaSep | SATerm)": a character that does
// not end the question of whether a lower-case letter comes next.
bool sb8_skippable(SentenceClass c) {
    return !(c == SentenceClass::OLetter || c == SentenceClass::Upper || c == SentenceClass::Lower ||
             is_para_sep(c) || is_sat_erm(c));
}

// The prefix a boundary is judged against: `SATerm Close* Sp*` (SB8, SB8a, SB9,
// SB10, SB11 all ask about it). `term` is the terminator that opened the run,
// `Other` when the run is not open; `seen_space` says whether a `Sp` has been
// seen, after which SB9's `Close` no longer extends the run.
struct TermRun {
    SentenceClass term = SentenceClass::Other;
    bool seen_space = false;
};

void advance(TermRun& run, SentenceClass c) {
    if (is_sat_erm(c)) {
        run.term = c;
        run.seen_space = false;
        return;
    }
    if (run.term == SentenceClass::Other) return;
    if (c == SentenceClass::Close && !run.seen_space) return;  // SB9's Close*
    if (c == SentenceClass::Sp) {
        run.seen_space = true;                                 // SB9's, then SB10's Sp*
        return;
    }
    run.term = SentenceClass::Other;
}

} // namespace

void sentence_bounds(const std::u16string& s, std::vector<std::size_t>& out) {
    out.clear();
    out.push_back(0);
    if (s.empty()) return;

    std::vector<uint32_t> cp;
    std::vector<SentenceClass> cls;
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

    // SB5 makes `Extend` and `Format` invisible: a boundary before one is no
    // break, and every rule after that reads the last character that is
    // neither (as WB4 does for words). `base[i]` is that character, or npos.
    const std::size_t n = cp.size();
    auto ignorable = [&](std::size_t i) {
        return cls[i] == SentenceClass::Extend || cls[i] == SentenceClass::Format;
    };
    std::vector<std::size_t> base(n, npos);
    for (std::size_t i = 0; i < n; ++i) {
        if (ignorable(i)) base[i] = i == 0 ? npos : base[i - 1];
        else base[i] = i;
    }

    TermRun run;
    for (std::size_t i = 0; i < n; ++i) {
        if (!ignorable(i)) advance(run, cls[i]);
        if (i + 1 >= n) break;
        const SentenceClass a = cls[i];
        const SentenceClass b = cls[i + 1];
        bool brk;
        if (a == SentenceClass::CR && b == SentenceClass::LF) {
            brk = false;                                                     // SB3
        } else if (is_para_sep(a)) {
            brk = true;                                                      // SB4
        } else if (ignorable(i + 1)) {
            brk = false;                                                     // SB5
        } else {
            const std::size_t p = base[i];
            const SentenceClass prev = p == npos ? SentenceClass::Other : cls[p];
            const std::size_t pp = (p == npos || p == 0) ? npos : base[p - 1];
            if (prev == SentenceClass::ATerm && b == SentenceClass::Numeric) {
                brk = false;                                                 // SB6
            } else if (prev == SentenceClass::ATerm && b == SentenceClass::Upper && pp != npos &&
                       (cls[pp] == SentenceClass::Upper || cls[pp] == SentenceClass::Lower)) {
                brk = false;                                                 // SB7
            } else if (run.term != SentenceClass::Other) {
                // The boundary sits just after `SATerm Close* Sp*`, which is
                // where SB8, SB8a, SB9, SB10 and SB11 all speak.
                bool lower_ahead = false;
                if (run.term == SentenceClass::ATerm) {
                    // SB8: `ATerm Close* Sp* × (¬(OLetter|Upper|Lower|ParaSep|SATerm))* Lower`.
                    std::size_t j = i + 1;
                    while (j < n && (ignorable(j) || sb8_skippable(cls[j]))) ++j;
                    lower_ahead = j < n && cls[j] == SentenceClass::Lower;
                }
                if (lower_ahead) {
                    brk = false;                                             // SB8
                } else if (b == SentenceClass::SContinue || b == SentenceClass::ATerm ||
                           b == SentenceClass::STerm) {
                    brk = false;                                             // SB8a
                } else if (!run.seen_space &&
                           (b == SentenceClass::Close || b == SentenceClass::Sp || is_para_sep(b))) {
                    brk = false;                                             // SB9
                } else if (b == SentenceClass::Sp || is_para_sep(b)) {
                    brk = false;                                             // SB10
                } else {
                    brk = true;                                              // SB11
                }
            } else {
                brk = false;                                                 // SB998
            }
        }
        if (brk) out.push_back(offset[i + 1]);
    }
    out.push_back(s.size());
}

} // namespace litebird
