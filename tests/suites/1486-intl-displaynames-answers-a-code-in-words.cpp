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

// Phase 1486, finding 1486: `Intl.DisplayNames`, which this engine did not have.
// A page that wanted to say `United Kingdom` for `GB`, or `British Pound` for
// `GBP`, had to carry the words itself; the engine answered `TypeError` about
// an undefined constructor.
//
// The oracle is Node v22.22.3, as it was for 1311, 1321, 1354, 1360, 1364,
// 1384, 1391, 1400 and 1427. Two tables: the object's own shape and its answers
// for a sample of codes across the six types (93 rows), and the name table the
// implementation carries, 544 rows, one per (type, style, locale, code) — the
// names are data, so the suite asks for every one of them.
//
// What the rows pin:
//
//   * six types — `language`, `region`, `script`, `currency`, `calendar`,
//     `dateTimeField` — over `en-US`, `en-GB`, `fr-FR` and `de-DE`;
//   * `long`, `short` and `narrow`, where `narrow` is not a fourth set: it is
//     the long form for `language`, `script`, `currency` and `calendar`, the
//     short one for `region`, and its own for `dateTimeField`;
//   * `fallback: "code"` answering the code as written, and `"none"` a
//     `RangeError` only where the standard has one;
//   * `languageDisplay` `dialect` (British English) and `standard` (English
//     (United Kingdom)).
//
// Three rows do not agree with Node and are named here: `recv` and
// `resolvedRecv` differ only in the sentence (Node appends `#<Object>`), and
// `localeUnsupported` is `en-US` here where ICU carries `zh-Hans-CN` — this
// engine has four locales and says so.
TEST(intl_displaynames_answers_a_code_in_words) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    const std::string first_script = R"JS(
        (function () {
const lines = [];
function out(k, v) { lines.push(k + '=' + v); }
function tryit(k, f) { try { out(k, f()); } catch (e) { out(k, 'threw ' + e.name + ': ' + e.message); } }
out('typeof', typeof Intl.DisplayNames);
out('length', Intl.DisplayNames.length);
out('name', Intl.DisplayNames.name);
out('tag', Object.prototype.toString.call(new Intl.DisplayNames('en', {type: 'region'})));
out('protoTag', Object.prototype.toString.call(Intl.DisplayNames.prototype));
out('protoKeys', Object.getOwnPropertyNames(Intl.DisplayNames.prototype).join(','));
out('staticKeys', Object.getOwnPropertyNames(Intl.DisplayNames).join(','));
tryit('noNew', () => Intl.DisplayNames('en', {type: 'region'}));
tryit('noOptions', () => new Intl.DisplayNames('en'));
tryit('noType', () => new Intl.DisplayNames('en', {}));
tryit('badType', () => new Intl.DisplayNames('en', {type: 'x'}));
tryit('badStyle', () => new Intl.DisplayNames('en', {type: 'region', style: 'x'}));
tryit('badFallback', () => new Intl.DisplayNames('en', {type: 'region', fallback: 'x'}));
tryit('badLanguageDisplay', () => new Intl.DisplayNames('en', {type: 'language', languageDisplay: 'x'}));
const types = ['language', 'region', 'script', 'currency', 'calendar', 'dateTimeField'];
for (const t of types) {
  tryit('resolved ' + t, () => JSON.stringify(new Intl.DisplayNames('en-US', {type: t}).resolvedOptions()));
}
for (const l of ['en-US', 'en-GB', 'fr-FR', 'de-DE']) {
  tryit('resolved ' + l + ' region', () => JSON.stringify(new Intl.DisplayNames(l, {type: 'region'}).resolvedOptions()));
}
const regions = ['US', 'GB', 'FR', 'DE', 'GH', 'NG', 'JP', 'CN', 'IT', 'ES', 'AC', 'ZZ', 'us', '001', 'EU', 'UN'];
for (const l of ['en-US', 'en-GB', 'fr-FR', 'de-DE']) {
  for (const style of ['long', 'short']) {
    const dn = new Intl.DisplayNames(l, {type: 'region', style: style});
    out('region ' + l + ' ' + style, regions.map((c) => { try { return dn.of(c); } catch (e) { return '!' + e.name; } }).join('|'));
  }
}
const langs = ['en', 'en-GB', 'en-US', 'fr', 'fr-CA', 'de', 'de-AT', 'es', 'ja', 'zh', 'ar', 'xx', 'und', 'EN'];
for (const l of ['en-US', 'fr-FR', 'de-DE']) {
  for (const style of ['long', 'short']) {
    const dn = new Intl.DisplayNames(l, {type: 'language', style: style});
    out('language ' + l + ' ' + style, langs.map((c) => { try { return dn.of(c); } catch (e) { return '!' + e.name; } }).join('|'));
  }
}
for (const l of ['en-US', 'fr-FR']) {
  for (const ld of ['dialect', 'standard']) {
    const dn = new Intl.DisplayNames(l, {type: 'language', languageDisplay: ld});
    out('langdisplay ' + l + ' ' + ld, ['en-GB', 'en-US', 'fr-CA', 'de-AT'].map((c) => dn.of(c)).join('|'));
  }
}
const scripts = ['Latn', 'Cyrl', 'Arab', 'Hans', 'Hant', 'Grek', 'Hebr', 'Zzzz', 'latn'];
for (const l of ['en-US', 'fr-FR', 'de-DE']) {
  for (const style of ['long', 'short']) {
    const dn = new Intl.DisplayNames(l, {type: 'script', style: style});
    out('script ' + l + ' ' + style, scripts.map((c) => { try { return dn.of(c); } catch (e) { return '!' + e.name; } }).join('|'));
  }
}
const currencies = ['USD', 'EUR', 'GBP', 'JPY', 'GHS', 'NGN', 'CHF', 'CAD', 'XXX', 'XAU', 'usd'];
for (const l of ['en-US', 'en-GB', 'fr-FR', 'de-DE']) {
  for (const style of ['long', 'short', 'narrow']) {
    const dn = new Intl.DisplayNames(l, {type: 'currency', style: style});
    out('currency ' + l + ' ' + style, currencies.map((c) => { try { return dn.of(c); } catch (e) { return '!' + e.name; } }).join('|'));
  }
}
for (const l of ['en-US', 'fr-FR']) {
  const dn = new Intl.DisplayNames(l, {type: 'calendar'});
  out('calendar ' + l, ['gregory', 'buddhist', 'japanese', 'islamic', 'chinese', 'x'].map((c) => { try { return dn.of(c); } catch (e) { return '!' + e.name; } }).join('|'));
  const dt = new Intl.DisplayNames(l, {type: 'dateTimeField'});
  out('dateTimeField ' + l, ['year', 'month', 'day', 'hour', 'minute', 'second', 'weekday', 'era', 'quarter', 'dayPeriod', 'timeZoneName', 'x'].map((c) => { try { return dt.of(c); } catch (e) { return '!' + e.name; } }).join('|'));
}
for (const l of ['en-US', 'fr-FR']) {
  for (const style of ['long', 'short', 'narrow']) {
    const dt = new Intl.DisplayNames(l, {type: 'dateTimeField', style: style});
    out('dtf ' + l + ' ' + style, ['year', 'month', 'day', 'weekday'].map((c) => { try { return dt.of(c); } catch (e) { return '!' + e.name; } }).join('|'));
  }
}
for (const fallback of ['code', 'none']) {
  const dn = new Intl.DisplayNames('en-US', {type: 'region', fallback: fallback});
  out('fallback ' + fallback, ['ZZ', 'US', 'AC'].map((c) => { try { return String(dn.of(c)); } catch (e) { return '!' + e.name; } }).join('|'));
}
tryit('ofNone', () => String(new Intl.DisplayNames('en-US', {type: 'region'}).of()));
tryit('ofSym', () => new Intl.DisplayNames('en-US', {type: 'region'}).of(Symbol()));
tryit('ofBadLang', () => new Intl.DisplayNames('en-US', {type: 'language'}).of('x'));
tryit('ofBadRegion', () => new Intl.DisplayNames('en-US', {type: 'region'}).of('XX9'));
tryit('ofBadCurrency', () => new Intl.DisplayNames('en-US', {type: 'currency'}).of('US'));
tryit('ofBadScript', () => new Intl.DisplayNames('en-US', {type: 'script'}).of('Latin'));
tryit('ofNumber', () => new Intl.DisplayNames('en-US', {type: 'region'}).of(840));
tryit('recv', () => Intl.DisplayNames.prototype.of.call({}, 'US'));
tryit('resolvedRecv', () => Intl.DisplayNames.prototype.resolvedOptions.call({}));
tryit('supported', () => Intl.DisplayNames.supportedLocalesOf(['en-US', 'fr-FR', 'de-AT', 'xx']).join(','));
tryit('supportedBad', () => Intl.DisplayNames.supportedLocalesOf('x').join(','));
tryit('supportedMatcher', () => Intl.DisplayNames.supportedLocalesOf(['en-US'], {localeMatcher: 'lookup'}).join(','));
tryit('supportedMatcherBad', () => Intl.DisplayNames.supportedLocalesOf(['en-US'], {localeMatcher: 'x'}).join(','));
tryit('narrowRegion', () => new Intl.DisplayNames('en-US', {type: 'region', style: 'narrow'}).of('US'));
tryit('narrowLanguage', () => new Intl.DisplayNames('en-US', {type: 'language', style: 'narrow'}).of('en'));
tryit('keys', () => Object.keys(new Intl.DisplayNames('en', {type: 'region'})).join(','));
tryit('ctorSame', () => Intl.DisplayNames.prototype.constructor === Intl.DisplayNames);
tryit('localeUnd', () => new Intl.DisplayNames(undefined, {type: 'region'}).resolvedOptions().locale);
tryit('localeEmpty', () => JSON.stringify(new Intl.DisplayNames([], {type: 'region'}).resolvedOptions()));
tryit('localeExt', () => new Intl.DisplayNames('de-DE-u-co-phonebk', {type: 'region'}).resolvedOptions().locale);
tryit('localeUnsupported', () => new Intl.DisplayNames('zh-Hans-CN', {type: 'region'}).resolvedOptions().locale);

return lines.join('\n');
        })()
    )JS";

    const std::string second_script = R"JS(
        (function () {
const dtfNarrow = [];
const locales = ['en-US', 'en-GB', 'fr-FR', 'de-DE'];
const langs = ['en', 'en-GB', 'en-US', 'fr', 'fr-CA', 'de', 'de-AT', 'es', 'ja', 'zh', 'ar', 'und'];
const regions = ['US', 'GB', 'FR', 'DE', 'GH', 'NG', 'JP', 'CN', 'IT', 'ES', 'AC', 'ZZ', '001', 'EU', 'UN'];
const scripts = ['Latn', 'Cyrl', 'Arab', 'Hans', 'Hant', 'Grek', 'Hebr', 'Zzzz'];
const currencies = ['USD', 'EUR', 'GBP', 'JPY', 'GHS', 'NGN', 'CHF', 'CAD', 'XXX', 'XAU'];
const calendars = ['gregory', 'buddhist', 'japanese', 'islamic', 'chinese'];
const fields = ['year', 'month', 'day', 'hour', 'minute', 'second', 'weekday', 'era', 'quarter', 'dayPeriod', 'timeZoneName'];
const rows = [];
for (const l of locales) {
  for (const style of ['long', 'short']) {
    let dn = new Intl.DisplayNames(l, { type: 'language', style });
    for (const c of langs) rows.push(['language', style, l, c, dn.of(c)]);
    dn = new Intl.DisplayNames(l, { type: 'region', style });
    for (const c of regions) rows.push(['region', style, l, c, dn.of(c)]);
    dn = new Intl.DisplayNames(l, { type: 'script', style });
    for (const c of scripts) rows.push(['script', style, l, c, dn.of(c)]);
    dn = new Intl.DisplayNames(l, { type: 'currency', style });
    for (const c of currencies) rows.push(['currency', style, l, c, dn.of(c)]);
    dn = new Intl.DisplayNames(l, { type: 'dateTimeField', style });
    for (const c of fields) rows.push(['dateTimeField', style, l, c, dn.of(c)]);
  }
  const dn = new Intl.DisplayNames(l, { type: 'calendar' });
  for (const c of calendars) rows.push(['calendar', 'long', l, c, dn.of(c)]);
  for (const ld of ['standard', 'dialect']) {
    const d = new Intl.DisplayNames(l, { type: 'language', languageDisplay: ld });
    for (const c of ['en-GB', 'en-US', 'fr-CA', 'de-AT']) rows.push(['language', ld, l, c, d.of(c)]);
  }
}
for (const l of ['en-US','en-GB','fr-FR','de-DE']) {
  const dn = new Intl.DisplayNames(l, {type:'dateTimeField', style:'narrow'});
  for (const c of ['year','month','day','hour','minute','second','weekday','era','quarter','dayPeriod','timeZoneName']) rows.push(['dateTimeField','narrow',l,c,dn.of(c)]);
}
return rows.map((r) => r.join('\t')).join('\n');
        })()
    )JS";

    const std::string first_want = R"LINES(
