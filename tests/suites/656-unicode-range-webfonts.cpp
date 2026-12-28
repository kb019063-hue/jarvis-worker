// Phase 656, finding 656: CSS Fonts 4 ranges restrict download AND glyph use.
TEST(unicode_range_selects_only_the_matching_composite_font_members) {
    using Ranges = std::vector<std::pair<uint32_t, uint32_t>>;
    std::size_t checks = 0;
    auto require = [&](bool yes) { ++checks; if (!yes) std::cerr << "unicode-range check " << checks << " failed\n"; assert(yes); };
    auto parse = [&](const std::string& descriptors) {
        const auto sheet = CssParser::parse("@font-face{font-family:R;src:url(x);" + descriptors + "}");
        require(sheet.font_faces.size() == 1);
        return sheet.font_faces[0].unicode_ranges;
    };
    const Ranges all{{0, 0x10ffff}};
    require(parse("") == all);
    for (const auto& [css, expected] : std::vector<std::pair<std::string, Ranges>>{
        {"U+58", {{0x58,0x58}}}, {"u+000058", {{0x58,0x58}}},
        {"U+0-10FFFF", all}, {"U+10????", {{0x100000,0x10ffff}}},
        {"U+?", {{0,15}}}, {"U+?????", {{0,0xfffff}}},
        {"U+4??", {{0x400,0x4ff}}}, {"U+AbCd", {{0xabcd,0xabcd}}},
        {"U+D800-DFFF", {{0xd800,0xdfff}}}, {"U+10FFFF", {{0x10ffff,0x10ffff}}},
        {"U+60-70, U+58-60, U+71", {{0x58,0x71}}},
        {" U+58 , u+1F600-1F64F ", {{0x58,0x58},{0x1f600,0x1f64f}}},
        {"U+58,U+58", {{0x58,0x58}}}, {"U+0", {{0,0}}}
    }) require(parse("unicode-range:" + css) == expected);
    for (const std::string css : {"", "U", "58", "U+", "U+-1", "U+110000", "U+FFFFFF", "U+??????",
        "U+11????", "U+0000000", "U+4?5", "U+?-20", "U+58-", "U+59-58", "U+0-110000",
        "U+58,", ",U+58", "U+58,,U+59", "U+58 garbage", "U+58 U+59", "U +58", "U+ 58",
        "U+58 -59", "U+58- 59", "U+58-59?", "U+58/**/59", "none", "initial", "inherit", "U+58!important"}) {
        require(parse("unicode-range:" + css) == all);
        require(parse("unicode-range:U+41;unicode-range:" + css) == Ranges{{0x41,0x41}});
    }
    require(parse("unicode-range:U+41;unicode-range:U+58") == Ranges{{0x58,0x58}});
    require(parse("unicode-range:/**/U+58/**/,/**/U+59") == Ranges{{0x58,0x59}});
    uint32_t seed=656;
    for (int i=0;i<600;++i) {
        seed=seed*1664525u+1013904223u;
        const uint32_t start=seed%0x110000u, end=std::min(0x10ffffu,start+(seed%8192));
        std::ostringstream css;css << "unicode-range:U+" << std::hex << start << '-' << end;
        require(parse(css.str())==Ranges{{start,end}});
        require(parse(css.str()+",U+110000")==all);
    }
    auto read = [](const char* path) {
        std::ifstream f(path, std::ios::binary | std::ios::ate); assert(f);
        const auto n=f.tellg(); assert(n>0); std::vector<uint8_t> b(static_cast<std::size_t>(n));
        f.seekg(0); f.read(reinterpret_cast<char*>(b.data()), n); assert(f); return b;
    };
    const auto narrow=read("tests/font/656-narrow.ttf"), wide=read("tests/font/656-wide.ttf"), missing=read("tests/font/656-missing.ttf");
    FontRenderer& fr=FontRenderer::instance();
    struct Restore {
        FontRenderer& target; FontRenderer saved;
        explicit Restore(FontRenderer& f):target(f),saved(std::move(f)){f=saved;}
        ~Restore(){target=std::move(saved);}
    } restore(fr);
    fr.clear_webfonts();
    auto add = [&](const char* family, const std::vector<uint8_t>& bytes, Ranges ranges, int& fetches, int weight=400, bool italic=false) {
        return fr.register_webfont(family, {[&bytes,&fetches] {++fetches;return bytes;}}, weight, weight, italic, std::move(ranges));
    };
    auto width = [&](const char* family, const char* text, int weight=400, bool italic=false) {
        return fr.measure_text(text,20,weight,family,italic);
    };
    auto equal = [&](float actual,float expected) {require(std::fabs(actual-expected)<0.01f);};
    int low=0,high=0;
    add("Range656",narrow,all,low); add("Range656",wide,{{0x58,0x58}},high);
    equal(width("Range656","Y"),20); require(low==1 && high==0);
    equal(width("Range656","X"),40); require(high==1);
    equal(width("Range656","XYXY"),120); require(low==1 && high==1);
    equal(width("Range656",""),0);
    int older=0,newer=0;
    add("Overlap656",wide,{{0x58,0x59}},older);add("Overlap656",narrow,{{0x58,0x58}},newer);
    equal(width("Overlap656","XY"),60);require(older==1 && newer==1);
    int absent=0;
    add("Overlap656",missing,{{0x58,0x58}},absent);
    equal(width("Overlap656","X"),20);require(absent==1); // range intersects actual cmap
    int bad=0;
    const std::vector<uint8_t> invalid{0,1,2};
    add("Overlap656",invalid,{{0x58,0x58}},bad);
    equal(width("Overlap656","X"),20);require(bad==1); // failed latest source falls back within composite
    int base=0,only_x=0;
    add("Base656",narrow,all,base);add("OnlyX656",wide,{{0x58,0x58}},only_x);
    equal(width("OnlyX656, Base656","XY"),60);require(base==1 && only_x==1);
    int no_match=0;
    add("Unused656",wide,{{0xffff,0xffff}},no_match);
    equal(width("Unused656, Base656","XYZ"),60);
    fr.em_ascent_descent(20,400,"Unused656, Base656");
    fr.draw_text(0,0,"XYZ",20,400,[](int,int,uint8_t){},"Unused656, Base656");
    require(no_match==0); // metrics and actual paint must not prefetch an unrelated subset
    int regular=0,bold=0;
    add("Style656",narrow,{{0x58,0x58}},regular,400);
    add("Style656",wide,{{0x59,0x59}},bold,700);
    equal(width("Style656, Base656","Y"),20);require(regular==0 && bold==0);
    equal(width("Style656, Base656","Y",700),40);require(bold==1);
    int hebrew_low=0,hebrew_high=0;
    add("Rtl656",narrow,all,hebrew_low);add("Rtl656",wide,{{0x5d0,0x5d0}},hebrew_high);
    equal(width("Rtl656","\xd7\x90\xd7\x91"),60);require(hebrew_low==1 && hebrew_high==1);
    int supplementary=0;
    add("Supplement656",invalid,{{0x1f600,0x1f64f}},supplementary);
    fr.glyph_advance_px(0x1f5ff,20,400,"Supplement656");require(supplementary==0);
    fr.glyph_advance_px(0x1f600,20,400,"Supplement656");require(supplementary==1);
    // Phase 669: the registration failed on its first in-range character;
    // a second character must not restart that failed source list.
    fr.glyph_advance_px(0x1f64f,20,400,"Supplement656");require(supplementary==1);
    fr.glyph_advance_px(0x1f650,20,400,"Supplement656");require(supplementary==1);
    // Subset owners survive both vector growth and the eight-face cache's
    // eviction while one shaped run is built, and while its caller paints it.
    std::vector<int> loads(12);
    for (uint32_t i=0;i<12;++i) add("Many656",narrow,{{'A'+i,'A'+i}},loads[i]);
    auto shaped=fr.shape_text("ABCDEFGHIJKL",20,400,"Many656",false);
    require(shaped.size()==12);
    for(const auto& glyph:shaped) {
        require(bool(glyph.face_owner));
        equal(glyph.advance,20);
        require(!fr.get_glyph_shaped(glyph,20,400).coverage.empty());
    }
    for(int n:loads) require(n==1);
    auto data_url=[](const std::vector<uint8_t>& bytes) {
        std::string s="data:font/ttf,";const char* hex="0123456789ABCDEF";
        for(auto c:bytes){s+='%';s+=hex[c>>4];s+=hex[c&15];}return s;
    };
    const auto doc=HtmlParser::parse("<style>"
        "@font-face{font-family:Css656;src:url('"+data_url(narrow)+"')}"
        "@font-face{font-family:Css656;src:url('"+data_url(wide)+"');unicode-range:U+58}"
        "</style><div id=x style='font:20px Css656'>XYXY</div>");
    auto resolver=DocumentStyles::build_resolver(*doc,nullptr,400,100);
    auto root=LayoutTree::build(doc,resolver,400,100);
    const auto element=doc->get_element_by_id("x");require(bool(root)&&bool(element));
    equal(laid_out_width(root,element->first_child()),120);
    std::cout << "unicode-range: " << checks << " checks passed (CSS Fonts 4, fontTools metrics/cmap, lazy fetch, layout)\n";
}
