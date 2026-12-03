// Phase 721, finding 721: CSS single-character canonical equivalence is not a direct-pair lookup.
TEST(normalized_font_pairs_select_and_emit_the_canonical_glyph) {
    std::size_t checks=0;
    auto require=[&](bool yes){++checks;if(!yes)std::cerr<<"normalized pair check "<<checks<<" failed\n";assert(yes);};
    auto equal=[&](float a,float b){require(std::fabs(a-b)<0.01f);};
    auto read=[](const std::string& path){std::ifstream f(path,std::ios::binary|std::ios::ate);assert(f);auto n=f.tellg();assert(n>0);std::vector<uint8_t>b(static_cast<std::size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);assert(f);return b;};
    auto base=read("tests/font/721-base.ttf"),composite=read("tests/font/721-composite.ttf"),literal_font=read("tests/font/721-literal.ttf");
    auto bytes=read("tests/font/721-normalized-pair-oracle.json");auto oracle=Json::parse(std::string(bytes.begin(),bytes.end()));
    auto utf8=[](uint32_t cp){std::string out;if(cp<0x80)out+=char(cp);else if(cp<0x800){out+=char(0xc0|(cp>>6));out+=char(0x80|(cp&63));}else if(cp<0x10000){out+=char(0xe0|(cp>>12));out+=char(0x80|((cp>>6)&63));out+=char(0x80|(cp&63));}else{out+=char(0xf0|(cp>>18));out+=char(0x80|((cp>>12)&63));out+=char(0x80|((cp>>6)&63));out+=char(0x80|(cp&63));}return out;};
    FontRenderer& fr=FontRenderer::instance();
    struct Restore{FontRenderer& target;FontRenderer saved;explicit Restore(FontRenderer& f):target(f),saved(std::move(f)){f=saved;}~Restore(){target=std::move(saved);}}restore(fr);
    fr.clear_webfonts();fr.set_fallbacks({});
    auto* primary=const_cast<TrueTypeFont*>(fr.face_for('X',400));if(primary)require(primary->load_memory(base));
    auto* bold_primary=const_cast<TrueTypeFont*>(fr.face_for('X',700));if(bold_primary&&bold_primary!=primary)require(bold_primary->load_memory(base));
    auto cases=oracle.get_property("cases");
    for(const auto& c:cases.array_elements()){
        const bool installed=c.get_property("mode").to_string()=="installed";
        fr.clear_webfonts();fr.set_fallbacks(installed?std::vector<std::string>{"tests/font/721-composite.ttf"}:std::vector<std::string>{});
        int base_loads=0,composite_loads=0,literal_loads=0;
        const bool literal=c.get_property("literal").is_truthy();
        fr.register_webfont("Base721",{[&]{++base_loads;return base;}});
        if(!installed)fr.register_webfont("Composite721",{[&]{++composite_loads;return composite;}});
        if(literal)fr.register_webfont("Literal721",{[&]{++literal_loads;return literal_font;}},400,400,false,
            c.get_property("canonical_range").is_truthy()?std::vector<std::pair<uint32_t,uint32_t>>{{0xc1,0xc1}}:std::vector<std::pair<uint32_t,uint32_t>>{{0,0x10ffff}});
        const std::string families=installed?"Base721":literal?"Base721,Literal721,Composite721":"Base721,Composite721";
        const auto text=c.get_property("text").to_string();auto actual=fr.shape_text(text,20,400,families,false);auto rows=c.get_property("rows");
        std::cerr<<"normalized case "<<c.get_property("name").to_string()<<"\n";
        require(actual.size()==rows.array_elements().size());
        for(std::size_t i=0;i<actual.size();++i){const auto& g=actual[i];const auto& row=rows.array_elements()[i];
            require(g.glyph==row.get_property("glyph").to_number());equal(g.advance,row.get_property("advance").to_number());
            equal(g.x_offset,row.get_property("x_offset").to_number());equal(g.y_offset,row.get_property("y_offset").to_number());
            require(g.cluster==row.get_property("cluster").to_number());require(g.face!=nullptr);require(g.face_owner.get()==g.face);
            equal(g.face->glyph_advance('Q',20),oracle.get_property("fonts").get_property(row.get_property("font").to_string()).get_property("sentinel").to_number());
        }
        equal(fr.measure_text(text,20,400,families),c.get_property("advance").to_number());require(base_loads==1);
        require(composite_loads==(!installed&&!literal&&c.get_property("name").to_string()!="named-ordinary"?1:0));
        require(literal_loads==(literal?1:0));
        fr.clear_webfonts();fr.set_fallbacks({});
        for(const auto& g:actual){require(bool(g.face_owner));equal(fr.get_glyph_shaped(g,20,400).advance,g.advance);}
    }
    // Unicode-derived canonical pair inventory, independently generated from
    // Python's Unicode 14 NFD/NFC, includes direct and non-direct spellings.
    // Restrict each face to the independently expected NFC scalar: sharing
    // one square glyph across cmap entries must not hide a wrong NFC result.
    fr.clear_webfonts();fr.set_fallbacks({});
    auto pairs=oracle.get_property("pairs");std::size_t pair_count=0;
    for(const auto& entry:pairs.array_elements()){
        const auto& p=entry.array_elements();const uint32_t a=p[0].to_number(),b=p[1].to_number(),cp=p[2].to_number();
        fr.clear_webfonts();fr.register_webfont("Composite721",{[&]{return composite;}},400,400,false,{{cp,cp}});
        auto actual=fr.shape_text(utf8(a)+utf8(b),20,400,"Composite721",false);
        auto normalized=fr.shape_text(utf8(cp),20,400,"Composite721",false);
        if(actual.size()!=1||actual[0].advance!=60)std::cerr<<"canonical inventory "<<a<<" + "<<b<<" -> "<<cp<<"\n";
        require(actual.size()==1&&normalized.size()==1);require(actual[0].face==normalized[0].face);
        require(actual[0].glyph==normalized[0].glyph);equal(actual[0].advance,60);equal(actual[0].x_offset,normalized[0].x_offset);equal(actual[0].y_offset,normalized[0].y_offset);require(actual[0].cluster==0);++pair_count;
    }
    const std::string alias="A\xcd\x81";
    // Descriptor eligibility must correspond to original pair OR NFC, and
    // style/weight precedes glyph coverage. Reverse member priority stays.
    for(int mode=0;mode<6;++mode){
        fr.clear_webfonts();fr.set_fallbacks({"tests/font/721-composite.ttf"});int first=0,later=0;
        fr.register_webfont("Base721",{[&]{return base;}});
        if(mode==0)fr.register_webfont("First721",{[&]{++first;return composite;}},700,700);
        if(mode==1)fr.register_webfont("First721",{[&]{++first;return composite;}},400,400,true);
        fr.register_webfont("First721",{[&]{return base;}},400,400,false);
        if(mode==2)fr.register_webfont("First721",{[&]{++first;return composite;}},400,400,false,{{0xc1,0xc1}});
        if(mode==3)fr.register_webfont("First721",{[&]{++first;return composite;}},400,400,false,{{0x41,0x41},{0x341,0x341}});
        if(mode==4)fr.register_webfont("First721",{[&]{++first;return composite;}},400,400,false,{{0x41,0x41}});
        if(mode==5)fr.register_webfont("First721",{[&]{++first;return composite;}},400,400,false,{{0xc0,0xc0}});
        fr.register_webfont("Later721",{[&]{++later;return composite;}});
        auto g=fr.shape_text(alias,20,400,"Base721,First721,Later721",false);
        require(g.size()==1);equal(g[0].advance,60);require(g[0].cluster==0);
        require(first==((mode==2||mode==3)?1:0));
        require(later==(mode==2?0:1));
    }
    fr.clear_webfonts();fr.set_fallbacks({});fr.register_webfont("Base721",{[&]{return base;}});fr.register_webfont("Composite721",{[&]{return composite;}});
    // Composition exclusions / multi-scalar NFC / compatibility-only forms
    // must not be treated as a supported canonical single character. Nor may
    // the new matcher consume an alias pair prefix in a larger cluster.
    for(const auto& text:std::vector<std::string>{"A\xcd\x84","\xef\xbc\xa1\xcc\x81","A\xcd\x81\xcc\xa3","\xe2\x80\x8d"+alias}){
        auto g=fr.shape_text(text,20,400,"Base721,Composite721",false);const auto* face=fr.face_for('A',400,fr.family_id_for("Base721"));bool found=false;
        for(const auto& x:g)if(x.face==face&&x.glyph==face->glyph_index('A'))found=true;
        require(found);
    }
    // Nominal API still cannot ask the composite-only face for A; saved source
    // clusters refer to the original bytes even after an NFC substitution.
    const auto* named=fr.face_for(0xc1,400,fr.family_id_for("Composite721"));require(named!=nullptr);
    require(fr.face_for('A',400,fr.family_id_for("Composite721"))!=named);
    auto italic=fr.shape_text("X"+alias+"X",20,400,"Base721,Composite721",true);require(italic.size()==3);require(italic[1].shear);require(italic[1].cluster==1);require(italic[2].cluster==4);equal(italic[1].advance,60);
    std::string definitions;const char* hex="0123456789ABCDEF";
    for(int i=0;i<2;++i){const auto& font=i?composite:base;std::string data="data:font/ttf,";for(auto b:font){data+='%';data+=hex[b>>4];data+=hex[b&15];}definitions+="@font-face{font-family:"+std::string(i?"Composite721":"Base721")+";src:url('"+data+"')}";}
    auto doc=HtmlParser::parse("<style>"+definitions+"</style><div id=x style='font:20px Base721,Composite721'>"+alias+"XX</div>");
    auto resolver=DocumentStyles::build_resolver(*doc,nullptr,400,100);auto root=LayoutTree::build(doc,resolver,400,100);auto el=doc->get_element_by_id("x");
    require(bool(root)&&bool(el));equal(laid_out_width(root,el->first_child()),100);
    std::cout<<"normalized font pairs: "<<checks<<" checks passed, "<<pair_count<<" Unicode canonical pairs + "<<cases.array_elements().size()<<" expected-run cases\n";
}