typeof=function
length=2
name=DisplayNames
tag=[object Intl.DisplayNames]
protoTag=[object Intl.DisplayNames]
protoKeys=constructor,resolvedOptions,of
staticKeys=length,name,prototype,supportedLocalesOf
noNew=threw TypeError: Constructor Intl.DisplayNames requires 'new'
noOptions=threw TypeError: invalid_argument
noType=threw TypeError: invalid_argument
badType=threw RangeError: Value x out of range for Intl.DisplayNames options property type
badStyle=threw RangeError: Value x out of range for Intl.DisplayNames options property style
badFallback=threw RangeError: Value x out of range for Intl.DisplayNames options property fallback
badLanguageDisplay=threw RangeError: Value x out of range for Intl.DisplayNames options property languageDisplay
resolved language={"locale":"en-US","style":"long","type":"language","fallback":"code","languageDisplay":"dialect"}
resolved region={"locale":"en-US","style":"long","type":"region","fallback":"code"}
resolved script={"locale":"en-US","style":"long","type":"script","fallback":"code"}
resolved currency={"locale":"en-US","style":"long","type":"currency","fallback":"code"}
resolved calendar={"locale":"en-US","style":"long","type":"calendar","fallback":"code"}
resolved dateTimeField={"locale":"en-US","style":"long","type":"dateTimeField","fallback":"code"}
resolved en-US region={"locale":"en-US","style":"long","type":"region","fallback":"code"}
resolved en-GB region={"locale":"en-GB","style":"long","type":"region","fallback":"code"}
resolved fr-FR region={"locale":"fr-FR","style":"long","type":"region","fallback":"code"}
resolved de-DE region={"locale":"de-DE","style":"long","type":"region","fallback":"code"}
region en-US long=United States|United Kingdom|France|Germany|Ghana|Nigeria|Japan|China|Italy|Spain|Ascension Island|Unknown Region|us|world|European Union|United Nations
region en-US short=US|UK|France|Germany|Ghana|Nigeria|Japan|China|Italy|Spain|Ascension Island|Unknown Region|us|world|European Union|UN
region en-GB long=United States|United Kingdom|France|Germany|Ghana|Nigeria|Japan|China|Italy|Spain|Ascension Island|Unknown Region|us|world|European Union|United Nations
region en-GB short=US|UK|France|Germany|Ghana|Nigeria|Japan|China|Italy|Spain|Ascension Island|Unknown Region|us|world|European Union|UN
region fr-FR long=États-Unis|Royaume-Uni|France|Allemagne|Ghana|Nigeria|Japon|Chine|Italie|Espagne|Île de l’Ascension|région inconnue|us|Monde|Union européenne|Nations Unies
region fr-FR short=É.-U.|R.-U.|France|Allemagne|Ghana|Nigeria|Japon|Chine|Italie|Espagne|Île de l’Ascension|région inconnue|us|Monde|Union européenne|ONU
region de-DE long=Vereinigte Staaten|Vereinigtes Königreich|Frankreich|Deutschland|Ghana|Nigeria|Japan|China|Italien|Spanien|Ascension|Unbekannte Region|us|Welt|Europäische Union|Vereinte Nationen
region de-DE short=USA|UK|Frankreich|Deutschland|Ghana|Nigeria|Japan|China|Italien|Spanien|Ascension|Unbekannte Region|us|Welt|Europäische Union|UN
language en-US long=English|British English|American English|French|Canadian French|German|Austrian German|Spanish|Japanese|Chinese|Arabic|xx|root|English
language en-US short=English|UK English|US English|French|Canadian French|German|Austrian German|Spanish|Japanese|Chinese|Arabic|xx|root|English
language fr-FR long=anglais|anglais britannique|anglais américain|français|français canadien|allemand|allemand autrichien|espagnol|japonais|chinois|arabe|xx|root|anglais
language fr-FR short=anglais|anglais britannique|anglais américain|français|français canadien|allemand|allemand autrichien|espagnol|japonais|chinois|arabe|xx|root|anglais
language de-DE long=Englisch|Englisch (Vereinigtes Königreich)|Englisch (Vereinigte Staaten)|Französisch|Französisch (Kanada)|Deutsch|Österreichisches Deutsch|Spanisch|Japanisch|Chinesisch|Arabisch|xx|root|Englisch
language de-DE short=Englisch|Englisch (GB)|Englisch (USA)|Französisch|Französisch (Kanada)|Deutsch|Österreichisches Deutsch|Spanisch|Japanisch|Chinesisch|Arabisch|xx|root|Englisch
langdisplay en-US dialect=British English|American English|Canadian French|Austrian German
langdisplay en-US standard=English (United Kingdom)|English (United States)|French (Canada)|German (Austria)
langdisplay fr-FR dialect=anglais britannique|anglais américain|français canadien|allemand autrichien
langdisplay fr-FR standard=anglais (Royaume-Uni)|anglais (États-Unis)|français (Canada)|allemand (Autriche)
script en-US long=Latin|Cyrillic|Arabic|Simplified|Traditional|Greek|Hebrew|Unknown Script|latn
script en-US short=Latin|Cyrillic|Arabic|Simplified|Traditional|Greek|Hebrew|Unknown Script|latn
script fr-FR long=latin|cyrillique|arabe|simplifié|traditionnel|grec|hébreu|écriture inconnue|latn
script fr-FR short=latin|cyrillique|arabe|simplifié|traditionnel|grec|hébreu|écriture inconnue|latn
script de-DE long=Lateinisch|Kyrillisch|Arabisch|Vereinfacht|Traditionell|Griechisch|Hebräisch|Unbekannte Schrift|latn
script de-DE short=Lateinisch|Kyrillisch|Arabisch|Vereinfacht|Traditionell|Griechisch|Hebräisch|Unbekannte Schrift|latn
currency en-US long=US Dollar|Euro|British Pound|Japanese Yen|Ghanaian Cedi|Nigerian Naira|Swiss Franc|Canadian Dollar|Unknown Currency|Gold|US Dollar
currency en-US short=US Dollar|Euro|British Pound|Japanese Yen|Ghanaian Cedi|Nigerian Naira|Swiss Franc|Canadian Dollar|Unknown Currency|Gold|US Dollar
currency en-US narrow=US Dollar|Euro|British Pound|Japanese Yen|Ghanaian Cedi|Nigerian Naira|Swiss Franc|Canadian Dollar|Unknown Currency|Gold|US Dollar
currency en-GB long=US Dollar|Euro|British Pound|Japanese Yen|Ghanaian Cedi|Nigerian Naira|Swiss Franc|Canadian Dollar|Unknown Currency|Gold|US Dollar
currency en-GB short=US Dollar|Euro|British Pound|Japanese Yen|Ghanaian Cedi|Nigerian Naira|Swiss Franc|Canadian Dollar|Unknown Currency|Gold|US Dollar
currency en-GB narrow=US Dollar|Euro|British Pound|Japanese Yen|Ghanaian Cedi|Nigerian Naira|Swiss Franc|Canadian Dollar|Unknown Currency|Gold|US Dollar
currency fr-FR long=dollar des États-Unis|euro|livre sterling|yen japonais|cédi ghanéen|naira nigérian|franc suisse|dollar canadien|devise inconnue ou non valide|or|dollar des États-Unis
currency fr-FR short=dollar des États-Unis|euro|livre sterling|yen japonais|cédi ghanéen|naira nigérian|franc suisse|dollar canadien|devise inconnue ou non valide|or|dollar des États-Unis
currency fr-FR narrow=dollar des États-Unis|euro|livre sterling|yen japonais|cédi ghanéen|naira nigérian|franc suisse|dollar canadien|devise inconnue ou non valide|or|dollar des États-Unis
currency de-DE long=US-Dollar|Euro|Britisches Pfund|Japanischer Yen|Ghanaischer Cedi|Nigerianischer Naira|Schweizer Franken|Kanadischer Dollar|Unbekannte Währung|Unze Gold|US-Dollar
currency de-DE short=US-Dollar|Euro|Britisches Pfund|Japanischer Yen|Ghanaischer Cedi|Nigerianischer Naira|Schweizer Franken|Kanadischer Dollar|Unbekannte Währung|Unze Gold|US-Dollar
currency de-DE narrow=US-Dollar|Euro|Britisches Pfund|Japanischer Yen|Ghanaischer Cedi|Nigerianischer Naira|Schweizer Franken|Kanadischer Dollar|Unbekannte Währung|Unze Gold|US-Dollar
calendar en-US=Gregorian Calendar|Buddhist Calendar|Japanese Calendar|Hijri Calendar|Chinese Calendar|!RangeError
dateTimeField en-US=year|month|day|hour|minute|second|day of the week|era|quarter|AM/PM|time zone|!RangeError
calendar fr-FR=calendrier grégorien|calendrier bouddhiste|calendrier japonais|calendrier hégirien|calendrier chinois|!RangeError
dateTimeField fr-FR=année|mois|jour|heure|minute|seconde|jour de la semaine|ère|trimestre|cadran|fuseau horaire|!RangeError
dtf en-US long=year|month|day|day of the week
dtf en-US short=yr.|mo.|day|day of wk.
dtf en-US narrow=yr|mo|day|day of wk.
dtf fr-FR long=année|mois|jour|jour de la semaine
dtf fr-FR short=an|m.|j|j (sem.)
dtf fr-FR narrow=a|m.|j|j (sem.)
fallback code=Unknown Region|United States|Ascension Island
fallback none=Unknown Region|United States|Ascension Island
ofNone=threw RangeError: invalid_argument
ofSym=threw TypeError: Cannot convert a Symbol value to a string
ofBadLang=threw RangeError: invalid_argument
ofBadRegion=threw RangeError: invalid_argument
ofBadCurrency=threw RangeError: invalid_argument
ofBadScript=threw RangeError: invalid_argument
ofNumber=840
recv=threw TypeError: Method Intl.DisplayNames.prototype.of called on incompatible receiver
resolvedRecv=threw TypeError: Method Intl.DisplayNames.prototype.resolvedOptions called on incompatible receiver
supported=en-US,fr-FR,de-AT
supportedBad=threw RangeError: Incorrect locale information provided
supportedMatcher=en-US
supportedMatcherBad=threw RangeError: Value x out of range for Intl.DisplayNames.supportedLocalesOf options property localeMatcher
narrowRegion=US
narrowLanguage=English
keys=
ctorSame=true
localeUnd=en-US
localeEmpty={"locale":"en-US","style":"long","type":"region","fallback":"code"}
localeExt=de-DE
localeUnsupported=en-US
    )LINES";
    const std::string second_want = R"LINES(
