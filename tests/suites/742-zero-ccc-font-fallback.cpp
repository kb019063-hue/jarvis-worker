// Phase 742, finding 742: ordinary Mn/Mc/Me marks can have canonical combining class zero.
TEST(zero_ccc_marks_choose_a_complete_font_unit) {
    std::size_t checks=0;
    auto require=[&](bool ok){++checks;if(!ok)std::cerr<<"zero-CCC check "<<checks<<" failed\n";assert(ok);};
    auto equal=[&](float a,float b){require(std::fabs(a-b)<0.01f);};
    auto read=[](const std::string& path){std::ifstream f(path,std::ios::binary|std::ios::ate);assert(f);auto n=f.tellg();assert(n>0);std::vector<uint8_t>b(static_cast<std::size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);assert(f);return b;};
    auto base=read("tests/font/742-base.ttf"),whole=read("tests/font/742-whole.ttf"),partial=read("tests/font/742-partial.ttf");
    auto bytes=read("tests/font/742-zero-ccc-oracle.json");auto oracle=Json::parse(std::string(bytes.begin(),bytes.end()));
    auto utf8=[](uint32_t cp){std::string s;if(cp<0x80)s+=char(cp);else if(cp<0x800){s+=char(0xc0|(cp>>6));s+=char(0x80|(cp&63));}else if(cp<0x10000){s+=char(0xe0|(cp>>12));s+=char(0x80|((cp>>6)&63));s+=char(0x80|(cp&63));}else{s+=char(0xf0|(cp>>18));s+=char(0x80|((cp>>12)&63));s+=char(0x80|((cp>>6)&63));s+=char(0x80|(cp&63));}return s;};
    auto& fr=FontRenderer::instance();
    struct Restore{FontRenderer& target;FontRenderer saved;explicit Restore(FontRenderer& f):target(f),saved(std::move(f)){f=saved;}~Restore(){target=std::move(saved);}}restore(fr);
    fr.clear_webfonts();fr.set_fallbacks({});
    auto* primary=const_cast<TrueTypeFont*>(fr.face_for('X',400));if(primary)require(primary->load_memory(base));
    auto* bold=const_cast<TrueTypeFont*>(fr.face_for('X',700));if(bold&&bold!=primary)require(bold->load_memory(base));
    auto cases=oracle.get_property("cases");
    for(const auto& c:cases.array_elements()){
        std::cerr<<"zero-CCC case "<<c.get_property("name").to_string()<<"\n";
        const bool installed=c.get_property("mode").to_string()=="installed";
        std::vector<std::string> paths;auto configured=c.get_property("installed");
        for(const auto& p:configured.array_elements())paths.push_back("tests/font/742-"+p.to_string()+".ttf");
        fr.clear_webfonts();fr.set_fallbacks(paths);int base_loads=0,whole_loads=0;
        fr.register_webfont("base",{[&]{++base_loads;return base;}});
        if(installed)fr.register_webfont("trap",{[&]{return base;}},400,400,false,{{0xe000,0xe000}});
        else{fr.register_webfont("whole",{[&]{++whole_loads;return whole;}});fr.register_webfont("partial",{[&]{return partial;}});}
        const auto text=c.get_property("text").to_string(),families=c.get_property("families").to_string();
        auto actual=fr.shape_text(text,20,400,families,false);auto rows=c.get_property("rows");require(actual.size()==rows.array_elements().size());
        for(std::size_t i=0;i<actual.size();++i){
            const auto& g=actual[i];const auto& r=rows.array_elements()[i];require(g.face!=nullptr);require(g.face_owner.get()==g.face);
            require(g.glyph==r.get_property("glyph").to_number());equal(g.advance,r.get_property("advance").to_number());equal(g.x_offset,r.get_property("x_offset").to_number());equal(g.y_offset,r.get_property("y_offset").to_number());require(g.cluster==r.get_property("cluster").to_number());
            equal(g.face->glyph_advance('Q',20),r.get_property("font").to_string()=="base"?20:40);
        }
        equal(fr.measure_text(text,20,400,families),c.get_property("advance").to_number());require(base_loads==1);require(whole_loads==(!installed&&c.get_property("name").to_string()!="named-ordinary"?1:0));
        fr.clear_webfonts();fr.set_fallbacks({});
        for(const auto& g:actual){require(bool(g.face_owner));equal(fr.get_glyph_shaped(g,20,400).advance,g.advance);}
    }
    // Independent Unicode category/CCC/script inventory checks FACE selection,
    // not full shaping parity for every script. Explicit cases above compare
    // HarfBuzz's full glyph/position/cluster rows, including spacing advances.
    auto inventory=oracle.get_property("inventory");
    for(bool installed:{false,true})for(const auto& row:inventory.array_elements()){
        const uint32_t cp=row.get_property("base").to_number(),mark=row.get_property("mark").to_number();
        fr.clear_webfonts();fr.set_fallbacks(installed?std::vector<std::string>{"tests/font/742-whole.ttf"}:std::vector<std::string>{});
        fr.register_webfont("base",{[&]{return base;}});if(!installed)fr.register_webfont("whole",{[&]{return whole;}});
        auto g=fr.shape_text(utf8(cp)+utf8(mark),20,400,installed?"base":"base,whole",false);require(!g.empty());
        for(const auto& glyph:g){if(!glyph.face||glyph.face->glyph_advance('Q',20)!=40||!glyph.glyph)std::cerr<<"inventory installed="<<installed<<" base="<<cp<<" mark="<<mark<<" glyph="<<glyph.glyph<<" sentinel="<<(glyph.face?glyph.face->glyph_advance('Q',20):0)<<"\n";require(glyph.face!=nullptr);equal(glyph.face->glyph_advance('Q',20),40);require(glyph.glyph!=0);require(bool(glyph.face_owner));}
    }
    // Phase 753 resolves this historical deferred case: U+A8FF is strong
    // Devanagari, so the complete same-script unit now uses the whole face.
    auto deferred=oracle.get_property("deferred_itemization");
    for(const auto& row:deferred.array_elements()){
        fr.clear_webfonts();fr.set_fallbacks({});fr.register_webfont("base",{[&]{return base;}});fr.register_webfont("whole",{[&]{return whole;}});
        auto g=fr.shape_text(utf8(row.get_property("base").to_number())+utf8(row.get_property("mark").to_number()),20,400,"base,whole",false);
        require(!g.empty());equal(g[0].face->glyph_advance('Q',20),40);
    }
    const std::string unit="B\xe2\x83\x9d";
    // Style/weight before coverage, complete original range intersection,
    // newest physical member priority, and failed source memoization.
    for(int mode=0;mode<7;++mode){
        fr.clear_webfonts();fr.set_fallbacks({});int first=0,later=0;
        fr.register_webfont("base",{[&]{return base;}});fr.register_webfont("first",{[&]{return base;}});
        std::vector<std::pair<uint32_t,uint32_t>> ranges={{0,0x10ffff}};
        if(mode==2)ranges={{'B','B'}};if(mode==3)ranges={{0x20dd,0x20dd}};if(mode==4)ranges={{'B','B'},{0x20dd,0x20dd}};
        fr.register_webfont("first",{[&]{++first;return whole;}},mode==0?700:400,mode==0?700:400,mode==1,ranges);
        if(mode==5)fr.register_webfont("first",{[&]{++first;return partial;}});
        if(mode==6)fr.register_webfont("first",{[&]{++first;return std::vector<uint8_t>{};}});
        fr.register_webfont("later",{[&]{++later;return whole;}});
        auto g=fr.shape_text(unit,20,400,"base,first,later",false);require(!g.empty());equal(g[0].advance,40);
        require(first==(mode<4?0:mode>=5?2:1));require(later==(mode<4?1:0));
        fr.shape_text(unit,20,400,"base,first,later",false);require(first==(mode<4?0:mode>=5?2:1));
    }
    // A composite family's union is not one physical font in this slice.
    fr.clear_webfonts();fr.set_fallbacks({});int split=0;
    fr.register_webfont("base",{[&]{return base;}});
    fr.register_webfont("split",{[&]{++split;return whole;}},400,400,false,{{'B','B'}});
    fr.register_webfont("split",{[&]{++split;return whole;}},400,400,false,{{0x20dd,0x20dd}});
    fr.register_webfont("whole",{[&]{return whole;}});
    auto union_miss=fr.shape_text(unit,20,400,"base,split,whole",false);require(!union_miss.empty());equal(union_miss[0].advance,40);require(split==0);
    // Whole has cmap entries for excluded components as well, so these are
    // boundary tests, not coverage misses. Never consume the supported prefix.
    for(uint32_t excluded:{0x34fu,0x200cu,0x200du,0x180bu,0x180fu,0xfe00u,0xfe0eu,0xfe0fu,0xe0100u,0xe0020u,0x1f3fbu,0xff9eu,0xff9fu}){
        auto g=fr.shape_text(unit+utf8(excluded),20,400,"base,whole",false);require(!g.empty());equal(g[0].advance,20);
        auto before=fr.shape_text("B"+utf8(excluded)+utf8(0x20dd),20,400,"base,whole",false);require(!before.empty());equal(before[0].advance,20);
    }
    for(const auto& text:std::vector<std::string>{utf8(0x200d)+unit,utf8(0x20dd)+utf8(0x20de)}){
        auto g=fr.shape_text(text,20,400,"base,whole",false);require(!g.empty());
        if(text.find('B')!=std::string::npos){bool found=false;for(const auto& x:g)if(x.face->glyph_advance('Q',20)==20&&x.glyph==x.face->glyph_index('B'))found=true;require(found);}
    }
    std::string boundary="B";for(int i=0;i<31;++i)boundary+=utf8(0x20dd);
    auto at=fr.shape_text(boundary,20,400,"base,whole",false);require(!at.empty());equal(at[0].advance,40);
    auto over=fr.shape_text(boundary+utf8(0x20dd),20,400,"base,whole",false);require(!over.empty());equal(over[0].advance,20);
    auto held=at[0];for(int i=0;i<12;++i){auto name="evict742-"+std::to_string(i);fr.register_webfont(name,{[&]{return whole;}});require(fr.face_for('B',400,fr.family_id_for(name))!=nullptr);}
    require(bool(held.face_owner));equal(fr.get_glyph_shaped(held,20,400).advance,40);
    fr.clear_webfonts();fr.register_webfont("base",{[&]{return base;}});fr.set_fallbacks({"/not/a/font742","tests/font/742-partial.ttf","tests/font/742-whole.ttf"});
    auto installed=fr.shape_text(unit,20,400,"base",true);require(!installed.empty());equal(installed[0].advance,40);require(installed[0].shear);fr.set_fallbacks({});equal(fr.get_glyph_shaped(installed[0],20,400).advance,40);
    std::vector<std::string> capped(24,"tests/font/742-base.ttf");capped.push_back("tests/font/742-whole.ttf");fr.set_fallbacks(capped);
    auto miss=fr.shape_text(unit,20,400,"base",false);require(!miss.empty());equal(miss[0].advance,20);
    fr.set_fallbacks({});fr.register_webfont("whole",{[&]{return whole;}});
    auto offsets=fr.shape_text("X"+utf8(0x1f600)+utf8(0x20dd)+"X",20,400,"base,whole",true);require(offsets.size()==4);require(offsets[1].cluster==1&&offsets[2].cluster==1&&offsets[3].cluster==8);require(offsets[1].shear);
    require(fr.face_for('B',400,fr.family_id_for("base"))!=fr.face_for(0x20dd,400,fr.family_id_for("whole")));
    std::string definitions;const char* hex="0123456789ABCDEF";
    for(int i=0;i<2;++i){const auto& font=i?whole:base;std::string data="data:font/ttf,";for(auto b:font){data+='%';data+=hex[b>>4];data+=hex[b&15];}definitions+="@font-face{font-family:"+std::string(i?"whole":"base")+";src:url('"+data+"')}";}
    auto doc=HtmlParser::parse("<style>"+definitions+"</style><div id=x style='font:20px base,whole'>"+unit+"XX</div>");auto resolver=DocumentStyles::build_resolver(*doc,nullptr,400,100);auto root=LayoutTree::build(doc,resolver,400,100);auto el=doc->get_element_by_id("x");require(bool(root)&&bool(el));equal(laid_out_width(root,el->first_child()),80);
    std::cout<<"zero-CCC fallback: "<<checks<<" checks, "<<inventory.array_elements().size()<<" category/CCC marks + "<<cases.array_elements().size()<<" expected runs passed\n";
}
