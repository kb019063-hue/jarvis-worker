// Phase 738, finding 738: `--render-png` is the interface the reftest oracle
// reads, so its pixels are a contract and not a convenience.
//
// tools/reftests/run_reftests.py paints each page and each reference with the
// same binary through `--render-png <file>`, then reads the file back and
// requires the pixels to agree. The harness reports a page it cannot decode or
// that is not a PNG at all, so a writer that starts emitting something else
// fails loudly — but nothing pinned that the *pixels* the writer emits are the
// pixels the renderer painted, which is what Phase 704's suite did for
// `--dump-layout`. A channel swap, a row/column transposition, an alpha
// dropped on the way in or out, or a writer that emits a blank canvas of the
// right size would all grade every pair as a mismatch with no test saying why.
// This suite is what stops that: it walks the same path src/main.cpp walks for
// `--render-png` (clear, render the display list, copy the renderer's pixels
// into an ImageData, save), reads the file back, and requires every pixel and
// the dimensions to be the renderer's own. The in-memory encode/decode pair
// that save_png is built on is pinned the same way, and a file that is not a
// PNG is pinned to fail to decode.
TEST(the_render_png_contract_writes_the_renderer_s_pixels) {
    using namespace litebird;

    // A page whose paint is not one colour: three solid blocks in distinct
    // channels, a gradient that changes along x, and the white background the
    // CLI clears to. A channel swap or a transposition changes a pixel here.
    const std::string html = R"html(
        <!doctype html>
        <html><body style="margin:0">
          <div style="position:absolute;left:10px;top:10px;width:60px;height:60px;
              background-color:rgb(255,0,0)"></div>
          <div style="position:absolute;left:80px;top:10px;width:60px;height:60px;
              background-color:rgb(0,0,255)"></div>
          <div style="position:absolute;left:10px;top:80px;width:60px;height:60px;
              background-color:rgb(0,255,0)"></div>
          <div style="position:absolute;left:80px;top:80px;width:60px;height:60px;
              background:linear-gradient(to right, rgb(0,0,0), rgb(0,0,255))"></div>
        </body></html>
    )html";

    constexpr int kWidth = 200;
    constexpr int kHeight = 150;

    auto doc = HtmlParser::parse(html);
    assert(doc);
    StyleResolver resolver = DocumentStyles::build_resolver(*doc, nullptr,
                                                            static_cast<float>(kWidth),
                                                            static_cast<float>(kHeight));
    auto root = LayoutTree::build(doc, resolver, static_cast<float>(kWidth),
                                   static_cast<float>(kHeight));
    assert(root);

    // The path of `--render-png` in src/main.cpp, step for step.
    BitmapRenderer bmp(kWidth, kHeight);
    bmp.clear(Color::white());
    bmp.render(DisplayList::build(root));

    ImageData img;
    img.width = kWidth;
    img.height = kHeight;
    img.pixels.resize(static_cast<std::size_t>(kWidth) * static_cast<std::size_t>(kHeight));
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            img.set_pixel(x, y, bmp.get_pixel(x, y).to_argb());
        }
    }

    // The premise: the renderer did not paint one colour, so a round trip that
    // lost the pattern would be caught by the comparison below and not by luck.
    bool saw_red = false, saw_blue = false, saw_green = false, saw_white = false;
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            const Color c = bmp.get_pixel(x, y);
            if (c.r > 200 && c.g < 60 && c.b < 60) saw_red = true;
            if (c.b > 200 && c.r < 60 && c.g < 60) saw_blue = true;
            if (c.g > 200 && c.r < 60 && c.b < 60) saw_green = true;
            if (c.r > 240 && c.g > 240 && c.b > 240) saw_white = true;
        }
    }
    assert(saw_red && saw_blue && saw_green && saw_white);

    // The file half: save_png writes the file the reftest harness reads back.
    const auto png_path = std::filesystem::temp_directory_path() /
                          ("litebird-render-png-" + std::to_string(getpid()) + ".png");
    assert(ImageDecoder::save_png(img, png_path.string()));

    auto decoded = ImageDecoder::decode_file(png_path.string());
    assert(decoded);
    assert(decoded->width == kWidth);
    assert(decoded->height == kHeight);
    assert(decoded->pixels.size() == img.pixels.size());
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            const std::size_t at = static_cast<std::size_t>(y) * kWidth + x;
            // The contract, end to end: the file the writer emitted carries the
            // pixels the renderer painted — not the pixels the copy loop
            // happened to leave in the ImageData, which is pinned beside it.
            assert(decoded->pixels[at] == bmp.get_pixel(x, y).to_argb());
            assert(decoded->pixels[at] == img.pixels[at]);
        }
    }
    std::filesystem::remove(png_path);

    // The in-memory half: save_png is encode_png plus a write, and the
    // reftest harness's contract is the bytes, so the pair is pinned too.
    const auto bytes = ImageDecoder::encode_png(img);
    assert(!bytes.empty());
    auto decoded_mem = ImageDecoder::decode_png(bytes.data(), bytes.size());
    assert(decoded_mem);
    assert(decoded_mem->width == kWidth);
    assert(decoded_mem->height == kHeight);
    assert(decoded_mem->pixels == img.pixels);
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            assert(decoded_mem->get_pixel(x, y) == bmp.get_pixel(x, y).to_argb());
        }
    }

    // The other half of the contract: a file that is not a PNG does not read.
    // The harness reports that as "the PNG does not read"; this is what makes
    // a writer that starts emitting something else fail here and not only there.
    const auto bad_path = std::filesystem::temp_directory_path() /
                          ("litebird-render-png-bad-" + std::to_string(getpid()) + ".bin");
    {
        std::ofstream out(bad_path, std::ios::binary);
        const char garbage[] = "this is not a PNG file at all";
        out.write(garbage, static_cast<std::streamsize>(sizeof(garbage) - 1));
    }
    assert(ImageDecoder::decode_file(bad_path.string()) == nullptr);
    std::filesystem::remove(bad_path);
}