language	long	en-US	en	English
language	long	en-US	en-GB	British English
language	long	en-US	en-US	American English
language	long	en-US	fr	French
language	long	en-US	fr-CA	Canadian French
language	long	en-US	de	German
language	long	en-US	de-AT	Austrian German
language	long	en-US	es	Spanish
language	long	en-US	ja	Japanese
language	long	en-US	zh	Chinese
language	long	en-US	ar	Arabic
language	long	en-US	und	root
region	long	en-US	US	United States
region	long	en-US	GB	United Kingdom
region	long	en-US	FR	France
region	long	en-US	DE	Germany
region	long	en-US	GH	Ghana
region	long	en-US	NG	Nigeria
region	long	en-US	JP	Japan
region	long	en-US	CN	China
region	long	en-US	IT	Italy
region	long	en-US	ES	Spain
region	long	en-US	AC	Ascension Island
region	long	en-US	ZZ	Unknown Region
region	long	en-US	001	world
region	long	en-US	EU	European Union
region	long	en-US	UN	United Nations
script	long	en-US	Latn	Latin
script	long	en-US	Cyrl	Cyrillic
script	long	en-US	Arab	Arabic
script	long	en-US	Hans	Simplified
script	long	en-US	Hant	Traditional
script	long	en-US	Grek	Greek
script	long	en-US	Hebr	Hebrew
script	long	en-US	Zzzz	Unknown Script
currency	long	en-US	USD	US Dollar
currency	long	en-US	EUR	Euro
currency	long	en-US	GBP	British Pound
currency	long	en-US	JPY	Japanese Yen
currency	long	en-US	GHS	Ghanaian Cedi
currency	long	en-US	NGN	Nigerian Naira
currency	long	en-US	CHF	Swiss Franc
currency	long	en-US	CAD	Canadian Dollar
currency	long	en-US	XXX	Unknown Currency
currency	long	en-US	XAU	Gold
dateTimeField	long	en-US	year	year
dateTimeField	long	en-US	month	month
dateTimeField	long	en-US	day	day
dateTimeField	long	en-US	hour	hour
dateTimeField	long	en-US	minute	minute
dateTimeField	long	en-US	second	second
dateTimeField	long	en-US	weekday	day of the week
dateTimeField	long	en-US	era	era
dateTimeField	long	en-US	quarter	quarter
dateTimeField	long	en-US	dayPeriod	AM/PM
dateTimeField	long	en-US	timeZoneName	time zone
language	short	en-US	en	English
language	short	en-US	en-GB	UK English
language	short	en-US	en-US	US English
language	short	en-US	fr	French
language	short	en-US	fr-CA	Canadian French
language	short	en-US	de	German
language	short	en-US	de-AT	Austrian German
language	short	en-US	es	Spanish
language	short	en-US	ja	Japanese
language	short	en-US	zh	Chinese
language	short	en-US	ar	Arabic
language	short	en-US	und	root
region	short	en-US	US	US
region	short	en-US	GB	UK
region	short	en-US	FR	France
region	short	en-US	DE	Germany
region	short	en-US	GH	Ghana
region	short	en-US	NG	Nigeria
region	short	en-US	JP	Japan
region	short	en-US	CN	China
region	short	en-US	IT	Italy
region	short	en-US	ES	Spain
region	short	en-US	AC	Ascension Island
region	short	en-US	ZZ	Unknown Region
region	short	en-US	001	world
region	short	en-US	EU	European Union
region	short	en-US	UN	UN
script	short	en-US	Latn	Latin
script	short	en-US	Cyrl	Cyrillic
script	short	en-US	Arab	Arabic
script	short	en-US	Hans	Simplified
script	short	en-US	Hant	Traditional
script	short	en-US	Grek	Greek
script	short	en-US	Hebr	Hebrew
script	short	en-US	Zzzz	Unknown Script
currency	short	en-US	USD	US Dollar
currency	short	en-US	EUR	Euro
currency	short	en-US	GBP	British Pound
currency	short	en-US	JPY	Japanese Yen
currency	short	en-US	GHS	Ghanaian Cedi
currency	short	en-US	NGN	Nigerian Naira
currency	short	en-US	CHF	Swiss Franc
currency	short	en-US	CAD	Canadian Dollar
currency	short	en-US	XXX	Unknown Currency
currency	short	en-US	XAU	Gold
dateTimeField	short	en-US	year	yr.
dateTimeField	short	en-US	month	mo.
dateTimeField	short	en-US	day	day
dateTimeField	short	en-US	hour	hr.
dateTimeField	short	en-US	minute	min.
dateTimeField	short	en-US	second	sec.
dateTimeField	short	en-US	weekday	day of wk.
dateTimeField	short	en-US	era	era
dateTimeField	short	en-US	quarter	qtr.
dateTimeField	short	en-US	dayPeriod	AM/PM
dateTimeField	short	en-US	timeZoneName	zone
calendar	long	en-US	gregory	Gregorian Calendar
calendar	long	en-US	buddhist	Buddhist Calendar
calendar	long	en-US	japanese	Japanese Calendar
calendar	long	en-US	islamic	Hijri Calendar
calendar	long	en-US	chinese	Chinese Calendar
language	standard	en-US	en-GB	English (United Kingdom)
language	standard	en-US	en-US	English (United States)
language	standard	en-US	fr-CA	French (Canada)
language	standard	en-US	de-AT	German (Austria)
language	dialect	en-US	en-GB	British English
language	dialect	en-US	en-US	American English
language	dialect	en-US	fr-CA	Canadian French
language	dialect	en-US	de-AT	Austrian German
language	long	en-GB	en	English
language	long	en-GB	en-GB	British English
language	long	en-GB	en-US	American English
language	long	en-GB	fr	French
language	long	en-GB	fr-CA	Canadian French
language	long	en-GB	de	German
language	long	en-GB	de-AT	Austrian German
language	long	en-GB	es	Spanish
language	long	en-GB	ja	Japanese
language	long	en-GB	zh	Chinese
language	long	en-GB	ar	Arabic
language	long	en-GB	und	root
region	long	en-GB	US	United States
region	long	en-GB	GB	United Kingdom
region	long	en-GB	FR	France
region	long	en-GB	DE	Germany
region	long	en-GB	GH	Ghana
region	long	en-GB	NG	Nigeria
region	long	en-GB	JP	Japan
region	long	en-GB	CN	China
region	long	en-GB	IT	Italy
region	long	en-GB	ES	Spain
region	long	en-GB	AC	Ascension Island
region	long	en-GB	ZZ	Unknown Region
region	long	en-GB	001	world
region	long	en-GB	EU	European Union
region	long	en-GB	UN	United Nations
script	long	en-GB	Latn	Latin
script	long	en-GB	Cyrl	Cyrillic
script	long	en-GB	Arab	Arabic
script	long	en-GB	Hans	Simplified
script	long	en-GB	Hant	Traditional
script	long	en-GB	Grek	Greek
script	long	en-GB	Hebr	Hebrew
script	long	en-GB	Zzzz	Unknown Script
currency	long	en-GB	USD	US Dollar
currency	long	en-GB	EUR	Euro
currency	long	en-GB	GBP	British Pound
currency	long	en-GB	JPY	Japanese Yen
currency	long	en-GB	GHS	Ghanaian Cedi
currency	long	en-GB	NGN	Nigerian Naira
currency	long	en-GB	CHF	Swiss Franc
currency	long	en-GB	CAD	Canadian Dollar
currency	long	en-GB	XXX	Unknown Currency
currency	long	en-GB	XAU	Gold
dateTimeField	long	en-GB	year	year
dateTimeField	long	en-GB	month	month
dateTimeField	long	en-GB	day	day
dateTimeField	long	en-GB	hour	hour
dateTimeField	long	en-GB	minute	minute
dateTimeField	long	en-GB	second	second
dateTimeField	long	en-GB	weekday	day of the week
dateTimeField	long	en-GB	era	era
dateTimeField	long	en-GB	quarter	quarter
dateTimeField	long	en-GB	dayPeriod	am/pm
dateTimeField	long	en-GB	timeZoneName	time zone
language	short	en-GB	en	English
language	short	en-GB	en-GB	UK English
language	short	en-GB	en-US	US English
language	short	en-GB	fr	French
language	short	en-GB	fr-CA	Canadian French
language	short	en-GB	de	German
language	short	en-GB	de-AT	Austrian German
language	short	en-GB	es	Spanish
language	short	en-GB	ja	Japanese
language	short	en-GB	zh	Chinese
language	short	en-GB	ar	Arabic
language	short	en-GB	und	root
region	short	en-GB	US	US
region	short	en-GB	GB	UK
region	short	en-GB	FR	France
region	short	en-GB	DE	Germany
region	short	en-GB	GH	Ghana
region	short	en-GB	NG	Nigeria
region	short	en-GB	JP	Japan
region	short	en-GB	CN	China
region	short	en-GB	IT	Italy
region	short	en-GB	ES	Spain
region	short	en-GB	AC	Ascension Island
region	short	en-GB	ZZ	Unknown Region
region	short	en-GB	001	world
region	short	en-GB	EU	European Union
region	short	en-GB	UN	UN
script	short	en-GB	Latn	Latin
script	short	en-GB	Cyrl	Cyrillic
script	short	en-GB	Arab	Arabic
script	short	en-GB	Hans	Simplified
script	short	en-GB	Hant	Traditional
script	short	en-GB	Grek	Greek
script	short	en-GB	Hebr	Hebrew
script	short	en-GB	Zzzz	Unknown Script
currency	short	en-GB	USD	US Dollar
currency	short	en-GB	EUR	Euro
currency	short	en-GB	GBP	British Pound
currency	short	en-GB	JPY	Japanese Yen
currency	short	en-GB	GHS	Ghanaian Cedi
currency	short	en-GB	NGN	Nigerian Naira
currency	short	en-GB	CHF	Swiss Franc
currency	short	en-GB	CAD	Canadian Dollar
currency	short	en-GB	XXX	Unknown Currency
currency	short	en-GB	XAU	Gold
dateTimeField	short	en-GB	year	yr
dateTimeField	short	en-GB	month	mo
dateTimeField	short	en-GB	day	day
dateTimeField	short	en-GB	hour	hr
dateTimeField	short	en-GB	minute	min
dateTimeField	short	en-GB	second	sec
dateTimeField	short	en-GB	weekday	day of wk
dateTimeField	short	en-GB	era	era
dateTimeField	short	en-GB	quarter	qtr
dateTimeField	short	en-GB	dayPeriod	am/pm
dateTimeField	short	en-GB	timeZoneName	zone
calendar	long	en-GB	gregory	Gregorian Calendar
calendar	long	en-GB	buddhist	Buddhist Calendar
calendar	long	en-GB	japanese	Japanese Calendar
calendar	long	en-GB	islamic	Hijri Calendar
calendar	long	en-GB	chinese	Chinese Calendar
language	standard	en-GB	en-GB	English (United Kingdom)
language	standard	en-GB	en-US	English (United States)
language	standard	en-GB	fr-CA	French (Canada)
language	standard	en-GB	de-AT	German (Austria)
language	dialect	en-GB	en-GB	British English
language	dialect	en-GB	en-US	American English
language	dialect	en-GB	fr-CA	Canadian French
language	dialect	en-GB	de-AT	Austrian German
language	long	fr-FR	en	anglais
language	long	fr-FR	en-GB	anglais britannique
language	long	fr-FR	en-US	anglais américain
language	long	fr-FR	fr	français
language	long	fr-FR	fr-CA	français canadien
language	long	fr-FR	de	allemand
language	long	fr-FR	de-AT	allemand autrichien
language	long	fr-FR	es	espagnol
language	long	fr-FR	ja	japonais
language	long	fr-FR	zh	chinois
language	long	fr-FR	ar	arabe
language	long	fr-FR	und	root
region	long	fr-FR	US	États-Unis
region	long	fr-FR	GB	Royaume-Uni
region	long	fr-FR	FR	France
region	long	fr-FR	DE	Allemagne
region	long	fr-FR	GH	Ghana
region	long	fr-FR	NG	Nigeria
region	long	fr-FR	JP	Japon
region	long	fr-FR	CN	Chine
region	long	fr-FR	IT	Italie
region	long	fr-FR	ES	Espagne
region	long	fr-FR	AC	Île de l’Ascension
region	long	fr-FR	ZZ	région inconnue
region	long	fr-FR	001	Monde
region	long	fr-FR	EU	Union européenne
region	long	fr-FR	UN	Nations Unies
script	long	fr-FR	Latn	latin
script	long	fr-FR	Cyrl	cyrillique
script	long	fr-FR	Arab	arabe
script	long	fr-FR	Hans	simplifié
script	long	fr-FR	Hant	traditionnel
script	long	fr-FR	Grek	grec
script	long	fr-FR	Hebr	hébreu
script	long	fr-FR	Zzzz	écriture inconnue
currency	long	fr-FR	USD	dollar des États-Unis
currency	long	fr-FR	EUR	euro
currency	long	fr-FR	GBP	livre sterling
currency	long	fr-FR	JPY	yen japonais
currency	long	fr-FR	GHS	cédi ghanéen
currency	long	fr-FR	NGN	naira nigérian
currency	long	fr-FR	CHF	franc suisse
currency	long	fr-FR	CAD	dollar canadien
currency	long	fr-FR	XXX	devise inconnue ou non valide
currency	long	fr-FR	XAU	or
dateTimeField	long	fr-FR	year	année
dateTimeField	long	fr-FR	month	mois
dateTimeField	long	fr-FR	day	jour
dateTimeField	long	fr-FR	hour	heure
dateTimeField	long	fr-FR	minute	minute
dateTimeField	long	fr-FR	second	seconde
dateTimeField	long	fr-FR	weekday	jour de la semaine
dateTimeField	long	fr-FR	era	ère
dateTimeField	long	fr-FR	quarter	trimestre
dateTimeField	long	fr-FR	dayPeriod	cadran
dateTimeField	long	fr-FR	timeZoneName	fuseau horaire
language	short	fr-FR	en	anglais
language	short	fr-FR	en-GB	anglais britannique
language	short	fr-FR	en-US	anglais américain
language	short	fr-FR	fr	français
language	short	fr-FR	fr-CA	français canadien
language	short	fr-FR	de	allemand
language	short	fr-FR	de-AT	allemand autrichien
language	short	fr-FR	es	espagnol
language	short	fr-FR	ja	japonais
language	short	fr-FR	zh	chinois
language	short	fr-FR	ar	arabe
language	short	fr-FR	und	root
region	short	fr-FR	US	É.-U.
region	short	fr-FR	GB	R.-U.
region	short	fr-FR	FR	France
region	short	fr-FR	DE	Allemagne
region	short	fr-FR	GH	Ghana
region	short	fr-FR	NG	Nigeria
region	short	fr-FR	JP	Japon
region	short	fr-FR	CN	Chine
region	short	fr-FR	IT	Italie
region	short	fr-FR	ES	Espagne
region	short	fr-FR	AC	Île de l’Ascension
region	short	fr-FR	ZZ	région inconnue
region	short	fr-FR	001	Monde
region	short	fr-FR	EU	Union européenne
region	short	fr-FR	UN	ONU
script	short	fr-FR	Latn	latin
script	short	fr-FR	Cyrl	cyrillique
script	short	fr-FR	Arab	arabe
script	short	fr-FR	Hans	simplifié
script	short	fr-FR	Hant	traditionnel
script	short	fr-FR	Grek	grec
script	short	fr-FR	Hebr	hébreu
script	short	fr-FR	Zzzz	écriture inconnue
currency	short	fr-FR	USD	dollar des États-Unis
currency	short	fr-FR	EUR	euro
currency	short	fr-FR	GBP	livre sterling
currency	short	fr-FR	JPY	yen japonais
currency	short	fr-FR	GHS	cédi ghanéen
currency	short	fr-FR	NGN	naira nigérian
currency	short	fr-FR	CHF	franc suisse
currency	short	fr-FR	CAD	dollar canadien
currency	short	fr-FR	XXX	devise inconnue ou non valide
currency	short	fr-FR	XAU	or
dateTimeField	short	fr-FR	year	an
dateTimeField	short	fr-FR	month	m.
dateTimeField	short	fr-FR	day	j
dateTimeField	short	fr-FR	hour	h
dateTimeField	short	fr-FR	minute	min
dateTimeField	short	fr-FR	second	s
dateTimeField	short	fr-FR	weekday	j (sem.)
dateTimeField	short	fr-FR	era	ère
dateTimeField	short	fr-FR	quarter	trim.
dateTimeField	short	fr-FR	dayPeriod	cadran
dateTimeField	short	fr-FR	timeZoneName	fuseau horaire
calendar	long	fr-FR	gregory	calendrier grégorien
calendar	long	fr-FR	buddhist	calendrier bouddhiste
calendar	long	fr-FR	japanese	calendrier japonais
calendar	long	fr-FR	islamic	calendrier hégirien
calendar	long	fr-FR	chinese	calendrier chinois
language	standard	fr-FR	en-GB	anglais (Royaume-Uni)
language	standard	fr-FR	en-US	anglais (États-Unis)
language	standard	fr-FR	fr-CA	français (Canada)
language	standard	fr-FR	de-AT	allemand (Autriche)
language	dialect	fr-FR	en-GB	anglais britannique
language	dialect	fr-FR	en-US	anglais américain
language	dialect	fr-FR	fr-CA	français canadien
language	dialect	fr-FR	de-AT	allemand autrichien
language	long	de-DE	en	Englisch
language	long	de-DE	en-GB	Englisch (Vereinigtes Königreich)
language	long	de-DE	en-US	Englisch (Vereinigte Staaten)
language	long	de-DE	fr	Französisch
language	long	de-DE	fr-CA	Französisch (Kanada)
language	long	de-DE	de	Deutsch
language	long	de-DE	de-AT	Österreichisches Deutsch
language	long	de-DE	es	Spanisch
language	long	de-DE	ja	Japanisch
language	long	de-DE	zh	Chinesisch
language	long	de-DE	ar	Arabisch
language	long	de-DE	und	root
region	long	de-DE	US	Vereinigte Staaten
region	long	de-DE	GB	Vereinigtes Königreich
region	long	de-DE	FR	Frankreich
region	long	de-DE	DE	Deutschland
region	long	de-DE	GH	Ghana
region	long	de-DE	NG	Nigeria
region	long	de-DE	JP	Japan
region	long	de-DE	CN	China
region	long	de-DE	IT	Italien
region	long	de-DE	ES	Spanien
region	long	de-DE	AC	Ascension
region	long	de-DE	ZZ	Unbekannte Region
region	long	de-DE	001	Welt
region	long	de-DE	EU	Europäische Union
region	long	de-DE	UN	Vereinte Nationen
script	long	de-DE	Latn	Lateinisch
script	long	de-DE	Cyrl	Kyrillisch
script	long	de-DE	Arab	Arabisch
script	long	de-DE	Hans	Vereinfacht
script	long	de-DE	Hant	Traditionell
script	long	de-DE	Grek	Griechisch
script	long	de-DE	Hebr	Hebräisch
script	long	de-DE	Zzzz	Unbekannte Schrift
currency	long	de-DE	USD	US-Dollar
currency	long	de-DE	EUR	Euro
currency	long	de-DE	GBP	Britisches Pfund
currency	long	de-DE	JPY	Japanischer Yen
currency	long	de-DE	GHS	Ghanaischer Cedi
currency	long	de-DE	NGN	Nigerianischer Naira
currency	long	de-DE	CHF	Schweizer Franken
currency	long	de-DE	CAD	Kanadischer Dollar
currency	long	de-DE	XXX	Unbekannte Währung
currency	long	de-DE	XAU	Unze Gold
dateTimeField	long	de-DE	year	Jahr
dateTimeField	long	de-DE	month	Monat
dateTimeField	long	de-DE	day	Tag
dateTimeField	long	de-DE	hour	Stunde
dateTimeField	long	de-DE	minute	Minute
dateTimeField	long	de-DE	second	Sekunde
dateTimeField	long	de-DE	weekday	Wochentag
dateTimeField	long	de-DE	era	Epoche
dateTimeField	long	de-DE	quarter	Quartal
dateTimeField	long	de-DE	dayPeriod	Tageshälfte
dateTimeField	long	de-DE	timeZoneName	Zeitzone
language	short	de-DE	en	Englisch
language	short	de-DE	en-GB	Englisch (GB)
language	short	de-DE	en-US	Englisch (USA)
language	short	de-DE	fr	Französisch
language	short	de-DE	fr-CA	Französisch (Kanada)
language	short	de-DE	de	Deutsch
language	short	de-DE	de-AT	Österreichisches Deutsch
language	short	de-DE	es	Spanisch
language	short	de-DE	ja	Japanisch
language	short	de-DE	zh	Chinesisch
language	short	de-DE	ar	Arabisch
language	short	de-DE	und	root
region	short	de-DE	US	USA
region	short	de-DE	GB	UK
region	short	de-DE	FR	Frankreich
region	short	de-DE	DE	Deutschland
region	short	de-DE	GH	Ghana
region	short	de-DE	NG	Nigeria
region	short	de-DE	JP	Japan
region	short	de-DE	CN	China
region	short	de-DE	IT	Italien
region	short	de-DE	ES	Spanien
region	short	de-DE	AC	Ascension
region	short	de-DE	ZZ	Unbekannte Region
region	short	de-DE	001	Welt
region	short	de-DE	EU	Europäische Union
region	short	de-DE	UN	UN
script	short	de-DE	Latn	Lateinisch
script	short	de-DE	Cyrl	Kyrillisch
script	short	de-DE	Arab	Arabisch
script	short	de-DE	Hans	Vereinfacht
script	short	de-DE	Hant	Traditionell
script	short	de-DE	Grek	Griechisch
script	short	de-DE	Hebr	Hebräisch
script	short	de-DE	Zzzz	Unbekannte Schrift
currency	short	de-DE	USD	US-Dollar
currency	short	de-DE	EUR	Euro
currency	short	de-DE	GBP	Britisches Pfund
currency	short	de-DE	JPY	Japanischer Yen
currency	short	de-DE	GHS	Ghanaischer Cedi
currency	short	de-DE	NGN	Nigerianischer Naira
currency	short	de-DE	CHF	Schweizer Franken
currency	short	de-DE	CAD	Kanadischer Dollar
currency	short	de-DE	XXX	Unbekannte Währung
currency	short	de-DE	XAU	Unze Gold
dateTimeField	short	de-DE	year	Jahr
dateTimeField	short	de-DE	month	Mon.
dateTimeField	short	de-DE	day	Tag
dateTimeField	short	de-DE	hour	Std.
dateTimeField	short	de-DE	minute	Min.
dateTimeField	short	de-DE	second	Sek.
dateTimeField	short	de-DE	weekday	Wochentag
dateTimeField	short	de-DE	era	Ep.
dateTimeField	short	de-DE	quarter	Quart.
dateTimeField	short	de-DE	dayPeriod	Tageshälfte
dateTimeField	short	de-DE	timeZoneName	Zeitzone
calendar	long	de-DE	gregory	Gregorianischer Kalender
calendar	long	de-DE	buddhist	Buddhistischer Kalender
calendar	long	de-DE	japanese	Japanischer Kalender
calendar	long	de-DE	islamic	Hidschra-Kalender
calendar	long	de-DE	chinese	Chinesischer Kalender
language	standard	de-DE	en-GB	Englisch (Vereinigtes Königreich)
language	standard	de-DE	en-US	Englisch (Vereinigte Staaten)
language	standard	de-DE	fr-CA	Französisch (Kanada)
language	standard	de-DE	de-AT	Deutsch (Österreich)
language	dialect	de-DE	en-GB	Englisch (Vereinigtes Königreich)
language	dialect	de-DE	en-US	Englisch (Vereinigte Staaten)
language	dialect	de-DE	fr-CA	Französisch (Kanada)
language	dialect	de-DE	de-AT	Österreichisches Deutsch
dateTimeField	narrow	en-US	year	yr
dateTimeField	narrow	en-US	month	mo
dateTimeField	narrow	en-US	day	day
dateTimeField	narrow	en-US	hour	hr
dateTimeField	narrow	en-US	minute	min
dateTimeField	narrow	en-US	second	sec
dateTimeField	narrow	en-US	weekday	day of wk.
dateTimeField	narrow	en-US	era	era
dateTimeField	narrow	en-US	quarter	qtr
dateTimeField	narrow	en-US	dayPeriod	AM/PM
dateTimeField	narrow	en-US	timeZoneName	zone
dateTimeField	narrow	en-GB	year	yr
dateTimeField	narrow	en-GB	month	mo
dateTimeField	narrow	en-GB	day	day
dateTimeField	narrow	en-GB	hour	hr
dateTimeField	narrow	en-GB	minute	min
dateTimeField	narrow	en-GB	second	sec
dateTimeField	narrow	en-GB	weekday	day of wk
dateTimeField	narrow	en-GB	era	era
dateTimeField	narrow	en-GB	quarter	qtr
dateTimeField	narrow	en-GB	dayPeriod	am/pm
dateTimeField	narrow	en-GB	timeZoneName	zone
dateTimeField	narrow	fr-FR	year	a
dateTimeField	narrow	fr-FR	month	m.
dateTimeField	narrow	fr-FR	day	j
dateTimeField	narrow	fr-FR	hour	h
dateTimeField	narrow	fr-FR	minute	min
dateTimeField	narrow	fr-FR	second	s
dateTimeField	narrow	fr-FR	weekday	j (sem.)
dateTimeField	narrow	fr-FR	era	ère
dateTimeField	narrow	fr-FR	quarter	trim.
dateTimeField	narrow	fr-FR	dayPeriod	cadran
dateTimeField	narrow	fr-FR	timeZoneName	fuseau horaire
dateTimeField	narrow	de-DE	year	J
dateTimeField	narrow	de-DE	month	M
dateTimeField	narrow	de-DE	day	Tag
dateTimeField	narrow	de-DE	hour	Std.
dateTimeField	narrow	de-DE	minute	Min.
dateTimeField	narrow	de-DE	second	Sek.
dateTimeField	narrow	de-DE	weekday	Wochent.
dateTimeField	narrow	de-DE	era	E
dateTimeField	narrow	de-DE	quarter	Q
dateTimeField	narrow	de-DE	dayPeriod	Tagesh.
dateTimeField	narrow	de-DE	timeZoneName	Zeitz.
    )LINES";

    const std::string first_got = js.eval(first_script).to_string();
    const std::string second_got = js.eval(second_script).to_string();

    std::vector<std::string> got = split_lines(first_got);
    std::vector<std::string> want = split_lines(first_want);
    bool ok = got.size() == want.size();
    if (!ok) {
        std::cerr << "Intl.DisplayNames suite: first table has " << got.size() << " rows, want "
                  << want.size() << "\n";
        std::cerr << "got:\n" << first_got << "\n";
    }
    std::size_t shown = 0;
    for (std::size_t i = 0; i < got.size() && i < want.size() && shown < 12; ++i) {
        if (got[i] == want[i]) continue;
        std::cerr << "Intl.DisplayNames suite, first table: " << got[i] << "  want  " << want[i] << "\n";
        ok = false;
        ++shown;
    }

    got = split_lines(second_got);
    want = split_lines(second_want);
    if (got.size() != want.size()) {
        std::cerr << "Intl.DisplayNames suite: names table has " << got.size() << " rows, want "
                  << want.size() << "\n";
        ok = false;
    }
    for (std::size_t i = 0; i < got.size() && i < want.size() && shown < 12; ++i) {
        if (got[i] == want[i]) continue;
        std::cerr << "Intl.DisplayNames suite, names table: " << got[i] << "  want  " << want[i] << "\n";
        ok = false;
        ++shown;
    }

    assert(ok);
}
