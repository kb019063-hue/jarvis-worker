// Phase 1483, finding 1483: Canvas 2D's own `letterSpacing` counted one character
// too few and kept the ligatures the spacing had taken away from CSS.
//
// Found by Phase 1465's measurement of the CSS side
// (`docs/phases/1465-a-non-zero-letter-spacing-turns-off-the-ligatures.md`,
// "What is not this phase's") and by the canvas probe beside it. Chromium
// 158.0.0, read through `tools/watch/chrome.sh` on 27 December 2026, 100px
// DejaVu Sans, `measureText(...).width`:
//
//   case                    letterSpacing  wordSpacing   Chromium    engine, before
//   "a"                     10px           0px            71.279       61.279
//   "ab"                    10px           0px           144.756      134.756
//   "abc"                   10px           0px           209.736      199.736
//   "a "                    10px           0px           113.066      103.066
//   "fi"                    10px           0px            82.988       62.988
//   "b "                     0px          20px           115.264       95.264
//   "a  "                    0px          20px           164.854      124.854
//   " b"                     0px          20px            95.264       95.264
//   " b "                    0px          20px           127.051      127.051
//   "a b"                   10px          20px           206.543      196.543
//
// Two rules explain every line. **A letter space follows every character, the
// last one included** — "a" gains 10 and "abc" 30 — where the engine dropped the
// final gap; and **a word space follows every U+0020** — a trailing one and one
// between spaces too — **unless the string opens with a space**, where Chromium
// measures none at all (" b" and " b " are the widths they are at zero word
// spacing). The engine counted neither the leading exclusion nor the trailing
// inclusion, so "a  " was 40px short.
//
// And `fi` is 20px wider than one letter space can explain: the letter spacing
// turns the optional ligatures off, as CSS Text 3 §3.1 says and Phase 1465 made
// the cascade do, so the two characters are two glyphs. Chromium's ink says so
// where the width alone could not — `actualBoundingBoxRight` for "fi" at 10px is
// 64.205 against 54.000 unspaced, a gap between the letters.
//
// The numbers are pinned on the CC0 fixture `tests/font/977-space.ttf` (1000
// upem; `A` 1000, `B` 1200, the `A B` ligature 1600, the space 600 → at 20px
// 20, 24, 32 and 12), so they are the font's and not the host's.

namespace {

/// A fresh `w`×`h` canvas as `ck`, the idiom of Phase 417's suite.
void fresh_spacing_canvas(JsInterpreter& js, const char* tag, int w, int h) {
    js.eval(std::string("var ") + tag + " = document.createElement('canvas'); " + tag +
            ".width = " + std::to_string(w) + "; " + tag + ".height = " + std::to_string(h) + ";");
    js.eval(std::string("var ck = ") + tag + ".getContext('2d');");
}

} // namespace

