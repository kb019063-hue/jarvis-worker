#include "litebird/dom/FormState.hpp"
#include "litebird/dom/CustomElementRegistry.hpp"
#include "litebird/dom/Document.hpp"
#include "litebird/dom/TreeWalk.hpp"
#include "litebird/net/Idna.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace litebird {

FormControlState& Element::ensure_form_state() {
    if (!m_form_state) m_form_state = std::make_shared<FormControlState>();
    return *m_form_state;
}

bool Element::is_defined() const {
    if (is_foreign()) return true;
    if (m_custom_state == CustomElementState::Custom) return true;
    // A built-in element that no definition was to customize is defined by
    // being one. An element that answers to a custom element name, or that a
    // definition was to customize (`<button is="x-y">`), is defined only once
    // its upgrade has returned the element: one whose constructor failed is
    // not `:defined`, whatever it is called.
    if (!is_value().empty()) return false;
    return !CustomElementRegistry::is_valid_custom_element_name(m_tag_name);
}

namespace forms {

bool (*pattern_matcher)(const std::string& pattern, const std::string& value) = nullptr;

namespace {

bool is_html(const Element& element, const char* tag) {
    return !element.is_foreign() && element.tag_name() == tag;
}

bool is_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f'; }

std::string lower(std::string text) {
    for (char& c : text) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return text;
}

std::string strip(const std::string& text) {
    std::size_t start = 0, end = text.size();
    while (start < end && is_space(text[start])) ++start;
    while (end > start && is_space(text[end - 1])) --end;
    return text.substr(start, end - start);
}

std::string strip_and_collapse(const std::string& text) {
    std::string out;
    bool pending = false;
    for (char c : text) {
        if (is_space(c)) { pending = !out.empty(); continue; }
        if (pending) { out += ' '; pending = false; }
        out += c;
    }
    return out;
}

std::string strip_newlines(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (char c : text) if (c != '\n' && c != '\r') out += c;
    return out;
}

// The root of the tree `node` is in. Kept alive by the returned pointer.
std::shared_ptr<const Node> tree_root(const Node& node) {
    std::shared_ptr<const Node> at = node.shared_from_this();
    for (;;) {
        auto parent = at->parent();
        if (!parent) return at;
        at = std::move(parent);
    }
}

std::shared_ptr<Element> shared(const Element& element) {
    return std::static_pointer_cast<Element>(const_cast<Element&>(element).shared_from_this());
}

const Element* ancestor(const Element& element, const char* tag) {
    for (auto at = element.parent(); at; at = at->parent()) {
        if (at->is_element() && is_html(static_cast<const Element&>(*at), tag)) return static_cast<const Element*>(at.get());
    }
    return nullptr;
}

bool is_descendant_of(const Node& node, const Node& ancestor_node) {
    for (auto at = node.parent(); at; at = at->parent()) {
        if (at.get() == &ancestor_node) return true;
    }
    return false;
}

const char* const kInputTypes[] = {
    "hidden", "text", "search", "tel", "url", "email", "password", "date", "month", "week", "time",
    "datetime-local", "number", "range", "color", "checkbox", "radio", "file", "submit", "image", "reset", "button"
};

enum class ValueMode { Value, Default, DefaultOn, Filename };

ValueMode value_mode(const std::string& type) {
    if (type == "hidden" || type == "submit" || type == "image" || type == "reset" || type == "button") return ValueMode::Default;
    if (type == "checkbox" || type == "radio") return ValueMode::DefaultOn;
    if (type == "file") return ValueMode::Filename;
    return ValueMode::Value;
}

bool is_number_type(const std::string& type) { return type == "number" || type == "range"; }

bool is_datetime_type(const std::string& type) {
    return type == "date" || type == "time" || type == "month" || type == "week" || type == "datetime-local";
}

bool is_steppable_type(const std::string& type) { return is_number_type(type) || is_datetime_type(type); }

constexpr double kMsPerDay = 86400000.0;
constexpr double kMsPerWeek = 604800000.0;

bool is_leap_year(int64_t y) { return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0); }

int days_in_month(int64_t y, unsigned m) {
    static constexpr int kDays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (m < 1 || m > 12) return 0;
    return m == 2 && is_leap_year(y) ? 29 : kDays[m - 1];
}

int64_t floor_div_i64(int64_t a, int64_t b) {
    int64_t q = a / b;
    int64_t r = a % b;
    if (r != 0 && ((r < 0) != (b < 0))) --q;
    return q;
}

int64_t floor_mod_i64(int64_t a, int64_t b) { return a - floor_div_i64(a, b) * b; }

// Howard Hinnant's civil-from-days / days-from-civil (1970-01-01 == 0).
int64_t days_from_civil(int64_t y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

void civil_from_days(int64_t z, int64_t& y, unsigned& m, unsigned& d) {
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = static_cast<int64_t>(yoe) + era * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp + (mp < 10 ? 3 : -9);
    y += (m <= 2);
}

int iso_weekday(int64_t days) { return static_cast<int>(floor_mod_i64(days + 3, 7)); } // 0=Mon..6=Sun

int iso_weeks_in_year(int64_t y) {
    const int wd_jan1 = iso_weekday(days_from_civil(y, 1, 1));
    return (wd_jan1 == 3 || (is_leap_year(y) && wd_jan1 == 2)) ? 53 : 52;
}

int64_t days_from_iso_week(int64_t y, unsigned w) {
    const int64_t jan4 = days_from_civil(y, 1, 4);
    const int64_t week1_monday = jan4 - iso_weekday(jan4);
    return week1_monday + static_cast<int64_t>(w - 1) * 7;
}

void iso_week_from_days(int64_t days, int64_t& iso_year, unsigned& iso_week) {
    const int64_t thu_days = days + (3 - iso_weekday(days));
    unsigned m = 0, d = 0;
    civil_from_days(thu_days, iso_year, m, d);
    const int64_t jan1 = days_from_civil(iso_year, 1, 1);
    iso_week = static_cast<unsigned>((thu_days - jan1) / 7 + 1);
}

bool parse_uint_range(const std::string& text, std::size_t from, std::size_t count, int64_t& out) {
    if (from + count > text.size() || count == 0) return false;
    int64_t v = 0;
    for (std::size_t i = from; i < from + count; ++i) {
        if (text[i] < '0' || text[i] > '9') return false;
        if (v > 1000000000LL) return false;
        v = v * 10 + (text[i] - '0');
    }
    out = v;
    return true;
}

bool all_digits(const std::string& text, std::size_t from, std::size_t count) {
    if (from + count > text.size()) return false;
    for (std::size_t i = from; i < from + count; ++i) if (text[i] < '0' || text[i] > '9') return false;
    return true;
}

bool parse_date_parts(const std::string& text, int64_t& y, unsigned& m, unsigned& d) {
    // HTML spec valid date string: YYYY-MM-DD (at least 4 year digits, year > 0).
    const std::size_t dash1 = text.find('-');
    if (dash1 == std::string::npos || dash1 < 4) return false;
    if (text.size() != dash1 + 6 || text[dash1 + 3] != '-') return false;
    int64_t year = 0, month = 0, day = 0;
    if (!parse_uint_range(text, 0, dash1, year) || year < 1) return false;
    if (!parse_uint_range(text, dash1 + 1, 2, month) || month < 1 || month > 12) return false;
    if (!parse_uint_range(text, dash1 + 4, 2, day) || day < 1 || day > days_in_month(year, static_cast<unsigned>(month))) {
        return false;
    }
    y = year;
    m = static_cast<unsigned>(month);
    d = static_cast<unsigned>(day);
    return true;
}

bool parse_month_parts(const std::string& text, int64_t& y, unsigned& m) {
    const std::size_t dash = text.find('-');
    if (dash == std::string::npos || dash < 4 || text.size() != dash + 3) return false;
    int64_t year = 0, month = 0;
    if (!parse_uint_range(text, 0, dash, year) || year < 1) return false;
    if (!parse_uint_range(text, dash + 1, 2, month) || month < 1 || month > 12) return false;
    y = year;
    m = static_cast<unsigned>(month);
    return true;
}

bool parse_week_parts(const std::string& text, int64_t& y, unsigned& w) {
    const std::size_t dash = text.find('-');
    if (dash == std::string::npos || dash < 4 || text.size() != dash + 4 || text[dash + 1] != 'W') return false;
    int64_t year = 0, week = 0;
    if (!parse_uint_range(text, 0, dash, year) || year < 1) return false;
    if (!parse_uint_range(text, dash + 2, 2, week) || week < 1 || week > iso_weeks_in_year(year)) return false;
    y = year;
    w = static_cast<unsigned>(week);
    return true;
}

bool parse_time_parts(const std::string& text, int& hh, int& mm, int& ss, int& ms) {
    if (text.size() < 5 || !all_digits(text, 0, 2) || text[2] != ':' || !all_digits(text, 3, 2)) return false;
    int64_t h = 0, m = 0, s = 0;
    if (!parse_uint_range(text, 0, 2, h) || h > 23) return false;
    if (!parse_uint_range(text, 3, 2, m) || m > 59) return false;
    int msec = 0;
    if (text.size() > 5) {
        if (text.size() < 8 || text[5] != ':' || !all_digits(text, 6, 2)) return false;
        if (!parse_uint_range(text, 6, 2, s) || s > 59) return false;
        if (text.size() > 8) {
            if (text[8] != '.' || text.size() < 10 || text.size() > 12 || !all_digits(text, 9, text.size() - 9)) {
                return false;
            }
            const std::size_t frac_len = text.size() - 9;
            int64_t frac = 0;
            parse_uint_range(text, 9, frac_len, frac);
            if (frac_len == 1) msec = static_cast<int>(frac * 100);
            else if (frac_len == 2) msec = static_cast<int>(frac * 10);
            else msec = static_cast<int>(frac);
        }
    }
    hh = static_cast<int>(h);
    mm = static_cast<int>(m);
    ss = static_cast<int>(s);
    ms = msec;
    return true;
}

bool parse_datetime_local_parts(const std::string& text, int64_t& y, unsigned& m, unsigned& d,
                                int& hh, int& mm, int& ss, int& ms, std::string* normalized_out = nullptr) {
    std::size_t sep = text.find('T');
    if (sep == std::string::npos) sep = text.find(' ');
    if (sep == std::string::npos) return false;
    const std::string date_part = text.substr(0, sep);
    const std::string time_part = text.substr(sep + 1);
    if (!parse_date_parts(date_part, y, m, d) || !parse_time_parts(time_part, hh, mm, ss, ms)) return false;
    if (normalized_out) *normalized_out = date_part + "T" + time_part;
    return true;
}

std::string format_year(int64_t y) {
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%04lld", static_cast<long long>(y));
    return buf;
}

std::string format_date_days(int64_t days) {
    int64_t y = 0;
    unsigned m = 0, d = 0;
    civil_from_days(days, y, m, d);
    if (y < 1 || y > 275760) return {};
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%s-%02u-%02u", format_year(y).c_str(), m, d);
    return buf;
}

std::string format_month_count(int64_t months) {
    const int64_t y = 1970 + floor_div_i64(months, 12);
    const unsigned m = static_cast<unsigned>(floor_mod_i64(months, 12) + 1);
    if (y < 1 || y > 275760) return {};
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%s-%02u", format_year(y).c_str(), m);
    return buf;
}

std::string format_week_days(int64_t days) {
    int64_t y = 0;
    unsigned w = 0;
    iso_week_from_days(days, y, w);
    if (y < 1 || y > 275760) return {};
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%s-W%02u", format_year(y).c_str(), w);
    return buf;
}

std::string format_time_ms(int64_t ms_of_day) {
    const int64_t wrapped = floor_mod_i64(ms_of_day, 86400000);
    const int ms = static_cast<int>(wrapped % 1000);
    const int total_sec = static_cast<int>(wrapped / 1000);
    const int hh = total_sec / 3600;
    const int mm = (total_sec / 60) % 60;
    const int ss = total_sec % 60;
    char buf[32];
    if (ss == 0 && ms == 0) {
        std::snprintf(buf, sizeof(buf), "%02d:%02d", hh, mm);
    } else if (ms == 0) {
        std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d", hh, mm, ss);
    } else {
        std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d.%03d", hh, mm, ss, ms);
        std::string out(buf);
        while (!out.empty() && out.back() == '0') out.pop_back();
        return out;
    }
    return buf;
}

std::string format_datetime_local_ms(int64_t ms) {
    const int64_t days = floor_div_i64(ms, 86400000);
    const int64_t rem = floor_mod_i64(ms, 86400000);
    const std::string date_str = format_date_days(days);
    if (date_str.empty()) return {};
    return date_str + "T" + format_time_ms(rem);
}

bool parse_type_value(const std::string& type, const std::string& text, double& out) {
    if (is_number_type(type)) return parse_number(text, out);
    if (type == "date") {
        int64_t y = 0; unsigned m = 0, d = 0;
        if (!parse_date_parts(text, y, m, d)) return false;
        out = static_cast<double>(days_from_civil(y, m, d)) * kMsPerDay;
        return true;
    }
    if (type == "month") {
        int64_t y = 0; unsigned m = 0;
        if (!parse_month_parts(text, y, m)) return false;
        out = static_cast<double>((y - 1970) * 12 + static_cast<int64_t>(m) - 1);
        return true;
    }
    if (type == "week") {
        int64_t y = 0; unsigned w = 0;
        if (!parse_week_parts(text, y, w)) return false;
        out = static_cast<double>(days_from_iso_week(y, w)) * kMsPerDay;
        return true;
    }
    if (type == "time") {
        int hh = 0, mm = 0, ss = 0, ms = 0;
        if (!parse_time_parts(text, hh, mm, ss, ms)) return false;
        out = static_cast<double>(((hh * 60 + mm) * 60 + ss) * 1000 + ms);
        return true;
    }
    if (type == "datetime-local") {
        int64_t y = 0; unsigned m = 0, d = 0;
        int hh = 0, mm = 0, ss = 0, ms = 0;
        if (!parse_datetime_local_parts(text, y, m, d, hh, mm, ss, ms)) return false;
        const int64_t day_ms = days_from_civil(y, m, d) * 86400000LL;
        const int64_t tod_ms = ((hh * 60LL + mm) * 60LL + ss) * 1000LL + ms;
        out = static_cast<double>(day_ms + tod_ms);
        return true;
    }
    return false;
}

std::string format_type_value(const std::string& type, double value) {
    if (!std::isfinite(value)) return {};
    if (is_number_type(type)) return number_to_string(value);
    if (type == "date") {
        const double days = std::floor(value / kMsPerDay);
        if (std::fabs(days) > 1e8) return {};
        return format_date_days(static_cast<int64_t>(days));
    }
    if (type == "month") {
        const double months = std::trunc(value);
        if (std::fabs(months) > 1e7) return {};
        return format_month_count(static_cast<int64_t>(months));
    }
    if (type == "week") {
        // Round half-day differences away or floor to UTC day representing the week's Monday.
        const double days = std::floor(value / kMsPerDay);
        if (std::fabs(days) > 1e8) return {};
        return format_week_days(static_cast<int64_t>(days));
    }
    if (type == "time") {
        const double trunc_ms = std::floor(value);
        if (std::fabs(trunc_ms) > 1e15) return {};
        return format_time_ms(static_cast<int64_t>(trunc_ms));
    }
    if (type == "datetime-local") {
        const double trunc_ms = std::floor(value);
        if (std::fabs(trunc_ms) > 1e15) return {};
        return format_datetime_local_ms(static_cast<int64_t>(trunc_ms));
    }
    return {};
}

double attr_number(const Element& element, const char* name, double fallback) {
    const std::string* text = element.attribute(name);
    double out = 0;
    return text && parse_number(*text, out) ? out : fallback;
}

bool has_attr_type_value(const Element& element, const char* name, const std::string& type, double& out) {
    const std::string* text = element.attribute(name);
    return text && parse_type_value(type, *text, out);
}

double default_step_for(const std::string& type) {
    return (type == "time" || type == "datetime-local") ? 60.0 : 1.0;
}

double step_scale_factor(const std::string& type) {
    if (type == "date") return kMsPerDay;
    if (type == "week") return kMsPerWeek;
    if (type == "time" || type == "datetime-local") return 1000.0;
    return 1.0;
}

// "Allowed value step" of a steppable input; 0 for step="any".
double step_of(const Element& input, const std::string& type) {
    const double def = default_step_for(type);
    const double scale = step_scale_factor(type);
    const std::string* text = input.attribute("step");
    if (!text) return def * scale;
    if (lower(*text) == "any") return 0;
    double value = 0;
    if (!parse_number(*text, value) || value <= 0) return def * scale;
    return value * scale;
}

double step_base(const Element& input, const std::string& type) {
    double out = 0;
    if (has_attr_type_value(input, "min", type, out)) return out;
    if (has_attr_type_value(input, "value", type, out)) return out;
    if (type == "week") return -259200000.0; // 1969-12-29T00:00:00Z (Monday of 1970-W01)
    return 0.0;
}

bool is_valid_color(const std::string& text) {
    if (text.size() != 7 || text[0] != '#') return false;
    for (std::size_t i = 1; i < 7; ++i) {
        const char c = text[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) return false;
    }
    return true;
}

bool is_valid_date(const std::string& text) {
    int64_t y = 0; unsigned m = 0, d = 0;
    return parse_date_parts(text, y, m, d);
}

bool is_valid_time(const std::string& text) {
    int hh = 0, mm = 0, ss = 0, ms = 0;
    return parse_time_parts(text, hh, mm, ss, ms);
}

std::string sanitize(const Element& input, const std::string& type, const std::string& raw) {
    if (type == "text" || type == "search" || type == "tel" || type == "password") return strip_newlines(raw);
    if (type == "url" || type == "email") return strip(strip_newlines(raw));
    if (type == "number") {
        double ignored = 0;
        return parse_number(raw, ignored) ? raw : std::string();
    }
    if (type == "range") {
        const double min = attr_number(input, "min", 0);
        double max = attr_number(input, "max", 100);
        if (max < min) max = min;
        double value = 0;
        if (!parse_number(raw, value)) value = max < min ? min : min + (max - min) / 2;
        value = std::min(std::max(value, min), max);
        const double step = step_of(input, "range");
        if (step > 0) {
            const double base = min;
            double aligned = base + std::round((value - base) / step) * step;
            if (aligned > max) aligned -= step;
            if (aligned < min) aligned = min;
            value = aligned;
        }
        return number_to_string(value);
    }
    if (type == "color") return is_valid_color(raw) ? lower(raw) : std::string("#000000");
    if (type == "date") return is_valid_date(raw) ? raw : std::string();
    if (type == "time") return is_valid_time(raw) ? raw : std::string();
    if (type == "datetime-local") {
        int64_t y = 0; unsigned m = 0, d = 0;
        int hh = 0, mm = 0, ss = 0, ms = 0;
        std::string normalized;
        return parse_datetime_local_parts(raw, y, m, d, hh, mm, ss, ms, &normalized) ? normalized : std::string();
    }
    if (type == "month") {
        int64_t y = 0; unsigned m = 0;
        return parse_month_parts(raw, y, m) ? raw : std::string();
    }
    if (type == "week") {
        int64_t y = 0; unsigned w = 0;
        return parse_week_parts(raw, y, w) ? raw : std::string();
    }
    return raw;
}

// The value of an input in value mode: what the control holds.
std::string input_value(const Element& input, const std::string& type) {
    const FormControlState* state = input.form_state();
    const std::string raw = state && state->value_dirty ? state->value : input.get_attribute("value");
    return sanitize(input, type, raw);
}

std::string normalize_newlines(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\r') {
            out += '\n';
            if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
        } else {
            out += text[i];
        }
    }
    return out;
}

