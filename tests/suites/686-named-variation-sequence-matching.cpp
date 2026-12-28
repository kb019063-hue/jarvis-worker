// Phase 686, finding 686: full variation coverage before nominal named-family fallback.
TEST(named_fonts_match_variation_sequences_before_base_characters) {
    std::size_t checks=0;
    auto require=[&](bool yes){++checks;if(!yes)std::cerr<<"sequence check "<<checks<<" failed\n";assert(yes);};
    auto equal=[&](float a,float b){require(std::fabs(a-b)<0.01f);};
    auto read=[](const std::string& path){std::ifstream f(path,std::ios::binary|std::ios::ate);assert(f);auto n=f.tellg();assert(n>0);std::vector<uint8_t>b(static_cast<std::size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);assert(f);return b;};
    const std::vector<std::string> labels={"plain","variant","default"};
    std::vector<std::vector<uint8_t>> fonts;
    for(const auto& label:labels)fonts.push_back(read("tests/font/686-"+label+".ttf"));
    auto json=read("tests/font/686-sequence-oracle.json");
    auto oracle=Json::parse(std::string(json.begin(),json.end()));
    FontRenderer& fr=FontRenderer::instance();
    struct Restore{FontRenderer& target;FontRenderer saved;explicit Restore(FontRenderer& f):target(f),saved(std::move(f)){f=saved;}~Restore(){target=std::move(saved);}}restore(fr);
    for(const auto& c:oracle.get_property("cases").array_elements()){
        fr.clear_webfonts();int loads[3]={0,0,0};
        for(int i=0;i<3;++i)fr.register_webfont(labels[i],{[&,i]{++loads[i];return fonts[i];}});
        std::string families;
        for(const auto& label:c.get_property("families").array_elements()){if(!families.empty())families+=", ";families+=label.to_string();}
        auto text=c.get_property("text").to_string();
        auto actual=fr.shape_text(text,20,400,families,false);
        auto rows=c.get_property("rows").array_elements();
        std::cerr<<"sequence case "<<c.get_property("name").to_string()<<"\n";
        if(actual.size()!=rows.size())std::cerr<<"actual glyphs="<<actual.size()<<" expected="<<rows.size()<<"\n";
        require(actual.size()==rows.size());
        for(std::size_t i=0;i<actual.size();++i){auto& g=actual[i];auto& row=rows[i];
            require(g.glyph==row.get_property("glyph").to_number());equal(g.advance,row.get_property("advance").to_number());
            equal(g.x_offset,row.get_property("x_offset").to_number());equal(g.y_offset,row.get_property("y_offset").to_number());
            require(g.cluster==row.get_property("cluster").to_number());require(g.face!=nullptr);
            auto label=row.get_property("font").to_string();
            equal(g.face->glyph_advance('Q',20),
                  oracle.get_property("fonts").get_property(label).get_property("sentinel_at_20px").to_number());
            require(bool(g.face_owner));
        }
        equal(fr.measure_text(text,20,400,families),c.get_property("advance").to_number());
        for(int i=0;i<3;++i)require(loads[i]==c.get_property("loads").array_elements()[i].to_number());
        // Repeated measurements and drawing-cache access must not refetch.
        equal(fr.measure_text(text,20,400,families),c.get_property("advance").to_number());
        for(auto& g:actual)if(g.advance>0)equal(fr.get_glyph_shaped(g,20,400).advance,g.advance);
        for(int i=0;i<3;++i)require(loads[i]==c.get_property("loads").array_elements()[i].to_number());
    }
    // Base range, not selector range, gates loading. Weight/style selection
    // precedes sequence coverage; matching composite members remain newest first.
    for(int mode=0;mode<5;++mode){
        fr.clear_webfonts();int trap=0,variant=0,plain=0,first_variant=0,later=0;
        fr.register_webfont("trap",{[&]{++trap;return fonts[1];}},400,400,false,{{0xfe0f,0xfe0f}});
        fr.register_webfont("first",{[&]{++variant;++first_variant;return fonts[1];}},mode==0?700:400,mode==0?700:400,mode==1);
        fr.register_webfont("first",{[&]{++plain;return fonts[0];}},400,400,false);
        if(mode==2)fr.register_webfont("first",{[&]{++variant;++first_variant;return fonts[1];}},400,400,false,{{0x58,0x58}});
        fr.register_webfont("later",{[&]{++variant;++later;return fonts[1];}});
        auto g=fr.shape_text("X\xef\xb8\x8fXX",20,400,"trap,first,later",mode==3);
        require(g.size()==3);equal(g[0].advance,40);equal(g[1].advance,20);require(trap==0);
        require(g[0].shear==(mode==3));require(g[0].cluster==0 && g[1].cluster==4);
        require(variant==1);require(plain==(mode==2?0:1));
        require(first_variant==(mode<2?0:1));require(later==(mode<2?1:0));
    }
    std::string definitions;
    for(int i=0;i<2;++i){std::string data="data:font/ttf,";const char* hex="0123456789ABCDEF";for(auto b:fonts[i]){data+='%';data+=hex[b>>4];data+=hex[b&15];}definitions+="@font-face{font-family:"+labels[i]+";src:url('"+data+"')}";}
    auto doc=HtmlParser::parse("<style>"+definitions+"</style><div id=x style='font:20px plain,variant'>X\xef\xb8\x8fXX</div>");
    auto resolver=DocumentStyles::build_resolver(*doc,nullptr,400,100);auto root=LayoutTree::build(doc,resolver,400,100);auto el=doc->get_element_by_id("x");
    require(bool(root)&&bool(el));equal(laid_out_width(root,el->first_child()),80);
    std::cout<<"named variation matching: "<<checks<<" checks passed (independent fontTools/HarfBuzz runs, lazy/style/range/cache/layout)\n";
}
