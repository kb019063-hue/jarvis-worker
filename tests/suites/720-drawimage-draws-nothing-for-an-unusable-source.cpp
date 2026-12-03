// Phase 720, finding 720: drawImage draws nothing for an unusable source.
//
// HTML §4.12.5.1 separates a wrong *kind* of argument from an unusable
// *source*, and drawImage threw the same TypeError for both. A value that is
// no image source at all — a string — is a TypeError, and that stays. But an
// `<img>` with no `src`, one whose fetch failed (404), one whose bytes do not
// decode, and an `ImageBitmap` that `close()` detached are step 2's "return,
// without drawing anything": no exception, no taint, no pixel moved. Throwing
// there turned a page's fallback path into a crash: the standard says there
// is merely nothing to draw yet.
//
// The same call is what answers the row's other half: the `<img>` branch
// fetches and decodes on demand, so a page that draws before any layout pass
// still gets its picture — asserted here as the control the unusable cases
// are measured against, and because the row's "Still open" described the
// TypeError for exactly that draw.

namespace {

std::string two_by_two_red_png() {
    const auto crc32 = [](const std::string& data) {
        static uint32_t table[256];
        static bool built = false;
        if (!built) {
            for (uint32_t i = 0; i < 256; ++i) {
                uint32_t c = i;
                for (int k = 0; k < 8; ++k) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
                table[i] = c;
            }
            built = true;
        }
        uint32_t c = 0xFFFFFFFFu;
        for (unsigned char b : data) c = table[(c ^ b) & 0xFF] ^ (c >> 8);
        return c ^ 0xFFFFFFFFu;
    };
    const auto be32 = [](uint32_t v) {
        std::string out;
        for (int shift = 24; shift >= 0; shift -= 8) out += static_cast<char>((v >> shift) & 0xFF);
        return out;
    };
    const auto chunk = [&](const std::string& kind, const std::string& body) {
        return be32(static_cast<uint32_t>(body.size())) + kind + body + be32(crc32(kind + body));
    };
    // One final stored (uncompressed) deflate block, so no zlib call is
    // needed here.
    static const unsigned char kIdat[] = {
        0x78, 0x01, 0x01, 0x12, 0x00, 0xED, 0xFF,
        0x00, 0xFF, 0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0x00, 0xFF,
        0xFF, 0x00, 0x00, 0xFF,
        0x47, 0xCA, 0x07, 0xF9
    };
    const std::string header = be32(2) + be32(2) + std::string("\x08\x06\x00\x00\x00", 5);
    return std::string("\x89PNG\r\n\x1a\n", 8) + chunk("IHDR", header) +
           chunk("IDAT", std::string(reinterpret_cast<const char*>(kIdat), sizeof(kIdat))) +
           chunk("IEND", "");
}

} // namespace

