namespace {

/// The rows of a probe's answer, without the raw literal's leading and trailing
/// blank line.
std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> out;
    std::string current;
    for (const char c : text) {
        if (c == '\n') {
            out.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) out.push_back(current);
    const auto blank = [](const std::string& line) {
        return line.find_first_not_of(' ') == std::string::npos;
    };
    while (!out.empty() && blank(out.front())) out.erase(out.begin());
    while (!out.empty() && blank(out.back())) out.pop_back();
    return out;
}

} // namespace

// Phase 1677, finding 1677: `resolvedOptions().locale`. Two resolvers stood in
// the tree and disagreed with each other -- `Collator` and `PluralRules` kept
// the requested tag, and the five others substituted the language's default
// region before looking for a shorter tag -- and neither answered what Node
// v22.22.3 answers, which is ECMA-402's `BestAvailableLocale`: the requested
// tag when it is one the engine carries, else the same tag with subtags cut
// from the right until one is, else `en-US`.
//
// So `new Intl.NumberFormat('en')` said `en-US`, `'de'` said `de-DE` and
// `'en-ZZ'` said `en-US` where Node says `en`, `de` and `en`. This table is
// seven objects across twelve requested locales: 84 answers, one resolver.
//
// The one place the answers were written to rather than deduced: `fr-CA` is a
// tag Node carries and this engine carries no patterns for, so the tag is
// answered as itself and formatted from `fr-FR`'s data.
TEST(a_requested_locale_is_answered_as_it_was_asked) {
    using namespace litebird;

    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    JsInterpreter& js = page.js;

    const std::string script = R"JS(
(function () {
const mk = [
  ["NumberFormat", (l) => new Intl.NumberFormat(l)],
  ["DateTimeFormat", (l) => new Intl.DateTimeFormat(l)],
  ["Collator", (l) => new Intl.Collator(l)],
  ["PluralRules", (l) => new Intl.PluralRules(l)],
  ["ListFormat", (l) => new Intl.ListFormat(l)],
  ["DisplayNames", (l) => new Intl.DisplayNames(l, {type: 'language'})],
  ["Segmenter", (l) => new Intl.Segmenter(l)],
];
const tags = ['en', 'en-GB', 'de', 'de-DE', 'fr', 'fr-FR', 'fr-CA', undefined, 'zz', 'en-ZZ', 'EN', 'en-us'];
const out = [];
for (const [name, f] of mk) {
  const row = [];
  for (const l of tags) {
    let r;
    try { r = f(l).resolvedOptions().locale; } catch (e) { r = e.constructor.name; }
    row.push(String(l) + "=" + r);
  }
  out.push(name.padEnd(15) + " " + row.join(" "));
}
return out.join('\n');
})()
    )JS";

    const std::string expected = R"LINES(
NumberFormat    en=en en-GB=en-GB de=de de-DE=de-DE fr=fr fr-FR=fr-FR fr-CA=fr-CA undefined=en-US zz=en-US en-ZZ=en EN=en en-us=en-US
DateTimeFormat  en=en en-GB=en-GB de=de de-DE=de-DE fr=fr fr-FR=fr-FR fr-CA=fr-CA undefined=en-US zz=en-US en-ZZ=en EN=en en-us=en-US
Collator        en=en en-GB=en de=de de-DE=de fr=fr fr-FR=fr fr-CA=fr-CA undefined=en-US zz=en-US en-ZZ=en EN=en en-us=en-US
PluralRules     en=en en-GB=en de=de de-DE=de fr=fr fr-FR=fr fr-CA=fr undefined=en-US zz=en-US en-ZZ=en EN=en en-us=en
ListFormat      en=en en-GB=en-GB de=de de-DE=de-DE fr=fr fr-FR=fr-FR fr-CA=fr-CA undefined=en-US zz=en-US en-ZZ=en EN=en en-us=en-US
DisplayNames    en=en en-GB=en-GB de=de de-DE=de-DE fr=fr fr-FR=fr-FR fr-CA=fr-CA undefined=en-US zz=en-US en-ZZ=en EN=en en-us=en-US
Segmenter       en=en en-GB=en-GB de=de de-DE=de-DE fr=fr fr-FR=fr-FR fr-CA=fr-CA undefined=en-US zz=en-US en-ZZ=en EN=en en-us=en-US
)LINES";

    const std::string got_text = js.eval(script).to_string();
    std::vector<std::string> got = split_lines(got_text);
    std::vector<std::string> want = split_lines(expected);
    bool ok = got.size() == want.size();
    if (!ok) std::cerr << "Intl locale suite: " << got.size() << " rows, want " << want.size() << "\n";
    int shown = 0;
    for (std::size_t i = 0; i < got.size() && i < want.size() && shown < 12; ++i) {
        if (got[i] == want[i]) continue;
        std::cerr << "Intl locale suite: " << got[i] << "  want  " << want[i] << "\n";
        ok = false;
        ++shown;
    }
    assert(ok);
}
