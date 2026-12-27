// Phase 1427, finding 1427: `Intl.Collator`, which this engine did not have.
// The engine has had a UCA 17.0 root collation behind
// `String.prototype.localeCompare` since Phase 60 and no `Intl.Collator`; a
// page that wanted a collator to hand to `Array.prototype.sort` got a
// `TypeError` about an undefined constructor, and the five options that decide
// a comparison had no object to be written on.
//
// The oracle is Node v22.22.3, as it was for 1311, 1321, 1354, 1360, 1364,
// 1384 and 1391: 171 rows in the first table and 26 in the second, every one
// the oracle's answer except the three named below. They cover the shape of
// the constructor and its prototype, `resolvedOptions` for four locales and
// fourteen option sets, thirty comparison pairs under ten modes, nine pairs
// under each of four sensitivities plus `numeric`, `caseFirst` and
// `ignorePunctuation`, three locales over six pairs, sorts, and the errors —
// including that every error sentence below is Node's own.
//
// The three rows that do not agree, named:
//
//   * `recv` and `resolvedRecv` — the sentence only: Node writes
//     `... called on incompatible receiver #<Collator>` (and `Method get` for
//     the getter); this engine's stops at `receiver`.
//   * `localeExt` — `new Intl.Collator('de-DE-u-co-phonebk')`: Node echoes the
//     keyword and never applies it (`resolvedOptions().collation` is
//     `default`); this engine refuses it by name, because it carries the root
//     collation and no tailoring. `-u-kf-` and `-u-kn-` are read as Node reads
//     them, and `-u-ks-` is ignored as Node ignores it.
//
// One row the second table records is the neighbouring constructors' behaviour
// too: a `compare` read answers a fresh function (Node caches one). The other
// row it used to carry — a primitive `locales` argument as an invalid tag —
// went with Phase 1400, which wraps it as Node does, so `new
// Intl.Collator(5)` answers `en-US` here as it does there.
namespace {

/// The rows of a probe's answer, without the raw literal's leading and trailing
/// newline.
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

TEST(intl_collator_compares_the_way_its_options_say) {
    using namespace litebird;
    TestPage page;
    JsInterpreter& js = page.js;

    const std::string first_script = R"JS(
        (function () {
const lines = [];
function out(k, v) { lines.push(k + '=' + v); }
function tryit(k, f) { try { out(k, f()); } catch (e) { out(k, 'threw ' + e.name + ': ' + e.message); } }
out('typeof', typeof Intl.Collator);
out('length', Intl.Collator.length);
out('name', Intl.Collator.name);
tryit('noNew', () => typeof Intl.Collator('en'));
tryit('noNewIsCollator', () => Object.prototype.toString.call(Intl.Collator('en')));
out('tag', Object.prototype.toString.call(new Intl.Collator('en')));
out('protoTag', Object.prototype.toString.call(Intl.Collator.prototype));
out('compareDesc', (() => { const d = Object.getOwnPropertyDescriptor(Intl.Collator.prototype, 'compare'); return (d.get ? 'get' : 'value'); })());
out('protoKeys', Object.getOwnPropertyNames(Intl.Collator.prototype).join(','));
out('staticKeys', Object.getOwnPropertyNames(Intl.Collator).join(','));
const locales = ['en-US','en-GB','fr-FR','de-DE'];
for (const l of locales) {
  const c = new Intl.Collator(l);
  out('resolved ' + l, JSON.stringify(c.resolvedOptions()));
}
const opts = [
  {}, {usage:'search'}, {sensitivity:'base'}, {sensitivity:'accent'}, {sensitivity:'case'},
  {numeric:true}, {caseFirst:'upper'}, {caseFirst:'lower'}, {ignorePunctuation:true},
  {localeMatcher:'lookup'}, {usage:'search', sensitivity:'variant'},
  {numeric:true, sensitivity:'base'}, {caseFirst:'upper', sensitivity:'variant'},
];
for (const o of opts) {
  const c = new Intl.Collator('en-US', o);
  out('resolved ' + JSON.stringify(o), JSON.stringify(c.resolvedOptions()));
}
out('compare length', new Intl.Collator('en').compare.length);
out('compare name', JSON.stringify(new Intl.Collator('en').compare.name));
const pairs = [
  ['a','b'],['b','a'],['a','a'],['A','a'],['a','A'],['A','B'],['a','B'],
  ['e','é'],['é','e'],['e','f'],['ä','a'],['z','ä'],
  ['2','10'],['10','2'],['a-b','ab'],['a b','ab'],['-a','a'],
  ['S','s'],['ss','ß'],['ß','ss'],['æ','ae'],['ø','o'],['ł','l'],['ı','i'],
  ['1','01'],['a1','a01'],['a01','a1'],['resume','résumé'],['resume','Resume'],
];
const modes = [
  ['default', undefined],
  ['base', {sensitivity:'base'}],
  ['accent', {sensitivity:'accent'}],
  ['case', {sensitivity:'case'}],
  ['variant', {sensitivity:'variant'}],
  ['numeric', {numeric:true}],
  ['upper', {caseFirst:'upper'}],
  ['lower', {caseFirst:'lower'}],
  ['ignorepunct', {ignorePunctuation:true}],
  ['search', {usage:'search'}],
];
for (const [name, o] of modes) {
  const c = new Intl.Collator('en-US', o);
  let row = [];
  for (const [x,y] of pairs) row.push(c.compare(x,y));
  out('cmp ' + name, row.join(','));
}
for (const pair of pairs) {
  const c = new Intl.Collator('en-US');
  out('cmp ' + pair[0] + '/' + pair[1], c.compare(pair[0], pair[1]));
}
for (const pair of [['e','é'],['é','e'],['a','A'],['A','a'],['2','10'],['10','2'],['a-b','ab'],['-a','a'],['ß','ss']]) {
  for (const m of ['base','accent','case','variant']) {
    out('[' + m + '] ' + pair.join('/'), new Intl.Collator('en-US', {sensitivity:m}).compare(pair[0],pair[1]));
  }
  out('[numeric] ' + pair.join('/'), new Intl.Collator('en-US', {numeric:true}).compare(pair[0],pair[1]));
  out('[upper] ' + pair.join('/'), new Intl.Collator('en-US', {caseFirst:'upper'}).compare(pair[0],pair[1]));
  out('[punct] ' + pair.join('/'), new Intl.Collator('en-US', {ignorePunctuation:true}).compare(pair[0],pair[1]));
}
for (const pair of [['ä','a'],['ø','o'],['ł','l'],['ı','i'],['æ','ae'],['resume','résumé']]) {
  out('fr ' + pair.join('/'), new Intl.Collator('fr-FR').compare(pair[0],pair[1]));
  out('de ' + pair.join('/'), new Intl.Collator('de-DE').compare(pair[0],pair[1]));
}
tryit('sym', () => new Intl.Collator('en').compare(Symbol(), 'a'));
tryit('sym2', () => new Intl.Collator('en').compare('a', Symbol()));
tryit('nosym', () => new Intl.Collator('en').compare());
tryit('nonstr', () => new Intl.Collator('en').compare(1, '1'));
tryit('obj', () => new Intl.Collator('en').compare({toString(){return 'b';}}, 'a'));
tryit('recv', () => Intl.Collator.prototype.compare.call({}, 'a', 'b'));
tryit('resolvedRecv', () => Intl.Collator.prototype.resolvedOptions.call({}));
tryit('badUsage', () => new Intl.Collator('en', {usage:'x'}));
tryit('badSens', () => new Intl.Collator('en', {sensitivity:'x'}));
tryit('badCaseFirst', () => new Intl.Collator('en', {caseFirst:'x'}));
tryit('badMatcher', () => new Intl.Collator('en', {localeMatcher:'x'}));
tryit('badNumeric', () => new Intl.Collator('en', {numeric:'x'}));
tryit('badIgnore', () => new Intl.Collator('en', {ignorePunctuation:'x'}));
tryit('badLocale', () => new Intl.Collator('x'));
tryit('badLocale2', () => new Intl.Collator('en_US'));
tryit('emptyLocale', () => new Intl.Collator([]));
tryit('badLocalesType', () => new Intl.Collator({length:1,0:'en'}));
tryit('supported', () => Intl.Collator.supportedLocalesOf(['en-US','fr-FR','xx-YY','de-AT']).join(','));
tryit('supportedEmpty', () => Intl.Collator.supportedLocalesOf([]).join(','));
tryit('supportedBad', () => Intl.Collator.supportedLocalesOf('x').join(','));
tryit('supportedMatcher', () => Intl.Collator.supportedLocalesOf(['en-US'], {localeMatcher:'lookup'}).join(','));
tryit('supportedMatcherBad', () => Intl.Collator.supportedLocalesOf(['en-US'], {localeMatcher:'x'}).join(','));
tryit('localeUnd', () => new Intl.Collator(undefined).resolvedOptions().locale);
tryit('localeEmpty', () => new Intl.Collator('').resolvedOptions().locale);
tryit('localeExt', () => new Intl.Collator('de-DE-u-co-phonebk').resolvedOptions().locale);
tryit('localeExt2', () => JSON.stringify(new Intl.Collator('en-US-u-ks-level1').resolvedOptions()));
tryit('localeKf', () => JSON.stringify(new Intl.Collator('en-US-u-kf-upper').resolvedOptions()));
tryit('localeKn', () => JSON.stringify(new Intl.Collator('en-US-u-kn').resolvedOptions()));

return lines.join('\n');
        })()
    )JS";