TEST(drawimage_of_an_unusable_source_draws_nothing_and_does_not_throw) {
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "litebird_drawimage_unusable";
    fs::create_directories(dir);
    {
        std::ofstream out(dir / "red.png", std::ios::binary);
        const std::string png = two_by_two_red_png();
        out.write(png.data(), static_cast<std::streamsize>(png.size()));
    }
    {
        std::ofstream out(dir / "not-an-image.png", std::ios::binary);
        out.write("this file's bytes decode to nothing", 33);
    }
    ResourceLoader::set_origin_root_for_testing("https://drawimg.example.test", dir.string());

    auto doc = std::make_shared<Document>();
    doc->set_url("https://drawimg.example.test/index.html");
    JsInterpreter js(doc);
    js.load_page("<!doctype html><img id=ok src=\"https://drawimg.example.test/red.png\">"
                 "<canvas id=a width=4 height=4></canvas>"
                 "<script>"
                 "  window.okimg = document.getElementById('ok');"
                 "  window.cv = document.getElementById('a');"
                 "  window.ctx = cv.getContext('2d');"
                 "</script>", true);
    js.notify_document_loaded();
    EventLoop::default_loop().run_until_idle(std::chrono::seconds(3));

    // Deliberately no layout build: every draw below happens before one, which
    // is the draw the row's "Still open" described.

    // Each attempt paints the marker pixel first and reads it back after: a
    // silent no-draw and a thrown error both leave it alone, so the pixel is
    // not what tells them apart — the exception (or its absence) is, and the
    // pixel proves the unusable draw moved nothing.
    js.eval("window.marker = function () {"
            "  ctx.clearRect(0, 0, 4, 4);"
            "  ctx.fillStyle = '#101010'; ctx.fillRect(0, 0, 1, 1);"
            "  return Array.from(ctx.getImageData(0, 0, 1, 1).data).join(',');"
            "};"
            "window.attempt = function (f) {"
            "  try { f(); return 'ok'; } catch (e) { return 'err:' + e.name; }"
            "};"
            "window.clean = function () {"
            "  try { return 'data:' + String(cv.toDataURL()).slice(5, 22); }"
            "  catch (e) { return 'err:' + e.name; }"
            "};");

    // --- The control: a usable image drawn before layout draws for real. The
    // loader fetches and decodes on demand; the row's "a page that draws
    // before layout gets a TypeError" no longer describes this.
    js.eval("marker();");
    const std::string control = js.eval(
        "attempt(function () { ctx.drawImage(okimg, 0, 0); }) + '|' +"
        "Array.from(ctx.getImageData(0, 0, 1, 1).data).join(',')").to_string();
    assert(control == "ok|255,0,0,255");

    // --- A fetch that failed: no exception, nothing drawn, canvas still
    // readable (the origin-clean step is about pixels drawn, and none were).
    js.eval("var src404 = document.createElement('img');"
            "src404.src = 'https://drawimg.example.test/missing.png';"
            "window.src404 = src404;");
    assert(js.eval("marker(); attempt(function () { ctx.drawImage(src404, 0, 0); })").to_string() == "ok");
    assert(js.eval("Array.from(ctx.getImageData(0, 0, 1, 1).data).join(',')").to_string() == "16,16,16,255");
    assert(js.eval("clean()").to_string() == "data:image/png;base64,");

    // --- An element with no `src` at all: the same silent answer.
    js.eval("var nosrc = document.createElement('img'); window.nosrc = nosrc;");
    assert(js.eval("marker(); attempt(function () { ctx.drawImage(nosrc, 0, 0); })").to_string() == "ok");
    assert(js.eval("Array.from(ctx.getImageData(0, 0, 1, 1).data).join(',')").to_string() == "16,16,16,255");

    // --- Bytes that do not decode: the fetch succeeds and the source is
    // still unusable — the same silent answer, not a thrown error.
    js.eval("var junk = document.createElement('img');"
            "junk.src = 'https://drawimg.example.test/not-an-image.png';"
            "window.junk = junk;");
    assert(js.eval("marker(); attempt(function () { ctx.drawImage(junk, 0, 0); })").to_string() == "ok");
    assert(js.eval("Array.from(ctx.getImageData(0, 0, 1, 1).data).join(',')").to_string() == "16,16,16,255");
    assert(js.eval("clean()").to_string() == "data:image/png;base64,");

    // --- A closed ImageBitmap is [[Detached]]: the standard's return-without-
    // drawing, where it used to be the thrown TypeError too.
    js.eval("window.bm = null; createImageBitmap(cv).then(function (b) { window.bm = b; });");
    js.eval("void 0");
    assert(js.eval("String(window.bm && window.bm.width)").to_string() == "4");
    assert(js.eval("window.bm.close(); marker();"
                   "attempt(function () { ctx.drawImage(window.bm, 0, 0); })").to_string() == "ok");
    assert(js.eval("Array.from(ctx.getImageData(0, 0, 1, 1).data).join(',')").to_string() == "16,16,16,255");

    // --- A value that is no image source at all is still a TypeError: the
    // thrown case is the wrong *kind* of argument, and only that.
    assert(js.eval("marker(); attempt(function () { ctx.drawImage('x', 0, 0); })").to_string() == "err:TypeError");
    assert(js.eval("Array.from(ctx.getImageData(0, 0, 1, 1).data).join(',')").to_string() == "16,16,16,255");
    assert(js.eval("attempt(function () { ctx.drawImage(cv, 0); })").to_string() == "err:TypeError");

    // --- The empty source rectangle keeps its long-standing silent answer
    // (§4.12.5.1: zero `sw` returns without drawing), pinned here so the
    // unusable-source change cannot quietly disturb it.
    assert(js.eval("marker(); attempt(function () { ctx.drawImage(okimg, 0, 0, 0, 4, 0, 0, 4, 4); })"
           ).to_string() == "ok");
    assert(js.eval("Array.from(ctx.getImageData(0, 0, 1, 1).data).join(',')").to_string() == "16,16,16,255");
}
