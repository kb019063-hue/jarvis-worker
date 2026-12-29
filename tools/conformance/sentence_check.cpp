// Runs UAX #29's sentence-boundary rules against the conformance suite the
// Unicode Consortium publishes, and prints the score.
//
//   build/sentence_check tests/sentence/SentenceBreakTest.txt
//
// SentenceBreakTest.txt states each case as code points with a `÷` where a
// sentence starts and a `×` where none does, so it needs no reference
// implementation to compare against: the expectations are Unicode's own, and
// the comments on each line name the rule that decided each boundary.
//
// Options:
//   --show N    print the first N failures with their inputs and expectations
//   --quiet     print only the score line
//   --filter X  run only the cases whose line contains X (for one case)

#include "litebird/render/SentenceBounds.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::string to_utf8(std::u16string_view s) {
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        uint32_t cp = static_cast<unsigned char>(s[i]);
        if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < s.size()) {
            const uint32_t low = static_cast<unsigned char>(s[i + 1]);
            if (low >= 0xDC00 && low <= 0xDFFF) {
                cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                ++i;
            }
        }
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
    return out;
}

struct Case {
    std::u16string text;
    std::vector<std::size_t> boundaries;  // UTF-16 offsets the file asks for
    std::string line;
};

// `÷ 0061 × 0308 ÷ 0062 ÷` — the marks come first, so each token after one
// says whether the code point that follows is a new sentence.
bool parse_case(const std::string& raw, Case& out) {
    // Every mark describes the code point that follows it, so the file states
    // one boundary per position: `÷ 0061 × 0308 ÷` is a break before `a`, none
    // before the combining mark, and one at the end.
    const std::string body = raw.substr(0, raw.find('#'));
    std::istringstream tokens(body);
    std::string token;
    std::vector<uint32_t> points;
    std::vector<bool> breaks;
    while (tokens >> token) {
        if (token == "\xC3\xB7" || token == "\xC3\x97") {   // ÷ or ×
            if (breaks.size() != points.size()) return false;  // two marks, no code point between
            breaks.push_back(token == "\xC3\xB7");
        } else {
            unsigned value = 0;
            if (std::sscanf(token.c_str(), "%x", &value) != 1) return false;
            if (breaks.size() != points.size() + 1) return false;  // a code point with no mark before it
            points.push_back(value);
        }
    }
    if (!points.empty() && breaks.size() != points.size() + 1) return false;
    if (!breaks.empty() && !breaks.front()) return false;

    out.boundaries.clear();
    out.text.clear();
    std::vector<std::size_t> offset_of;
    for (uint32_t cp : points) {
        offset_of.push_back(out.text.size());
        if (cp < 0x10000) {
            out.text.push_back(static_cast<char16_t>(cp));
        } else {
            const uint32_t rest = cp - 0x10000;
            out.text.push_back(static_cast<char16_t>(0xD800 + (rest >> 10)));
            out.text.push_back(static_cast<char16_t>(0xDC00 + (rest & 0x3FF)));
        }
    }
    offset_of.push_back(out.text.size());
    for (std::size_t i = 0; i < breaks.size(); ++i) {
        if (breaks[i]) out.boundaries.push_back(offset_of[i]);
    }
    out.line = raw;
    return true;
}

} // namespace

int main(int argc, char** argv) {
    std::string path;
    int show = 10;
    bool quiet = false;
    std::string filter;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--show" && i + 1 < argc) show = std::atoi(argv[++i]);
        else if (arg == "--quiet") quiet = true;
        else if (arg == "--filter" && i + 1 < argc) filter = argv[++i];
        else if (arg.rfind("--", 0) == 0) { std::fprintf(stderr, "unknown option %s\n", arg.c_str()); return 2; }
        else path = arg;
    }
    if (path.empty()) {
        std::fprintf(stderr, "usage: sentence_check tests/sentence/SentenceBreakTest.txt [--show N] [--quiet] [--filter X]\n");
        return 2;
    }
    if (quiet) show = 0;
    std::ifstream input(path);
    if (!input) {
        std::fprintf(stderr, "cannot read %s\n", path.c_str());
        return 2;
    }
    std::size_t cases = 0, passed = 0, failed = 0, boundaries = 0;
    std::string raw;
    while (std::getline(input, raw)) {
        if (raw.empty() || raw[0] == '#' || raw.find('\xC3') == std::string::npos) continue;
        if (!filter.empty() && raw.find(filter) == std::string::npos) continue;
        Case c;
        if (!parse_case(raw, c)) {
            std::fprintf(stderr, "cannot parse: %s\n", raw.c_str());
            return 2;
        }
        ++cases;
        boundaries += c.boundaries.size();
        std::vector<std::size_t> got;
        litebird::sentence_bounds(c.text, got);
        if (got == c.boundaries) {
            ++passed;
            continue;
        }
        ++failed;
        if (static_cast<int>(failed) <= show) {
            std::string shown;
            for (char ch : raw.substr(0, raw.find('#'))) {
                const unsigned char u = static_cast<unsigned char>(ch);
                if (u < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04X", u);
                    shown += buf;
                } else {
                    shown.push_back(ch);
                }
            }
            std::cout << "FAIL " << shown << "\n";
            std::cout << "  want";
            for (std::size_t b : c.boundaries) std::cout << " " << b;
            std::cout << "\n  got ";
            for (std::size_t b : got) std::cout << " " << b;
            std::cout << "\n  text " << to_utf8(c.text) << "\n";
        }
    }
    std::cout << "Sentence boundaries: " << passed << "/" << cases << " cases"
              << (failed ? " -- " : " (") << boundaries << " boundaries"
              << (failed ? "" : ")") << ", " << (failed ? std::to_string(failed) + " FAIL" : "PASS")
              << "\n";
    return failed == 0 ? 0 : 1;
}
