// Date (ECMA-262 21.4).
//
// A date is one number: milliseconds since 1970-01-01T00:00:00Z, or NaN for an
// invalid date. Calendar arithmetic is done here with integer day counts; the
// C library is only asked for the local time-zone offset.

#include "litebird/js/BigInt.hpp"
#include "litebird/js/JsBuiltins.hpp"
#include "litebird/js/BuiltinsIntl.hpp"
#include "litebird/js/EventLoop.hpp"
#include "litebird/js/Heap.hpp"
#include "litebird/js/ZoneNameTables.hpp"
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <ctime>
#include <limits>
#include <unistd.h>

namespace litebird {

namespace {

using Args = const std::vector<JsValue>&;

const double kNaN = std::numeric_limits<double>::quiet_NaN();
const double kMsPerDay = 86400000.0;
const double kMaxTime = 8.64e15;

JsValue self() { return JsValue::current_this(); }

// ---- Calendar arithmetic ---------------------------------------------------

/// Days since the epoch for a proleptic Gregorian date (month is 1-12).
double days_from_civil(double year, int month, int day) {
    year -= month <= 2;
    const double era = std::floor(year / 400.0);
    const double yoe = year - era * 400.0;
    const double doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const double doe = yoe * 365 + std::floor(yoe / 4) - std::floor(yoe / 100) + doy;
    return era * 146097 + doe - 719468;
}

struct Civil {
    double year;
    int month;      // 0-11
    int day;        // 1-31
    int weekday;    // 0 = Sunday
    int hour, minute, second, ms;
};

Civil civil_from_time(double t) {
    Civil c{};
    double days = std::floor(t / kMsPerDay);
    double in_day = t - days * kMsPerDay;
    c.hour = static_cast<int>(in_day / 3600000.0);
    c.minute = static_cast<int>(std::fmod(in_day / 60000.0, 60.0));
    c.second = static_cast<int>(std::fmod(in_day / 1000.0, 60.0));
    c.ms = static_cast<int>(std::fmod(in_day, 1000.0));
    c.weekday = static_cast<int>(std::fmod(std::fmod(days + 4, 7.0) + 7.0, 7.0));

    double z = days + 719468;
    const double era = std::floor(z / 146097.0);
    const double doe = z - era * 146097;
    const double yoe = std::floor((doe - std::floor(doe / 1460) + std::floor(doe / 36524) - std::floor(doe / 146096)) / 365);
    const double doy = doe - (365 * yoe + std::floor(yoe / 4) - std::floor(yoe / 100));
    const double mp = std::floor((5 * doy + 2) / 153);
    c.day = static_cast<int>(doy - std::floor((153 * mp + 2) / 5) + 1);
    int month = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    c.year = yoe + era * 400 + (month <= 2 ? 1 : 0);
    c.month = month - 1;
    return c;
}

/// MakeDay + MakeTime + MakeDate: components may overflow their ranges and
/// are normalised (month 12 is January of the next year, and so on).
double make_time(double year, double month, double day, double hour, double minute, double second, double ms) {
    for (double v : {year, month, day, hour, minute, second, ms}) {
        if (!std::isfinite(v)) return kNaN;
    }
    year = std::trunc(year); month = std::trunc(month); day = std::trunc(day);
    hour = std::trunc(hour); minute = std::trunc(minute); second = std::trunc(second); ms = std::trunc(ms);
    // MakeDay floors the mathematical quotient before converting it back
    // to binary64. Floating division can round a negative non-integer up
    // to an integer first, so use exact integer division in the signed
    // 64-bit range. Larger months keep the division path, and it is exact
    // there too (Phase 1332): an integer-valued double that large is a
    // multiple of a spacing of 2048 or more, the quotient's spacing
    // swallows the fractional part, and the halfway case that could still
    // separate the two paths would need a month no such double holds.
    // Measured against integer arithmetic over cancelling cases to 2^119,
    // both signs and both doors, with no disagreement.
    double month_years;
    if (month >= -0x1p63 && month < 0x1p63) {
        const int64_t integral_month = static_cast<int64_t>(month);
        int64_t quotient = integral_month / 12;
        if (integral_month % 12 < 0) --quotient;
        month_years = static_cast<double>(quotient);
    } else {
        month_years = std::floor(month / 12.0);
    }
    double y = year + month_years;
    if (!std::isfinite(y)) return kNaN;
    // Year cutoff (Phase 1343): a balanced year past 400000 was refused
    // outright, but day and time components can cancel it back inside the
    // finite time range (year 500000 with a cancelling hour is exactly the
    // range maximum in the reference engine). Balanced years up to
    // 400000 keep the Phase 594/1332 behaviour unchanged, huge cancelling
    // months included. Past that, the measured reference window applies:
    // raw year within +/-1000000 and raw month within +/-10000000, which
    // bounds the balanced year to [-1833334, 1833333]; inside it every
    // intermediate day count is an exact integer in binary64. Outside it
    // the reference engine answers NaN for the same configurations.
    const bool reference_window = std::fabs(year) <= 1000000 && std::fabs(month) <= 10000000 &&
                                  y >= -1833334 && y <= 1833333;
    if (std::fabs(y) > 400000 && !reference_window) return kNaN;
    // The subtraction month - floor(month / 12) * 12 can overflow or
    // catastrophically cancel for huge finite inputs. fmod keeps the
    // remainder bounded before converting it to an integer.
    double remainder = std::fmod(month, 12.0);
    if (remainder < 0) remainder += 12.0;
    int m = static_cast<int>(remainder);
    double days = days_from_civil(y, m + 1, 1) + day - 1;
    return days * kMsPerDay + hour * 3600000.0 + minute * 60000.0 + second * 1000.0 + ms;
}

double time_clip(double t) {
    if (!std::isfinite(t) || std::fabs(t) > kMaxTime) return kNaN;
    return std::trunc(t) + 0.0;     // + 0.0 turns -0 into +0
}

// ---- Local time ------------------------------------------------------------

/// Offset of local time from UTC, in milliseconds, at the UTC instant `t`.
double local_offset_ms(double t) {
    if (!std::isfinite(t)) return 0.0;
    std::time_t seconds = static_cast<std::time_t>(std::floor(t / 1000.0));
    std::tm local{};
    if (!localtime_r(&seconds, &local)) return 0.0;
    return static_cast<double>(local.tm_gmtoff) * 1000.0;
}

/// The zone with this id in the generated table (kZones is sorted), or
/// null.
const zone_names::Zone* find_zone(const char* id) {
    std::uint32_t lo = 0;
    std::uint32_t hi = static_cast<std::uint32_t>(sizeof(zone_names::kZones) /
                                                  sizeof(zone_names::kZones[0]));
    while (lo < hi) {
        const std::uint32_t mid = lo + (hi - lo) / 2;
        const int cmp = std::strcmp(id, zone_names::kZones[mid].id);
        if (cmp == 0) return &zone_names::kZones[mid];
        if (cmp < 0) hi = mid;
        else lo = mid + 1;
    }
    return nullptr;
}

/// The zone id of the environment this process formats for: TZ when it names
/// a zone ZoneNameTables knows, else whatever /etc/localtime points at.
/// Resolved per TZ value (the test suites switch TZ between cases).
const char* current_zone_id() {
    static std::string seen_tz;
    static std::string zone_of_tz;
    static std::string zone_of_local;
    static bool local_done = false;
    const char* env = std::getenv("TZ");
    const std::string tz = env == nullptr ? std::string() : std::string(env);
    if (!tz.empty()) {
        if (tz != seen_tz) {
            seen_tz = tz;
            std::string cand = tz;
            if (cand[0] == ':') cand.erase(0, 1);
            const std::string prefix = "/usr/share/zoneinfo/";
            if (cand.compare(0, prefix.size(), prefix) == 0) cand.erase(0, prefix.size());
            zone_of_tz = cand.empty() || find_zone(cand.c_str()) == nullptr ? std::string() : cand;
        }
        return zone_of_tz.c_str();
    }
    if (!local_done) {
        local_done = true;
        char buf[4096];
        const ssize_t n = readlink("/etc/localtime", buf, sizeof(buf) - 1);
        if (n > 0) {
            std::string cand(buf, static_cast<size_t>(n));
            const std::string prefix = "/usr/share/zoneinfo/";
            if (cand.compare(0, prefix.size(), prefix) == 0) cand.erase(0, prefix.size());
            if (!cand.empty() && find_zone(cand.c_str()) != nullptr) zone_of_local = cand;
        }
    }
    return zone_of_local.c_str();
}

/// The long name Chromium's `Date.prototype.toString` prints in the
/// parentheses, from the generated table; the C library's abbreviation is
/// the fallback for a zone outside the table (a POSIX TZ string, a zone
/// added after the table was generated).
std::string local_zone_name(double t) {
    if (std::isfinite(t)) {
        const char* id = current_zone_id();
        if (*id != '\0') {
            const zone_names::Zone* zone = find_zone(id);
            if (zone != nullptr && zone->count > 0) {
                const Civil c = civil_from_time(t);
                const int year = static_cast<int>(c.year);
                const double doy = days_from_civil(year, c.month + 1, 1) - days_from_civil(year, 1, 1);
                // year * 1e8 + seconds-into-year: a stride wider than any
                // year's 31622400 seconds keeps the keys ordered.
                const std::int64_t key = static_cast<std::int64_t>(year) * 100000000 +
                                         static_cast<std::int64_t>(doy + c.day - 1) * 86400 +
                                         static_cast<std::int64_t>(c.hour) * 3600 +
                                         static_cast<std::int64_t>(c.minute) * 60 + c.second;
                // Last segment that has begun by `key`; before 1800 the
                // first segment's name stands, past 2067 the last's.
                std::uint32_t lo = 0;
                std::uint32_t hi = zone->count;
                while (lo < hi) {
                    const std::uint32_t mid = lo + (hi - lo) / 2;
                    const zone_names::Seg& seg = zone->segs[mid];
                    const std::int64_t at = static_cast<std::int64_t>(seg.year) * 100000000 + seg.sec;
                    if (at <= key) lo = mid + 1;
                    else hi = mid;
                }
                const std::uint32_t hit = lo == 0 ? 0 : lo - 1;
                return zone_names::kNames[zone->segs[hit].name];
            }
        }
    }
    std::time_t seconds = static_cast<std::time_t>(std::floor(t / 1000.0));
    std::tm local{};
    if (!localtime_r(&seconds, &local) || !local.tm_zone) return "Coordinated Universal Time";
    const std::string zone = local.tm_zone;
    if (zone == "UTC") return "Coordinated Universal Time";
    if (zone == "GMT") return "Greenwich Mean Time";
    return zone;
}

double to_local(double t) { return t + local_offset_ms(t); }

/// Every offset (in milliseconds) the zone may be using for a wall clock near
/// `local`. An instant whose local reading is `local` is `local - offset`, so
/// each such offset is a fixed point of `o -> local_offset_ms(local - o)`;
/// sampling a day either side of the wall clock and iterating to the fixed
/// point finds both sides of a transition that repeats or skips it.
int local_offsets(double local, double out[8]) {
    int n = 0;
    auto add = [&](double offset) {
        if (!std::isfinite(offset)) return;
        for (int i = 0; i < n; ++i) {
            if (out[i] == offset) return;
        }
        if (n < 8) out[n++] = offset;
    };
    for (int day = -1; day <= 1; ++day) {
        double offset = local_offset_ms(local + day * kMsPerDay);
        for (int round = 0; round < 3; ++round) {
            add(offset);
            const double next = local_offset_ms(local - offset);
            if (next == offset) break;
            offset = next;
        }
        add(local_offset_ms(local - offset));
    }
    return n;
}

/// The offset to use for the wall clock `local`: `local_offset_ms` when that
/// reading is one the zone really shows, which is every ordinary instant.
double local_offset_for_wall_clock(double local) {
    const double naive = local_offset_ms(local);
    // Almost every wall clock is one the zone shows, with the same offset the
    // whole day around it: the reading `local - naive` agrees, and so do the
    // readings a day either side, which no single transition can leave alone.
    if (local_offset_ms(local - naive) == naive &&
        local_offset_ms(local - kMsPerDay) == naive &&
        local_offset_ms(local + kMsPerDay) == naive) {
        return naive;
    }
    bool before_gap = false;
    double gap_offset = 0.0;
    bool overlap = false;
    double earliest = 0.0;
    double offsets[8];
    const int count = local_offsets(local, offsets);
    for (int i = 0; i < count; ++i) {
        const double offset = offsets[i];
        const double instant = local - offset;
        const double actual = local_offset_ms(instant);
        if (actual == offset) {
            if (!overlap || instant < earliest) earliest = instant;
            overlap = true;
        } else if (actual > offset && (!before_gap || offset < gap_offset)) {
            // This offset's own instant reads later than the wall clock asks
            // for, so it governed the clock before a transition that skipped it.
            before_gap = true;
            gap_offset = offset;
        }
    }
    if (overlap) return local - earliest;
    if (before_gap) return gap_offset;
    return naive;
}

/// The inverse of `to_local` — ECMA-262 §21.4.1.9's UTC (t): the instant whose
/// local reading is `local`. A wall clock skipped by a forward transition has
/// no instant, and the specification answers with the offset in effect before
/// the transition; a wall clock repeated by a backward transition has two, and
/// it answers with the earlier one. The answer is not TimeClipped: §21.4.1.9
/// takes any Number and the transitions near the range's edge stay inside it.
double from_local(double local) {
    if (!std::isfinite(local)) return kNaN;
    return local - local_offset_for_wall_clock(local);
}

double now_ms() {
    return js_current_time_ms();
}

} // namespace

double js_current_time_ms() {
    using namespace std::chrono;
    // Wall-clock time, moved forward by however far the event loop has skipped
    // ahead: a script that sets a 100 ms timer and then reads the clock must
    // see 100 ms gone, whether or not the host really waited.
    const auto wall = duration_cast<milliseconds>(system_clock::now().time_since_epoch());
    return static_cast<double>((wall + EventLoop::default_loop().clock_skew()).count());
}

namespace {

// ---- Parsing ---------------------------------------------------------------

const char* kMonthNames[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
const char* kDayNames[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

bool read_digits(const std::string& s, size_t& i, int count, int& out) {
    if (i + static_cast<size_t>(count) > s.size()) return false;
    int value = 0;
    for (int k = 0; k < count; ++k) {
        char c = s[i + static_cast<size_t>(k)];
        if (c < '0' || c > '9') return false;
        value = value * 10 + (c - '0');
    }
    i += static_cast<size_t>(count);
    out = value;
    return true;
}

/// ISO 8601 as profiled by ECMA-262: YYYY[-MM[-DD]][THH:mm[:ss[.sss]]][Z|±HH:mm].
bool parse_iso(const std::string& s, double& out) {
    size_t i = 0;
    int sign = 1;
    int year = 0;
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) {
        sign = s[i] == '-' ? -1 : 1;
        ++i;
        if (!read_digits(s, i, 6, year)) return false;
    } else if (!read_digits(s, i, 4, year)) {
        return false;
    }
    year *= sign;
    int month = 1, day = 1, hour = 0, minute = 0, second = 0, ms = 0;
    bool has_time = false;
    bool has_offset = false;
    bool invalid_offset = false;
    bool nonzero_fraction = false;
    double offset_minutes = 0;

    if (i < s.size() && s[i] == '-') {
        ++i;
        if (!read_digits(s, i, 2, month)) return false;
        if (i < s.size() && s[i] == '-') {
            ++i;
            if (!read_digits(s, i, 2, day)) return false;
        }
    }
    if (i < s.size() && (s[i] == 'T' || s[i] == 't' || s[i] == ' ')) {
        ++i;
        has_time = true;
        if (!read_digits(s, i, 2, hour)) return false;
        if (i >= s.size() || s[i] != ':') return false;
        ++i;
        if (!read_digits(s, i, 2, minute)) return false;
        if (i < s.size() && s[i] == ':') {
            ++i;
            if (!read_digits(s, i, 2, second)) return false;
            if (i < s.size() && (s[i] == '.' || s[i] == ',')) {
                ++i;
                // Any number of fraction digits; only milliseconds are kept.
                int digits = 0;
                int value = 0;
                while (i < s.size() && s[i] >= '0' && s[i] <= '9') {
                    nonzero_fraction = nonzero_fraction || s[i] != '0';
                    if (digits < 3) value = value * 10 + (s[i] - '0');
                    ++digits;
                    ++i;
                }
                if (digits == 0) return false;
                for (; digits < 3; ++digits) value *= 10;
                ms = value;
            }
        }
        if (i < s.size() && (s[i] == 'Z' || s[i] == 'z')) {
            ++i;
            has_offset = true;
        } else if (i < s.size() && (s[i] == '+' || s[i] == '-')) {
            int offset_sign = s[i] == '-' ? -1 : 1;
            ++i;
            int oh = 0, om = 0;
            if (!read_digits(s, i, 2, oh)) return false;
            if (i < s.size() && s[i] == ':') ++i;
            if (!read_digits(s, i, 2, om)) return false;
            invalid_offset = oh > 23 || om > 59;
            offset_minutes = offset_sign * (oh * 60 + om);
            has_offset = true;
        }
    }
    if (i != s.size()) return false;
    if (month < 1 || month > 12 || day < 1 || day > 31 || hour > 24 || minute > 59 || second > 59) return false;
    // Recognized invalid forms must not fall through to legacy parsing.
    // For 24:00, check every fractional digit, including those discarded
    // when converting to millisecond precision.
    if ((sign < 0 && year == 0) || invalid_offset ||
        (hour == 24 && (minute || second || nonzero_fraction))) {
        out = kNaN;
        return true;
    }

    double t = make_time(year, month - 1, day, hour, minute, second, ms);
    // A date-only form is UTC; a date-time without an offset is local time.
    if (has_offset) t -= offset_minutes * 60000.0;
    else if (has_time) t = from_local(t);
    out = t;
    return true;
}

// Legacy numeric fields can be arbitrarily long; never overflow while
// accumulating one. Leading zeroes remain valid regardless of their count.
bool append_legacy_digit(int& value, char c) {
    int digit = c - '0';
    if (value > (std::numeric_limits<int>::max() - digit) / 10) return false;
    value = value * 10 + digit;
    return true;
}

/// The legacy formats engines accept in practice: "Mar 5, 2024 10:00:00",
/// "5 March 2024", "Tue Mar 05 2024 10:00:00 GMT+0100", "2024/03/05".
bool parse_legacy(const std::string& s, double& out) {
    int year = -1, month = -1, day = -1, hour = 0, minute = 0, second = 0;
    bool has_offset = false;
    double offset_minutes = 0;
    bool pm = false, am = false;
    std::vector<int> numbers;

    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (std::isalpha(c)) {
            size_t start = i;
            while (i < s.size() && std::isalpha(static_cast<unsigned char>(s[i]))) ++i;
            std::string word = s.substr(start, i - start);
            for (char& ch : word) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            if (word == "am") { am = true; continue; }
            if (word == "pm") { pm = true; continue; }
            if (word == "gmt" || word == "utc" || word == "ut" || word == "z") { has_offset = true; continue; }
            bool matched = false;
            if (word.size() >= 3) {
                for (int m = 0; m < 12; ++m) {
                    std::string name = kMonthNames[m];
                    for (char& ch : name) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                    if (word.compare(0, 3, name) == 0) { month = m; matched = true; break; }
                }
            }
            (void)matched;      // weekday names and unknown words are ignored
            continue;
        }
        if (std::isdigit(c)) {
            size_t start = i;
            int value = 0;
            while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) {
                if (value < 100000000) value = value * 10 + (s[i] - '0');
                ++i;
            }
            if (i < s.size() && s[i] == ':') {
                // hh:mm[:ss]
                hour = value;
                ++i;
                int mm = 0;
                size_t digits_start = i;
                while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) {
                    if (!append_legacy_digit(mm, s[i++])) return false;
                }
                if (i == digits_start) return false;
                minute = mm;
                if (i < s.size() && s[i] == ':') {
                    ++i;
                    int ss = 0;
                    while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) {
                        if (!append_legacy_digit(ss, s[i++])) return false;
                    }
                    second = ss;
                    if (i < s.size() && s[i] == '.') {
                        ++i;
                        while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) ++i;
                    }
                }
                continue;
            }
            (void)start;
            numbers.push_back(value);
            continue;
        }
        if ((c == '+' || c == '-') && has_offset && i + 1 < s.size() && std::isdigit(static_cast<unsigned char>(s[i + 1]))) {
            // Unseparated GMT+0100 offsets have at most four digits. With a
            // colon, the first field is hours and a one- or two-digit minute
            // field follows (GMT+0100:00 is a 100-hour offset in Chromium).
            int sign = c == '-' ? -1 : 1;
            ++i;
            size_t digits = 0;
            int value = 0;
            while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) {
                if (!append_legacy_digit(value, s[i])) return false;
                ++digits;
                ++i;
            }

            int oh = 0;
            int om = 0;
            if (i < s.size() && s[i] == ':') {
                ++i;
                bool empty_minute_separator = false;
                if (i < s.size() && s[i] == ':') {
                    // Chromium skips one empty field here: GMT+01::00 is the
                    // same one-hour offset as GMT+01:00.
                    ++i;
                    empty_minute_separator = true;
                }
                if (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) {
                    size_t minute_digits = 0;
                    int minute_value = 0;
                    while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) {
                        if (minute_digits < 2 && !append_legacy_digit(minute_value, s[i])) return false;
                        ++minute_digits;
                        ++i;
                    }
                    // Chromium ignores a minute field with more than two
                    // digits or a value outside 0..59.
                    if (minute_digits <= 2 && minute_value <= 59) om = minute_value;
                } else if (empty_minute_separator) {
                    return false;
                }
                // A third field (or a trailing colon) is not this offset
                // syntax: GMT+01:00:00 is NaN in the reference browser.
                if (i < s.size() && s[i] == ':') return false;
                oh = value;
            } else {
                if (digits > 4) return false;
                oh = digits <= 2 ? value : value / 100;
                om = digits <= 2 ? 0 : value % 100;
            }
            offset_minutes = sign * (static_cast<double>(oh) * 60.0 + om);
            continue;
        }
        if (c == '(') {
            while (i < s.size() && s[i] != ')') ++i;     // "(Central European Time)"
        }
        ++i;
    }

    if (month >= 0) {
        // "Mar 5 2024" or "5 Mar 2024": the larger number is the year.
        if (numbers.size() < 2) return false;
        if (numbers[0] > 31) { year = numbers[0]; day = numbers[1]; }
        else { day = numbers[0]; year = numbers[1]; }
    } else {
        if (numbers.size() < 3) return false;
        if (numbers[0] > 31) { year = numbers[0]; month = numbers[1] - 1; day = numbers[2]; }   // 2024/03/05
        else { month = numbers[0] - 1; day = numbers[1]; year = numbers[2]; }                   // 3/5/2024
    }
    if (year >= 0 && year < 50) year += 2000;
    else if (year >= 50 && year < 100) year += 1900;
    if (month < 0 || month > 11 || day < 1 || day > 31 || hour > 24 || minute > 59 || second > 59) return false;
    if (pm && hour < 12) hour += 12;
    if (am && hour == 12) hour = 0;

    double t = make_time(year, month, day, hour, minute, second, 0);
    out = has_offset ? t - offset_minutes * 60000.0 : from_local(t);
    return true;
}

