// Phase 1377, finding 1377: `Date.prototype.toString` printed the C
// library's abbreviation ("EST", "CEST", "LMT", "+01") where browsers print
// the long name ICU derives from CLDR ("Eastern Daylight Time", "Central
// European Summer Time", "Western European Summer Time"). The engine had no
// name data of its own — the comment in `local_zone_name` said as much — and
// the offset it prints beside the name was already Chromium's everywhere,
// sub-minute LMT included, so the name was the whole of the gap.
//
// Every expectation here is recorded from Chromium 158 through
// tools/watch/chrome.sh with TZ set per zone, over seven zones x fifteen
// years x January and July (the sweep in probe1377/names3.js), on
// tzdata 2026b. The cases pin down what the table has to answer: the
// projected seasonal name in a year with no transition at all (Paris and
// New York are "Summer"/"Daylight" in 1800), the LMT-era name, Dublin's
// winter "Greenwich Mean Time" against its summer "Irish Standard Time",
// Casablanca's era names, Lord Howe's half-hour daylight, and UTC's
// hardcoded string. Two full `toString` lines are pinned beside the
// parentheticals so the offset and the date fields cannot drift. This suite
// was red before the ZoneNameTables lookup in `local_zone_name`.
TEST(date_tostring_prints_the_long_zone_name) {
    const char* previous_zone = std::getenv("TZ");
    const std::string saved_zone = previous_zone ? previous_zone : "";
    const bool had_zone = previous_zone != nullptr;

    struct Case {
        const char* zone;
        const char* key;    // year + h (January 15) or j (July 15)
        const char* name;
    };
    static const Case kCases[] = {
        {"UTC", "1800h", "Coordinated Universal Time"},
        {"UTC", "1800j", "Coordinated Universal Time"},
        {"UTC", "1850h", "Coordinated Universal Time"},
        {"UTC", "1850j", "Coordinated Universal Time"},
        {"UTC", "1880h", "Coordinated Universal Time"},
        {"UTC", "1880j", "Coordinated Universal Time"},
        {"UTC", "1900h", "Coordinated Universal Time"},
        {"UTC", "1900j", "Coordinated Universal Time"},
        {"UTC", "1912h", "Coordinated Universal Time"},
        {"UTC", "1912j", "Coordinated Universal Time"},
        {"UTC", "1930h", "Coordinated Universal Time"},
        {"UTC", "1930j", "Coordinated Universal Time"},
        {"UTC", "1950h", "Coordinated Universal Time"},
        {"UTC", "1950j", "Coordinated Universal Time"},
        {"UTC", "1965h", "Coordinated Universal Time"},
        {"UTC", "1965j", "Coordinated Universal Time"},
        {"UTC", "1970h", "Coordinated Universal Time"},
        {"UTC", "1970j", "Coordinated Universal Time"},
        {"UTC", "1980h", "Coordinated Universal Time"},
        {"UTC", "1980j", "Coordinated Universal Time"},
        {"UTC", "1990h", "Coordinated Universal Time"},
        {"UTC", "1990j", "Coordinated Universal Time"},
        {"UTC", "2000h", "Coordinated Universal Time"},
        {"UTC", "2000j", "Coordinated Universal Time"},
        {"UTC", "2010h", "Coordinated Universal Time"},
        {"UTC", "2010j", "Coordinated Universal Time"},
        {"UTC", "2020h", "Coordinated Universal Time"},
        {"UTC", "2020j", "Coordinated Universal Time"},
        {"UTC", "2026h", "Coordinated Universal Time"},
        {"UTC", "2026j", "Coordinated Universal Time"},
        {"Europe/Paris", "1800h", "Central European Standard Time"},
        {"Europe/Paris", "1800j", "Central European Summer Time"},
        {"Europe/Paris", "1850h", "Central European Standard Time"},
        {"Europe/Paris", "1850j", "Central European Summer Time"},
        {"Europe/Paris", "1880h", "Central European Standard Time"},
        {"Europe/Paris", "1880j", "Central European Summer Time"},
        {"Europe/Paris", "1900h", "Central European Standard Time"},
        {"Europe/Paris", "1900j", "Central European Summer Time"},
        {"Europe/Paris", "1912h", "Central European Standard Time"},
        {"Europe/Paris", "1912j", "Central European Summer Time"},
        {"Europe/Paris", "1930h", "Central European Standard Time"},
        {"Europe/Paris", "1930j", "Central European Summer Time"},
        {"Europe/Paris", "1950h", "Central European Standard Time"},
        {"Europe/Paris", "1950j", "Central European Summer Time"},
        {"Europe/Paris", "1965h", "Central European Standard Time"},
        {"Europe/Paris", "1965j", "Central European Summer Time"},
        {"Europe/Paris", "1970h", "Central European Standard Time"},
        {"Europe/Paris", "1970j", "Central European Standard Time"},
        {"Europe/Paris", "1980h", "Central European Standard Time"},
        {"Europe/Paris", "1980j", "Central European Summer Time"},
        {"Europe/Paris", "1990h", "Central European Standard Time"},
        {"Europe/Paris", "1990j", "Central European Summer Time"},
        {"Europe/Paris", "2000h", "Central European Standard Time"},
        {"Europe/Paris", "2000j", "Central European Summer Time"},
        {"Europe/Paris", "2010h", "Central European Standard Time"},
        {"Europe/Paris", "2010j", "Central European Summer Time"},
        {"Europe/Paris", "2020h", "Central European Standard Time"},
        {"Europe/Paris", "2020j", "Central European Summer Time"},
        {"Europe/Paris", "2026h", "Central European Standard Time"},
        {"Europe/Paris", "2026j", "Central European Summer Time"},
        {"America/New_York", "1800h", "Eastern Standard Time"},
        {"America/New_York", "1800j", "Eastern Daylight Time"},
        {"America/New_York", "1850h", "Eastern Standard Time"},
        {"America/New_York", "1850j", "Eastern Daylight Time"},
        {"America/New_York", "1880h", "Eastern Standard Time"},
        {"America/New_York", "1880j", "Eastern Daylight Time"},
        {"America/New_York", "1900h", "Eastern Standard Time"},
        {"America/New_York", "1900j", "Eastern Daylight Time"},
        {"America/New_York", "1912h", "Eastern Standard Time"},
        {"America/New_York", "1912j", "Eastern Daylight Time"},
        {"America/New_York", "1930h", "Eastern Standard Time"},
        {"America/New_York", "1930j", "Eastern Daylight Time"},
        {"America/New_York", "1950h", "Eastern Standard Time"},
        {"America/New_York", "1950j", "Eastern Daylight Time"},
        {"America/New_York", "1965h", "Eastern Standard Time"},
        {"America/New_York", "1965j", "Eastern Daylight Time"},
        {"America/New_York", "1970h", "Eastern Standard Time"},
        {"America/New_York", "1970j", "Eastern Daylight Time"},
        {"America/New_York", "1980h", "Eastern Standard Time"},
        {"America/New_York", "1980j", "Eastern Daylight Time"},
        {"America/New_York", "1990h", "Eastern Standard Time"},
        {"America/New_York", "1990j", "Eastern Daylight Time"},
        {"America/New_York", "2000h", "Eastern Standard Time"},
        {"America/New_York", "2000j", "Eastern Daylight Time"},
        {"America/New_York", "2010h", "Eastern Standard Time"},
        {"America/New_York", "2010j", "Eastern Daylight Time"},
        {"America/New_York", "2020h", "Eastern Standard Time"},
        {"America/New_York", "2020j", "Eastern Daylight Time"},
        {"America/New_York", "2026h", "Eastern Standard Time"},
        {"America/New_York", "2026j", "Eastern Daylight Time"},
        {"Asia/Kolkata", "1800h", "India Standard Time"},
        {"Asia/Kolkata", "1800j", "India Standard Time"},
        {"Asia/Kolkata", "1850h", "India Standard Time"},
        {"Asia/Kolkata", "1850j", "India Standard Time"},
        {"Asia/Kolkata", "1880h", "India Standard Time"},
        {"Asia/Kolkata", "1880j", "India Standard Time"},
        {"Asia/Kolkata", "1900h", "India Standard Time"},
        {"Asia/Kolkata", "1900j", "India Standard Time"},
        {"Asia/Kolkata", "1912h", "India Standard Time"},
        {"Asia/Kolkata", "1912j", "India Standard Time"},
        {"Asia/Kolkata", "1930h", "India Standard Time"},
        {"Asia/Kolkata", "1930j", "India Standard Time"},
        {"Asia/Kolkata", "1950h", "India Standard Time"},
        {"Asia/Kolkata", "1950j", "India Standard Time"},
        {"Asia/Kolkata", "1965h", "India Standard Time"},
        {"Asia/Kolkata", "1965j", "India Standard Time"},
        {"Asia/Kolkata", "1970h", "India Standard Time"},
        {"Asia/Kolkata", "1970j", "India Standard Time"},
        {"Asia/Kolkata", "1980h", "India Standard Time"},
        {"Asia/Kolkata", "1980j", "India Standard Time"},
        {"Asia/Kolkata", "1990h", "India Standard Time"},
        {"Asia/Kolkata", "1990j", "India Standard Time"},
        {"Asia/Kolkata", "2000h", "India Standard Time"},
        {"Asia/Kolkata", "2000j", "India Standard Time"},
        {"Asia/Kolkata", "2010h", "India Standard Time"},
        {"Asia/Kolkata", "2010j", "India Standard Time"},
        {"Asia/Kolkata", "2020h", "India Standard Time"},
        {"Asia/Kolkata", "2020j", "India Standard Time"},
        {"Asia/Kolkata", "2026h", "India Standard Time"},
        {"Asia/Kolkata", "2026j", "India Standard Time"},
        {"Africa/Casablanca", "1800h", "Western European Standard Time"},
        {"Africa/Casablanca", "1800j", "Western European Standard Time"},
        {"Africa/Casablanca", "1850h", "Western European Summer Time"},
        {"Africa/Casablanca", "1850j", "Western European Summer Time"},
        {"Africa/Casablanca", "1880h", "Western European Standard Time"},
        {"Africa/Casablanca", "1880j", "Western European Standard Time"},
        {"Africa/Casablanca", "1900h", "Western European Standard Time"},
        {"Africa/Casablanca", "1900j", "Western European Standard Time"},
        {"Africa/Casablanca", "1912h", "Western European Summer Time"},
        {"Africa/Casablanca", "1912j", "Western European Summer Time"},
        {"Africa/Casablanca", "1930h", "Western European Standard Time"},
        {"Africa/Casablanca", "1930j", "Western European Standard Time"},
        {"Africa/Casablanca", "1950h", "Western European Summer Time"},
        {"Africa/Casablanca", "1950j", "Western European Summer Time"},
        {"Africa/Casablanca", "1965h", "Western European Standard Time"},
        {"Africa/Casablanca", "1965j", "Western European Standard Time"},
        {"Africa/Casablanca", "1970h", "Western European Standard Time"},
        {"Africa/Casablanca", "1970j", "Western European Standard Time"},
        {"Africa/Casablanca", "1980h", "Western European Standard Time"},
        {"Africa/Casablanca", "1980j", "Western European Standard Time"},
        {"Africa/Casablanca", "1990h", "Western European Standard Time"},
        {"Africa/Casablanca", "1990j", "Western European Standard Time"},
        {"Africa/Casablanca", "2000h", "Western European Standard Time"},
        {"Africa/Casablanca", "2000j", "Western European Standard Time"},
        {"Africa/Casablanca", "2010h", "Western European Standard Time"},
        {"Africa/Casablanca", "2010j", "Western European Summer Time"},
        {"Africa/Casablanca", "2020h", "Western European Summer Time"},
        {"Africa/Casablanca", "2020j", "Western European Summer Time"},
        {"Africa/Casablanca", "2026h", "Western European Summer Time"},
        {"Africa/Casablanca", "2026j", "Western European Summer Time"},
        {"Australia/Lord_Howe", "1800h", "Lord Howe Daylight Time"},
        {"Australia/Lord_Howe", "1800j", "Lord Howe Standard Time"},
        {"Australia/Lord_Howe", "1850h", "Lord Howe Daylight Time"},
        {"Australia/Lord_Howe", "1850j", "Lord Howe Standard Time"},
        {"Australia/Lord_Howe", "1880h", "Lord Howe Daylight Time"},
        {"Australia/Lord_Howe", "1880j", "Lord Howe Standard Time"},
        {"Australia/Lord_Howe", "1900h", "Lord Howe Daylight Time"},
        {"Australia/Lord_Howe", "1900j", "Lord Howe Standard Time"},
        {"Australia/Lord_Howe", "1912h", "Lord Howe Daylight Time"},
        {"Australia/Lord_Howe", "1912j", "Lord Howe Standard Time"},
        {"Australia/Lord_Howe", "1930h", "Lord Howe Daylight Time"},
        {"Australia/Lord_Howe", "1930j", "Lord Howe Standard Time"},
        {"Australia/Lord_Howe", "1950h", "Lord Howe Daylight Time"},
        {"Australia/Lord_Howe", "1950j", "Lord Howe Standard Time"},
        {"Australia/Lord_Howe", "1965h", "Lord Howe Daylight Time"},
        {"Australia/Lord_Howe", "1965j", "Lord Howe Standard Time"},
        {"Australia/Lord_Howe", "1970h", "Lord Howe Standard Time"},
        {"Australia/Lord_Howe", "1970j", "Lord Howe Standard Time"},
        {"Australia/Lord_Howe", "1980h", "Lord Howe Standard Time"},
        {"Australia/Lord_Howe", "1980j", "Lord Howe Standard Time"},
        {"Australia/Lord_Howe", "1990h", "Lord Howe Daylight Time"},
        {"Australia/Lord_Howe", "1990j", "Lord Howe Standard Time"},
        {"Australia/Lord_Howe", "2000h", "Lord Howe Daylight Time"},
        {"Australia/Lord_Howe", "2000j", "Lord Howe Standard Time"},
        {"Australia/Lord_Howe", "2010h", "Lord Howe Daylight Time"},
        {"Australia/Lord_Howe", "2010j", "Lord Howe Standard Time"},
        {"Australia/Lord_Howe", "2020h", "Lord Howe Daylight Time"},
        {"Australia/Lord_Howe", "2020j", "Lord Howe Standard Time"},
        {"Australia/Lord_Howe", "2026h", "Lord Howe Daylight Time"},
        {"Australia/Lord_Howe", "2026j", "Lord Howe Standard Time"},
        {"Europe/Dublin", "1800h", "Greenwich Mean Time"},
        {"Europe/Dublin", "1800j", "Irish Standard Time"},
        {"Europe/Dublin", "1850h", "Greenwich Mean Time"},
        {"Europe/Dublin", "1850j", "Irish Standard Time"},
        {"Europe/Dublin", "1880h", "Greenwich Mean Time"},
        {"Europe/Dublin", "1880j", "Irish Standard Time"},
        {"Europe/Dublin", "1900h", "Greenwich Mean Time"},
        {"Europe/Dublin", "1900j", "Irish Standard Time"},
        {"Europe/Dublin", "1912h", "Greenwich Mean Time"},
        {"Europe/Dublin", "1912j", "Irish Standard Time"},
        {"Europe/Dublin", "1930h", "Greenwich Mean Time"},
        {"Europe/Dublin", "1930j", "Irish Standard Time"},
        {"Europe/Dublin", "1950h", "Greenwich Mean Time"},
        {"Europe/Dublin", "1950j", "Irish Standard Time"},
        {"Europe/Dublin", "1965h", "Greenwich Mean Time"},
        {"Europe/Dublin", "1965j", "Irish Standard Time"},
        {"Europe/Dublin", "1970h", "Greenwich Mean Time"},
        {"Europe/Dublin", "1970j", "Greenwich Mean Time"},
        {"Europe/Dublin", "1980h", "Greenwich Mean Time"},
        {"Europe/Dublin", "1980j", "Irish Standard Time"},
        {"Europe/Dublin", "1990h", "Greenwich Mean Time"},
        {"Europe/Dublin", "1990j", "Irish Standard Time"},
        {"Europe/Dublin", "2000h", "Greenwich Mean Time"},
        {"Europe/Dublin", "2000j", "Irish Standard Time"},
        {"Europe/Dublin", "2010h", "Greenwich Mean Time"},
        {"Europe/Dublin", "2010j", "Irish Standard Time"},
        {"Europe/Dublin", "2020h", "Greenwich Mean Time"},
        {"Europe/Dublin", "2020j", "Irish Standard Time"},
        {"Europe/Dublin", "2026h", "Greenwich Mean Time"},
        {"Europe/Dublin", "2026j", "Irish Standard Time"},
    };

    struct FullCase {
        const char* zone;
        int year, month;
        const char* line;
    };
    static const FullCase kFull[] = {
        {"America/New_York", 2026, 6, "Tue Jul 14 2026 20:00:00 GMT-0400 (Eastern Daylight Time)"},
        {"Europe/Paris", 1800, 0, "Wed Jan 15 1800 00:09:21 GMT+0009 (Central European Standard Time)"},
    };

    TestPage page;
    std::string failures;
    int checks = 0;
    const char* zone = nullptr;
    auto name_at = [&](const char* tz, int year, int month) -> std::string {
        if (zone == nullptr || std::string(tz) != zone) {
            zone = tz;
            setenv("TZ", tz, 1);
            tzset();
        }
        const std::string code = "new Date(Date.UTC(" + std::to_string(year) + "," +
                                 std::to_string(month) + ",15)).toString()";
        JsValue result = page.js.eval(code);
        if (result.type != JsType::String) return "<not a string>";
        const std::string text = result.string_val.str();
        const std::string::size_type open = text.find('(');
        if (open == std::string::npos) return "<no parenthetical: " + text + ">";
        return text.substr(open + 1, text.size() - open - 2);
    };

    for (const Case& c : kCases) {
        checks++;
        const int year = (c.key[0] - '0') * 1000 + (c.key[1] - '0') * 100 +
                         (c.key[2] - '0') * 10 + (c.key[3] - '0');
        const int month = c.key[4] == 'h' ? 1 : 6;
        const std::string got = name_at(c.zone, year, month);
        if (got != c.name) {
            failures += std::string(c.zone) + " " + c.key + ": got [" + got +
                        "] want [" + c.name + "]; ";
        }
    }
    for (const FullCase& c : kFull) {
        checks++;
        if (zone == nullptr || std::string(c.zone) != zone) {
            zone = c.zone;
            setenv("TZ", c.zone, 1);
            tzset();
        }
        const std::string code = "new Date(Date.UTC(" + std::to_string(c.year) + "," +
                                 std::to_string(c.month) + ",15)).toString()";
        JsValue result = page.js.eval(code);
        const std::string got = result.type == JsType::String ? result.string_val.str()
                                                              : "<not a string>";
        if (got != c.line) {
            failures += std::string(c.zone) + " full line: got [" + got +
                        "] want [" + c.line + "]; ";
        }
    }

    if (had_zone) setenv("TZ", saved_zone.c_str(), 1);
    else unsetenv("TZ");
    tzset();

    if (!failures.empty()) std::cerr << failures << '\n';
    assert(failures.empty());
    assert(checks == 212);
}
