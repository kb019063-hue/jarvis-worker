// Phase 955, finding 955: Indic normalization is font-aware, not nominal NFC.
TEST(devanagari_nukta_normalization_uses_font_coverage) {
    auto read=[](const std::string& path){std::ifstream f(path,std::ios::binary|std::ios::ate);assert(f);auto n=f.tellg();assert(n>0);std::vector<uint8_t>b(static_cast<std::size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);assert(f);return b;};
    auto bytes=read("tests/font/955-nukta-oracle.json");
    auto oracle=Json::parse(std::string(bytes.begin(),bytes.end()));
    std::size_t checks=0, failures=0, cases=0;
    auto require=[&](bool ok){++checks;if(!ok){++failures;std::cerr<<"Nukta check failed: "<<checks<<"\n";}};
    auto contracts=oracle.get_property("cases");
    for(const auto& c:contracts.array_elements()){
        ++cases; const auto before=failures;
        TrueTypeFont font; require(font.load_memory(read("tests/font/955-"+c.get_property("font").to_string()+".ttf")));
        std::vector<uint32_t> cps;auto values=c.get_property("codepoints");for(const auto& v:values.array_elements())cps.push_back(v.to_number());
        auto got=font.shape_glyphs(cps);auto rows=c.get_property("rows");require(got.size()==rows.array_elements().size());
        for(std::size_t i=0;i<std::min(got.size(),rows.array_elements().size());++i){
            const auto& g=got[i];const auto& r=rows.array_elements()[i].array_elements();
            require(g.glyph==r[0].to_number());require(g.x_advance==r[1].to_number());require(g.y_advance==r[2].to_number());
            require(g.x_offset==r[3].to_number());require(g.y_offset==r[4].to_number());require(g.cluster==r[5].to_number());
        }
        if(before!=failures){std::cerr<<"Nukta mismatch: "<<c.get_property("name").to_string()<<"\n";for(const auto& g:got)std::cerr<<g.glyph<<","<<g.x_advance<<","<<g.y_advance<<","<<g.x_offset<<","<<g.y_offset<<","<<g.cluster<<"; ";std::cerr<<"\nexpected ";for(const auto& r:rows.array_elements()){for(const auto& v:r.array_elements())std::cerr<<v.to_number()<<",";std::cerr<<"; ";}std::cerr<<"\n";}
    }
    // The public matcher must not lose CGJ merely because it has no nominal
    // glyph, and byte clusters must survive expansion and face ownership.
    auto& fr=FontRenderer::instance();
    struct Restore{FontRenderer& target;FontRenderer saved;explicit Restore(FontRenderer& f):target(f),saved(std::move(f)){f=saved;}~Restore(){target=std::move(saved);}}restore(fr);
    fr.clear_webfonts();fr.set_fallbacks({});
    auto base=read("tests/font/927-base.ttf");
    auto* primary=const_cast<TrueTypeFont*>(fr.face_for('X',400));if(primary)require(primary->load_memory(base));
    for(const auto& c:contracts.array_elements()){
        const auto label=c.get_property("font").to_string(),name=c.get_property("name").to_string();
        if(label=="no-composite" || name.find("full-long-")==0)continue;
        auto data=read("tests/font/955-"+label+".ttf");
        fr.clear_webfonts();fr.register_webfont("nukta955",{[data]{return data;}});
        const auto text=c.get_property("text").to_string();
        std::vector<uint32_t> offsets;for(std::size_t k=0;k<text.size();++k)if((static_cast<unsigned char>(text[k])&0xc0)!=0x80)offsets.push_back(k);
        const auto got=fr.shape_text(text,20,400,"nukta955",false);auto rows=c.get_property("rows");
        const auto before=failures;require(got.size()==rows.array_elements().size());
        for(std::size_t k=0;k<std::min(got.size(),rows.array_elements().size());++k){
            const auto& g=got[k];const auto& r=rows.array_elements()[k].array_elements();
            require(g.face!=nullptr);require(g.face_owner.get()==g.face);require(g.glyph==r[0].to_number());
            require(std::fabs(g.advance-r[1].to_number()*0.02)<0.01);
            require(std::fabs(g.x_offset-r[3].to_number()*0.02)<0.01);require(std::fabs(g.y_offset-r[4].to_number()*0.02)<0.01);
            const auto cp=static_cast<std::size_t>(r[5].to_number());require(cp<offsets.size());if(cp<offsets.size())require(g.cluster==offsets[cp]);
        }
        if(before!=failures)std::cerr<<"Nukta public matcher mismatch: "<<name<<"\n";
        fr.clear_webfonts();for(const auto& g:got)require(bool(g.face_owner));
    }
    // A CSS range split can leave the second face with inherited marks only.
    // Its local itemizer cannot infer Dev2; retaining CGJ here must not paint
    // a new notdef. Check ink equivalence, glyph validity, source clusters and
    // owners independently of the single-face contracts above.
    for(const auto& c:oracle.get_property("fragments").array_elements()){
        const auto before=failures;
        const auto first=read("tests/font/955-full.ttf");
        const auto second=read("tests/font/955-"+c.get_property("font").to_string()+".ttf");
        fr.clear_webfonts();
        fr.register_webfont("fragmentbase",{[first]{return first;}},400,400,false,{{0x931,0x931}});
        fr.register_webfont("fragmentmark",{[second]{return second;}},400,400,false,{{0x300,0x36f}});
        fr.register_webfont("fragmentcontrol",{[first]{return first;}},400,400,false,{{0x34f,0x34f}});
        const auto text=c.get_property("text").to_string();
        const auto got=fr.shape_text(text,20,400,"fragmentbase,fragmentmark,fragmentcontrol",false);
        require(got.size()>=2);
        for(const auto& g:got){require(g.glyph!=0);require(g.face_owner.get()==g.face);require(g.cluster<text.size());}
        std::map<std::pair<int,int>,int> with,without;
        fr.draw_text(0,60,text,20,400,[&](int x,int y,uint8_t a){with[{x,y}]+=a;},"fragmentbase,fragmentmark,fragmentcontrol");
        fr.draw_text(0,60,text.substr(0,text.size()-2),20,400,[&](int x,int y,uint8_t a){without[{x,y}]+=a;},"fragmentbase,fragmentmark,fragmentcontrol");
        require(with==without);
        fr.clear_webfonts();for(const auto& g:got)require(bool(g.face_owner));
        if(before!=failures)std::cerr<<"Fragment mismatch: "<<c.get_property("name").to_string()<<"\n";
    }
    std::cout<<"Nukta955: "<<cases<<" cases, "<<checks<<" checks, "<<failures<<" failures\n";
    assert(failures==0);
}
