// Phase 707, finding 707: match the pair before splitting base and mark fonts.
TEST(named_combining_pairs_use_complete_or_canonically_equivalent_faces) {
    std::size_t checks=0;
    auto require=[&](bool yes){++checks;if(!yes)std::cerr<<"combining pair check "<<checks<<" failed\n";assert(yes);};
    auto equal=[&](float a,float b){require(std::fabs(a-b)<0.01f);};
    auto read=[](const std::string& path){std::ifstream f(path,std::ios::binary|std::ios::ate);assert(f);auto n=f.tellg();assert(n>0);std::vector<uint8_t>b(static_cast<std::size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);assert(f);return b;};
    const std::vector<std::string> labels={"base","whole","composite"};std::vector<std::vector<uint8_t>> fonts;
    for(const auto& label:labels)fonts.push_back(read("tests/font/707-"+label+".ttf"));
    auto bytes=read("tests/font/707-combining-oracle.json");auto oracle=Json::parse(std::string(bytes.begin(),bytes.end()));
    FontRenderer& fr=FontRenderer::instance();
    struct Restore{FontRenderer& target;FontRenderer saved;explicit Restore(FontRenderer& f):target(f),saved(std::move(f)){f=saved;}~Restore(){target=std::move(saved);}}restore(fr);
    fr.set_fallbacks({});auto cases=oracle.get_property("cases");
    for(const auto& c:cases.array_elements()){
        fr.clear_webfonts();int loads[3]={0,0,0};
        for(int i=0;i<3;++i)fr.register_webfont(labels[i],{[&,i]{++loads[i];return fonts[i];}});
        std::string families;auto names=c.get_property("families");
        for(const auto& n:names.array_elements()){if(!families.empty())families+=",";families+=n.to_string();}
        auto text=c.get_property("text").to_string();auto actual=fr.shape_text(text,20,400,families,false);auto rows=c.get_property("rows");
        std::cerr<<"combining case "<<c.get_property("name").to_string()<<"\n";
        require(actual.size()==rows.array_elements().size());
        for(std::size_t i=0;i<actual.size();++i){const auto& g=actual[i];const auto& row=rows.array_elements()[i];
            require(g.glyph==row.get_property("glyph").to_number());equal(g.advance,row.get_property("advance").to_number());
            equal(g.x_offset,row.get_property("x_offset").to_number());equal(g.y_offset,row.get_property("y_offset").to_number());
            require(g.cluster==row.get_property("cluster").to_number());require(g.face!=nullptr);require(g.face_owner.get()==g.face);
            equal(g.face->glyph_advance('Q',20),oracle.get_property("fonts").get_property(row.get_property("font").to_string()).get_property("sentinel").to_number());
        }
        equal(fr.measure_text(text,20,400,families),c.get_property("advance").to_number());
        // The first successful named pair is enough: later families stay lazy.
        bool finished=false;
        const std::string selected=rows.array_elements()[c.get_property("name").to_string()=="rtl-mark"?2:0].get_property("font").to_string();
        for(const auto& n:names.array_elements()){
            const auto label=n.to_string();int index=label=="base"?0:label=="whole"?1:2;
            require(loads[index]==(finished?0:1));if(label==selected)finished=true;
        }
        // Saved glyphs survive registrations/cache resets, with marks zero-advance.
        fr.clear_webfonts();for(const auto& g:actual){require(bool(g.face_owner));if(g.advance>0)equal(fr.get_glyph_shaped(g,20,400).advance,g.advance);}
    }
    const std::string pair="A\xcc\x8a";
    // Descriptors are checked against the original pair OR its NFC composite.
    // A single matching physical member must supply the pair in this slice.
    for(int mode=0;mode<7;++mode){
        fr.clear_webfonts();int trap=0,first=0,later=0;
        fr.register_webfont("trap",{[&]{++trap;return fonts[1];}},400,400,false,{{0x58,0x58}});
        if(mode==0)fr.register_webfont("first",{[&]{++first;return fonts[1];}},700,700);
        if(mode==1)fr.register_webfont("first",{[&]{++first;return fonts[1];}},400,400,true);
        fr.register_webfont("first",{[&]{return fonts[0];}},400,400,false);
        if(mode==2)fr.register_webfont("first",{[&]{++first;return fonts[2];}},400,400,false,{{0xc5,0xc5}});
        if(mode==3)fr.register_webfont("first",{[&]{++first;return fonts[1];}},400,400,false,{{0x41,0x41},{0x30a,0x30a}});
        if(mode==4)fr.register_webfont("first",{[&]{++first;return fonts[1];}},400,400,false,{{0x41,0x41}});
        if(mode==5)fr.register_webfont("first",{[&]{++first;return fonts[2];}},400,400,false,{{0x41,0x41},{0x30a,0x30a}});
        if(mode==6){fr.register_webfont("first",{[&]{++first;return fonts[1];}},400,400,false,{{0x41,0x41}});fr.register_webfont("first",{[&]{++first;return fonts[1];}},400,400,false,{{0x30a,0x30a}});}
        fr.register_webfont("later",{[&]{++later;return fonts[2];}});
        auto g=fr.shape_text(pair,20,400,"trap,first,later",false);require(g.size()==1);
        equal(g[0].advance,mode==3?40:60);require(g[0].cluster==0);require(trap==0);
        require(first==((mode==2||mode==3||mode==5)?1:0));require(later==((mode==2||mode==3)?0:1));
    }
    // A failed winning entry advances through src fallbacks before the next
    // physical member/family. Failures stay memoized across repeated shapes.
    for (bool recover : {false, true}) {
        fr.clear_webfonts(); int bad=0, good=0, later=0;
        std::vector<FontRenderer::WebfontFetcher> sources;
        sources.push_back([&]{++bad;return std::vector<uint8_t>{0,1,2};});
        if (recover) sources.push_back([&]{++good;return fonts[1];});
        fr.register_webfont("failed", std::move(sources));
        fr.register_webfont("later", {[&]{++later;return fonts[2];}});
        for (int repeat=0;repeat<2;++repeat) {
            auto g=fr.shape_text(pair,20,400,"failed,later",false);
            require(g.size()==1); equal(g[0].advance,recover?40:60);
        }
        require(bad==1);require(good==(recover?1:0));require(later==(recover?0:1));
    }
    fr.clear_webfonts();fr.register_webfont("base",{[&]{return fonts[0];}});fr.register_webfont("composite",{[&]{return fonts[2];}});
    // Do not greedily match a prefix of a selector-extended cluster, or
    // treat a leading mark / join-control context as this pair slice.
    auto base=fr.face_for('A',400,fr.family_id_for("base"));require(base!=nullptr);
    for(const auto& text:std::vector<std::string>{pair+"\xcc\x81\xef\xb8\x8f","\xe2\x80\x8d"+pair}){
        auto g=fr.shape_text(text,20,400,"base,composite",false);bool found=false;
        for(const auto& x:g)if(x.face==base && x.glyph==base->glyph_index('A'))found=true;
        require(found);
    }
    // Phase 734: the formerly excluded complete multi-mark unit now matches.
    auto multiple=fr.shape_text(pair+"\xcc\x81",20,400,"base,composite",false);
    require(multiple.size()==1);equal(multiple[0].advance,60);
    // One-codepoint APIs retain their nominal-cmap semantics.
    require(fr.face_for('A',400,fr.family_id_for("composite"))!=fr.face_for(0xc5,400,fr.family_id_for("composite")));
    fr.register_webfont("whole",{[&]{return fonts[1];}});
    auto italic=fr.shape_text(pair,20,400,"base,whole",true);require(italic.size()==1);require(italic[0].shear);equal(italic[0].advance,40);
    std::string definitions;const char* hex="0123456789ABCDEF";
    for(int i:{0,2}){std::string data="data:font/ttf,";for(auto b:fonts[i]){data+='%';data+=hex[b>>4];data+=hex[b&15];}definitions+="@font-face{font-family:"+labels[i]+";src:url('"+data+"')}";}
    auto doc=HtmlParser::parse("<style>"+definitions+"</style><div id=x style='font:20px base,composite'>"+pair+"XX</div>");
    auto resolver=DocumentStyles::build_resolver(*doc,nullptr,400,100);auto root=LayoutTree::build(doc,resolver,400,100);auto el=doc->get_element_by_id("x");
    require(bool(root)&&bool(el));equal(laid_out_width(root,el->first_child()),100);
    std::cout<<"named combining pairs: "<<checks<<" checks passed (fontTools/NFC/HarfBuzz, style/range/lazy/owners/layout)\n";
}