double parse_date(const std::string& text) {
    size_t begin = text.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) return kNaN;
    size_t end = text.find_last_not_of(" \t\r\n");
    std::string s = text.substr(begin, end - begin + 1);
    double t = kNaN;
    if (parse_iso(s, t)) return time_clip(t);
    if (parse_legacy(s, t)) return time_clip(t);
    return kNaN;
}

// ---- Formatting ------------------------------------------------------------

std::string format_year(double year) {
    char buffer[32];
    if (year >= 0 && year <= 9999) std::snprintf(buffer, sizeof(buffer), "%04d", static_cast<int>(year));
    else std::snprintf(buffer, sizeof(buffer), "%c%06d", year < 0 ? '-' : '+', static_cast<int>(std::fabs(year)));
    return buffer;
}

// DateString and toUTCString use a minimum-four-digit magnitude, not ISO's
// signed-six-digit expanded year. Positive display years never have a plus.
std::string format_display_year(double year) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%s%04d", year < 0 ? "-" : "", static_cast<int>(std::fabs(year)));
    return buffer;
}

std::string to_iso_string(double t) {
    Civil c = civil_from_time(t);
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "-%02d-%02dT%02d:%02d:%02d.%03dZ", c.month + 1, c.day, c.hour, c.minute, c.second, c.ms);
    return format_year(c.year) + buffer;
}