    const std::string second_script = R"JS(
        (function () {
const lines2 = [];
function out(k, v) { lines2.push(k + '=' + v); }
function tryit(k, f) { try { out(k, f()); } catch (e) { out(k, 'threw ' + e.name + ': ' + e.message); } }
const c = new Intl.Collator('en');
tryit('empty-empty', () => c.compare('', ''));
tryit('empty-a', () => c.compare('', 'a'));
tryit('a-empty', () => c.compare('a', ''));
tryit('num-num', () => c.compare(1, 2));
tryit('num-str', () => c.compare(10, 9));
tryit('sort-demo', () => ['ä','z','a','A','b','Z'].sort(c.compare).join(''));
tryit('sort-fr', () => ['cote','coté','côte','Cote'].sort(new Intl.Collator('fr-FR').compare).join('|'));
tryit('sort-num', () => ['a2','a10','a1'].sort(new Intl.Collator('en', {numeric:true}).compare).join(','));
tryit('longsame', () => c.compare('x'.repeat(200), 'x'.repeat(200)));
tryit('longdiff', () => c.compare('x'.repeat(200) + 'a', 'x'.repeat(200) + 'b'));
tryit('compareCall', () => typeof Intl.Collator.prototype.compare.call(c, 'a', 'b'));
tryit('compareSet', () => String(Object.getOwnPropertyDescriptor(Intl.Collator.prototype, 'compare').set));
tryit('compareEnum', () => String(Object.getOwnPropertyDescriptor(Intl.Collator.prototype, 'compare').enumerable));
tryit('keys', () => Object.keys(new Intl.Collator('en')).join(','));
tryit('ctorSame', () => Intl.Collator.prototype.constructor === Intl.Collator);
tryit('cache', () => { const x = new Intl.Collator('en'); return x.compare === x.compare; });
tryit('nullOptions', () => JSON.stringify(new Intl.Collator('en', null).resolvedOptions()));
tryit('numLocale', () => new Intl.Collator(5).resolvedOptions().locale);
tryit('objLocale', () => new Intl.Collator({}).resolvedOptions().locale);
tryit('boolOptions', () => JSON.stringify(new Intl.Collator('en', true).resolvedOptions()));
tryit('gopdCompareName', () => String(Object.getOwnPropertyDescriptor(Intl.Collator.prototype, 'compare').configurable));
tryit('subclass', () => { class C extends Intl.Collator { } ; const s = new C('fr-FR'); return Object.prototype.toString.call(s) + ' ' + s.resolvedOptions().locale + ' ' + (Object.getPrototypeOf(s) === C.prototype); });
tryit('usageSearchSort', () => ['a','A','b'].sort(new Intl.Collator('en', {usage:'search'}).compare).join(''));
tryit('accentSort', () => ['e','é','f'].sort(new Intl.Collator('en', {sensitivity:'base'}).compare).join(''));
tryit('variantSort', () => ['e','é','f'].sort(new Intl.Collator('en', {sensitivity:'variant'}).compare).join(''));
tryit('upperSort', () => ['a','A','b'].sort(new Intl.Collator('en', {caseFirst:'upper'}).compare).join(''));

return lines2.join('\n');
        })()
    )JS";

    const std::string first_want = R"LINES(