bool is_valid_email(const std::string& text) {
    const auto at = text.find('@');
    if (at == std::string::npos || at == 0 || at + 1 >= text.size() || text.find('@', at + 1) != std::string::npos) return false;
    static const std::string local_extra = ".!#$%&'*+/=?^_`{|}~-";
    for (std::size_t i = 0; i < at; ++i) {
        const char c = text[i];
        const bool alnum = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (!alnum && local_extra.find(c) == std::string::npos) return false;
    }
    std::size_t start = at + 1;
    while (start <= text.size()) {
        std::size_t dot = text.find('.', start);
        if (dot == std::string::npos) dot = text.size();
        if (dot == start || dot - start > 63) return false;
        for (std::size_t i = start; i < dot; ++i) {
            const char c = text[i];
            const bool alnum = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
            if (!alnum && !(c == '-' && i != start && i + 1 != dot)) return false;
        }
        start = dot + 1;
        if (dot == text.size()) break;
    }
    return true;
}

bool is_absolute_url(const std::string& text) {
    std::size_t i = 0;
    if (text.empty() || !((text[0] >= 'a' && text[0] <= 'z') || (text[0] >= 'A' && text[0] <= 'Z'))) return false;
    while (i < text.size() && text[i] != ':') {
        const char c = text[i];
        const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.';
        if (!ok) return false;
        ++i;
    }
    if (i >= text.size()) return false;
    const std::string scheme = lower(text.substr(0, i));
    const bool special = scheme == "http" || scheme == "https" || scheme == "ftp" || scheme == "ws" || scheme == "wss" || scheme == "file";
    if (!special) return true;
    // A special scheme needs a host.
    std::size_t rest = i + 1;
    while (rest < text.size() && (text[rest] == '/' || text[rest] == '\\')) ++rest;
    return scheme == "file" || rest < text.size();
}

// The first <legend> child of a fieldset: controls inside it stay enabled.
const Element* first_legend(const Element& fieldset) {
    for (const auto& child : fieldset.children()) {
        if (child->is_element() && is_html(static_cast<const Element&>(*child), "legend")) {
            return static_cast<const Element*>(child.get());
        }
    }
    return nullptr;
}

void collect_options(const Element& select, std::vector<std::shared_ptr<Element>>& out) {
    for (const auto& child : select.children()) {
        if (!child->is_element()) continue;
        auto element = std::static_pointer_cast<Element>(child);
        if (is_html(*element, "option")) out.push_back(element);
        else if (is_html(*element, "optgroup")) {
            for (const auto& inner : element->children()) {
                if (inner->is_element() && is_html(static_cast<const Element&>(*inner), "option")) {
                    out.push_back(std::static_pointer_cast<Element>(inner));
                }
            }
        }
    }
}

bool option_disabled(const Element& option) {
    if (option.has_attribute("disabled")) return true;
    auto parent = option.parent();
    return parent && parent->is_element() && is_html(static_cast<const Element&>(*parent), "optgroup") &&
           static_cast<const Element&>(*parent).has_attribute("disabled");
}

// What the option itself says, before a single select picks one.
bool raw_selected(const Element& option) {
    const FormControlState* state = option.form_state();
    if (state && state->has_selected) return state->selected;
    return option.has_attribute("selected");
}

// Whether the "nothing selected" a script asked for still stands.
bool none_still_holds(const Element& select, const std::vector<std::shared_ptr<Element>>& options) {
    const FormControlState* state = select.form_state();
    if (!state || !state->select_none) return false;
    if (state->none_options.size() != options.size()) return false;
    for (std::size_t i = 0; i < options.size(); ++i) {
        if (state->none_options[i] != options[i].get()) return false;
    }
    return true;
}

// The index of the one selected option of a single select, or -1.
int single_selection(const Element& select, const std::vector<std::shared_ptr<Element>>& options) {
    int picked = -1;
    for (std::size_t i = 0; i < options.size(); ++i) {
        if (raw_selected(*options[i])) picked = static_cast<int>(i);
    }
    if (picked >= 0 || none_still_holds(select, options)) return picked;
    // A drop-down always shows something: the first option that can be chosen.
    int size = 0;
    if (const std::string* text = select.attribute("size")) size = std::atoi(text->c_str());
    if (size > 1) return -1;
    for (std::size_t i = 0; i < options.size(); ++i) {
        if (!option_disabled(*options[i])) return static_cast<int>(i);
    }
    return -1;
}

void clear_none(Element& select) {
    if (FormControlState* state = select.form_state()) {
        state->select_none = false;
        state->none_options.clear();
    }
}

} // namespace

// --- Classification ---------------------------------------------------------------

bool is_listed(const Element& element) {
    if (element.is_foreign()) return false;
    const std::string& tag = element.tag_name();
    return tag == "input" || tag == "button" || tag == "select" || tag == "textarea" || tag == "fieldset" ||
           tag == "output" || tag == "object";
}

bool is_submittable(const Element& element) {
    if (element.is_foreign()) return false;
    const std::string& tag = element.tag_name();
    return tag == "input" || tag == "button" || tag == "select" || tag == "textarea";
}

bool is_labelable(const Element& element) {
    if (element.is_foreign()) return false;
    const std::string& tag = element.tag_name();
    if (tag == "input") return input_type(element) != "hidden";
    return tag == "button" || tag == "select" || tag == "textarea" || tag == "meter" || tag == "output" || tag == "progress";
}

bool is_interactive_content(const Element& element) {
    if (element.is_foreign()) return false;
    const std::string& tag = element.tag_name();
    if (tag == "a" || tag == "area") return element.has_attribute("href");
    if (tag == "audio" || tag == "video") return element.has_attribute("controls");
    if (tag == "img" || tag == "object") return element.has_attribute("usemap");
    if (tag == "input") return input_type(element) != "hidden";
    return tag == "button" || tag == "details" || tag == "embed" || tag == "iframe" || tag == "label" ||
           tag == "select" || tag == "summary" || tag == "textarea";
}

std::string input_type(const Element& input) {
    const std::string* text = input.attribute("type");
    if (!text) return "text";
    const std::string wanted = lower(*text);
    for (const char* known : kInputTypes) {
        if (wanted == known) return wanted;
    }
    return "text";
}

std::string button_type(const Element& button) {
    const std::string* text = button.attribute("type");
    if (!text) return "submit";
    const std::string wanted = lower(*text);
    return wanted == "reset" || wanted == "button" ? wanted : std::string("submit");
}

bool is_submit_button(const Element& element) {
    if (is_html(element, "button")) return button_type(element) == "submit";
    if (is_html(element, "input")) {
        const std::string type = input_type(element);
        return type == "submit" || type == "image";
    }
    return false;
}

bool has_text_selection(const Element& element) {
    if (is_html(element, "textarea")) return true;
    if (!is_html(element, "input")) return false;
    const std::string type = input_type(element);
    return type == "text" || type == "search" || type == "url" || type == "tel" || type == "password";
}