std::string date_part(const Civil& c) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%s %s %02d ", kDayNames[c.weekday], kMonthNames[c.month], c.day);
    return buffer + format_display_year(c.year);
}

std::string time_part(double t, const Civil& c) {
    double offset = local_offset_ms(t) / 60000.0;
    int abs_offset = static_cast<int>(std::fabs(offset));
    char buffer[96];
    std::snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d GMT%c%02d%02d (%s)", c.hour, c.minute, c.second,
                  offset < 0 ? '-' : '+', abs_offset / 60, abs_offset % 60, local_zone_name(t).c_str());
    return buffer;
}

std::string to_utc_string(double t) {
    Civil c = civil_from_time(t);
    char buffer[96];
    std::snprintf(buffer, sizeof(buffer), "%s, %02d %s %s %02d:%02d:%02d GMT", kDayNames[c.weekday], c.day,
                  kMonthNames[c.month], format_display_year(c.year).c_str(), c.hour, c.minute, c.second);
    return buffer;
}

// ---- Date objects ----------------------------------------------------------

std::shared_ptr<double> time_slot(const JsValue& value, const char* method) {
    if (!value.object_val || value.object_val->klass != ObjectClass::Date || !value.object_val->internal) {
        js_throw_type_error(std::string("Date.prototype.") + method + " called on a value that is not a Date");
    }
    return std::static_pointer_cast<double>(value.object_val->internal);
}

