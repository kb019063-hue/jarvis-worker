// Phase 684, finding 684: cmap14 selects a glyph, not an extra visible character.
TEST(cmap14_variants_shape_with_their_base_face_and_clusters) {
    std::size_t checks = 0;
    auto require = [&](bool yes) { ++checks; if (!yes) std::cerr << "cmap14 check " << checks << " failed\n"; assert(yes); };
    auto equal = [&](float a,float b) { require(std::fabs(a-b)<0.01f); };
    auto read = [](const char* path) {
        std::ifstream f(path,std::ios::binary|std::ios::ate); assert(f); auto n=f.tellg();assert(n>0);
        std::vector<uint8_t> b(static_cast<std::size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);assert(f);return b;
    };
    const auto bytes = read("tests/font/684-variation.ttf");
    const auto json_bytes = read("tests/font/684-variation-oracle.json");
    const auto oracle = Json::parse(std::string(json_bytes.begin(),json_bytes.end()));
    TrueTypeFont font;
    require(font.load_memory(bytes));
    // Independent glyph IDs/advances and ALL SIX fields of each HarfBuzz row.
    const auto x = static_cast<uint16_t>(oracle.get_property("glyphs").get_property("X").get_property("id").to_number());
    const auto y = static_cast<uint16_t>(oracle.get_property("glyphs").get_property("Y").get_property("id").to_number());
    const auto z = static_cast<uint16_t>(oracle.get_property("glyphs").get_property("Z").get_property("id").to_number());
    require(font.glyph_index('X')==x);
    for (uint32_t cp : {'X','Y','Z'}) require(font.variation_glyph_index(cp,0xfe00)==x);
    require(font.variation_glyph_index('X',0xfe0e)==x);
    require(font.variation_glyph_index('X',0xfe0f)==y);
    require(font.variation_glyph_index('X',0xe0100)==z);
    require(font.variation_glyph_index('X',0xe01ef)==y);
    require(font.variation_glyph_index(0x1f600,0xfe0f)==z);
    require(font.variation_glyph_index('Z',0xfe0f)==0);
    require(font.variation_glyph_index('X',0xfe01)==0);
    require(font.variation_glyph_index(0x110000,0xfe0f)==0);
    require(font.variation_glyph_index('X','Y')==0);
    for (const auto& c : oracle.get_property("cases").array_elements()) {
        std::vector<uint32_t> cps;
        for (const auto& cp : c.get_property("codepoints").array_elements()) cps.push_back(static_cast<uint32_t>(cp.to_number()));
        const auto actual = font.shape_glyphs(cps,true,c.get_property("direction").to_string()=="rtl");
        const auto expected = c.get_property("rows");
        require(actual.size()==expected.array_elements().size());
        for (std::size_t i=0;i<actual.size();++i) {
            const auto& g=actual[i];const auto& row=expected.array_elements()[i].array_elements();
            require(g.glyph==row[0].to_number());require(g.x_advance==row[1].to_number());
            require(g.y_advance==row[2].to_number());require(g.x_offset==row[3].to_number());
            require(g.y_offset==row[4].to_number());require(g.cluster==row[5].to_number());
        }
    }
    // Mutate ONLY optional cmap14 data. Ordinary cmap remains usable; a bad
    // table must be ignored, without following offsets into adjacent tables.
    auto u16 = [&](std::size_t p) { return uint16_t((bytes[p]<<8)|bytes[p+1]); };
    auto u32 = [&](std::size_t p) { return (uint32_t(bytes[p])<<24)|(uint32_t(bytes[p+1])<<16)|(uint32_t(bytes[p+2])<<8)|bytes[p+3]; };
    std::size_t cmap=0, sub=0;
    for(std::size_t i=0;i<u16(4);++i) {auto p=12+16*i;if(std::string(bytes.begin()+p,bytes.begin()+p+4)=="cmap")cmap=u32(p+8);}
    require(cmap!=0);
    for(std::size_t i=0;i<u16(cmap+2);++i){auto p=cmap+4+8*i;auto s=cmap+u32(p+4);if(u16(s)==14)sub=s;}
    require(sub!=0);
    const std::size_t length=u32(sub+2);
    auto write = [](std::vector<uint8_t>& b,std::size_t p,uint32_t v,int n) {for(int i=n-1;i>=0;--i){b[p+i]=uint8_t(v);v>>=8;}};
    auto rejected = [&](std::vector<uint8_t> b) {
        TrueTypeFont bad;require(bad.load_memory(std::move(b)));
        require(bad.glyph_index('X')==x);
        require(bad.variation_glyph_index('X',0xfe0f)==0);
        require(bad.variation_glyph_index('X',0xfe00)==0);
    };
    for(uint32_t n : {0u,1u,9u,10u,0xffffffffu}) {auto b=bytes;write(b,sub+2,n,4);rejected(std::move(b));}
    {auto b=bytes;write(b,sub+6,0xffffffffu,4);rejected(std::move(b));}
    // Selector order, legal selector property, offsets inside header / beyond
    // cmap14, table counts, Unicode scalar ranges and glyph bounds.
    for(auto [offset,value,n] : std::vector<std::tuple<std::size_t,uint32_t,int>>{
        {sub+10,0x41,3}, {sub+21,0xfe00,3},
        {sub+13,1,4}, {sub+13,0xffffffffu,4}, {sub+13,uint32_t(length-2),4}
    }) {auto b=bytes;write(b,offset,value,n);rejected(std::move(b));}
    const auto defaults=sub+u32(sub+13);
    for(auto [offset,value,n] : std::vector<std::tuple<std::size_t,uint32_t,int>>{
        {defaults,0xffffffffu,4}, {defaults+4,0x10ffff,3}, {defaults+4,0xd800,3}
    }) {auto b=bytes;write(b,offset,value,n);rejected(std::move(b));}
    // Exact default-array sharing is valid and must not be mistaken for a
    // partial overlap. Reuse the first selector's array for the second.
    { auto b=bytes;write(b,sub+21+3,uint32_t(defaults-sub),4);
      TrueTypeFont shared;require(shared.load_memory(std::move(b)));
      require(shared.variation_glyph_index('X',0xfe0e)==x);
      require(shared.variation_glyph_index('X',0xfe0f)==y); }
    // A zero-count table embedded inside another array is in bounds but
    // partially overlapping: without the disjointness guard it could alias
    // arbitrary suffixes and amplify validation work across many selectors.
    { auto b=bytes;write(b,defaults+4,0,4);
      write(b,sub+21+3,uint32_t(defaults-sub+4),4);rejected(std::move(b)); }
    const auto nondefaults=sub+u32(sub+10+2*11+7);
    require(nondefaults>sub && nondefaults<sub+length);
    for(auto [offset,value,n] : std::vector<std::tuple<std::size_t,uint32_t,int>>{
        {nondefaults,0xffffffffu,4},{nondefaults+4,0x110000,3},
        {nondefaults+7,0xffffu,2},{nondefaults+9,0x58,3}
    }) {auto b=bytes;write(b,offset,value,n);rejected(std::move(b));}
    // Every truncated length through the declared record header is refused;
    // surrounding SFNT bytes are deliberately still present.
    for(std::size_t n=11;n<65;++n) {auto b=bytes;write(b,sub+2,uint32_t(n),4);rejected(std::move(b));}
    // Reloading cannot retain the previous font's UVS offsets on failure or
    // on a different font with only ordinary cmaps.
    require(!font.load_memory({0,1,2}));require(font.variation_glyph_index('X',0xfe0f)==0);
    require(font.load_memory(read("tests/font/661-first.ttf")));
    require(font.variation_glyph_index('X',0xfe0f)==0);
    require(font.load_memory(bytes));

    FontRenderer& fr=FontRenderer::instance();
    struct Restore {FontRenderer& target;FontRenderer saved;explicit Restore(FontRenderer& f):target(f),saved(std::move(f)){f=saved;}~Restore(){target=std::move(saved);}} restore(fr);
    fr.clear_webfonts();
    int loads=0,trap=0;
    fr.register_webfont("Base684",{[&]{++loads;return bytes;}});
    fr.register_webfont("SelectorTrap684",{[&]{++trap;return bytes;}},400,400,false,{{0xfe0f,0xfe0f}});
    const std::string pair="X\xef\xb8\x8fX";
    equal(fr.measure_text(pair,20,400,"SelectorTrap684, Base684"),60);
    require(loads==1 && trap==0); // A selector cannot independently pick a face.
    auto shaped=fr.shape_text(pair,20,400,"Base684",false);
    require(shaped.size()==2);require(shaped[0].glyph==y && shaped[0].cluster==0);
    require(shaped[1].glyph==x && shaped[1].cluster==4);
    equal(fr.get_glyph_shaped(shaped[0],20,400).advance,40);
    equal(fr.get_glyph_shaped(shaped[1],20,400).advance,20);
    equal(fr.measure_text("X\xf3\xa0\x84\x80X",20,400,"Base684"),80);
    equal(fr.measure_text("\xf0\x9f\x98\x80\xef\xb8\x8fX",20,400,"Base684"),80);
    std::string data="data:font/ttf,";const char* hex="0123456789ABCDEF";
    for(auto b:bytes){data+='%';data+=hex[b>>4];data+=hex[b&15];}
    auto doc=HtmlParser::parse("<style>@font-face{font-family:Css684;src:url('"+data+"')}</style><div id=x style='font:20px Css684'>"+pair+"</div>");
    auto resolver=DocumentStyles::build_resolver(*doc,nullptr,400,100);
    auto root=LayoutTree::build(doc,resolver,400,100);auto el=doc->get_element_by_id("x");
    require(bool(root)&&bool(el));equal(laid_out_width(root,el->first_child()),60);
    std::cout<<"cmap14: "<<checks<<" checks passed (fontTools, six-field HarfBuzz, malformed boundaries, selected-face CSS/layout)\n";
}