// --- Ownership --------------------------------------------------------------------

std::shared_ptr<Element> form_owner(const Element& control) {
    if (const std::string* id = control.attribute("form")) {
        if (is_listed(control) || is_html(control, "label") || is_html(control, "legend") || is_html(control, "option")) {
            auto root = tree_root(control);
            auto found = id->empty() ? nullptr : root->descendant_with_id(*id);
            return found && is_html(*found, "form") ? found : nullptr;
        }
    }
    for (auto at = control.parent(); at; at = at->parent()) {
        if (at->is_element() && is_html(static_cast<const Element&>(*at), "form")) {
            return std::static_pointer_cast<Element>(at);
        }
    }
    return nullptr;
}

std::vector<std::shared_ptr<Element>> form_controls(const Element& form) {
    std::vector<std::shared_ptr<Element>> out;
    auto root = tree_root(form);
    for_each_descendant(*root, [&](Node& node) {
        if (!node.is_element()) return true;
        auto& element = static_cast<Element&>(node);
        if (!is_listed(element)) return true;
        if (is_html(element, "input") && input_type(element) == "image") return true;
        // Without a form attribute anywhere near, only what is inside the
        // form can belong to it, and that is settled by one look upwards.
        if (!element.has_attribute("form") && !is_descendant_of(element, form)) return true;
        if (form_owner(element).get() == &form) out.push_back(shared(element));
        return true;
    });
    return out;
}

std::vector<std::shared_ptr<Element>> fieldset_controls(const Element& fieldset) {
    std::vector<std::shared_ptr<Element>> out;
    for_each_descendant(fieldset, [&](Node& node) {
        if (node.is_element() && is_listed(static_cast<Element&>(node))) out.push_back(shared(static_cast<Element&>(node)));
        return true;
    });
    return out;
}

std::shared_ptr<Element> label_control(const Element& label) {
    if (const std::string* id = label.attribute("for")) {
        auto root = tree_root(label);
        auto found = id->empty() ? nullptr : root->descendant_with_id(*id);
        return found && is_labelable(*found) ? found : nullptr;
    }
    std::shared_ptr<Element> found;
    for_each_descendant(label, [&](Node& node) {
        if (node.is_element() && is_labelable(static_cast<Element&>(node))) {
            found = shared(static_cast<Element&>(node));
            return false;
        }
        return true;
    });
    return found;
}

std::vector<std::shared_ptr<Element>> labels_of(const Element& control) {
    std::vector<std::shared_ptr<Element>> out;
    if (!is_labelable(control)) return out;
    auto root = tree_root(control);
    for_each_descendant(*root, [&](Node& node) {
        if (node.is_element() && is_html(static_cast<Element&>(node), "label") &&
            label_control(static_cast<Element&>(node)).get() == &control) {
            out.push_back(shared(static_cast<Element&>(node)));
        }
        return true;
    });
    return out;
}

std::vector<std::shared_ptr<Element>> radio_group(const Element& radio) {
    std::vector<std::shared_ptr<Element>> out;
    const std::string* name = radio.attribute("name");
    if (!name || name->empty()) {
        out.push_back(shared(radio));
        return out;
    }
    auto owner = form_owner(radio);
    auto root = tree_root(radio);
    for_each_descendant(*root, [&](Node& node) {
        if (!node.is_element()) return true;
        auto& element = static_cast<Element&>(node);
        if (!is_html(element, "input") || input_type(element) != "radio") return true;
        const std::string* other = element.attribute("name");
        if (!other || *other != *name) return true;
        if (form_owner(element) == owner) out.push_back(shared(element));
        return true;
    });
    if (out.empty()) out.push_back(shared(radio));       // the root itself is a radio
    return out;
}

// --- Value ------------------------------------------------------------------------

std::string textarea_raw_value(const Element& textarea) {
    const FormControlState* state = textarea.form_state();
    return state && state->value_dirty ? state->value : textarea.text_content();
}

std::string value(const Element& control) {
    if (control.is_foreign()) return control.get_attribute("value");
    const std::string& tag = control.tag_name();
    if (tag == "input") {
        const std::string type = input_type(control);
        switch (value_mode(type)) {
            case ValueMode::Value: return input_value(control, type);
            case ValueMode::Default: return control.get_attribute("value");
            case ValueMode::DefaultOn: return control.has_attribute("value") ? control.get_attribute("value") : std::string("on");
            case ValueMode::Filename: return std::string();
        }
    }
    if (tag == "textarea") return normalize_newlines(textarea_raw_value(control));
    if (tag == "select") {
        auto selected = selected_options(control);
        return selected.empty() ? std::string() : option_value(*selected.front());
    }
    if (tag == "option") return option_value(control);
    if (tag == "output") {
        const FormControlState* state = control.form_state();
        return state && state->value_dirty ? state->value : control.text_content();
    }
    return control.get_attribute("value");
}

bool set_value(Element& control, const std::string& new_value) {
    if (control.is_foreign()) {
        control.set_attribute("value", new_value);
        return true;
    }
    const std::string& tag = control.tag_name();
    if (tag == "input") {
        const std::string type = input_type(control);
        switch (value_mode(type)) {
            case ValueMode::Value: {
                FormControlState& state = control.ensure_form_state();
                state.value = sanitize(control, type, new_value);
                state.value_dirty = true;
                state.selection_set = false;
                control.mark_needs_layout();
                Node::bump_tree_version();
                return true;
            }
            case ValueMode::Default:
            case ValueMode::DefaultOn:
                control.set_attribute("value", new_value);
                return true;
            case ValueMode::Filename:
                return new_value.empty();
        }
    }
    if (tag == "textarea" || tag == "output") {
        FormControlState& state = control.ensure_form_state();
        state.value = new_value;
        state.value_dirty = true;
        state.selection_set = false;
        control.mark_needs_layout();
        Node::bump_tree_version();
        return true;
    }
    if (tag == "select") {
        auto options = select_options(control);
        int found = -1;
        for (std::size_t i = 0; i < options.size(); ++i) {
            if (option_value(*options[i]) == new_value) { found = static_cast<int>(i); break; }
        }
        set_selected_index(control, found);
        return true;
    }
    control.set_attribute("value", new_value);
    return true;
}

std::string default_value(const Element& control) {
    if (is_html(control, "textarea")) return control.text_content();
    if (is_html(control, "output")) {
        // Remembered when the value was first changed; until then the text.
        return control.text_content();
    }
    return control.get_attribute("value");
}

// --- Checkboxes and radio buttons -------------------------------------------------

bool checked(const Element& input) {
    const FormControlState* state = input.form_state();
    if (state && state->has_checked) return state->checked;
    if (!input.has_attribute("checked")) return false;
    if (!is_html(input, "input") || input_type(input) != "radio") return true;
    // Several radio buttons of one group marked `checked` in the markup: the
    // last one is the one that is checked.
    bool after = false;
    for (const auto& member : radio_group(input)) {
        if (member.get() == &input) { after = true; continue; }
        if (!after) continue;
        const FormControlState* other = member->form_state();
        if (other && other->has_checked ? other->checked : member->has_attribute("checked")) return false;
    }
    return true;
}

void set_checked(Element& input, bool new_value, bool make_dirty) {
    const bool radio = is_html(input, "input") && input_type(input) == "radio";
    if (radio && new_value) {
        for (const auto& member : radio_group(input)) {
            if (member.get() == &input) continue;
            FormControlState& other = member->ensure_form_state();
            other.checked = false;
            other.has_checked = true;
        }
    }
    FormControlState& state = input.ensure_form_state();
    state.checked = new_value;
    state.has_checked = true;
    if (make_dirty) state.checked_dirty = true;
    input.mark_needs_layout();
    Node::bump_tree_version();
}

// --- select and option ------------------------------------------------------------

bool is_multiple_select(const Element& select) { return select.has_attribute("multiple"); }

std::vector<std::shared_ptr<Element>> select_options(const Element& select) {
    std::vector<std::shared_ptr<Element>> out;
    collect_options(select, out);
    return out;
}

std::vector<std::shared_ptr<Element>> selected_options(const Element& select) {
    std::vector<std::shared_ptr<Element>> out;
    auto options = select_options(select);
    if (is_multiple_select(select)) {
        for (const auto& option : options) if (raw_selected(*option)) out.push_back(option);
        return out;
    }
    const int index = single_selection(select, options);
    if (index >= 0) out.push_back(options[static_cast<std::size_t>(index)]);
    return out;
}

int selected_index(const Element& select) {
    auto options = select_options(select);
    if (is_multiple_select(select)) {
        for (std::size_t i = 0; i < options.size(); ++i) if (raw_selected(*options[i])) return static_cast<int>(i);
        return -1;
    }
    return single_selection(select, options);
}

void set_selected_index(Element& select, int index) {
    auto options = select_options(select);
    for (std::size_t i = 0; i < options.size(); ++i) {
        FormControlState& state = options[i]->ensure_form_state();
        state.selected = static_cast<int>(i) == index;
        state.has_selected = true;
        if (state.selected) state.selected_dirty = true;
    }
    FormControlState& state = select.ensure_form_state();
    if (index < 0 || index >= static_cast<int>(options.size())) {
        state.select_none = true;
        state.none_options.clear();
        for (const auto& option : options) state.none_options.push_back(option.get());
    } else {
        clear_none(select);
    }
    select.mark_needs_layout();
    Node::bump_tree_version();
}

std::shared_ptr<Element> option_select(const Element& option) {
    auto parent = option.parent();
    if (parent && parent->is_element() && is_html(static_cast<const Element&>(*parent), "optgroup")) parent = parent->parent();
    if (parent && parent->is_element() && is_html(static_cast<const Element&>(*parent), "select")) {
        return std::static_pointer_cast<Element>(parent);
    }
    return nullptr;
}

bool option_selected(const Element& option) {
    auto select = option_select(option);
    if (!select || is_multiple_select(*select)) return raw_selected(option);
    auto options = select_options(*select);
    const int index = single_selection(*select, options);
    return index >= 0 && options[static_cast<std::size_t>(index)].get() == &option;
}

void set_option_selected(Element& option, bool new_value) {
    auto select = option_select(option);
    if (select && !is_multiple_select(*select) && new_value) {
        for (const auto& other : select_options(*select)) {
            if (other.get() == &option) continue;
            FormControlState& state = other->ensure_form_state();
            state.selected = false;
            state.has_selected = true;
        }
    }
    FormControlState& state = option.ensure_form_state();
    state.selected = new_value;
    state.has_selected = true;
    state.selected_dirty = true;
    if (select) {
        // Unselecting the shown option of a drop-down selects the first one
        // again; choosing one ends "nothing selected".
        clear_none(*select);
        select->mark_needs_layout();
    }
    Node::bump_tree_version();
}

std::string option_text(const Element& option) {
    std::string text;
    for_each_descendant(option, [&](Node& node) {
        if (node.is_text()) {
            // Text inside a <script> in the option does not count.
            auto parent = node.parent();
            if (parent && parent->is_element() && static_cast<Element&>(*parent).tag_name() == "script") return true;
            text += node.text_content();
        }
        return true;
    });
    return strip_and_collapse(text);
}

std::string option_value(const Element& option) {
    if (const std::string* text = option.attribute("value")) return *text;
    return option_text(option);
}

std::string option_label(const Element& option) {
    if (const std::string* text = option.attribute("label")) {
        if (!text->empty()) return *text;
    }
    return option_text(option);
}

// --- Selector states --------------------------------------------------------------

bool matches_checked(const Element& element) {
    if (element.is_foreign()) return false;
    if (element.tag_name() == "input") {
        const std::string type = input_type(element);
        return (type == "checkbox" || type == "radio") && checked(element);
    }
    if (element.tag_name() == "option") return option_selected(element);
    return false;
}

bool can_be_disabled(const Element& element) {
    if (element.is_foreign()) return false;
    const std::string& tag = element.tag_name();
    return tag == "button" || tag == "input" || tag == "select" || tag == "textarea" || tag == "optgroup" ||
           tag == "option" || tag == "fieldset";
}

bool is_disabled(const Element& element) {
    if (!can_be_disabled(element)) return false;
    if (element.has_attribute("disabled")) return true;
    const std::string& tag = element.tag_name();
    if (tag == "option") return option_disabled(element);
    if (tag == "optgroup") return false;
    // Inside a disabled fieldset, except inside its first legend.
    const Node* below = &element;
    for (auto at = element.parent(); at; at = at->parent()) {
        if (at->is_element()) {
            const auto& up = static_cast<const Element&>(*at);
            if (is_html(up, "fieldset") && up.has_attribute("disabled")) {
                const Element* legend = first_legend(up);
                if (!(legend && (legend == below || is_descendant_of(element, *legend)))) return true;
            }
        }
        below = at.get();
    }
    return false;
}

bool can_be_required(const Element& element) {
    if (element.is_foreign()) return false;
    const std::string& tag = element.tag_name();
    return tag == "input" || tag == "select" || tag == "textarea";
}

bool is_required(const Element& element) {
    return can_be_required(element) && element.has_attribute("required");
}