JsValue make_date(double t) {
    JsObject* cell = Heap::default_heap().allocate_object();
    // §20.3.3.1 through §10.1.14: the constructor's default prototype comes
    // from the realm the newTarget names — GetFunctionRealm walks a bound
    // newTarget to its target's realm (`bind/get-fn-realm.js`) — not from
    // whichever realm is current.
    cell->prototype = JsValue::default_proto_realm()->date_proto;
    cell->klass = ObjectClass::Date;
    cell->internal = std::make_shared<double>(t);
    return JsValue::make_object(cell);
}

/// The engine slot a Temporal.Instant carries its epoch nanoseconds in;
/// the slot's absence is the brand check its prototype's accessor makes.
const char* const kTemporalInstantSlot = "%temporal_instant_ns";

/// The Temporal.Instant range is exactly the Date range in nanoseconds:
/// ±8.64e21.
void check_temporal_instant_range(const BigIntData& epoch_ns) {
    static const BigIntData kMaxEpochNs = *bigint_from_string("8640000000000000000000").big_int_value();
    BigIntData magnitude = epoch_ns;
    magnitude.negative = false;
    if (bigint_compare(magnitude, kMaxEpochNs) > 0) {
        js_throw_range_error("Temporal.Instant epoch nanoseconds out of range");
    }
}

