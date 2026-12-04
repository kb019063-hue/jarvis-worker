// Phase 734, finding 734: match an isolated starter and its entire nonzero-CCC mark run.
TEST(isolated_multimark_font_runs_match_atomically) {
    std::size_t checks=0;
    auto require=[&](bool ok){++checks;if(!ok)std::cerr<<"multi-mark check "<<checks<<" failed\n";assert(ok);};
    auto equal=[&](float a,float b){require(std::fabs(a-b)<0.01f);};
    auto read=[](const std::string& path){std::ifstream f(path,std::ios::binary|std::ios::ate);assert(f);auto n=f.tellg();assert(n>0);std::vector<uint8_t> b(static_cast<std::size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);assert(f);return b;};
    auto base=read("tests/font/734-base.ttf"),whole=read("tests/font/734-whole.ttf"),partial=read("tests/font/734-partial.ttf"),composite=read("tests/font/734-composite.ttf");
    auto bytes=read("tests/font/734-multimark-oracle.json");auto oracle=Json::parse(std::string(bytes.begin(),bytes.end()));
    auto utf8=[](uint32_t cp){std::string out;if(cp<0x80)out+=char(cp);else if(cp<0x800){out+=char(0xc0|(cp>>6));out+=char(0x80|(cp&63));}else if(cp<0x10000){out+=char(0xe0|(cp>>12));out+=char(0x80|((cp>>6)&63));out+=char(0x80|(cp&63));}else{out+=char(0xf0|(cp>>18));out+=char(0x80|((cp>>12)&63));out+=char(0x80|((cp>>6)&63));out+=char(0x80|(cp&63));}return out;};
    auto& fr=FontRenderer::instance();
    struct Restore{FontRenderer& target;FontRenderer saved;explicit Restore(FontRenderer& f):target(f),saved(std::move(f)){f=saved;}~Restore(){target=std::move(saved);}} restore(fr);
    fr.clear_webfonts();fr.set_fallbacks({});
    auto* primary=const_cast<TrueTypeFont*>(fr.face_for('X',400));if(primary)require(primary->load_memory(base));
    auto* bold=const_cast<TrueTypeFont*>(fr.face_for('X',700));if(bold&&bold!=primary)require(bold->load_memory(base));
    auto cases=oracle.get_property("cases");
    for(const auto& c:cases.array_elements()){
        std::cerr<<"multi-mark case "<<c.get_property("name").to_string()<<"\n";
        const bool installed=c.get_property("mode").to_string()=="installed";
        std::vector<std::string> paths;auto configured=c.get_property("installed");
        for(const auto& p:configured.array_elements())paths.push_back("tests/font/734-"+p.to_string()+".ttf");
        fr.clear_webfonts();fr.set_fallbacks(paths);
        fr.register_webfont("base",{[&]{return base;}});
        if(installed)fr.register_webfont("trap",{[&]{return base;}},400,400,false,{{0xe000,0xe000}});
        if(!installed){fr.register_webfont("whole",{[&]{return whole;}});fr.register_webfont("partial",{[&]{return partial;}});fr.register_webfont("composite",{[&]{return composite;}});}
        auto actual=fr.shape_text(c.get_property("text").to_string(),20,400,c.get_property("families").to_string(),false);
        auto rows=c.get_property("rows");require(actual.size()==rows.array_elements().size());
        for(std::size_t i=0;i<actual.size();++i){
            const auto& g=actual[i];const auto& r=rows.array_elements()[i];
            require(g.glyph==r.get_property("glyph").to_number());equal(g.advance,r.get_property("advance").to_number());
            equal(g.x_offset,r.get_property("x_offset").to_number());equal(g.y_offset,r.get_property("y_offset").to_number());require(g.cluster==r.get_property("cluster").to_number());
            const auto label=r.get_property("font").to_string();
            equal(g.face->glyph_advance('Q',20),label=="base"?20:label=="composite"?60:40);
            require(bool(g.face_owner));
        }
        // All named and installed owners must survive registry replacement.
        fr.clear_webfonts();fr.set_fallbacks({});
        for(const auto& g:actual){require(bool(g.face_owner));equal(fr.get_glyph_shaped(g,20,400).advance,g.advance);}
    }
    // Independent Unicode inventory; range-gate each result so shared glyph
    // outlines cannot hide choosing the wrong normalization scalar.
    auto inventory=oracle.get_property("inventory");
    for(const auto& row:inventory.array_elements()){
        const auto& v=row.array_elements();std::string text;
        for(const auto& cp:v[0].array_elements())text+=utf8(cp.to_number());
        const uint32_t target=v[1].to_number();
        fr.clear_webfonts();fr.set_fallbacks({});fr.register_webfont("composite",{[&]{return composite;}},400,400,false,{{target,target}});
        auto actual=fr.shape_text(text,20,400,"composite",false);
        auto expected=fr.shape_text(utf8(target),20,400,"composite",false);
        require(actual.size()==1&&expected.size()==1);require(actual[0].face==expected[0].face);require(actual[0].glyph==expected[0].glyph);equal(actual[0].advance,60);require(actual[0].cluster==0);
    }
    const std::string literal="B\xcc\x8a\xcc\xa3",canonical="A\xcc\x8a\xcc\x81";
    // Style/weight first; literal ranges must cover EVERY input scalar.
    // Original-range eligibility must not authorize the canonical glyph.
    for(int mode=0;mode<8;++mode){
        fr.clear_webfonts();fr.set_fallbacks({});int first=0,last=0;
        fr.register_webfont("base",{[&]{return base;}});
        fr.register_webfont("first",{[&]{return base;}});
        std::vector<std::pair<uint32_t,uint32_t>> ranges={{0,0x10ffff}};
        if(mode==2)ranges={{'B','B'},{0x30a,0x30a}};
        if(mode==3)ranges={{'B','B'},{0x30a,0x30a},{0x323,0x323}};
        if(mode==4)ranges={{0x1fa,0x1fa}};
        if(mode==5)ranges={{'A','A'},{0x30a,0x30a},{0x301,0x301}};
        fr.register_webfont("first",{[&]{++first;return mode==4||mode==5?composite:whole;}},mode==0?700:400,mode==0?700:400,mode==1,ranges);
        if(mode==6)fr.register_webfont("first",{[&]{++first;return partial;}});
        if(mode==7)fr.register_webfont("first",{[&]{++first;return std::vector<uint8_t>{};}});
        fr.register_webfont("last",{[&]{++last;return whole;}});
        const auto text=mode==4||mode==5?canonical:literal;
        auto g=fr.shape_text(text,20,400,"base,first,last",false);require(!g.empty());
        equal(g[0].advance,mode==4?60:40);
        require(first==(mode==0||mode==1||mode==2?0:mode>=6?2:1));
        require(last==(mode==0||mode==1||mode==2||mode==5?1:0));
        fr.shape_text(text,20,400,"base,first,last",false);require(first==(mode==0||mode==1||mode==2?0:mode>=6?2:1));
    }
    // No cross-member aggregation even if the family's union has every cmap:
    // a base+ring subset and a mark-only subset are not one shaping font.
    fr.clear_webfonts();fr.set_fallbacks({});int subset=0,later=0;
    fr.register_webfont("base",{[&]{return base;}});
    fr.register_webfont("split",{[&]{++subset;return whole;}},400,400,false,{{'B','B'},{0x30a,0x30a}});
    fr.register_webfont("split",{[&]{++subset;return whole;}},400,400,false,{{0x323,0x323}});
    fr.register_webfont("later",{[&]{++later;return whole;}});
    auto union_miss=fr.shape_text(literal,20,400,"base,split,later",false);
    require(!union_miss.empty());equal(union_miss[0].advance,40);require(subset==0&&later==1);
    // Literal multi-scalar NFC and composition exclusions are not eligible
    // for the single-NFC branch in a composite-only face.
    fr.clear_webfonts();fr.set_fallbacks({});fr.register_webfont("base",{[&]{return base;}});fr.register_webfont("composite",{[&]{return composite;}});
    for(const auto& text:std::vector<std::string>{"A\xcc\x81\xcc\x8a","A\xcc\x8a\xcd\x84"}){
        auto g=fr.shape_text(text,20,400,"base,composite",false);require(!g.empty());equal(g[0].advance,20);
    }
    // Installed search: invalid paths do not consume the 24 valid-face cap;
    // a full loaded face outranks unvisited paths, and ownership survives reset.
    fr.clear_webfonts();fr.register_webfont("base",{[&]{return base;}});
    fr.set_fallbacks({"/not/a/font/734","tests/font/734-partial.ttf","tests/font/734-whole.ttf"});
    auto installed=fr.shape_text(literal,20,400,"base",true);require(installed.size()==3);equal(installed[0].advance,40);require(installed[0].shear);
    auto saved_owner=installed[0].face_owner;fr.set_fallbacks({});require(bool(saved_owner));equal(fr.get_glyph_shaped(installed[0],20,400).advance,40);
    std::vector<std::string> capped(24,"tests/font/734-base.ttf");capped.push_back("tests/font/734-whole.ttf");fr.set_fallbacks(capped);
    auto miss=fr.shape_text(literal,20,400,"base",false);require(!miss.empty());equal(miss[0].advance,20);
    // 32-scalar bound is inclusive. Reject the entire over-bound/selector/
    // joined/CCC-zero-mark continuation, never a supported prefix.
    fr.clear_webfonts();fr.set_fallbacks({});fr.register_webfont("base",{[&]{return base;}});fr.register_webfont("whole",{[&]{return whole;}});
    std::string boundary="B";for(int i=0;i<31;++i)boundary+="\xcc\x8a";
    auto at=fr.shape_text(boundary,20,400,"base,whole",false);require(!at.empty());equal(at[0].advance,40);
    // Canonical NFD expansion can exceed the separate 32-scalar temporary
    // bound even when input fits. Full literal coverage must still succeed.
    std::string expanded="B";for(int i=0;i<31;++i)expanded+="\xcd\x84";
    auto expansion=fr.shape_text(expanded,20,400,"base,whole",false);require(!expansion.empty());equal(expansion[0].advance,40);
    // Retained whole-run owners also survive the eight-face positive cache.
    auto held=at.front();for(int i=0;i<12;++i){auto name="evict734-"+std::to_string(i);fr.register_webfont(name,{[&]{return whole;}});require(fr.face_for('B',400,fr.family_id_for(name))!=nullptr);}
    require(bool(held.face_owner));equal(fr.get_glyph_shaped(held,20,400).advance,40);
    for(const auto& text:std::vector<std::string>{boundary+"\xcc\x8a",literal+"\xef\xb8\x8f",literal+"\xe2\x80\x8d",literal+"\xcd\x8f","\xe2\x80\x8d"+literal,"\xcc\x8a\xcc\xa3"}){
        auto g=fr.shape_text(text,20,400,"base,whole",false);bool found=false;
        const auto* face=fr.face_for('B',400,fr.family_id_for("base"));
        for(const auto& x:g)if(x.face==face&&x.glyph==face->glyph_index('B'))found=true;
        if(text[0]=='B'||text.find('B')!=std::string::npos)require(found);
    }
    // Nominal lookup does not acquire cluster semantics; byte offsets after
    // NFC replacement and a supplementary starter refer to original input.
    const auto* whole_face=fr.face_for(0x323,400,fr.family_id_for("whole"));require(whole_face!=nullptr);require(fr.face_for('B',400,fr.family_id_for("base"))!=whole_face);
    fr.register_webfont("composite",{[&]{return composite;}});
    auto offsets=fr.shape_text("X"+canonical+"X",20,400,"base,composite",true);require(offsets.size()==3);require(offsets[1].cluster==1);require(offsets[2].cluster==6);require(offsets[1].shear);equal(offsets[1].advance,60);
    std::string definitions;const char* hex="0123456789ABCDEF";
    for(int i=0;i<2;++i){const auto& font=i?whole:base;std::string data="data:font/ttf,";for(auto b:font){data+='%';data+=hex[b>>4];data+=hex[b&15];}definitions+="@font-face{font-family:"+std::string(i?"whole":"base")+";src:url('"+data+"')}";}
    auto doc=HtmlParser::parse("<style>"+definitions+"</style><div id=x style='font:20px base,whole'>"+literal+"XX</div>");
    auto resolver=DocumentStyles::build_resolver(*doc,nullptr,400,100);auto root=LayoutTree::build(doc,resolver,400,100);auto el=doc->get_element_by_id("x");require(bool(root)&&bool(el));equal(laid_out_width(root,el->first_child()),80);
    std::cout<<"multi-mark fallback: "<<checks<<" checks, "<<inventory.array_elements().size()<<" canonical sequences + "<<cases.array_elements().size()<<" expected runs passed\n";
}
