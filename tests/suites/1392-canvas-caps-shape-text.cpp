// Phase 1392, finding 1392: Canvas caps features reach both measurement and paint.
TEST(canvas_font_variant_caps_shapes_all_text_runs) {
    using namespace litebird;
    std::size_t checks = 0;
    auto require = [&](bool ok) {
        ++checks;
        if (!ok) std::cerr << "Canvas caps check " << checks << " failed\n";
        assert(ok);
    };
    FontRenderer& fonts = FontRenderer::instance();
    struct RestoreFonts {
        FontRenderer& target;
        FontRenderer saved;
        explicit RestoreFonts(FontRenderer& f) : target(f), saved(std::move(f)) { f = saved; }
        ~RestoreFonts() { target = std::move(saved); }
    } restore(fonts);
    require(fonts.register_font_file("tests/font/1349-caps.ttf") != FontRenderer::kNoFamily);
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval("var ca=document.createElement('canvas'); ca.width=180; ca.height=60;"
            "var cx=ca.getContext('2d'); cx.font='20px Caps1349';"
            "var oc=new OffscreenCanvas(180,60); var ox=oc.getContext('2d'); ox.font='20px Caps1349';");
    struct Case { const char* mode; const char* text; double expected; };
    const Case cases[] = {
        {"normal", "abfAB", 100}, {"small-caps", "abfAB", 76},
        {"all-small-caps", "abfAB", 60.8}, {"petite-caps", "cdCD", 60.8},
        {"all-petite-caps", "cdCD", 42.4}, {"unicase", "eE", 22.4},
        {"titling-caps", "Ff", 31.6}, {"small-caps", "xyz", 60},
        {"small-caps", "ab\\u200bfAB", 76}, {"all-small-caps", "ab\\u200bfAB", 60.8},
    };
    for (const char* context : {"cx", "ox"}) {
        for (const Case& c : cases) {
            js.eval(std::string(context) + ".fontVariantCaps='" + c.mode + "';");
            const double width = js.eval(std::string(context) + ".measureText('" + c.text + "').width").to_number();
            require(std::fabs(width - c.expected) < 0.03);
        }
        js.eval(std::string(context) + ".fontVariantCaps='small-caps';" + context +
                ".save();" + context + ".fontVariantCaps='normal';" + context + ".restore();" +
                context + ".fontVariantCaps='invalid';");
        require(js.eval(std::string(context) + ".fontVariantCaps").to_string() == "small-caps");
        require(std::fabs(js.eval(std::string(context) + ".measureText('ab').width").to_number() - 24) < 0.03);
        // RLO forces the RTL run path even though these fixture glyphs are Latin.
        const double rtl_normal = js.eval(std::string(context) + ".fontVariantCaps='normal';" + context +
                                          ".measureText('\\u202eab\\u202c').width").to_number();
        const double rtl_small = js.eval(std::string(context) + ".fontVariantCaps='small-caps';" + context +
                                         ".measureText('\\u202eab\\u202c').width").to_number();
        require(std::fabs(rtl_normal - 40) < 0.03);
        require(std::fabs(rtl_small - 24) < 0.03);
    }
    js.eval("function capsInk(ctx,mode,stroke,limited){"
            "ctx.clearRect(0,0,180,60);ctx.fontVariantCaps=mode;"
            "if(stroke){if(limited)ctx.strokeText('ab',10,35,25);else ctx.strokeText('ab',10,35);}"
            "else {if(limited)ctx.fillText('ab',10,35,25);else ctx.fillText('ab',10,35);}"
            "var d=ctx.getImageData(0,0,180,60).data;var right=-1;"
            "for(var x=0;x<180;x++)for(var y=0;y<60;y++)if(d[(y*180+x)*4+3])right=x;return right;}");
    for (const char* context : {"cx", "ox"}) {
        for (const char* stroke : {"false", "true"}) {
            const std::string args = std::string(context) + ",";
            const std::string suffix = std::string(",") + stroke + ",false)";
            const double normal = js.eval("capsInk(" + args + "'normal'" + suffix).to_number();
            const double small = js.eval("capsInk(" + args + "'small-caps'" + suffix).to_number();
            require(normal > 0 && small > 0 && small < normal);
            const double limited = js.eval("capsInk(" + args + "'normal'," + stroke + ",true)").to_number();
            require(limited > 0 && limited < normal);
        }
    }
    std::cout << "Canvas caps: " << checks << " checks\n";
}
