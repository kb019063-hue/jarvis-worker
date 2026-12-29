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

// Phase 1551, finding 1551: `Intl.Segmenter` had one granularity. Phase 1442
// built `grapheme` on the caret walk's UAX #29 tables and refused `word` and
// `sentence` with a RangeError; this phase adds `word`, so a page that wanted
// the words of a sentence (a search box, a word count, a double-click's
// extent) no longer had to guess them.
//
// The oracle is Node v22.22.3 (ICU 78.2, Unicode 17.0), as it was for the
// grapheme tables and every `Intl` phase. The class table is *derived by
// probing* that segmenter -- `tools/gen_word_break_tables.py` puts every code
// point in seventeen contexts and reads the fingerprint of its answers -- so
// the classes are ICU's and not a UCD file somebody transcribed.
//
// Two tables. The first is 45 strings of text and the segments they make:
// words, numbers, the six "between two of the same" classes (`can't`, `3.14`,
// `1,000`, `A.B.C`), the extenders (`under_score`, `x_y_z`), emoji ZWJ and
// regional-indicator pairs, the newline classes (`x\r\ny` is one segment),
// and scripts whose words are letters (Greek, Cyrillic, Devanagari, Thai).
// The second is the object's shape: `resolvedOptions().granularity` is what the
// object was made with, `isWordLike` is on the data object only for words, and
// `containing()` answers the segment an index falls in.
//
// Two divergences, named rather than hidden:
//
//   * **Han, Hiragana and Hangul are dictionary words in ICU.** `日本語` is one
//     segment there and three here, and `한국어` likewise: UAX #29 leaves those
//     scripts as `Other`, so the boundaries are the possible-word ones and the
//     dictionary that joins them is data this engine does not carry. Katakana
//     is a class of its own and agrees, as the `カタカナ・テスト` row shows.
//   * **`sentence` is still a RangeError**, and its row says so -- that
//     granularity is the next piece of the row, not this phase's.
TEST(intl_segmenter_segments_words) {
    using namespace litebird;

    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    JsInterpreter& js = page.js;

    const std::string script = R"JS(
(function () {
const corpus = ["Hello, world!", "can't stop", "3.14 and 1,000", "a-b", "under_score", "x²+y", "日本語のテキスト", "한국어", "カタカナ・テスト", "😀👍🏽 ok", "  spaced  out  ", "", "a", "_", "--", "...", "1.", "١٢٣", "№5", "foo@bar.com", "http://x.y/z", "e.g. this", "A.B.C", "αβγ δεζ", "Привет, мир", "नमस्ते दुनिया", "áb", "a‍b", "🇬🇭🇺🇸 flags", "12:30", "3,14", "$1,000.50", "a—b", "«quoted»", "tab\there", "line\nbreak", "x\r\ny", "1st 2nd 3rd", "U.S.A.", "e.g.,i.e.", "ไทย", "ab", "x_y_z", "ＡＢＣ１２３", "½ ⅓", "3–4"];
const w = new Intl.Segmenter('en', {granularity: 'word'});
const out = [];
for (const s of corpus) {
  out.push(JSON.stringify(s) + "\t" + [...w.segment(s)].map(x => JSON.stringify(x.segment) + "/" + x.isWordLike).join("|"));
}
const g = new Intl.Segmenter('en', {granularity: 'grapheme'});
const first_g = [...g.segment('ab')][0];
const first_w = [...w.segment('a b')][0];
const shape = [];
shape.push("word granularity=" + w.resolvedOptions().granularity);
shape.push("grapheme granularity=" + g.resolvedOptions().granularity);
shape.push("default granularity=" + new Intl.Segmenter().resolvedOptions().granularity);
shape.push("grapheme keys=" + Object.keys(first_g).join(","));
shape.push("word keys=" + Object.keys(first_w).join(","));
shape.push("word containing(1)=" + JSON.stringify({...w.segment('a b').containing(1)}));
shape.push("word containing(3)=" + JSON.stringify({...w.segment('a b').containing(3)}));
shape.push("word containing(-1)=" + String(w.segment('a b').containing(-1)));
shape.push("word containing(99)=" + String(w.segment('a b').containing(99)));
shape.push("word count=" + [...w.segment('a b c')].length);
shape.push("word indexes=" + [...w.segment('a b c')].map(x => x.index).join(","));
shape.push("isWordLike of space=" + String(first_w.isWordLike));
shape.push("segment length=" + w.segment('ab').length);
let sentence = null;
try { new Intl.Segmenter('en', {granularity: 'sentence'}); } catch (e) { sentence = e.constructor.name + ": " + e.message; }
shape.push("sentence=" + String(sentence));
let bad = null;
try { new Intl.Segmenter('en', {granularity: 'bogus'}); } catch (e) { bad = e.constructor.name + ": " + e.message; }
shape.push("bad granularity=" + String(bad));
return out.join('\n') + '\n---\n' + shape.join('\n');
})()
    )JS";

    const std::string expected = R"LINES(