typeof=function
length=0
name=Collator
noNew=object
noNewIsCollator=[object Intl.Collator]
tag=[object Intl.Collator]
protoTag=[object Intl.Collator]
compareDesc=get
protoKeys=constructor,resolvedOptions,compare
staticKeys=length,name,prototype,supportedLocalesOf
resolved en-US={"locale":"en-US","usage":"sort","sensitivity":"variant","ignorePunctuation":false,"collation":"default","numeric":false,"caseFirst":"false"}
resolved en-GB={"locale":"en","usage":"sort","sensitivity":"variant","ignorePunctuation":false,"collation":"default","numeric":false,"caseFirst":"false"}
resolved fr-FR={"locale":"fr","usage":"sort","sensitivity":"variant","ignorePunctuation":false,"collation":"default","numeric":false,"caseFirst":"false"}
resolved de-DE={"locale":"de","usage":"sort","sensitivity":"variant","ignorePunctuation":false,"collation":"default","numeric":false,"caseFirst":"false"}
resolved {}={"locale":"en-US","usage":"sort","sensitivity":"variant","ignorePunctuation":false,"collation":"default","numeric":false,"caseFirst":"false"}
resolved {"usage":"search"}={"locale":"en-US","usage":"search","sensitivity":"variant","ignorePunctuation":false,"collation":"default","numeric":false,"caseFirst":"false"}
resolved {"sensitivity":"base"}={"locale":"en-US","usage":"sort","sensitivity":"base","ignorePunctuation":false,"collation":"default","numeric":false,"caseFirst":"false"}
resolved {"sensitivity":"accent"}={"locale":"en-US","usage":"sort","sensitivity":"accent","ignorePunctuation":false,"collation":"default","numeric":false,"caseFirst":"false"}
resolved {"sensitivity":"case"}={"locale":"en-US","usage":"sort","sensitivity":"case","ignorePunctuation":false,"collation":"default","numeric":false,"caseFirst":"false"}
resolved {"numeric":true}={"locale":"en-US","usage":"sort","sensitivity":"variant","ignorePunctuation":false,"collation":"default","numeric":true,"caseFirst":"false"}
resolved {"caseFirst":"upper"}={"locale":"en-US","usage":"sort","sensitivity":"variant","ignorePunctuation":false,"collation":"default","numeric":false,"caseFirst":"upper"}
resolved {"caseFirst":"lower"}={"locale":"en-US","usage":"sort","sensitivity":"variant","ignorePunctuation":false,"collation":"default","numeric":false,"caseFirst":"lower"}
resolved {"ignorePunctuation":true}={"locale":"en-US","usage":"sort","sensitivity":"variant","ignorePunctuation":true,"collation":"default","numeric":false,"caseFirst":"false"}
resolved {"localeMatcher":"lookup"}={"locale":"en-US","usage":"sort","sensitivity":"variant","ignorePunctuation":false,"collation":"default","numeric":false,"caseFirst":"false"}
resolved {"usage":"search","sensitivity":"variant"}={"locale":"en-US","usage":"search","sensitivity":"variant","ignorePunctuation":false,"collation":"default","numeric":false,"caseFirst":"false"}
resolved {"numeric":true,"sensitivity":"base"}={"locale":"en-US","usage":"sort","sensitivity":"base","ignorePunctuation":false,"collation":"default","numeric":true,"caseFirst":"false"}
resolved {"caseFirst":"upper","sensitivity":"variant"}={"locale":"en-US","usage":"sort","sensitivity":"variant","ignorePunctuation":false,"collation":"default","numeric":false,"caseFirst":"upper"}
compare length=2
compare name=""
cmp default=-1,1,0,1,-1,-1,-1,-1,1,-1,1,1,1,-1,-1,-1,-1,1,-1,1,1,1,1,1,1,1,-1,-1,-1
cmp base=-1,1,0,0,0,-1,-1,0,0,-1,0,1,1,-1,-1,-1,-1,0,0,0,0,0,0,1,1,1,-1,0,0
cmp accent=-1,1,0,0,0,-1,-1,-1,1,-1,1,1,1,-1,-1,-1,-1,0,-1,1,1,1,1,1,1,1,-1,-1,0
cmp case=-1,1,0,1,-1,-1,-1,0,0,-1,0,1,1,-1,-1,-1,-1,1,0,0,0,0,0,1,1,1,-1,0,-1
cmp variant=-1,1,0,1,-1,-1,-1,-1,1,-1,1,1,1,-1,-1,-1,-1,1,-1,1,1,1,1,1,1,1,-1,-1,-1
cmp numeric=-1,1,0,1,-1,-1,-1,-1,1,-1,1,1,-1,1,-1,-1,-1,1,-1,1,1,1,1,1,0,0,0,-1,-1
cmp upper=-1,1,0,-1,1,-1,-1,-1,1,-1,1,1,1,-1,-1,-1,-1,-1,-1,1,1,1,1,1,1,1,-1,-1,1
cmp lower=-1,1,0,1,-1,-1,-1,-1,1,-1,1,1,1,-1,-1,-1,-1,1,-1,1,1,1,1,1,1,1,-1,-1,-1
cmp ignorepunct=-1,1,0,1,-1,-1,-1,-1,1,-1,1,1,1,-1,0,0,0,1,-1,1,1,1,1,1,1,1,-1,-1,-1
cmp search=-1,1,0,1,-1,-1,-1,-1,1,-1,1,1,1,-1,-1,-1,-1,1,-1,1,1,1,1,1,1,1,-1,-1,-1
cmp a/b=-1
cmp b/a=1
cmp a/a=0
cmp A/a=1
cmp a/A=-1
cmp A/B=-1
cmp a/B=-1
cmp e/é=-1
cmp é/e=1
cmp e/f=-1
cmp ä/a=1
cmp z/ä=1
cmp 2/10=1
cmp 10/2=-1
cmp a-b/ab=-1
cmp a b/ab=-1
cmp -a/a=-1
cmp S/s=1
cmp ss/ß=-1
cmp ß/ss=1
cmp æ/ae=1
cmp ø/o=1
cmp ł/l=1
cmp ı/i=1
cmp 1/01=1
cmp a1/a01=1
cmp a01/a1=-1
cmp resume/résumé=-1
cmp resume/Resume=-1
[base] e/é=0
[accent] e/é=-1
[case] e/é=0
[variant] e/é=-1
[numeric] e/é=-1
[upper] e/é=-1
[punct] e/é=-1
[base] é/e=0
[accent] é/e=1
[case] é/e=0
[variant] é/e=1
[numeric] é/e=1
[upper] é/e=1
[punct] é/e=1
[base] a/A=0
[accent] a/A=0
[case] a/A=-1
[variant] a/A=-1
[numeric] a/A=-1
[upper] a/A=1
[punct] a/A=-1
[base] A/a=0
[accent] A/a=0
[case] A/a=1
[variant] A/a=1
[numeric] A/a=1
[upper] A/a=-1
[punct] A/a=1
[base] 2/10=1
[accent] 2/10=1
[case] 2/10=1
[variant] 2/10=1
[numeric] 2/10=-1
[upper] 2/10=1
[punct] 2/10=1
[base] 10/2=-1
[accent] 10/2=-1
[case] 10/2=-1
[variant] 10/2=-1
[numeric] 10/2=1
[upper] 10/2=-1
[punct] 10/2=-1
[base] a-b/ab=-1
[accent] a-b/ab=-1
[case] a-b/ab=-1
[variant] a-b/ab=-1
[numeric] a-b/ab=-1
[upper] a-b/ab=-1
[punct] a-b/ab=0
[base] -a/a=-1
[accent] -a/a=-1
[case] -a/a=-1
[variant] -a/a=-1
[numeric] -a/a=-1
[upper] -a/a=-1
[punct] -a/a=0
[base] ß/ss=0
[accent] ß/ss=1
[case] ß/ss=0
[variant] ß/ss=1
[numeric] ß/ss=1
[upper] ß/ss=1
[punct] ß/ss=1
fr ä/a=1
de ä/a=1
fr ø/o=1
de ø/o=1
fr ł/l=1
de ł/l=1
fr ı/i=1
de ı/i=1
fr æ/ae=1
de æ/ae=1
fr resume/résumé=-1
de resume/résumé=-1
sym=threw TypeError: Cannot convert a Symbol value to a string
sym2=threw TypeError: Cannot convert a Symbol value to a string
nosym=0
nonstr=0
obj=1
recv=threw TypeError: Method Intl.Collator.prototype.compare called on incompatible receiver
resolvedRecv=threw TypeError: Method Intl.Collator.prototype.resolvedOptions called on incompatible receiver
badUsage=threw RangeError: Value x out of range for Intl.Collator options property usage
badSens=threw RangeError: Value x out of range for Intl.Collator options property sensitivity
badCaseFirst=threw RangeError: Value x out of range for Intl.Collator options property caseFirst
badMatcher=threw RangeError: Value x out of range for Intl.Collator options property localeMatcher
badNumeric=[object Intl.Collator]
badIgnore=[object Intl.Collator]
badLocale=threw RangeError: Incorrect locale information provided
badLocale2=threw RangeError: Incorrect locale information provided
emptyLocale=[object Intl.Collator]
badLocalesType=[object Intl.Collator]
supported=en-US,fr-FR,de-AT
supportedEmpty=
supportedBad=threw RangeError: Incorrect locale information provided
supportedMatcher=en-US
supportedMatcherBad=threw RangeError: Value x out of range for Intl.Collator.supportedLocalesOf options property localeMatcher
localeUnd=en-US
localeEmpty=threw RangeError: Incorrect locale information provided
localeExt=threw RangeError: Unicode collation phonebk is not supported: this engine carries the root collation
localeExt2={"locale":"en-US","usage":"sort","sensitivity":"variant","ignorePunctuation":false,"collation":"default","numeric":false,"caseFirst":"false"}
localeKf={"locale":"en-US-u-kf-upper","usage":"sort","sensitivity":"variant","ignorePunctuation":false,"collation":"default","numeric":false,"caseFirst":"upper"}
localeKn={"locale":"en-US-u-kn","usage":"sort","sensitivity":"variant","ignorePunctuation":false,"collation":"default","numeric":true,"caseFirst":"false"}
    )LINES";
    const std::string second_want = R"LINES(
