// Phase 1380, finding 1380: a canvas operation that reads the destination
// (`copy`, `source-in`, `source-out`, `destination-in`, `destination-atop`)
// changes the pixels the shape does not reach as well, and the browser applies
// it to the whole clip region of the draw, not only to the shape.
//
// Found from the Still open clause of
// `docs/tasks/980-twelve-of-the-sixteen-composite-operations-of-a-canvas.md`,
// which had wondered whether the antialiased edge of a blended shape differs.
// It does not: measured on 23 December 2026 against Chromium 158.0.0 through
// `tools/watch/chrome.sh`, the engine already answers every one of the sixteen
// operations identically at a half-covered edge (a `fillRect(1.5, 0, 2, 8)`
// under a half-alpha blue over opaque red prints 64/128/64 alpha and the same
// RGB in both). What differs is the pixels the shape does not touch at all.
//
// In Chromium 158, on an 8 by 8 canvas filled opaque red and then drawn with an
// opaque blue `fillRect(4, 4, 1, 1)`:
//
//   copy              the other 63 pixels are transparent: 1 opaque pixel
//   copy, clipped to `rect(2, 2, 2, 2)`
//                     exactly those 4 pixels are cleared, 60 stay red
//   destination-in    the other 63 pixels are transparent too
//   source-in         the same
//   destination-atop  the same
//   source-out        everything is transparent, the shape included
//   destination-out   the other 63 pixels are untouched red -- the operation
//                     does not read the destination in a way an empty source
//                     changes
//   source-over, multiply, screen, xor, lighter
//                     untouched outside the shape
//
// The engine painted the covered pixels and stopped, so `copy` left 63 red
// pixels where the browser leaves one. The five operations are the ones whose
// result with an empty source is not the destination; this suite holds the
// whole region for each of them, the clip that bounds it, and the controls that
// must not move.
TEST(a_destination_reading_operation_covers_the_clip) {
    using namespace litebird;

    TestPage page;
    page.js.load_page(
        "<!doctype html><html><body><canvas id=\"c\" width=\"8\" height=\"8\"></canvas></body></html>");
    page.js.notify_document_loaded();
    page.js.eval(
        "var g = document.getElementById('c').getContext('2d');"
        // Opaque red everywhere, the operation asked for, an opaque blue shape
        // at (rx, 4) one pixel square, and the whole canvas read back as four
        // properties of one string: how many pixels are opaque, what the four
        // corners are, what the shape's pixel is.
        "function probe(op, rx, clip) {"
        "  g.save(); g.globalCompositeOperation = 'source-over';"
        "  g.clearRect(0, 0, 8, 8);"
        "  g.fillStyle = 'rgb(255,0,0)'; g.fillRect(0, 0, 8, 8);"
        "  if (clip) { g.beginPath(); g.rect(2, 2, 2, 2); g.clip(); }"
        "  g.globalCompositeOperation = op;"
        "  g.fillStyle = 'rgb(0,0,255)'; g.fillRect(rx, 4, 1, 1);"
        "  g.restore();"
        "  var d = g.getImageData(0, 0, 8, 8).data;"
        "  var opaque = 0;"
        "  for (var i = 3; i < d.length; i += 4) if (d[i] > 0) opaque++;"
        "  function at(x, y) { var i = (y * 8 + x) * 4;"
        "    return d[i] + ',' + d[i+1] + ',' + d[i+2] + ',' + d[i+3]; }"
        "  return opaque + ' ' + at(0, 0) + ' ' + at(7, 7) + ' ' + at(rx, 4);"
        "}");

    const auto probe = [&](const char* op, int rx, bool clip) {
        return page
            .js.eval(std::string("probe('") + op + "', " + std::to_string(rx) + ", " +
                     (clip ? "true" : "false") + ")")
            .to_string();
    };

    // ---- 1. `copy` applies to the whole canvas ---------------------------
    // One opaque pixel, blue, at (4, 4); every other pixel transparent. The
    // engine before this phase answered `64 255,0,0,255 255,0,0,255 0,0,255,255`.
    assert(probe("copy", 4, false) == "1 0,0,0,0 0,0,0,0 0,0,255,255");

    // ---- 2. A clip bounds it: the draw may change the clip and nothing else
    // A `rect(2, 2, 2, 2)` clip over a shape at (4, 4), which is outside it:
    // the four clipped pixels are cleared and the other sixty stay red. That is
    // the measurement that says the region is the clip, not the canvas and not
    // the shape.
    const std::string clipped = probe("copy", 4, true);
    assert(clipped.rfind("60 ", 0) == 0);
    assert(clipped.find("255,0,0,255") != std::string::npos);
    // The shape's own pixel is outside the clip, so it stayed red.
    assert(clipped.find("255,0,0,255 255,0,0,255") != std::string::npos);

    // ---- 3. The four other destination-reading operations do the same -----
    // The two corners the shape never reaches are gone, whatever the shape's
    // own pixel answers.
    const auto fields = [](const std::string& answer) {
        std::vector<std::string> parts;
        std::string current;
        for (char ch : answer) {
            if (ch == ' ') { parts.push_back(current); current.clear(); }
            else current.push_back(ch);
        }
        parts.push_back(current);
        return parts;
    };
    for (const char* op : {"source-in", "source-out", "destination-in", "destination-atop"}) {
        const std::vector<std::string> parts = fields(probe(op, 4, false));
        assert(parts.size() == 4);
        assert(parts[1] == "0,0,0,0");
        assert(parts[2] == "0,0,0,0");
    }
    // The shape's pixel still answers for itself: `destination-in` keeps the
    // destination inside the source (red, opaque), `source-in` the source.
    assert(probe("destination-in", 4, false) == "1 0,0,0,0 0,0,0,0 255,0,0,255");
    assert(probe("source-in", 4, false) == "1 0,0,0,0 0,0,0,0 0,0,255,255");
    // `source-out` keeps what is outside the destination, so nothing survives.
    assert(probe("source-out", 4, false) == "0 0,0,0,0 0,0,0,0 0,0,0,0");
    // `destination-atop` keeps the destination where the source is, so the
    // shape's pixel is red and the rest is gone -- and it is translucent there,
    // because the destination keeps the source's alpha.
    assert(probe("destination-atop", 4, false) == "1 0,0,0,0 0,0,0,0 255,0,0,255");

    // ---- 4. The operations that do not read the destination stay put ------
    // `destination-out` darkens only what the source covers; `source-over`,
    // `multiply`, `xor` and `lighter` leave the other 63 pixels as they were.
    for (const char* op : {"source-over", "destination-out", "multiply", "screen", "xor", "lighter",
                           "overlay", "darken", "lighten"}) {
        const std::vector<std::string> parts = fields(probe(op, 4, false));
        assert(parts.size() == 4);
        assert(parts[1] == "255,0,0,255");
        assert(parts[2] == "255,0,0,255");
    }

    // ---- 5. A partly covered shape still leaves nothing outside it --------
    // The half-covered case that the task row had wondered about: a `copy` of a
    // shape from x=1.5 to 3.5 is 64/128/64 alpha across columns 1 to 3 and
    // transparent everywhere else, exactly as Chromium 158 answers.
    page.js.eval(
        "function fractional(op) {"
        "  g.save(); g.globalCompositeOperation = 'source-over';"
        "  g.clearRect(0, 0, 8, 8);"
        "  g.fillStyle = 'rgb(255,0,0)'; g.fillRect(0, 0, 8, 8);"
        "  g.globalCompositeOperation = op;"
        "  g.fillStyle = 'rgba(0,0,255,0.5)'; g.fillRect(1.5, 0, 2, 8);"
        "  g.restore();"
        "  var d = g.getImageData(0, 0, 8, 8).data;"
        "  var cols = [];"
        "  for (var x = 0; x < 5; x++) { var i = (4 * 8 + x) * 4;"
        "    cols.push(d[i] + ',' + d[i+1] + ',' + d[i+2] + ',' + d[i+3]); }"
        "  return cols.join(' | ');"
        "}");
    assert(page.js.eval("fractional('copy')").to_string() ==
           "0,0,0,0 | 0,0,255,64 | 0,0,255,128 | 0,0,255,64 | 0,0,0,0");
    // And the same edge under an operation that does not read the destination
    // is untouched outside the shape, which is the control for this phase.
    assert(page.js.eval("fractional('destination-out')").to_string() ==
           "255,0,0,255 | 255,0,0,191 | 255,0,0,127 | 255,0,0,191 | 255,0,0,255");
}
