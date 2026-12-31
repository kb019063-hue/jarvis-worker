// Phase 1578, finding 1578: `Intl.Segmenter` segments sentences.
//
// `granularity: "sentence"` was refused with a `RangeError`; it now answers,
// from UAX #29's rules in `src/render/SentenceBounds.cpp` over the
// `Sentence_Break` table the vendored Unicode property file generates. The
// rules themselves are graded against Unicode's own `SentenceBreakTest.txt` by
// `make sentence-conformance` (512/512 cases); this suite holds what a *browser*
// answers for real text, recorded from Node v22.22.3 (ICU 78.2, Unicode 17.0)
// by `tests/computed/1578-sentence-cases.js`, and the word and grapheme rows
// are here so a change to the sentence rules cannot move those boundaries.
//
// The data object for `sentence` carries no `isWordLike` (the last three `api:`
// rows say so), and `word`'s still does.
TEST(intl_segmenter_segments_sentences) {
    struct Case {
        const char* name;
        const char* expected;
    };
    static const Case kCases[] = {
        {"sentence:empty", "[]"},
        {"sentence:one-word", "[[\"Hello\",0]]"},
        {"sentence:three", "[[\"Hello there. \",0],[\"How are you? \",13],[\"I am fine!\",26]]"},
        {"sentence:abbreviation", "[[\"Dr. \",0],[\"Smith went home. \",4],[\"He slept.\",21]]"},
        {"sentence:initials", "[[\"The U.S.A. is big. \",0],[\"Really.\",19]]"},
        {"sentence:close-before-space", "[[\"etc.) \",0],[\"The end.\",6]]"},
        {"sentence:quoted", "[[\"He said \\\"hi.\\\" \",0],[\"Then left.\",14]]"},
        {"sentence:parentheses", "[[\"(He left.) \",0],[\"She stayed.\",11]]"},
        {"sentence:paragraph-separator", "[[\"One line\\n\",0],[\"Two lines. \",9],[\"Three.\",20]]"},
        {"sentence:newlines-only", "[[\"\\n\",0],[\"\\n\",1],[\"A\\n\",2],[\"\\n\",4],[\"B\\n\",5],[\"\\n\",7]]"},
        {"sentence:spaces-around-newline", "[[\"Hi.  \\n\",0],[\"  Bye.\",6]]"},
        {"sentence:lower-after-stop", "[[\"a.b\",0]]"},
        {"sentence:lower-after-space", "[[\"a. b\",0]]"},
        {"sentence:upper-initials", "[[\"A. \",0],[\"B. \",3],[\"C\",6]]"},
        {"sentence:no-space-after-sterm", "[[\"x!\",0],[\"y\",2]]"},
        {"sentence:ellipsis", "[[\"Wait... what? \",0],[\"Yes!\",14]]"},
        {"sentence:two-abbreviations", "[[\"e.g. this and i.e. that. \",0],[\"Ok.\",25]]"},
        {"sentence:number-after-abbreviation", "[[\"See Fig. 3 for details. \",0],[\"Then stop.\",24]]"},
        {"sentence:decimal-point", "[[\"Price is 3.14 dollars. \",0],[\"Fine.\",23]]"},
        {"sentence:digits-both-sides", "[[\"1.5 a. \",0],[\"2\",7]]"},
        {"sentence:tab-after-stop", "[[\"No.\\t\",0],[\"Yes.\",4]]"},
        {"sentence:spanish", "[[\"\302\241Hola! \",0],[\"\302\277Qu\303\251 tal? \",7],[\"Bien.\",17]]"},
        {"sentence:cyrillic", "[[\"\320\234\320\276\321\201\320\272\320\262\320\260. \",0],[\"\320\241\321\202\320\276\320\273\320\270\321\206\320\260. \",8],[\"\320\240\320\276\321\201\321\201\320\270\321\217!\",17]]"},
        {"sentence:cjk", "[[\"\346\235\261\344\272\254\343\201\253\350\241\214\343\201\243\343\201\237\343\200\202\",0],[\"\346\245\275\343\201\227\343\201\213\343\201\243\343\201\237\357\274\201\",7]]"},
        {"sentence:arabic", "[[\"\331\205\330\261\330\255\330\250\330\247. \",0],[\"\331\203\331\212\331\201 \330\255\330\247\331\204\331\203\330\237\",7]]"},
        {"sentence:combining-on-close", "[[\"etc.)\314\201 \",0],[\"The end.\",7]]"},
        {"sentence:word-joiner", "[[\"\342\201\240e\342\201\240t\342\201\240c\342\201\240.\342\201\240 \",0],[\"T\342\201\240h\342\201\240e\",10]]"},
        {"sentence:trailing-space", "[[\"Ends with a stop. \",0]]"},
        {"word:not-moved", "[[\"The\",0,true],[\" \",3,false],[\"quick\",4,true],[\" \",9,false],[\"brown\",10,true],[\" \",15,false],[\"fox\",16,true],[\".\",19,false],[\" \",20,false],[\"Jumps\",21,true],[\"!\",26,false]]"},
        {"word:is-word-like", "[[\"a\",0,true],[\" \",1,false],[\"b\",2,true]]"},
        {"grapheme:not-moved", "[[\"e\314\201\",0],[\"\360\237\230\200\",2],[\"x\",4]]"},
        {"api:resolved", "\"sentence\""},
        {"api:bad-granularity", "RangeError: Value sentences out of range for Intl.Segmenter options property granularity"},
        {"api:sentence-has-is-word-like", "false"},
        {"api:default-granularity", "grapheme"},
    };
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
var results = [];
function OUT(line) { results.push(String(line)); }
const cases = [
  ['sentence:empty', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('')],
  ['sentence:one-word', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('Hello')],
  ['sentence:three', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('Hello there. How are you? I am fine!')],
  ['sentence:abbreviation', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('Dr. Smith went home. He slept.')],
  ['sentence:initials', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('The U.S.A. is big. Really.')],
  ['sentence:close-before-space', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('etc.) The end.')],
  ['sentence:quoted', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('He said "hi." Then left.')],
  ['sentence:parentheses', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('(He left.) She stayed.')],
  ['sentence:paragraph-separator', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('One line\nTwo lines. Three.')],
  ['sentence:newlines-only', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('\n\nA\n\nB\n\n')],
  ['sentence:spaces-around-newline', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('Hi.  \n  Bye.')],
  ['sentence:lower-after-stop', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('a.b')],
  ['sentence:lower-after-space', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('a. b')],
  ['sentence:upper-initials', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('A. B. C')],
  ['sentence:no-space-after-sterm', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('x!y')],
  ['sentence:ellipsis', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('Wait... what? Yes!')],
  ['sentence:two-abbreviations', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('e.g. this and i.e. that. Ok.')],
  ['sentence:number-after-abbreviation', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('See Fig. 3 for details. Then stop.')],
  ['sentence:decimal-point', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('Price is 3.14 dollars. Fine.')],
  ['sentence:digits-both-sides', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('1.5 a. 2')],
  ['sentence:tab-after-stop', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('No.\tYes.')],
  ['sentence:spanish', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('\u00a1Hola! \u00bfQu\u00e9 tal? Bien.')],
  ['sentence:cyrillic', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('\u041c\u043e\u0441\u043a\u0432\u0430. \u0421\u0442\u043e\u043b\u0438\u0446\u0430. \u0420\u043e\u0441\u0441\u0438\u044f!')],
  ['sentence:cjk', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('\u6771\u4eac\u306b\u884c\u3063\u305f\u3002\u697d\u3057\u304b\u3063\u305f\uff01')],
  ['sentence:arabic', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('\u0645\u0631\u062d\u0628\u0627. \u0643\u064a\u0641 \u062d\u0627\u0644\u0643\u061f')],
  ['sentence:combining-on-close', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('etc.)\u0301 The end.')],
  ['sentence:word-joiner', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('\u2060e\u2060t\u2060c\u2060.\u2060 T\u2060h\u2060e')],
  ['sentence:trailing-space', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('Ends with a stop. ')],
  ['word:not-moved', () => new Intl.Segmenter('en', {granularity: 'word'}).segment('The quick brown fox. Jumps!')],
  ['word:is-word-like', () => new Intl.Segmenter('en', {granularity: 'word'}).segment('a b')],
  ['grapheme:not-moved', () => new Intl.Segmenter('en', {granularity: 'grapheme'}).segment('e\u0301\u{1F600}x')],
];

function answer(name, makeSegments) {
  const [kind, ...rest] = name.split(':');
  const segments = makeSegments();
  if (kind === 'api') return segments;
  const parts = [];
  for (const part of segments) {
    const entry = [part.segment, part.index];
    if (kind === 'word') entry.push('isWordLike' in part ? part.isWordLike : 'absent');
    parts.push(entry);
  }
  return JSON.stringify(parts);
}

for (const [name, make] of cases) {
  OUT(name + '\t' + answer(name, make));
}

// ---- the interface, asked of Node the same way ---------------------------
OUT('api:resolved\t' + JSON.stringify(new Intl.Segmenter('en', {granularity: 'sentence'}).resolvedOptions().granularity));
OUT('api:bad-granularity\t' + (function () {
  try {
    new Intl.Segmenter('en', {granularity: 'sentences'});
    return 'no throw';
  } catch (e) {
    return e.name + ': ' + e.message;
  }
})());
OUT('api:sentence-has-is-word-like\t' + (function () {
  const seg = new Intl.Segmenter('en', {granularity: 'sentence'});
  for (const part of seg.segment('One. Two.')) return 'isWordLike' in part;
  return 'no segments';
})());
OUT('api:default-granularity\t' + new Intl.Segmenter('en').resolvedOptions().granularity);

)JS");
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(30));
    const std::string got = js.eval("results.join('\\n')").to_string();
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start <= got.size()) {
        const std::size_t end = got.find('\n', start);
        lines.push_back(got.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (end == std::string::npos) break;
        start = end + 1;
    }
    assert(lines.size() == sizeof(kCases) / sizeof(kCases[0]));
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const std::string want = std::string(kCases[i].name) + "\t" + kCases[i].expected;
        if (lines[i] != want) {
            std::fprintf(stderr, "case %zu %s\n  want [%s]\n  got  [%s]\n", i, kCases[i].name,
                         want.c_str(), lines[i].c_str());
        }
        assert(lines[i] == want);
    }
}