JsValue make_temporal_instant(const JsValue& epoch_ns, JsObject* prototype) {
    JsValue instance = JsValue::make_object();
    JsObject* cell = instance.object_val.get();
    cell->prototype = prototype;
    cell->slots[kTemporalInstantSlot] = epoch_ns;
    return instance;
}

/// %Temporal.Instant.prototype% of the current realm, resolved through the
/// realm's Temporal global at call time. The natives below must not capture
/// the prototype value instead: a capture is a handle the collector cannot
/// see into, so the captured cell counts as held from outside the heap
/// (see CellRef) — and the prototype's `constructor` points back at the
/// constructor, closing a cycle the collector then keeps alive for the
/// life of the process, one per realm. Suite 1008's GC-delta assertion is
/// what caught that (finding 1633). The current realm at a native call is
/// the callee's, which is the realm that installed the method/constructor.
JsObject* temporal_instant_prototype() {
    JsIntrinsics& realm = JsIntrinsics::get();
    if (const JsValue* temporal = realm.find_global("Temporal")) {
        JsValue proto = temporal->get_property("Instant").get_property("prototype");
        if (proto.is_object_like()) {
            return proto.property_cell();
        }
    }
    return realm.object_proto;
}

double arg_or(Args args, size_t index, double fallback) {
    return index < args.size() ? js_to_number(args[index]) : fallback;
}

double time_from_components(Args args, bool local) {
    // ToNumber can run script or throw. Sequence each conversion explicitly:
    // C++ function arguments do not guarantee JavaScript's left-to-right order.
    double year = js_to_number(args[0]);
    const double month = arg_or(args, 1, 0);
    const double day = arg_or(args, 2, 1);
    const double hour = arg_or(args, 3, 0);
    const double minute = arg_or(args, 4, 0);
    const double second = arg_or(args, 5, 0);
    const double ms = arg_or(args, 6, 0);
    // Two-digit years mean 19xx, a compatibility rule from the first browsers.
    if (std::isfinite(year)) {
        double truncated = std::trunc(year);
        if (truncated >= 0 && truncated <= 99) year = 1900 + truncated;
    }
    double t = make_time(year, month, day, hour, minute, second, ms);
    return time_clip(local ? from_local(t) : t);
}