bool is_read_write(const Element& element) {
    if (element.is_foreign()) return false;
    const std::string& tag = element.tag_name();
    if (tag == "textarea") return !element.has_attribute("readonly") && !is_disabled(element);
    if (tag == "input") {
        const std::string type = input_type(element);
        if (value_mode(type) != ValueMode::Value || type == "range" || type == "color") return false;
        return !element.has_attribute("readonly") && !is_disabled(element);
    }
    if (const std::string* editable = element.attribute("contenteditable")) {
        return lower(*editable) != "false";
    }
    return false;
}

bool placeholder_shown(const Element& element) {
    if (element.is_foreign() || !element.has_attribute("placeholder")) return false;
    if (element.tag_name() == "textarea") return value(element).empty();
    if (element.tag_name() != "input") return false;
    const std::string type = input_type(element);
    const bool takes_placeholder = type == "text" || type == "search" || type == "url" || type == "tel" ||
                                   type == "email" || type == "password" || type == "number";
    return takes_placeholder && value(element).empty();
}

int validity_for_selector(const Element& element) {
    if (element.is_foreign()) return 0;
    const std::string& tag = element.tag_name();
    if (tag == "form" || tag == "fieldset") return invalid_controls(element).empty() ? 1 : 2;
    if (!will_validate(element)) return 0;
    return validity(element).valid() ? 1 : 2;
}

// --- Validation -------------------------------------------------------------------

bool will_validate(const Element& control) {
    if (!is_submittable(control)) return false;
    if (is_disabled(control)) return false;
    if (ancestor(control, "datalist")) return false;
    const std::string& tag = control.tag_name();
    if (tag == "button") return button_type(control) == "submit";
    if (tag == "input") {
        const std::string type = input_type(control);
        if (type == "hidden" || type == "reset" || type == "button") return false;
        if (control.has_attribute("readonly")) return false;
    }
    if (tag == "textarea" && control.has_attribute("readonly")) return false;
    return true;
}

// Defined with the Decimal arithmetic further down, beside the range it
// judges by — the same code the sentence words its bounds from.
bool number_validity_in_decimal(const Element& control, const std::string& type,
                                const std::string& current, Validity& out);