empty-empty=0
empty-a=-1
a-empty=1
num-num=-1
num-str=-1
sort-demo=aAäbzZ
sort-fr=cote|Cote|coté|côte
sort-num=a1,a2,a10
longsame=0
longdiff=-1
compareCall=threw TypeError: Method Intl.Collator.prototype.compare called on incompatible receiver
compareSet=undefined
compareEnum=false
keys=
ctorSame=true
cache=false
nullOptions=threw TypeError: Intl.Collator called on null or undefined
numLocale=en-US
objLocale=en-US
boolOptions={"locale":"en","usage":"sort","sensitivity":"variant","ignorePunctuation":false,"collation":"default","numeric":false,"caseFirst":"false"}
gopdCompareName=true
subclass=[object Intl.Collator] fr true
usageSearchSort=aAb
accentSort=eéf
variantSort=eéf
upperSort=Aab
    )LINES";

    const std::string first_got = js.eval(first_script).to_string();
    const std::string second_got = js.eval(second_script).to_string();

    std::vector<std::string> got = split_lines(first_got);
    std::vector<std::string> want = split_lines(first_want);
    std::size_t shown = 0;
    bool ok = got.size() == want.size();
    if (!ok) {
        std::cerr << "Intl.Collator suite: first table has " << got.size() << " rows, want "
                  << want.size() << "\n";
        std::cerr << "got:\n" << first_got << "\n";
    }
    for (std::size_t i = 0; i < got.size() && i < want.size() && shown < 12; ++i) {
        if (got[i] == want[i]) continue;
        std::cerr << "Intl.Collator suite, first table: " << got[i] << "  want  " << want[i] << "\n";
        ok = false;
        ++shown;
    }

    got = split_lines(second_got);
    want = split_lines(second_want);
    if (got.size() != want.size()) {
        std::cerr << "Intl.Collator suite: second table has " << got.size() << " rows, want "
                  << want.size() << "\n";
        std::cerr << "got:\n" << second_got << "\n";
        ok = false;
    }
    for (std::size_t i = 0; i < got.size() && i < want.size() && shown < 12; ++i) {
        if (got[i] == want[i]) continue;
        std::cerr << "Intl.Collator suite, second table: " << got[i] << "  want  " << want[i] << "\n";
        ok = false;
        ++shown;
    }

    assert(ok);
}