enum class Field { Year, Month, Day, Weekday, Hour, Minute, Second, Ms };

JsValue::NativeFn getter(const char* name, Field field, bool local) {
    return [name, field, local](Args) {
        double t = *time_slot(self(), name);
        if (std::isnan(t)) return JsValue::make_number(kNaN);
        Civil c = civil_from_time(local ? to_local(t) : t);
        switch (field) {
            case Field::Year: return JsValue::make_number(c.year);
            case Field::Month: return JsValue::make_number(c.month);
            case Field::Day: return JsValue::make_number(c.day);
            case Field::Weekday: return JsValue::make_number(c.weekday);
            case Field::Hour: return JsValue::make_number(c.hour);
            case Field::Minute: return JsValue::make_number(c.minute);
            case Field::Second: return JsValue::make_number(c.second);
            case Field::Ms: return JsValue::make_number(c.ms);
        }
        return JsValue::make_number(kNaN);
    };
}

/// Setters replace `count` consecutive fields starting at `first` with the
/// arguments supplied and leave the rest as they are.
JsValue::NativeFn setter(const char* name, Field first, int max_args, bool local) {
    return [name, first, max_args, local](Args args) {
        auto slot = time_slot(self(), name);
        double t = *slot; // Snapshot before ToNumber: conversion hooks can mutate the Date.
        if (args.empty()) {
            *slot = kNaN;
            return JsValue::make_number(kNaN);
        }

        // The largest setter is setHours (four arguments). Even an invalid
        // Date must convert every supplied argument before the NaN return.
        double converted[4];
        converted[0] = js_to_number(args[0]);
        if (first == Field::Year) {
            // FullYear recovers from NaN with calendar +0, NOT LocalTime(+0).
            // For local FullYear, LocalTime precedes optional month/day conversion.
            t = std::isnan(t) ? 0 : (local ? to_local(t) : t);
        }
        size_t count = 1;
        for (; count < static_cast<size_t>(max_args) && count < args.size(); ++count) {
            converted[count] = js_to_number(args[count]);
        }
        if (first != Field::Year) {
            // Do not overwrite a mutation made by a hook if the snapshot was NaN.
            if (std::isnan(t)) return JsValue::make_number(kNaN);
            if (local) t = to_local(t);
        }
        Civil c = civil_from_time(t);
        double fields[7] = {c.year, static_cast<double>(c.month), static_cast<double>(c.day),
                            static_cast<double>(c.hour), static_cast<double>(c.minute),
                            static_cast<double>(c.second), static_cast<double>(c.ms)};
        int start = 0;
        switch (first) {
            case Field::Year: start = 0; break;
            case Field::Month: start = 1; break;
            case Field::Day: start = 2; break;
            case Field::Hour: start = 3; break;
            case Field::Minute: start = 4; break;
            case Field::Second: start = 5; break;
            case Field::Ms: start = 6; break;
            default: break;
        }
        for (size_t i = 0; i < count; ++i) {
            fields[start + i] = converted[i];
        }
        double result = make_time(fields[0], fields[1], fields[2], fields[3], fields[4], fields[5], fields[6]);
        *slot = time_clip(local ? from_local(result) : result);
        return JsValue::make_number(*slot);
    };
}

std::string to_date_string(double t) {
    if (std::isnan(t)) return "Invalid Date";
    Civil c = civil_from_time(to_local(t));
    return date_part(c) + " " + time_part(t, c);
}

} // namespace

double js_parse_date_string(const std::string& text) {
    return parse_date(text);
}