Validity validity(const Element& control) {
    Validity out;
    if (!is_submittable(control)) return out;
    if (const FormControlState* state = control.form_state()) out.custom_error = !state->custom_validity.empty();
    const std::string& tag = control.tag_name();
    const bool required = control.has_attribute("required");

    if (tag == "select") {
        if (required) {
            auto selected = selected_options(control);
            if (selected.empty()) {
                out.value_missing = true;
            } else if (!is_multiple_select(control)) {
                // The placeholder label option: the first option, a child of
                // the select, with an empty value.
                auto options = select_options(control);
                if (!options.empty() && selected.front() == options.front() &&
                    options.front()->parent().get() == &control && option_value(*options.front()).empty()) {
                    out.value_missing = true;
                }
            }
        }
        return out;
    }
    if (tag == "textarea") {
        // Chromium and jsdom both raise valueMissing for a required-empty
        // textarea unless the control itself is disabled or readonly — a
        // fieldset-disabled textarea included (probed in phase 1336).
        const bool barred = is_disabled(control) || control.has_attribute("readonly");
        if (!barred) out.value_missing = required && value(control).empty();
        return out;
    }
    if (tag != "input") return out;

    const std::string type = input_type(control);
    if (type == "checkbox") {
        out.value_missing = required && !checked(control);
        return out;
    }
    if (type == "radio") {
        bool group_required = false, any_checked = false;
        for (const auto& member : radio_group(control)) {
            group_required = group_required || member->has_attribute("required");
            any_checked = any_checked || checked(*member);
        }
        out.value_missing = group_required && !any_checked;
        return out;
    }
    if (type == "file") {
        out.value_missing = required;
        return out;
    }
    if (value_mode(type) != ValueMode::Value) return out;

    const std::string current = input_value(control, type);
    // Value-mode text: the references raise valueMissing only for an enabled,
    // non-readonly control (checkbox/radio/file/select raise regardless, and
    // are handled in their own branches above).
    const bool barred = is_disabled(control) || control.has_attribute("readonly");
    if (!barred && required && current.empty() && type != "range" && type != "color") out.value_missing = true;
    if (current.empty()) return out;

    if (type == "email") {
        if (control.has_attribute("multiple")) {
            std::size_t start = 0;
            while (start <= current.size()) {
                std::size_t comma = current.find(',', start);
                if (comma == std::string::npos) comma = current.size();
                if (!is_valid_email(strip(current.substr(start, comma - start)))) out.type_mismatch = true;
                start = comma + 1;
            }
        } else {
            out.type_mismatch = !is_valid_email(current);
        }
    } else if (type == "url") {
        out.type_mismatch = !is_absolute_url(current);
    }

    const bool takes_pattern = type == "text" || type == "search" || type == "url" || type == "tel" ||
                               type == "email" || type == "password";
    if (takes_pattern && pattern_matcher) {
        if (const std::string* pattern = control.attribute("pattern")) {
            out.pattern_mismatch = !pattern_matcher(*pattern, current);
        }
    }

    if (is_steppable_type(type)) {
        // `number` and `range` are judged in Decimal, as Chromium's
        // StepRange judges them (Phase 1478): the double path below lost the
        // digit at the edges Phase 1436 measured — `1e-324` against a
        // `1e-323` step is a quotient of 0.1 in Decimal and 0 in double, and
        // a bound written `39.e0` never reached the comparison at all. The
        // range is the one the sentence below this function already words
        // from (`number_step_range`), so the flags and the message agree.
        // The date/time family keeps the double path: its values are counts
        // of days and milliseconds a double holds exactly.
        if ((type == "number" || type == "range") &&
            number_validity_in_decimal(control, type, current, out)) {
            return out;
        }
        double number = 0;
        if (parse_type_value(type, current, number)) {
            double min = 0, max = 0;
            const bool has_min = has_attr_type_value(control, "min", type, min);
            const bool has_max = has_attr_type_value(control, "max", type, max);
            if (type == "time" && has_min && has_max && min > max) {
                if (number < min && number > max) {
                    out.range_underflow = true;
                    out.range_overflow = true;
                }
            } else {
                if (has_min && number < min) out.range_underflow = true;
                if (has_max && number > max) out.range_overflow = true;
            }
            const double step = step_of(control, type);
            if (step > 0) {
                const double steps = (number - step_base(control, type)) / step;
                if (std::fabs(steps - std::round(steps)) > 1e-9 * std::max(1.0, std::fabs(steps))) out.step_mismatch = true;
            }
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// The sentence Chromium writes for a validity flag.
//
// Measured control by control against Chromium 158 (en-US) in Phase 1436; the
// sentences below are that browser's, and its own number text is what a bound
// or a stepped value is printed in. Which controls are valid is not decided
// here: `validity()` above stays the only judge of that, and this file only
// words what it found.

// A bound or stepped value is printed in blink::Decimal's text, not in
// JavaScript's Number→string: `min="1e3"` answers `1e+3` where `min="1000"`
// answers `1000`, because the literal's own coefficient and exponent are kept,
// rounded to 15 significant digits when the exponent is negative, and printed
// in decimal only while the exponent is at most zero and the value at least
// 1e-7. The two nearest values of a step are computed in this arithmetic, so
// the operations are here as well.
struct Decimal {
    int sign = 1;
    bool nan = false;
    bool infinite = false;
    int exponent = 0;
    std::uint64_t coefficient = 0;
};

constexpr int kDecimalExponentMax = 1023;
constexpr int kDecimalExponentMin = -1023;
constexpr int kDecimalPrecision = 18;
constexpr std::uint64_t kDecimalMaxCoefficient = 999999999999999999ULL;
constexpr int kDecimalSignificantDigits = 15; // DBL_DIG

int decimal_digits(std::uint64_t value) {
    int count = 0;
    std::uint64_t power = 1;
    while (value >= power) {
        ++count;
        if (power >= std::numeric_limits<std::uint64_t>::max() / 10) break;
        power *= 10;
    }
    return count;
}

std::uint64_t decimal_scale_down(std::uint64_t value, int digits) {
    while (digits-- > 0 && value) value /= 10;
    return value;
}

std::uint64_t decimal_scale_up(std::uint64_t value, int digits) {
    while (digits-- > 0) value *= 10;
    return value;
}

Decimal decimal_make(int sign, int exponent, std::uint64_t coefficient) {
    Decimal out;
    if (exponent >= kDecimalExponentMin && exponent <= kDecimalExponentMax) {
        while (coefficient > kDecimalMaxCoefficient) {
            coefficient /= 10;
            ++exponent;
        }
    }
    if (exponent > kDecimalExponentMax) {
        out.infinite = true;
        out.sign = sign;
        return out;
    }
    if (exponent < kDecimalExponentMin) return out;
    out.coefficient = coefficient;
    out.exponent = exponent;
    out.sign = coefficient ? sign : 1;
    return out;
}

Decimal decimal_nan() {
    Decimal out;
    out.nan = true;
    return out;
}

Decimal decimal_infinite(int sign) {
    Decimal out;
    out.infinite = true;
    out.sign = sign;
    return out;
}

bool decimal_is_finite(const Decimal& value) { return !value.nan && !value.infinite; }

bool decimal_is_zero(const Decimal& value) { return decimal_is_finite(value) && value.coefficient == 0; }

Decimal decimal_int(std::int64_t value) {
    const bool negative = value < 0;
    const std::uint64_t magnitude =
        negative ? static_cast<std::uint64_t>(-(value + 1)) + 1 : static_cast<std::uint64_t>(value);
    return decimal_make(negative ? -1 : 1, 0, magnitude);
}

Decimal decimal_negated(const Decimal& value) {
    if (value.nan) return value;
    Decimal out = value;
    out.sign = -out.sign;
    if (out.coefficient == 0) out.sign = 1;
    return out;
}

// The literal's own coefficient and exponent, as blink::Decimal reads it: at
// most eighteen significant digits, digits past that only move the exponent.
Decimal decimal_from_string(const std::string& text) {
    enum State { Start, Sign, Zero, Digits, Dot, DotDigits, Exponent, ExponentSign, ExponentDigits };
    State state = Start;
    int sign = 1;
    int exponent = 0;
    int exponent_sign = 1;
    int digits = 0;
    int digits_after_dot = 0;
    int extra_digits = 0;
    std::uint64_t accumulator = 0;
    for (const char ch : text) {
        switch (state) {
            case Digits:
                if (ch >= '0' && ch <= '9') {
                    if (digits < kDecimalPrecision) {
                        ++digits;
                        accumulator = accumulator * 10 + static_cast<std::uint64_t>(ch - '0');
                    } else {
                        ++extra_digits;
                    }
                    break;
                }
                if (ch == '.') { state = Dot; break; }
                if (ch == 'e' || ch == 'E') { state = Exponent; break; }
                return decimal_nan();
            case Dot:
            case DotDigits:
                if (ch >= '0' && ch <= '9') {
                    if (digits < kDecimalPrecision) {
                        ++digits;
                        ++digits_after_dot;
                        accumulator = accumulator * 10 + static_cast<std::uint64_t>(ch - '0');
                    }
                    state = DotDigits;
                    break;
                }
                if (ch == 'e' || ch == 'E') { state = Exponent; break; }
                return decimal_nan();
            case Exponent:
                if (ch == '+') { exponent_sign = 1; state = ExponentSign; break; }
                if (ch == '-') { exponent_sign = -1; state = ExponentSign; break; }
                if (ch >= '0' && ch <= '9') { exponent = ch - '0'; state = ExponentDigits; break; }
                return decimal_nan();
            case ExponentDigits:
                if (ch >= '0' && ch <= '9') {
                    exponent = exponent * 10 + (ch - '0');
                    if (exponent > kDecimalExponentMax + kDecimalPrecision) {
                        if (accumulator) {
                            return exponent_sign < 0 ? decimal_make(1, 0, 0) : decimal_infinite(sign);
                        }
                        return decimal_make(sign, 0, 0);
                    }
                    state = ExponentDigits;
                    break;
                }
                return decimal_nan();
            case ExponentSign:
                if (ch >= '0' && ch <= '9') { exponent = ch - '0'; state = ExponentDigits; break; }
                return decimal_nan();
            case Sign:
                if (ch >= '1' && ch <= '9') {
                    accumulator = static_cast<std::uint64_t>(ch - '0');
                    digits = 1;
                    state = Digits;
                    break;
                }
                if (ch == '0') { state = Zero; break; }
                if (ch == '.') { state = Dot; break; }
                return decimal_nan();
            case Start:
                if (ch >= '1' && ch <= '9') {
                    accumulator = static_cast<std::uint64_t>(ch - '0');
                    digits = 1;
                    state = Digits;
                    break;
                }
                if (ch == '-') { sign = -1; state = Sign; break; }
                if (ch == '+') { sign = 1; state = Sign; break; }
                if (ch == '0') { state = Zero; break; }
                if (ch == '.') { state = Dot; break; }
                return decimal_nan();
            case Zero:
                if (ch == '0') break;
                if (ch >= '1' && ch <= '9') {
                    accumulator = static_cast<std::uint64_t>(ch - '0');
                    digits = 1;
                    state = Digits;
                    break;
                }
                if (ch == '.') { state = Dot; break; }
                if (ch == 'e' || ch == 'E') { state = Exponent; break; }
                return decimal_nan();
        }
    }
    if (state == Zero) return decimal_make(sign, 0, 0);
    if (state != Digits && state != ExponentDigits && state != DotDigits) return decimal_nan();
    int result_exponent = exponent * exponent_sign - digits_after_dot + extra_digits;
    if (result_exponent < kDecimalExponentMin) return decimal_make(1, 0, 0);
    const int overflow = result_exponent - kDecimalExponentMax + 1;
    if (overflow > 0) {
        if (overflow + digits - digits_after_dot > kDecimalPrecision) return decimal_infinite(sign);
        accumulator = decimal_scale_up(accumulator, overflow);
        result_exponent -= overflow;
    }
    return decimal_make(sign, result_exponent, accumulator);
}

std::string decimal_to_string(const Decimal& value) {
    if (value.infinite) return value.sign < 0 ? "-Infinity" : "Infinity";
    if (value.nan) return "NaN";
    std::string out;
    if (value.sign < 0 && value.coefficient) out += '-';
    int original_exponent = value.exponent;
    std::uint64_t coefficient = value.coefficient;
    if (original_exponent < 0) {
        std::uint64_t last_digit = 0;
        while (decimal_digits(coefficient) > kDecimalSignificantDigits) {
            last_digit = coefficient % 10;
            coefficient /= 10;
            ++original_exponent;
        }
        if (last_digit >= 5) ++coefficient;
        while (original_exponent < 0 && coefficient && coefficient % 10 == 0) {
            coefficient /= 10;
            ++original_exponent;
        }
    }
    const std::string digits = std::to_string(coefficient);
    int length = static_cast<int>(digits.size());
    const int adjusted_exponent = original_exponent + length - 1;
    if (original_exponent <= 0 && adjusted_exponent >= -6) {
        if (original_exponent == 0) {
            out += digits;
            return out;
        }
        if (adjusted_exponent >= 0) {
            for (int i = 0; i < length; ++i) {
                out += digits[static_cast<std::size_t>(i)];
                if (i == adjusted_exponent) out += '.';
            }
            return out;
        }
        out += "0.";
        for (int i = adjusted_exponent + 1; i < 0; ++i) out += '0';
        out += digits;
        return out;
    }
    out += digits[0];
    while (length >= 2 && digits[static_cast<std::size_t>(length - 1)] == '0') --length;
    if (length >= 2) {
        out += '.';
        for (int i = 1; i < length; ++i) out += digits[static_cast<std::size_t>(i)];
    }
    if (adjusted_exponent) {
        out += adjusted_exponent < 0 ? "e" : "e+";
        out += std::to_string(adjusted_exponent);
    }
    return out;
}

struct AlignedDecimal {
    int exponent = 0;
    std::uint64_t lhs = 0;
    std::uint64_t rhs = 0;
};

AlignedDecimal decimal_align(const Decimal& lhs, const Decimal& rhs) {
    AlignedDecimal out;
    const int lhs_exponent = lhs.exponent;
    const int rhs_exponent = rhs.exponent;
    out.exponent = std::min(lhs_exponent, rhs_exponent);
    std::uint64_t lhs_coefficient = lhs.coefficient;
    std::uint64_t rhs_coefficient = rhs.coefficient;
    if (lhs_exponent > rhs_exponent) {
        const int lhs_digit_count = decimal_digits(lhs_coefficient);
        if (lhs_digit_count) {
            const int shift = lhs_exponent - rhs_exponent;
            const int overflow = lhs_digit_count + shift - kDecimalPrecision;
            if (overflow <= 0) {
                lhs_coefficient = decimal_scale_up(lhs_coefficient, shift);
            } else {
                lhs_coefficient = decimal_scale_up(lhs_coefficient, shift - overflow);
                rhs_coefficient = decimal_scale_down(rhs_coefficient, overflow);
                out.exponent += overflow;
            }
        }
    } else if (lhs_exponent < rhs_exponent) {
        const int rhs_digit_count = decimal_digits(rhs_coefficient);
        if (rhs_digit_count) {
            const int shift = rhs_exponent - lhs_exponent;
            const int overflow = rhs_digit_count + shift - kDecimalPrecision;
            if (overflow <= 0) {
                rhs_coefficient = decimal_scale_up(rhs_coefficient, shift);
            } else {
                rhs_coefficient = decimal_scale_up(rhs_coefficient, shift - overflow);
                lhs_coefficient = decimal_scale_down(lhs_coefficient, overflow);
                out.exponent += overflow;
            }
        }
    }
    out.lhs = lhs_coefficient;
    out.rhs = rhs_coefficient;
    return out;
}

Decimal decimal_add(const Decimal& lhs, const Decimal& rhs) {
    if (!decimal_is_finite(lhs) || !decimal_is_finite(rhs)) {
        if (lhs.nan) return lhs;
        if (rhs.nan) return rhs;
        if (lhs.infinite && rhs.infinite) return lhs.sign == rhs.sign ? lhs : decimal_nan();
        return lhs.infinite ? lhs : rhs;
    }
    const AlignedDecimal aligned = decimal_align(lhs, rhs);
    if (lhs.sign == rhs.sign) {
        const std::uint64_t sum = aligned.lhs + aligned.rhs;
        return decimal_make(lhs.sign, aligned.exponent, sum);
    }
    if (aligned.lhs >= aligned.rhs) return decimal_make(lhs.sign, aligned.exponent, aligned.lhs - aligned.rhs);
    return decimal_make(rhs.sign, aligned.exponent, aligned.rhs - aligned.lhs);
}

Decimal decimal_sub(const Decimal& lhs, const Decimal& rhs) {
    if (!decimal_is_finite(lhs) || !decimal_is_finite(rhs)) {
        if (lhs.nan) return lhs;
        if (rhs.nan) return rhs;
        if (lhs.infinite && rhs.infinite) return lhs.sign == rhs.sign ? decimal_nan() : lhs;
        if (lhs.infinite) return lhs;
        return decimal_infinite(-rhs.sign);
    }
    return decimal_add(lhs, decimal_negated(rhs));
}

Decimal decimal_mul(const Decimal& lhs, const Decimal& rhs) {
    const int sign = lhs.sign == rhs.sign ? 1 : -1;
    if (!decimal_is_finite(lhs) || !decimal_is_finite(rhs)) {
        if (lhs.nan || rhs.nan) return decimal_nan();
        if (decimal_is_zero(lhs) || decimal_is_zero(rhs)) return decimal_nan();
        return decimal_infinite(sign);
    }
    unsigned __int128 product = static_cast<unsigned __int128>(lhs.coefficient) * rhs.coefficient;
    int result_exponent = lhs.exponent + rhs.exponent;
    while (product > std::numeric_limits<std::uint64_t>::max()) {
        product /= 10;
        ++result_exponent;
    }
    return decimal_make(sign, result_exponent, static_cast<std::uint64_t>(product));
}

Decimal decimal_div(const Decimal& lhs, const Decimal& rhs) {
    const int sign = lhs.sign == rhs.sign ? 1 : -1;
    if (!decimal_is_finite(lhs) || !decimal_is_finite(rhs)) {
        if (lhs.nan || rhs.nan) return decimal_nan();
        if (lhs.infinite && rhs.infinite) return decimal_nan();
        if (lhs.infinite) return decimal_infinite(sign);
        return decimal_make(sign, 0, 0);
    }
    if (decimal_is_zero(rhs)) return decimal_is_zero(lhs) ? decimal_nan() : decimal_infinite(sign);
    int result_exponent = lhs.exponent - rhs.exponent;
    if (decimal_is_zero(lhs)) return decimal_make(sign, result_exponent, 0);
    std::uint64_t remainder = lhs.coefficient;
    const std::uint64_t divisor = rhs.coefficient;
    std::uint64_t result = 0;
    for (;;) {
        while (remainder < divisor && result < kDecimalMaxCoefficient / 10) {
            remainder *= 10;
            result *= 10;
            --result_exponent;
        }
        if (remainder < divisor) break;
        const std::uint64_t quotient = remainder / divisor;
        if (result > kDecimalMaxCoefficient - quotient) break;
        result += quotient;
        remainder %= divisor;
        if (!remainder) break;
    }
    if (remainder > divisor / 2) ++result;
    return decimal_make(sign, result_exponent, result);
}

bool decimal_is_multiple_of_powers(std::uint64_t coefficient, int count) {
    return !coefficient || !(coefficient % decimal_scale_up(1, count));
}

// Half away from zero.
Decimal decimal_round(const Decimal& value) {
    if (!decimal_is_finite(value) || value.exponent >= 0) return value;
    std::uint64_t result = value.coefficient;
    const int digit_count = decimal_digits(result);
    const int drop = -value.exponent;
    if (digit_count < drop) return decimal_make(1, 0, 0);
    result = decimal_scale_down(result, drop - 1);
    if (result % 10 >= 5) result += 10;
    result /= 10;
    return decimal_make(value.sign, 0, result);
}

Decimal decimal_floor(const Decimal& value) {
    if (!decimal_is_finite(value) || value.exponent >= 0) return value;
    std::uint64_t result = value.coefficient;
    const int digit_count = decimal_digits(result);
    const int drop = -value.exponent;
    if (digit_count < drop) return value.sign < 0 ? decimal_int(-1) : decimal_make(1, 0, 0);
    result = decimal_scale_down(result, drop);
    if (value.sign < 0 && !decimal_is_multiple_of_powers(value.coefficient, drop)) ++result;
    return decimal_make(value.sign, 0, result);
}

Decimal decimal_ceil(const Decimal& value) {
    if (!decimal_is_finite(value) || value.exponent >= 0) return value;
    std::uint64_t result = value.coefficient;
    const int digit_count = decimal_digits(result);
    const int drop = -value.exponent;
    if (digit_count <= drop) return value.sign > 0 ? decimal_int(1) : decimal_make(1, 0, 0);
    result = decimal_scale_down(result, drop);
    if (value.sign > 0 && !decimal_is_multiple_of_powers(value.coefficient, drop)) ++result;
    return decimal_make(value.sign, 0, result);
}

// -1, 0, 1, or 2 for unordered.
int decimal_compare(const Decimal& lhs, const Decimal& rhs) {
    const Decimal difference = decimal_sub(lhs, rhs);
    if (difference.nan) return 2;
    if (difference.infinite) return difference.sign < 0 ? -1 : 1;
    if (!difference.coefficient) return 0;
    return difference.sign < 0 ? -1 : 1;
}

Decimal decimal_abs(const Decimal& value) {
    Decimal out = value;
    out.sign = 1;
    return out;
}

// Zero has no exponent in Chromium's number text: a computed candidate of 0 is
// `0`, not `0.0`.
std::string decimal_to_number_text(const Decimal& value) {
    if (decimal_is_zero(value)) return value.sign < 0 ? "-0" : "0";
    return decimal_to_string(value);
}

Decimal decimal_double_max() {
    static const Decimal value = decimal_from_string("1.7976931348623157e+308");
    return value;
}

// Chromium's a-number-is-too-small/large text prints the bound in the number's
// own text; a bound that is not a number literal of its own is printed from the
// value the engine parsed instead.
std::string number_text_of_literal(const std::string& literal) {
    if (literal.empty()) return {};
    const char first = literal[0];
    if (first != '-' && first != '.' && !(first >= '0' && first <= '9')) return {};
    const Decimal value = decimal_from_string(literal);
    if (!decimal_is_finite(value)) return {};
    const Decimal largest = decimal_double_max();
    if (decimal_compare(value, decimal_negated(largest)) < 0 || decimal_compare(value, largest) > 0) return {};
    return decimal_to_string(decimal_is_zero(value) ? decimal_make(1, 0, 0) : value);
}

std::string number_text_of_double(double value) {
    if (!std::isfinite(value)) return {};
    if (value == std::floor(value) && std::fabs(value) < 1e15) {
        return decimal_to_string(decimal_int(static_cast<std::int64_t>(value)));
    }
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.17g", value);
    return decimal_to_string(decimal_from_string(buffer));
}

std::string two_digits(int value) {
    char buffer[8];
    std::snprintf(buffer, sizeof(buffer), "%02d", value);
    return buffer;
}

const char* month_name(unsigned month) {
    static const char* const names[] = {"January", "February", "March", "April", "May", "June", "July",
                                        "August", "September", "October", "November", "December"};
    return month >= 1 && month <= 12 ? names[month - 1] : "";
}

// The narrow no-break space Chromium puts before the meridiem (U+202F).
const char* const kMeridiemSpace = "\xe2\x80\xaf";

std::string clock_text(int hour, int minute, int second, int millisecond, bool with_seconds, bool with_milliseconds) {
    const int hour12 = hour % 12 == 0 ? 12 : hour % 12;
    std::string out = std::to_string(hour12) + ":" + two_digits(minute);
    if (with_seconds) {
        out += ":" + two_digits(second);
        if (with_milliseconds) {
            char buffer[8];
            std::snprintf(buffer, sizeof(buffer), ".%03d", millisecond);
            out += buffer;
        }
    }
    out += kMeridiemSpace;
    out += hour < 12 ? "AM" : "PM";
    return out;
}

// A temporal value as Chromium serializes it. The step decides whether seconds
// are part of the shape at all, and a nonzero second or millisecond puts them
// back: `min="09:00:00.5"` answers `9:00:00.500 AM` even at the default step.
std::string serialize_temporal(const std::string& type, std::int64_t value, bool has_step, std::int64_t step) {
    int format = 0; // 0: no seconds, 1: seconds, 2: milliseconds
    if (has_step) {
        if (step % 1000 != 0) format = 2;
        else if (step % 60000 != 0) format = 1;
    }
    if (type == "month") return format_month_count(value);
    const std::int64_t days = floor_div_i64(value, 86400000);
    const std::int64_t day_ms = floor_mod_i64(value, 86400000);
    const int total_seconds = static_cast<int>(day_ms / 1000);
    const int second = total_seconds % 60;
    const int millisecond = static_cast<int>(day_ms % 1000);
    if (millisecond != 0) format = 2;
    else if (format == 0 && second != 0) format = 1;
    std::string clock = two_digits(total_seconds / 3600) + ":" + two_digits((total_seconds / 60) % 60);
    if (format >= 1) clock += ":" + two_digits(second);
    if (format >= 2 && millisecond != 0) {
        char buffer[8];
        std::snprintf(buffer, sizeof(buffer), ".%03d", millisecond);
        clock += buffer;
    }
    if (type == "date") return format_date_days(days);
    if (type == "week") return format_week_days(days);
    if (type == "time") return clock;
    if (type == "datetime-local") {
        const std::string date = format_date_days(days);
        if (date.empty()) return {};
        return date + "T" + clock;
    }
    return {};
}

// The same value in the shape an en-US browser shows: `01/09/2020`, `9:00 AM`,
// `February 2020`, `Week 02, 2020`, `01/02/2020, 9:30 AM`.
std::string localize_temporal(const std::string& type, const std::string& iso) {
    if (iso.empty()) return {};
    const auto split_date = [](const std::string& text, std::string& year, std::string& month, std::string& day) {
        const auto first = text.find('-');
        if (first == std::string::npos) return false;
        year = text.substr(0, first);
        const auto second = text.find('-', first + 1);
        if (second == std::string::npos) {
            month = text.substr(first + 1);
            day.clear();
            return true;
        }
        month = text.substr(first + 1, second - first - 1);
        day = text.substr(second + 1);
        return true;
    };
    const auto split_clock = [](const std::string& text, int& hour, int& minute, int& second, int& millisecond,
                               bool& has_seconds, bool& has_milliseconds) {
        if (text.size() < 5) return false;
        hour = std::atoi(text.substr(0, 2).c_str());
        minute = std::atoi(text.substr(3, 2).c_str());
        second = 0;
        millisecond = 0;
        has_seconds = text.size() >= 8 && text[5] == ':';
        has_milliseconds = false;
        if (has_seconds) {
            second = std::atoi(text.substr(6, 2).c_str());
            const auto dot = text.find('.', 8);
            if (dot != std::string::npos) {
                has_milliseconds = true;
                std::string fraction = text.substr(dot + 1);
                while (fraction.size() < 3) fraction += '0';
                millisecond = std::atoi(fraction.substr(0, 3).c_str());
            }
        }
        return true;
    };
    std::string year, month, day;
    if (type == "date") {
        if (!split_date(iso, year, month, day)) return iso;
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%02d/%02d/%s", std::atoi(month.c_str()), std::atoi(day.c_str()),
                      year.c_str());
        return buffer;
    }
    if (type == "month") {
        if (!split_date(iso, year, month, day)) return iso;
        return std::string(month_name(static_cast<unsigned>(std::atoi(month.c_str())))) + " " + year;
    }
    if (type == "week") {
        const auto dash = iso.find("-W");
        if (dash == std::string::npos) return iso;
        return "Week " + iso.substr(dash + 2) + ", " + iso.substr(0, dash);
    }
    if (type == "time") {
        int hour = 0, minute = 0, second = 0, millisecond = 0;
        bool has_seconds = false, has_milliseconds = false;
        if (!split_clock(iso, hour, minute, second, millisecond, has_seconds, has_milliseconds)) return iso;
        return clock_text(hour, minute, second, millisecond, has_seconds, has_milliseconds);
    }
    if (type == "datetime-local") {
        const auto t = iso.find('T');
        if (t == std::string::npos) return iso;
        const std::string date = localize_temporal("date", iso.substr(0, t));
        const std::string clock = localize_temporal("time", iso.substr(t + 1));
        if (date.empty() || clock.empty()) return iso;
        return date + ", " + clock;
    }
    return iso;
}

// A RFC 3492 punycode label, decoded; false when the label is not punycode.
bool punycode_decode(const std::string& input, std::string& out) {
    constexpr std::uint32_t kBase = 36, kTMin = 1, kTMax = 26, kSkew = 38, kDamp = 700;
    std::vector<std::uint32_t> output;
    const auto find_delimiter = input.rfind('-');
    std::size_t position = 0;
    if (find_delimiter != std::string::npos) {
        for (std::size_t i = 0; i < find_delimiter; ++i) {
            const unsigned char c = static_cast<unsigned char>(input[i]);
            if (c >= 0x80) return false;
            output.push_back(c);
        }
        position = find_delimiter + 1;
    }
    std::uint32_t n = 128, i = 0, bias = 72;
    const auto digit_value = [](unsigned char c) -> int {
        if (c >= '0' && c <= '9') return c - '0' + 26;
        if (c >= 'a' && c <= 'z') return c - 'a';
        if (c >= 'A' && c <= 'Z') return c - 'A';
        return -1;
    };
    while (position < input.size()) {
        const std::uint32_t old_i = i;
        std::uint32_t weight = 1;
        for (std::uint32_t k = kBase;; k += kBase) {
            if (position >= input.size()) return false;
            const int digit = digit_value(static_cast<unsigned char>(input[position++]));
            if (digit < 0) return false;
            i += static_cast<std::uint32_t>(digit) * weight;
            const std::uint32_t threshold = k <= bias ? kTMin : (k >= bias + kTMax ? kTMax : k - bias);
            if (static_cast<std::uint32_t>(digit) < threshold) break;
            weight *= kBase - threshold;
        }
        const std::uint32_t length = static_cast<std::uint32_t>(output.size()) + 1;
        std::uint32_t delta = i - old_i;
        delta = old_i == 0 ? delta / kDamp : delta / 2;
        delta += delta / length;
        std::uint32_t k = 0;
        while (delta > ((kBase - kTMin) * kTMax) / 2) {
            delta /= kBase - kTMin;
            k += kBase;
        }
        bias = k + ((kBase - kTMin + 1) * delta) / (delta + kSkew);
        n += i / length;
        i %= length;
        output.insert(output.begin() + i, n);
        ++i;
    }
    out.clear();
    for (const std::uint32_t code_point : output) {
        if (code_point < 0x80) {
            out += static_cast<char>(code_point);
        } else if (code_point < 0x800) {
            out += static_cast<char>(0xC0 | (code_point >> 6));
            out += static_cast<char>(0x80 | (code_point & 0x3F));
        } else if (code_point < 0x10000) {
            out += static_cast<char>(0xE0 | (code_point >> 12));
            out += static_cast<char>(0x80 | ((code_point >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (code_point & 0x3F));
        } else if (code_point < 0x110000) {
            out += static_cast<char>(0xF0 | (code_point >> 18));
            out += static_cast<char>(0x80 | ((code_point >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((code_point >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (code_point & 0x3F));
        } else {
            return false;
        }
    }
    return true;
}

// The domain as a reader sees it: an `xn--` label is shown decoded, and a
// domain that does not map back to itself is shown as it stands — which is what
// a browser's IDN-to-Unicode does with every failure (a label that is not
// punycode, a character UTS #46 rejects, a label over 63 octets).
std::string domain_to_unicode(const std::string& domain) {
    // A leading dot or two is the root the reader wrote, not an empty label.
    std::size_t lead = 0;
    while (lead < domain.size() && domain[lead] == '.') ++lead;
    const std::string head = domain.substr(0, lead);
    const std::string rest = domain.substr(lead);
    std::string decoded;
    std::size_t start = 0;
    while (start <= rest.size()) {
        std::size_t dot = rest.find('.', start);
        if (dot == std::string::npos) dot = rest.size();
        const std::string label = rest.substr(start, dot - start);
        if (!decoded.empty()) decoded += '.';
        if (label.size() > 4 && label.compare(0, 4, "xn--") == 0) {
            std::string unicode_label;
            if (punycode_decode(label.substr(4), unicode_label) && !unicode_label.empty() &&
                unicode_label.front() != '-' && unicode_label.back() != '-' &&
                unicode_label.find("--", 2) == std::string::npos) {
                std::string ascii_again;
                if (domain_to_ascii(unicode_label, ascii_again, false) && lower(ascii_again) == lower(label)) {
                    decoded += unicode_label;
                    if (dot == domain.size()) break;
                    start = dot + 1;
                    continue;
                }
            }
            decoded += label;
        } else {
            decoded += label;
        }
        if (dot == rest.size()) break;
        start = dot + 1;
    }
    std::string round_trip;
    if (rest.empty() || !domain_to_ascii(decoded, round_trip, false) || lower(round_trip) != lower(rest)) {
        return domain;
    }
    return head + decoded;
}

// The address as Chromium shows it inside a sentence: decoded only when it is
// all ASCII and the domain carries an `xn--` label.
std::string email_display_address(const std::string& address) {
    for (const char c : address) {
        if (static_cast<unsigned char>(c) >= 0x80) return address;
    }
    const auto at = address.find('@');
    if (at == std::string::npos) return address;
    const std::string domain = address.substr(at + 1);
    if (domain.find("xn--") == std::string::npos) return address;
    return address.substr(0, at + 1) + domain_to_unicode(domain);
}

// One character (a whole code point, quoted as Chromium quotes it).
std::string code_point_at(const std::string& text, std::size_t index) {
    const unsigned char lead = static_cast<unsigned char>(text[index]);
    std::size_t length = 1;
    if (lead >= 0xF0) length = 4;
    else if (lead >= 0xE0) length = 3;
    else if (lead >= 0xC0) length = 2;
    if (index + length > text.size()) length = 1;
    return text.substr(index, length);
}

std::string value_missing_message(const Element& control) {
    const std::string& tag = control.tag_name();
    if (tag == "select") return "Please select an item in the list.";
    if (tag == "input") {
        const std::string type = input_type(control);
        if (type == "checkbox") return "Please check this box if you want to proceed.";
        if (type == "radio") return "Please select one of these options.";
        if (type == "file") {
            return control.has_attribute("multiple") ? "Please select one or more files." : "Please select a file.";
        }
    }
    return "Please fill out this field.";
}

bool local_part_character_is_valid(unsigned char c) {
    if (c >= 0x80) return false;
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return true;
    static const std::string extra = "!#$%&'*+/=?^_`{|}~.-";
    return extra.find(static_cast<char>(c)) != std::string::npos;
}

bool domain_character_is_valid(unsigned char c) {
    if (c >= 0x80) return false;
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return true;
    return c == '.' || c == '-';
}

bool dots_are_valid(const std::string& domain) {
    if (domain.empty()) return true;
    if (domain.front() == '.' || domain.back() == '.') return false;
    return domain.find("..") == std::string::npos;
}

std::string email_mismatch_message(const Element& control, const std::string& value) {
    const bool multiple = control.has_attribute("multiple");
    std::string invalid;
    bool found = false;
    if (!multiple) {
        if (is_valid_email(value)) return {};
        invalid = value;
        found = true;
    } else {
        std::size_t start = 0;
        while (start <= value.size()) {
            std::size_t comma = value.find(',', start);
            if (comma == std::string::npos) comma = value.size();
            const std::string token = strip(value.substr(start, comma - start));
            if (!is_valid_email(token)) {
                invalid = token;
                found = true;
                break;
            }
            if (comma == value.size()) break;
            start = comma + 1;
        }
    }
    if (!found) return {};
    if (invalid.empty()) return "Please enter a non-empty email address.";
    const auto at = invalid.find('@');
    if (at == std::string::npos) {
        return "Please include an '@' in the email address. '" + invalid + "' is missing an '@'.";
    }
    const std::string shown = email_display_address(invalid);
    if (at == 0) return "Please enter a part followed by '@'. '" + shown + "' is incomplete.";
    const std::string domain = invalid.substr(at + 1);
    if (domain.empty()) return "Please enter a part following '@'. '" + shown + "' is incomplete.";
    for (std::size_t i = 0; i < at; ++i) {
        if (!local_part_character_is_valid(static_cast<unsigned char>(invalid[i]))) {
            return "A part followed by '@' should not contain the symbol '" + code_point_at(invalid, i) + "'.";
        }
    }
    for (std::size_t i = 0; i < domain.size(); ++i) {
        if (!domain_character_is_valid(static_cast<unsigned char>(domain[i]))) {
            return "A part following '@' should not contain the symbol '" + code_point_at(domain, i) + "'.";
        }
    }
    if (!dots_are_valid(domain)) {
        const auto at_shown = shown.find('@');
        const std::string shown_domain = at_shown == std::string::npos ? shown : shown.substr(at_shown + 1);
        return "'.' is used at a wrong position in '" + shown_domain + "'.";
    }
    if (multiple) return "Please enter a comma separated list of email addresses.";
    return "Please enter an email address.";
}

std::string type_mismatch_message(const Element& control) {
    if (control.tag_name() != "input") return "Please enter a value of the right kind.";
    const std::string type = input_type(control);
    if (type == "url") return "Please enter a URL.";
    if (type == "email") return email_mismatch_message(control, input_value(control, type));
    return "Please enter a value of the right kind.";
}

// The two nearest values of a step: Chromium clamps the value into [min, max],
// rounds it to the step from the step base, and its neighbour is one step away.
struct NumberStepRange {
    Decimal base = decimal_int(0);
    Decimal step = decimal_int(1);
    Decimal minimum = decimal_negated(decimal_double_max());
    Decimal maximum = decimal_double_max();
    bool has_min = false;
    bool has_max = false;
};

NumberStepRange number_step_range(const Element& control, const std::string& type) {
    NumberStepRange range;
    if (type == "range") {
        range.minimum = decimal_int(0);
        range.maximum = decimal_int(100);
    }
    if (const std::string* text = control.attribute("min")) {
        const std::string parsed = number_text_of_literal(*text);
        if (!parsed.empty()) {
            range.minimum = decimal_from_string(*text);
            range.has_min = true;
        }
    }
    if (const std::string* text = control.attribute("max")) {
        const std::string parsed = number_text_of_literal(*text);
        if (!parsed.empty()) {
            range.maximum = decimal_from_string(*text);
            range.has_max = true;
        }
    }
    range.base = range.has_min ? range.minimum : decimal_int(0);
    if (!range.has_min) {
        if (const std::string* text = control.attribute("value")) {
            if (!number_text_of_literal(*text).empty()) range.base = decimal_from_string(*text);
        }
    }
    if (const std::string* text = control.attribute("step")) {
        if (lower(*text) != "any" && !text->empty()) {
            const std::string parsed = number_text_of_literal(*text);
            if (!parsed.empty()) {
                const Decimal step = decimal_from_string(*text);
                if (decimal_compare(step, decimal_int(0)) > 0) range.step = step;
            }
        }
    }
    return range;
}

// The range and step flags of a `number` or `range` control, judged in
// Decimal from the same `number_step_range` the sentence below words from:
// underflow and overflow against the literal bounds, and step mismatch by
// whether (value − base) / step is a whole number of steps, the quotient
// computed in Decimal and rounded half away from zero as `decimal_round`
// does. Returns false when the value is no finite Decimal, leaving the
// double path in `validity` to answer.
bool number_validity_in_decimal(const Element& control, const std::string& type,
                                const std::string& current, Validity& out) {
    const NumberStepRange range = number_step_range(control, type);
    const Decimal number_value = decimal_from_string(current);
    if (!decimal_is_finite(number_value)) return false;
    if (range.has_min && decimal_compare(number_value, range.minimum) < 0) out.range_underflow = true;
    if (range.has_max && decimal_compare(number_value, range.maximum) > 0) out.range_overflow = true;
    const std::string* step_text = control.attribute("step");
    const bool step_any = step_text && lower(*step_text) == "any";
    if (!step_any) {
        const Decimal quotient = decimal_div(decimal_sub(number_value, range.base), range.step);
        if (decimal_is_finite(quotient) && decimal_compare(quotient, decimal_round(quotient)) != 0) {
            out.step_mismatch = true;
        }
    }
    return true;
}

std::string number_bound_text(const Element& control, bool underflow) {
    const char* name = underflow ? "min" : "max";
    const std::string* text = control.attribute(name);
    if (text) {
        const std::string parsed = number_text_of_literal(*text);
        if (!parsed.empty()) return parsed;
    }
    double value = 0;
    if (text && parse_number(*text, value)) return number_text_of_double(value);
    return {};
}

Decimal decimal_from_double(double value) {
    if (!std::isfinite(value)) return decimal_nan();
    if (value == std::floor(value) && std::fabs(value) < 1e15) {
        return decimal_int(static_cast<std::int64_t>(value));
    }
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.17g", value);
    return decimal_from_string(buffer);
}

std::int64_t decimal_to_int64(const Decimal& value) {
    if (!decimal_is_finite(value)) return 0;
    const Decimal rounded = decimal_round(value);
    const std::string text = decimal_to_string(rounded);
    if (text.empty()) return 0;
    if (text.find('e') != std::string::npos) {
        const double approximate = std::strtod(text.c_str(), nullptr);
        if (approximate > 9.2e18) return std::numeric_limits<std::int64_t>::max();
        if (approximate < -9.2e18) return std::numeric_limits<std::int64_t>::min();
        return static_cast<std::int64_t>(approximate);
    }
    const double approximate = std::strtod(text.c_str(), nullptr);
    if (approximate > 9.2e18) return std::numeric_limits<std::int64_t>::max();
    if (approximate < -9.2e18) return std::numeric_limits<std::int64_t>::min();
    return static_cast<std::int64_t>(approximate);
}

// Chromium's message for a number or a range, in its own order: a range whose
// bounds cross, a value that cannot equal a bound the two of which are one, the
// bound a value falls past, and the two values a step allows.
std::string number_message(const Element& control, const std::string& current, const Validity& flags, bool range_type) {
    const std::string parsed_value = number_text_of_literal(current);
    if (parsed_value.empty()) return {};
    const Decimal value = decimal_from_string(current);
    if (!decimal_is_finite(value)) return {};
    const NumberStepRange range = number_step_range(control, range_type ? "range" : "number");
    if (decimal_compare(range.maximum, range.minimum) < 0) {
        return "Minimum value (" + decimal_to_number_text(range.minimum) + ") must be less than the maximum value (" +
               decimal_to_number_text(range.maximum) + ").";
    }
    if (decimal_compare(value, range.minimum) != 0 && decimal_compare(range.minimum, range.maximum) == 0) {
        return "Value must be " + decimal_to_number_text(range.minimum) + ".";
    }
    if (decimal_compare(value, range.minimum) < 0) {
        return "Value must be greater than or equal to " + decimal_to_number_text(range.minimum) + ".";
    }
    if (decimal_compare(value, range.maximum) > 0) {
        return "Value must be less than or equal to " + decimal_to_number_text(range.maximum) + ".";
    }
    if (!flags.step_mismatch) return {};
    Decimal in_range = decimal_compare(value, range.maximum) < 0 ? value : range.maximum;
    if (decimal_compare(in_range, range.minimum) < 0) in_range = range.minimum;
    const Decimal steps = decimal_round(decimal_div(decimal_sub(in_range, range.base), range.step));
    Decimal candidate = decimal_add(range.base, decimal_mul(steps, range.step));
    if (decimal_compare(candidate, range.maximum) > 0) {
        candidate = decimal_sub(candidate, range.step);
    } else if (decimal_compare(candidate, range.minimum) < 0) {
        candidate = decimal_add(candidate, range.step);
    }
    if (decimal_compare(candidate, range.minimum) < 0 || decimal_compare(candidate, range.maximum) > 0) {
        candidate = in_range;
    }
    const bool below = decimal_compare(candidate, value) < 0;
    const Decimal neighbour = below ? decimal_add(candidate, range.step) : decimal_sub(candidate, range.step);
    const bool neighbour_usable = decimal_is_finite(neighbour) &&
                                  decimal_compare(neighbour, range.minimum) >= 0 &&
                                  decimal_compare(neighbour, range.maximum) <= 0;
    if (!neighbour_usable) {
        return "Please enter a valid value. The nearest valid value is " + decimal_to_number_text(candidate) + ".";
    }
    Decimal low = candidate, high = neighbour;
    if (decimal_compare(low, high) > 0) {
        low = neighbour;
        high = candidate;
    }
    return "Please enter a valid value. The two nearest valid values are " + decimal_to_number_text(low) + " and " +
           decimal_to_number_text(high) + ".";
}

// A temporal control measures its value in its own unit: milliseconds since the
// epoch for date, week and datetime-local, milliseconds since midnight for time,
// and months since 1970 for month. Chromium bounds every one of them, and a
// bound that is not given is that type's own limit — which is why a `date` whose
// `max` is 0001-01-01 has one date in it.
struct TemporalStepRange {
    std::int64_t base = 0;
    std::int64_t step = 0;
    std::int64_t minimum = 0;
    std::int64_t maximum = 0;
    bool has_min = false;
    bool has_max = false;
    bool has_step = false;
    bool reversed = false;
};

std::int64_t temporal_default_minimum(const std::string& type) {
    if (type == "date" || type == "week" || type == "datetime-local") return -62135596800000LL; // 0001-01-01
    if (type == "month") return -23628;                                                         // 0001-01
    return 0;                                                                                    // time
}

std::int64_t temporal_default_maximum(const std::string& type) {
    if (type == "date" || type == "datetime-local") return 8640000000000000LL; // 275760-09-13
    if (type == "week") return 8639999568000000LL;                             // the Monday of its week
    if (type == "month") return 3285488;                                       // 275760-09
    return 86399999;                                                           // 23:59:59.999
}

std::int64_t temporal_step_unit(const Element& control, const std::string& type, bool& has_step) {
    const char* scale_text = type == "date"    ? "86400000"
                             : type == "week"  ? "604800000"
                             : (type == "time" || type == "datetime-local") ? "1000"
                                                                            : "1";
    const Decimal scale = decimal_from_string(scale_text);
    // 60 seconds where the type counts seconds, one unit everywhere else.
    Decimal step = decimal_int(type == "time" || type == "datetime-local" ? 60 : 1);
    const std::string* text = control.attribute("step");
    has_step = true;
    if (text) {
        if (lower(*text) == "any") {
            has_step = false;
            return 0;
        }
        if (!text->empty() && !number_text_of_literal(*text).empty()) {
            const Decimal parsed = decimal_from_string(*text);
            if (decimal_compare(parsed, decimal_int(0)) > 0) step = parsed;
        }
    }
    // Date, month and week round the written step, then scale it; time and
    // datetime-local scale it first and round the milliseconds.
    if (type == "date" || type == "month" || type == "week") {
        step = decimal_round(step);
        if (decimal_compare(step, decimal_int(1)) < 0) step = decimal_int(1);
        return decimal_to_int64(decimal_mul(step, scale));
    }
    step = decimal_mul(step, scale);
    step = decimal_round(step);
    if (decimal_compare(step, decimal_int(1)) < 0) step = decimal_int(1);
    return decimal_to_int64(step);
}

TemporalStepRange temporal_step_range(const Element& control, const std::string& type) {
    TemporalStepRange range;
    range.minimum = temporal_default_minimum(type);
    range.maximum = temporal_default_maximum(type);
    double parsed = 0;
    if (has_attr_type_value(control, "min", type, parsed)) {
        range.minimum = static_cast<std::int64_t>(parsed);
        range.has_min = true;
    }
    if (has_attr_type_value(control, "max", type, parsed)) {
        range.maximum = static_cast<std::int64_t>(parsed);
        range.has_max = true;
    }
    range.base = 0;
    if (type == "week") range.base = -259200000; // 1969-12-29, the Monday of 1970-W01
    if (range.has_min) {
        range.base = range.minimum;
    } else if (has_attr_type_value(control, "value", type, parsed)) {
        range.base = static_cast<std::int64_t>(parsed);
    }
    range.step = temporal_step_unit(control, type, range.has_step);
    range.reversed = (range.has_min || range.has_max) && type == "time" && range.maximum < range.minimum;
    return range;
}

std::int64_t round_half_away(std::int64_t numerator, std::int64_t denominator) {
    if (denominator == 0) return 0;
    const bool negative = (numerator < 0) != (denominator < 0);
    const std::uint64_t n = numerator < 0 ? static_cast<std::uint64_t>(-(numerator + 1)) + 1
                                          : static_cast<std::uint64_t>(numerator);
    const std::uint64_t d = denominator < 0 ? static_cast<std::uint64_t>(-(denominator + 1)) + 1
                                            : static_cast<std::uint64_t>(denominator);
    const std::uint64_t quotient = (n + d / 2) / d;
    return negative ? -static_cast<std::int64_t>(quotient) : static_cast<std::int64_t>(quotient);
}

// Chromium's message for a date, a time, a month, a week or a datetime-local, in
// the order its validity object reports them.
std::string temporal_message(const Element& control, const std::string& type, const std::string& current,
                             const Validity& flags) {
    double parsed = 0;
    if (!parse_type_value(type, current, parsed)) return {};
    const std::int64_t value = static_cast<std::int64_t>(parsed);
    const TemporalStepRange range = temporal_step_range(control, type);
    const auto text_of = [&](std::int64_t candidate) {
        return localize_temporal(type, serialize_temporal(type, candidate, range.has_step, range.step));
    };
    const bool numeric_type = type == "time";
    if (range.maximum < range.minimum && !range.reversed) {
        const std::string low = text_of(range.minimum);
        const std::string high = text_of(range.maximum);
        if (low.empty() || high.empty()) return {};
        return numeric_type ? "Minimum value (" + low + ") must be less than the maximum value (" + high + ")."
                            : "Minimum date (" + low + ") must come before Maximum date (" + high + ").";
    }
    if (range.reversed && value < range.minimum && value > range.maximum) {
        return "Value must be between " + text_of(range.minimum) + " and " + text_of(range.maximum) + ".";
    }
    if (value != range.minimum && range.minimum == range.maximum) {
        return "Value must be " + text_of(range.minimum) + ".";
    }
    if (value < range.minimum) return "Value must be " + text_of(range.minimum) + " or later.";
    if (value > range.maximum) return "Value must be " + text_of(range.maximum) + " or earlier.";
    if (!flags.step_mismatch || !range.has_step) return {};
    std::int64_t in_range = std::min(value, range.maximum);
    in_range = std::max(in_range, range.minimum);
    std::int64_t candidate = range.base + round_half_away(in_range - range.base, range.step) * range.step;
    if (candidate > range.maximum) candidate -= range.step;
    else if (candidate < range.minimum) candidate += range.step;
    if (candidate < range.minimum || candidate > range.maximum) candidate = in_range;
    const std::int64_t neighbour = candidate < value ? candidate + range.step : candidate - range.step;
    const bool neighbour_usable = neighbour >= range.minimum && neighbour <= range.maximum;
    if (!neighbour_usable) {
        return "Please enter a valid value. The nearest valid value is " + text_of(candidate) + ".";
    }
    std::int64_t low = candidate, high = neighbour;
    if (low > high) {
        low = neighbour;
        high = candidate;
    }
    return "Please enter a valid value. The two nearest valid values are " + text_of(low) + " and " + text_of(high) +
           ".";
}

bool is_steppable_message_type(const std::string& type) {
    return is_number_type(type) || type == "date" || type == "month" || type == "week" || type == "time" ||
           type == "datetime-local";
}

std::string validation_message(const Element& control) {
    if (!will_validate(control)) return std::string();
    const Validity v = validity(control);
    if (v.custom_error) {
        const FormControlState* state = control.form_state();
        return state ? state->custom_validity : std::string();
    }
    if (v.value_missing) return value_missing_message(control);
    if (v.type_mismatch) return type_mismatch_message(control);
    if (v.pattern_mismatch) return "Please match the requested format.";
    const std::string& tag = control.tag_name();
    if (tag != "input") return std::string();
    const std::string type = input_type(control);
    if (!is_steppable_message_type(type)) return std::string();
    const std::string current = input_value(control, type);
    if (current.empty()) return std::string();
    // A time whose `min` is later than its `max` is a range that crosses
    // midnight: Chromium reports the value valid and still words the sentence.
    const bool reversed_time = type == "time" && temporal_step_range(control, type).reversed;
    if (!reversed_time && !v.range_underflow && !v.range_overflow && !v.step_mismatch) return std::string();
    if (is_number_type(type)) return number_message(control, current, v, type == "range");
    return temporal_message(control, type, current, v);
}

std::vector<std::shared_ptr<Element>> invalid_controls(const Element& form_or_fieldset) {
    std::vector<std::shared_ptr<Element>> out;
    auto controls = is_html(form_or_fieldset, "form") ? form_controls(form_or_fieldset) : fieldset_controls(form_or_fieldset);
    for (const auto& control : controls) {
        if (will_validate(*control) && !validity(*control).valid()) out.push_back(control);
    }
    return out;
}

// --- Numbers & Date/Time ----------------------------------------------------------

bool parse_number(const std::string& text, double& out) {
    // -?digits(.digits?)?([eE][+-]?digits)? or -?.digits...
    // Chromium accepts a point with no fraction digits after it where digits
    // came before (`39.e0`, `1.e-5`, `4.E+198` — measured in Phase 1436):
    // a '.' demands a digit on one side of it, not specifically after it.
    std::size_t i = 0;
    const std::size_t n = text.size();
    if (i < n && text[i] == '-') ++i;
    std::size_t digits = 0;
    while (i < n && text[i] >= '0' && text[i] <= '9') { ++i; ++digits; }
    if (i < n && text[i] == '.') {
        ++i;
        std::size_t fraction = 0;
        while (i < n && text[i] >= '0' && text[i] <= '9') { ++i; ++fraction; }
        digits += fraction;
    }
    if (digits == 0) return false;
    if (i < n && (text[i] == 'e' || text[i] == 'E')) {
        ++i;
        if (i < n && (text[i] == '+' || text[i] == '-')) ++i;
        std::size_t exponent = 0;
        while (i < n && text[i] >= '0' && text[i] <= '9') { ++i; ++exponent; }
        if (exponent == 0) return false;
    }
    if (i != n) return false;
    out = std::strtod(text.c_str(), nullptr);
    return std::isfinite(out);
}

std::string number_to_string(double value) {
    if (value == 0) return "0";
    if (value == std::floor(value) && std::fabs(value) < 1e15) {
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%.0f", value);
        return buffer;
    }
    // The shortest text that reads back as the same number.
    char buffer[40];
    for (int precision = 1; precision <= 17; ++precision) {
        std::snprintf(buffer, sizeof(buffer), "%.*g", precision, value);
        if (std::strtod(buffer, nullptr) == value) break;
    }
    return buffer;
}

bool has_value_as_number(const std::string& type) { return is_steppable_type(type); }

bool has_value_as_date(const std::string& type) {
    return type == "date" || type == "month" || type == "week" || type == "time";
}

double value_as_number(const Element& input) {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    if (!is_html(input, "input")) return nan;
    const std::string type = input_type(input);
    if (!has_value_as_number(type)) return nan;
    double out = 0;
    if (!parse_type_value(type, input_value(input, type), out)) return nan;
    return out;
}

bool set_value_as_number(Element& input, double value) {
    if (!is_html(input, "input")) return false;
    const std::string type = input_type(input);
    if (!has_value_as_number(type)) return false;
    if (std::isnan(value)) {
        set_value(input, std::string());
        return true;
    }
    const std::string formatted = format_type_value(type, value);
    set_value(input, formatted);
    return true;
}

bool value_as_utc_ms(const Element& input, double& out) {
    if (!is_html(input, "input")) return false;
    const std::string type = input_type(input);
    if (!has_value_as_date(type)) return false;
    const std::string current = input_value(input, type);
    if (current.empty()) return false;
    if (type == "month") {
        int64_t y = 0; unsigned m = 0;
        if (!parse_month_parts(current, y, m)) return false;
        out = static_cast<double>(days_from_civil(y, m, 1)) * kMsPerDay;
        return true;
    }
    return parse_type_value(type, current, out);
}

bool set_value_as_utc_ms(Element& input, double ms) {
    if (!is_html(input, "input")) return false;
    const std::string type = input_type(input);
    if (!has_value_as_date(type)) return false;
    if (!std::isfinite(ms)) {
        set_value(input, std::string());
        return true;
    }
    if (type == "date") {
        const double days = std::floor(ms / kMsPerDay);
        if (std::fabs(days) > 1e8) { set_value(input, std::string()); return true; }
        set_value(input, format_date_days(static_cast<int64_t>(days)));
        return true;
    }
    if (type == "time") {
        const double trunc_ms = std::floor(ms);
        if (std::fabs(trunc_ms) > 1e15) { set_value(input, std::string()); return true; }
        set_value(input, format_time_ms(static_cast<int64_t>(trunc_ms)));
        return true;
    }
    if (type == "week") {
        const double days = std::floor(ms / kMsPerDay);
        if (std::fabs(days) > 1e8) { set_value(input, std::string()); return true; }
        set_value(input, format_week_days(static_cast<int64_t>(days)));
        return true;
    }
    if (type == "month") {
        const double days = std::floor(ms / kMsPerDay);
        if (std::fabs(days) > 1e8) { set_value(input, std::string()); return true; }
        int64_t y = 0; unsigned m = 0, d = 0;
        civil_from_days(static_cast<int64_t>(days), y, m, d);
        if (y < 1 || y > 275760) { set_value(input, std::string()); return true; }
        set_value(input, format_month_count((y - 1970) * 12 + static_cast<int64_t>(m) - 1));
        return true;
    }
    return false;
}

bool step(Element& input, int count) {
    if (!is_html(input, "input")) return false;
    const std::string type = input_type(input);
    if (!is_steppable_type(type)) return false;
    const double step_size = step_of(input, type);
    if (step_size <= 0) return false;
    double min = 0, max = 0;
    bool has_min = has_attr_type_value(input, "min", type, min);
    bool has_max = has_attr_type_value(input, "max", type, max);
    if (type == "range") {
        has_min = true;
        has_max = true;
        min = attr_number(input, "min", 0);
        max = attr_number(input, "max", 100);
    }
    if (has_min && has_max && min > max && type != "time") return true;
    const double base = step_base(input, type);
    double number = 0;
    if (!parse_type_value(type, input_value(input, type), number)) number = 0;

    const double steps = (number - base) / step_size;
    const bool aligned = std::fabs(steps - std::round(steps)) <= 1e-9 * std::max(1.0, std::fabs(steps));
    if (!aligned) {
        // Not on a step: go to the nearest one in the direction asked for.
        number = base + (count > 0 ? std::ceil(steps) : std::floor(steps)) * step_size;
    } else {
        number += count * step_size;
    }
    if (type == "time" && has_min && has_max && min > max) {
        // Wrap within 24h for reversed time range; clamp only into [min, 86400000) U [0, max].
        number = std::fmod(std::fmod(number, kMsPerDay) + kMsPerDay, kMsPerDay);
    } else {
        if (has_min && number < min) number = base + std::ceil((min - base) / step_size - 1e-9) * step_size;
        if (has_max && number > max) number = base + std::floor((max - base) / step_size + 1e-9) * step_size;
    }
    const std::string formatted = format_type_value(type, number);
    if (!formatted.empty() || is_number_type(type)) set_value(input, formatted);
    return true;
}

// --- Reset and submission ---------------------------------------------------------

void reset_control(Element& control) {
    if (control.is_foreign()) return;
    const std::string& tag = control.tag_name();
    FormControlState* state = control.form_state();
    if (tag == "input" || tag == "textarea" || tag == "output") {
        if (state) {
            state->value.clear();
            state->value_dirty = false;
            state->checked_dirty = false;
            state->has_checked = false;
            state->selection_set = false;
        }
    } else if (tag == "select") {
        for (const auto& option : select_options(control)) {
            if (FormControlState* option_state = option->form_state()) {
                option_state->has_selected = false;
                option_state->selected_dirty = false;
            }
        }
        clear_none(control);
    }
    control.mark_needs_layout();
    Node::bump_tree_version();
}

std::vector<Entry> entry_list(const Element& form, const Element* submitter) {
    std::vector<Entry> out;
    for (const auto& control : form_controls(form)) {
        const Element& field = *control;
        if (ancestor(field, "datalist") || is_disabled(field)) continue;
        const std::string& tag = field.tag_name();
        std::string type;
        if (tag == "input") type = input_type(field);
        const bool is_button = tag == "button" || type == "submit" || type == "reset" || type == "button" || type == "image";
        if (is_button && &field != submitter) continue;
        if ((type == "checkbox" || type == "radio") && !checked(field)) continue;
        if (tag == "fieldset" || tag == "output" || tag == "object") continue;
        const std::string name = field.get_attribute("name");
        if (name.empty()) continue;
        if (tag == "select") {
            for (const auto& option : selected_options(field)) {
                if (!option_disabled(*option)) out.push_back({name, option_value(*option), false});
            }
        } else if (type == "file") {
            out.push_back({name, std::string(), true});
        } else {
            out.push_back({name, value(field), false});
        }
    }
    return out;
}

void attribute_changed(Element& element, const std::string& name, bool had_old, const std::string& old_value) {
    if (element.is_foreign()) return;
    const std::string& tag = element.tag_name();
    FormControlState* state = element.form_state();
    if (tag == "input") {
        if (name == "checked") {
            // The attribute is the default; a box nobody has touched follows it.
            if (state && state->checked_dirty) return;
            if (state) state->has_checked = false;
            if (element.has_attribute("checked") && input_type(element) == "radio") {
                set_checked(element, true, false);
                element.ensure_form_state().has_checked = true;
            }
        } else if (name == "type") {
            // Changing the kind of control: what it holds moves between the
            // attribute and the state as the standard lays down.
            Element before("input");
            if (had_old) before.m_attributes["type"] = old_value;
            const ValueMode old_mode = value_mode(input_type(before));
            const ValueMode new_mode = value_mode(input_type(element));
            if (old_mode == new_mode) return;
            if (old_mode == ValueMode::Value && state && state->value_dirty && !state->value.empty() &&
                (new_mode == ValueMode::Default || new_mode == ValueMode::DefaultOn)) {
                const std::string keep = state->value;
                state->value.clear();
                state->value_dirty = false;
                element.set_attribute("value", keep);
            } else if (state && new_mode != ValueMode::Value) {
                state->value.clear();
                state->value_dirty = false;
            } else if (state && old_mode != ValueMode::Value && new_mode == ValueMode::Value) {
                state->value.clear();
                state->value_dirty = false;
            }
        }
    } else if (tag == "option" && name == "selected") {
        if (state && state->selected_dirty) return;
        if (state) state->has_selected = false;
        if (element.has_attribute("selected")) {
            if (auto select = option_select(element)) {
                clear_none(*select);
                if (!is_multiple_select(*select)) {
                    for (const auto& other : select_options(*select)) {
                        if (other.get() == &element) continue;
                        if (FormControlState* other_state = other->form_state()) {
                            if (other_state->has_selected && other_state->selected) other_state->selected = false;
                        }
                    }
                }
            }
        }
    }
}

} // namespace forms

// --- The shorthands on Element ---------------------------------------------------

std::string Element::value() const { return forms::value(*this); }
void Element::set_value(std::string val) { forms::set_value(*this, val); }
bool Element::checked() const {
    return m_tag_name == "option" ? forms::option_selected(*this) : forms::checked(*this);
}
void Element::set_checked(bool c) { forms::set_checked(*this, c); }
bool Element::disabled() const { return forms::is_disabled(*this); }

} // namespace litebird