"Hello, world!"	"Hello"/true|","/false|" "/false|"world"/true|"!"/false
"can't stop"	"can't"/true|" "/false|"stop"/true
"3.14 and 1,000"	"3.14"/true|" "/false|"and"/true|" "/false|"1,000"/true
"a-b"	"a"/true|"-"/false|"b"/true
"under_score"	"under_score"/true
"x²+y"	"x"/true|"²"/false|"+"/false|"y"/true
"日本語のテキスト"	"日"/true|"本"/true|"語"/true|"の"/true|"テキスト"/true
"한국어"	"한"/true|"국"/true|"어"/true
"カタカナ・テスト"	"カタカナ"/true|"・"/false|"テスト"/true
"😀👍🏽 ok"	"😀"/false|"👍🏽"/false|" "/false|"ok"/true
"  spaced  out  "	"  "/false|"spaced"/true|"  "/false|"out"/true|"  "/false
""	
"a"	"a"/true
"_"	"_"/false
"--"	"-"/false|"-"/false
"..."	"."/false|"."/false|"."/false
"1."	"1"/true|"."/false
"١٢٣"	"١٢٣"/true
"№5"	"№"/false|"5"/true
"foo@bar.com"	"foo"/true|"@"/false|"bar.com"/true
"http://x.y/z"	"http"/true|":"/false|"/"/false|"/"/false|"x.y"/true|"/"/false|"z"/true
"e.g. this"	"e.g"/true|"."/false|" "/false|"this"/true
"A.B.C"	"A.B.C"/true
"αβγ δεζ"	"αβγ"/true|" "/false|"δεζ"/true
"Привет, мир"	"Привет"/true|","/false|" "/false|"мир"/true
"नमस्ते दुनिया"	"नमस्ते"/true|" "/false|"दुनिया"/true
"áb"	"áb"/true
"a‍b"	"a‍b"/true
"🇬🇭🇺🇸 flags"	"🇬🇭"/false|"🇺🇸"/false|" "/false|"flags"/true
"12:30"	"12"/true|":"/false|"30"/true
"3,14"	"3,14"/true
"$1,000.50"	"$"/false|"1,000.50"/true
"a—b"	"a"/true|"—"/false|"b"/true
"«quoted»"	"«"/false|"quoted"/true|"»"/false
"tab\there"	"tab"/true|"\t"/false|"here"/true
"line\nbreak"	"line"/true|"\n"/false|"break"/true
"x\r\ny"	"x"/true|"\r\n"/false|"y"/true
"1st 2nd 3rd"	"1st"/true|" "/false|"2nd"/true|" "/false|"3rd"/true
"U.S.A."	"U.S.A"/true|"."/false
"e.g.,i.e."	"e.g"/true|"."/false|","/false|"i.e"/true|"."/false
"ไทย"	"ไทย"/true
"ab"	"ab"/true
"x_y_z"	"x_y_z"/true
"ＡＢＣ１２３"	"ＡＢＣ１２３"/true
"½ ⅓"	"½"/false|" "/false|"⅓"/false
"3–4"	"3"/true|"–"/false|"4"/true
---
word granularity=word
grapheme granularity=grapheme
default granularity=grapheme
grapheme keys=segment,index,input
word keys=segment,index,input,isWordLike
word containing(1)={"segment":" ","index":1,"input":"a b","isWordLike":false}
word containing(3)={}
word containing(-1)=undefined
word containing(99)=undefined
word count=5
word indexes=0,1,2,3,4
isWordLike of space=true
segment length=undefined
sentence=RangeError: Intl.Segmenter granularity "sentence" is not supported yet; "grapheme" and "word" are
bad granularity=RangeError: Value bogus out of range for Intl.Segmenter options property granularity
)LINES";

    const std::string got_text = js.eval(script).to_string();
    std::vector<std::string> got = split_lines(got_text);
    std::vector<std::string> want = split_lines(expected);
    bool ok = got.size() == want.size();
    if (!ok) {
        std::cerr << "Intl.Segmenter word suite: " << got.size() << " rows, want " << want.size() << "\n";
    }
    int shown = 0;
    for (std::size_t i = 0; i < got.size() && i < want.size() && shown < 12; ++i) {
        if (got[i] == want[i]) continue;
        std::cerr << "Intl.Segmenter word suite: " << got[i] << "  want  " << want[i] << "\n";
        ok = false;
        ++shown;
    }
    assert(ok);
}