void install_date_builtins(JsIntrinsics& realm) {
    JsObject* dp = realm.date_proto;

    JsValue date_ctor = js_make_native("Date", 7, [](Args args) {
        // Called as a function, Date() ignores its arguments and returns a string.
        if (!JsValue::current_is_construct()) return JsValue::make_string(to_date_string(now_ms()));
        if (args.empty()) return make_date(time_clip(now_ms()));
        if (args.size() == 1) {
            const JsValue& value = args[0];
            if (value.object_val && value.object_val->klass == ObjectClass::Date && value.object_val->internal) {
                return make_date(*std::static_pointer_cast<double>(value.object_val->internal));
            }
            JsValue primitive = js_to_primitive(value);
            if (primitive.type == JsType::String) return make_date(parse_date(primitive.string_val.str()));
            return make_date(time_clip(js_to_number(primitive)));
        }
        return make_date(time_from_components(args, true));
    });
    date_ctor.define_property("prototype", js_object_value(dp), 0);
    js_define_hidden(dp, "constructor", date_ctor);

    js_define_method(date_ctor, "now", 0, [](Args) { return JsValue::make_number(now_ms()); });
    js_define_method(date_ctor, "parse", 1, [](Args args) {
        return JsValue::make_number(parse_date(js_to_string(js_arg(args, 0))));
    });
    js_define_method(date_ctor, "UTC", 7, [](Args args) {
        if (args.empty()) return JsValue::make_number(kNaN);
        return JsValue::make_number(time_from_components(args, false));
    });
    realm.add_global("Date", date_ctor);

    auto& to_primitive = dp->properties.entry("@@\x01toPrimitive");
    to_primitive.second = js_make_method("[Symbol.toPrimitive]", 1, [](Args args) {
        JsValue receiver = self();
        if (!receiver.is_object_like()) {
            js_throw_type_error("Date.prototype[Symbol.toPrimitive] requires an object");
        }
        const JsValue& hint = js_arg(args, 0);
        if (hint.type != JsType::String) {
            js_throw_type_error("Invalid hint for Date.prototype[Symbol.toPrimitive]");
        }
        const auto text = hint.string_val.view();
        const bool string_first = text == "default" || text == "string";
        if (!string_first && text != "number") {
            js_throw_type_error("Invalid hint for Date.prototype[Symbol.toPrimitive]");
        }
        // OrdinaryToPrimitive, not ToPrimitive: redispatching @@toPrimitive
        // here would recurse, and this method is generic rather than Date-branded.
        const char* order[2] = {string_first ? "toString" : "valueOf",
                                string_first ? "valueOf" : "toString"};
        for (const char* name : order) {
            JsValue method = receiver.get_property(name);
            if (!method.is_function()) continue;
            JsValue result = js_call(method, receiver, {});
            if (!result.is_object_like()) return result;
        }
        js_throw_type_error("Cannot convert object to primitive value");
    });
    to_primitive.flags = PropertyMap::Configurable; // non-writable, non-enumerable

    // ---- Temporal.Instant and Date.prototype.toTemporalInstant ------------
    //
    // The slice of Temporal that Date.prototype.toTemporalInstant returns
    // (finding 1633), installed with the Date builtins because the
    // per-realm installer list in JsIntrinsics::install (JsOps.cpp) is a
    // file other pull requests hold, and Date is the first feature to
    // reach Temporal. An Instant is an ordinary object whose epoch
    // nanoseconds ride in an engine slot (kTemporalInstantSlot) that the
    // prototype's accessor reads; the slot's absence is the brand check.
    // The rest of Temporal does not exist yet.
    JsValue instant_prototype = JsValue::make_object();
    JsValue instant_ctor = js_make_native("Instant", 1, [](Args args) {
        if (!JsValue::current_is_construct()) {
            js_throw_type_error("Temporal.Instant is a constructor");
        }
        const JsValue& epoch_ns = js_arg(args, 0);
        if (!epoch_ns.is_bigint()) {
            js_throw_type_error("Temporal.Instant constructor requires a BigInt");
        }
        check_temporal_instant_range(*epoch_ns.big_int_value());
        // OrdinaryCreateFromConstructor(newTarget, %Temporal.Instant.prototype%):
        // a new.target naming a prototype object wins over the intrinsic.
        JsObject* prototype = temporal_instant_prototype();
        const JsValue* new_target = JsValue::current_new_target();
        if (new_target && new_target->is_object_like()) {
            JsValue proto = new_target->get_property("prototype");
            if (proto.is_object_like()) {
                prototype = proto.property_cell();
            }
        }
        return make_temporal_instant(epoch_ns, prototype);
    });
    instant_ctor.define_property("prototype", instant_prototype, 0);
    js_define_hidden(instant_prototype.object_val.get(), "constructor", instant_ctor);
    // The accessor, named the way BuiltinsCollections names its getters
    // (js_define_getter would put the property under "get epochNanoseconds"
    // and leave the function itself named "epochNanoseconds").
    {
        JsValue epoch_getter = js_make_native("get epochNanoseconds", 0, [](Args) {
            JsValue receiver = self();
            JsObject* cell = receiver.property_cell();
            const JsValue* epoch_ns = cell ? cell->find_slot(kTemporalInstantSlot) : nullptr;
            if (!epoch_ns) {
                js_throw_type_error(
                    "Temporal.Instant.prototype.epochNanoseconds called on incompatible receiver");
            }
            return *epoch_ns;
        });
        epoch_getter.mark_not_constructor();
        JsObject* proto_cell = instant_prototype.object_val.get();
        auto& entry = proto_cell->properties.entry("epochNanoseconds");
        entry.second = std::move(epoch_getter);
        entry.setter.reset();
        entry.flags = PropertyMap::Configurable | PropertyMap::Accessor;
        proto_cell->has_accessors = true;
    }
    {
        auto& tag = instant_prototype.object_val.get()->properties.entry("@@\x01toStringTag");
        tag.second = JsValue::make_string("Temporal.Instant");
        tag.flags = PropertyMap::Configurable;
    }

    JsValue temporal = JsValue::make_object();
    temporal.object_val.get()->prototype = nullptr;   // a namespace object
    temporal.define_property("Instant", instant_ctor, PropertyMap::Writable | PropertyMap::Configurable);
    {
        auto& tag = temporal.object_val.get()->properties.entry("@@\x01toStringTag");
        tag.second = JsValue::make_string("Temporal");
        tag.flags = PropertyMap::Configurable;
    }
    realm.add_global("Temporal", temporal);

    // ECMA-262 Date.prototype.toTemporalInstant ( ): RequireInternalSlot
    // ([[DateValue]]) is time_slot's TypeError — Date.prototype itself has
    // no slot here, so it refuses like any other non-Date — then
    // NumberToBigInt(t) × 10^6, whose NaN case is a RangeError.
    js_define_method(dp, "toTemporalInstant", 0, [](Args) {
        const double t = *time_slot(self(), "toTemporalInstant");
        if (std::isnan(t)) {
            js_throw_range_error("Invalid Date");
        }
        // In BigInt so the ends of the Date range stay exact past 2^53:
        // js_number_to_string of an integral double is its exact digits.
        JsValue epoch_ns = bigint_mul(*bigint_from_string(js_number_to_string(t)).big_int_value(),
                                      *bigint_from_string("1000000").big_int_value());
        return make_temporal_instant(epoch_ns, temporal_instant_prototype());
    });

    // ---- Value access -----------------------------------------------------
    js_define_method(dp, "getTime", 0, [](Args) { return JsValue::make_number(*time_slot(self(), "getTime")); });
    js_define_method(dp, "valueOf", 0, [](Args) { return JsValue::make_number(*time_slot(self(), "valueOf")); });
    js_define_method(dp, "setTime", 1, [](Args args) {
        auto slot = time_slot(self(), "setTime");
        *slot = time_clip(js_to_number(js_arg(args, 0)));
        return JsValue::make_number(*slot);
    });
    js_define_method(dp, "getTimezoneOffset", 0, [](Args) {
        double t = *time_slot(self(), "getTimezoneOffset");
        if (std::isnan(t)) return JsValue::make_number(kNaN);
        // Subtract as specified: negating a zero offset would produce -0.
        return JsValue::make_number((t - to_local(t)) / 60000.0);
    });
    js_define_method(dp, "getYear", 0, [](Args) {
        double t = *time_slot(self(), "getYear");
        if (std::isnan(t)) return JsValue::make_number(kNaN);
        return JsValue::make_number(civil_from_time(to_local(t)).year - 1900);
    });

    js_define_method(dp, "setYear", 1, [](Args args) {
        auto slot = time_slot(self(), "setYear");
        // Annex B snapshots/localizes DateValue before year conversion. NaN
        // recovers at calendar +0, not at the local rendering of the epoch.
        double t = *slot;
        t = std::isnan(t) ? 0 : to_local(t);
        double year = js_to_number(js_arg(args, 0));
        if (std::isfinite(year)) {
            double truncated = std::trunc(year);
            if (truncated >= 0 && truncated <= 99) year = 1900 + truncated;
        }
        Civil c = civil_from_time(t);
        *slot = time_clip(from_local(make_time(year, c.month, c.day, c.hour, c.minute, c.second, c.ms)));
        return JsValue::make_number(*slot);
    });

    struct Accessor { const char* local; const char* utc; Field field; };
    static const Accessor getters[] = {
        {"getFullYear", "getUTCFullYear", Field::Year},   {"getMonth", "getUTCMonth", Field::Month},
        {"getDate", "getUTCDate", Field::Day},            {"getDay", "getUTCDay", Field::Weekday},
        {"getHours", "getUTCHours", Field::Hour},         {"getMinutes", "getUTCMinutes", Field::Minute},
        {"getSeconds", "getUTCSeconds", Field::Second},   {"getMilliseconds", "getUTCMilliseconds", Field::Ms},
    };
    for (const auto& g : getters) {
        js_define_method(dp, g.local, 0, getter(g.local, g.field, true));
        js_define_method(dp, g.utc, 0, getter(g.utc, g.field, false));
    }

    struct Mutator { const char* local; const char* utc; Field field; int max_args; };
    static const Mutator setters[] = {
        {"setFullYear", "setUTCFullYear", Field::Year, 3},   {"setMonth", "setUTCMonth", Field::Month, 2},
        {"setDate", "setUTCDate", Field::Day, 1},            {"setHours", "setUTCHours", Field::Hour, 4},
        {"setMinutes", "setUTCMinutes", Field::Minute, 3},   {"setSeconds", "setUTCSeconds", Field::Second, 2},
        {"setMilliseconds", "setUTCMilliseconds", Field::Ms, 1},
    };
    for (const auto& s : setters) {
        js_define_method(dp, s.local, s.max_args, setter(s.local, s.field, s.max_args, true));
        js_define_method(dp, s.utc, s.max_args, setter(s.utc, s.field, s.max_args, false));
    }

    // ---- Formatting -------------------------------------------------------
    js_define_method(dp, "toISOString", 0, [](Args) {
        double t = *time_slot(self(), "toISOString");
        if (std::isnan(t)) js_throw_range_error("Invalid time value");
        return JsValue::make_string(to_iso_string(t));
    });
    js_define_method(dp, "toJSON", 1, [](Args) {
        // §21.4.4.37 is deliberately generic: conversion precedes looking up
        // toISOString, and only a non-finite *Number* suppresses that call.
        JsValue object = js_to_object(self());
        JsValue primitive = js_to_primitive(object, JsPrimitiveHint::Number);
        if (primitive.type == JsType::Number && !std::isfinite(primitive.number_val)) {
            return JsValue::make_null();
        }
        return js_call(object.get_property("toISOString"), object, {});
    });
    js_define_method(dp, "toString", 0, [](Args) {
        return JsValue::make_string(to_date_string(*time_slot(self(), "toString")));
    });
    js_define_method(dp, "toDateString", 0, [](Args) {
        double t = *time_slot(self(), "toDateString");
        if (std::isnan(t)) return JsValue::make_string("Invalid Date");
        return JsValue::make_string(date_part(civil_from_time(to_local(t))));
    });
    js_define_method(dp, "toTimeString", 0, [](Args) {
        double t = *time_slot(self(), "toTimeString");
        if (std::isnan(t)) return JsValue::make_string("Invalid Date");
        return JsValue::make_string(time_part(t, civil_from_time(to_local(t))));
    });
    JsValue utc_string = js_make_method("toUTCString", 0, [](Args) {
        double t = *time_slot(self(), "toUTCString");
        if (std::isnan(t)) return JsValue::make_string("Invalid Date");
        return JsValue::make_string(to_utc_string(t));
    });
    // Annex B aliases the function object, not merely its implementation.
    js_define_hidden(dp, "toUTCString", utc_string);
    js_define_hidden(dp, "toGMTString", utc_string);

    js_define_method(dp, "toLocaleDateString", 0, [](Args args) {
        const double t = *time_slot(self(), "toLocaleDateString");
        if (std::isnan(t)) return JsValue::make_string("Invalid Date");
        return intl_to_locale_string_date(t, js_arg(args, 0), js_arg(args, 1), DateLocaleMode::DateOnly);
    });
    js_define_method(dp, "toLocaleTimeString", 0, [](Args args) {
        const double t = *time_slot(self(), "toLocaleTimeString");
        if (std::isnan(t)) return JsValue::make_string("Invalid Date");
        return intl_to_locale_string_date(t, js_arg(args, 0), js_arg(args, 1), DateLocaleMode::TimeOnly);
    });
    js_define_method(dp, "toLocaleString", 0, [](Args args) {
        const double t = *time_slot(self(), "toLocaleString");
        if (std::isnan(t)) return JsValue::make_string("Invalid Date");
        return intl_to_locale_string_date(t, js_arg(args, 0), js_arg(args, 1), DateLocaleMode::AnyAll);
    });
}

} // namespace litebird