TEST(canvas_letter_spacing_counts_every_character_and_turns_the_ligatures_off) {
    using namespace litebird;

    // The face, registered where the canvas's family lookup will find it.
    auto& fr = FontRenderer::instance();
    struct Restore {
        FontRenderer& target;
        FontRenderer saved;
        explicit Restore(FontRenderer& f) : target(f), saved(std::move(f)) { f = saved; }
        ~Restore() { target = std::move(saved); }
    } restore(fr);
    fr.clear_webfonts();
    fr.set_fallbacks({});
    std::ifstream file("tests/font/977-space.ttf", std::ios::binary | std::ios::ate);
    assert(file);
    const auto size = file.tellg();
    assert(size > 0);
    std::vector<uint8_t> bytes(static_cast<std::size_t>(size));
    file.seekg(0);
    file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    assert(file);
    fr.register_webfont("dunlinlig", {[&] { return bytes; }});

    TestPage page;
    JsInterpreter& js = page.js;

    // ---- 1. The advance of every character, the last one included -----------
    auto width = [&](const std::string& text, const std::string& letter, const std::string& word) {
        fresh_spacing_canvas(js, "m", 400, 40);
        js.eval("ck.font = '20px dunlinlig';");
        js.eval("ck.letterSpacing = '" + letter + "'; ck.wordSpacing = '" + word + "';");
        return js.eval("ck.measureText('" + text + "').width").to_number();
    };
    // `A` is 20px and `B` 24px over that face; the ligature is 32.
    assert(std::fabs(width("AB", "0px", "0px") - 32.0) < 0.01);
    assert(std::fabs(width("A", "0px", "0px") - 20.0) < 0.01);
    // One letter space after the single character — the gap the engine dropped.
    assert(std::fabs(width("A", "10px", "0px") - 30.0) < 0.01);
    // Two characters: the ligature is not made, so 20 + 24, and 10 after each.
    assert(std::fabs(width("AB", "10px", "0px") - 64.0) < 0.01);
    // A negative spacing takes them away and still turns the ligature off.
    assert(std::fabs(width("AB", "-10px", "0px") - 24.0) < 0.01);
    // `0` is the exception: no spacing, and the ligature stands.
    assert(std::fabs(width("AB", "0px", "0px") - 32.0) < 0.01);
    assert(std::fabs(width("", "10px", "10px") - 0.0) < 0.01);

    // ---- 2. The word space: every U+0020, unless the string opens with one ---
    // `A B` is 20 + 12 + 24 over that face.
    assert(std::fabs(width("A B", "0px", "0px") - 56.0) < 0.01);
    assert(std::fabs(width("A B", "0px", "10px") - 66.0) < 0.01);
    // A trailing space takes it as well (Chromium 158: "b " is 20px wider at
    // 20px word spacing), which is the half the engine lost.
    assert(std::fabs(width("A ", "0px", "0px") - 32.0) < 0.01);
    assert(std::fabs(width("A ", "0px", "10px") - 42.0) < 0.01);
    // Two of them take two.
    assert(std::fabs(width("A  ", "0px", "10px") - 64.0) < 0.01);
    // A string that opens with a space takes none at all — Chromium's answer.
    assert(std::fabs(width(" A", "0px", "10px") - 32.0) < 0.01);
    assert(std::fabs(width(" A ", "0px", "10px") - 44.0) < 0.01);
    // The letter spacing is unaffected by that exclusion.
    assert(std::fabs(width(" A", "5px", "10px") - 42.0) < 0.01);
    // And both together, on a string that does not open with a space.
    assert(std::fabs(width("A B", "5px", "10px") - 81.0) < 0.01);

    // ---- 3. The trailing gap is advance and not ink --------------------------
    // A single character cannot be a ligature, so this is the spacing alone: its
    // width grows by the letter space and its ink does not move at all. Chromium
    // 158 answers the same way — `a` at 100px measures 71.279 with the ink right
    // edge it has at 61.279 — and it is what says the gap belongs in the advance.
    fresh_spacing_canvas(js, "box", 400, 40);
    js.eval("ck.font = '20px dunlinlig';"
            "var abR0 = ck.measureText('A').actualBoundingBoxRight;"
            "var w0 = ck.measureText('A').width;");
    js.eval("ck.letterSpacing = '10px';"
            "var abR1 = ck.measureText('A').actualBoundingBoxRight;"
            "var w1 = ck.measureText('A').width;");
    assert(js.eval("String(Math.round(w1 - w0))").to_string() == "10");
    assert(js.eval("String(Math.round(abR1 - abR0))").to_string() == "0");
    // On two characters the same gap sits between the glyphs instead, so the
    // second one's ink moves right by exactly 10 — and the last gap is still
    // only in the advance: `B`'s ink ends 38px in and the width is 64.
    fresh_spacing_canvas(js, "box2", 400, 40);
    js.eval("ck.font = '20px dunlinlig'; var bare = ck.measureText('B').actualBoundingBoxRight;");
    js.eval("ck.letterSpacing = '10px'; var spaced = ck.measureText('B').actualBoundingBoxRight;");
    assert(js.eval("String(Math.round(spaced - bare))").to_string() == "0");
    assert(js.eval("String(Math.round(ck.measureText('AB').actualBoundingBoxRight))")
               .to_string() == "38");
    assert(js.eval("String(Math.round(ck.measureText('AB').width))").to_string() == "64");

    // ---- 4. The ink itself: one rectangle ligated, two spaced ----------------
    js.eval("function gaps(cx, w, h) { var d = cx.getImageData(0, 0, w, h).data;"
            "var cols = []; for (var x = 0; x < w; x++) { var any = false;"
            "for (var y = 0; y < h; y++) { if (d[(y * w + x) * 4 + 3] > 0) { any = true; break; } }"
            "cols.push(any); } var first = cols.indexOf(true), last = cols.lastIndexOf(true);"
            "if (first < 0) return 0; var runs = 1; for (var i = first; i <= last; i++) {"
            "if (!cols[i] && cols[i - 1]) runs++; } return runs; }");
    fresh_spacing_canvas(js, "k1", 200, 40);
    js.eval("ck.font = '20px dunlinlig'; ck.fillStyle = '#000000'; ck.fillText('AB', 5, 30);"
            "var tight = gaps(ck, 200, 40);");
    fresh_spacing_canvas(js, "k2", 200, 40);
    js.eval("ck.font = '20px dunlinlig'; ck.fillStyle = '#000000'; ck.letterSpacing = '10px';"
            "ck.fillText('AB', 5, 30); var spaced = gaps(ck, 200, 40);");
    // One ink run is the ligature; two are the two letters the spacing keeps
    // apart, which is the drawing of §3.1's rule.
    assert(js.eval("String(tight)").to_string() == "1");
    assert(js.eval("String(spaced)").to_string() == "2");
}
