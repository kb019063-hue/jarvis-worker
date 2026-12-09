// Phase 977, finding 977: no space cmap must not turn invisible controls into ink.
TEST(default_ignorable_output_without_space_preserves_shaping_and_visible_notdef) {
    auto read=[](const std::string& path){std::ifstream f(path,std::ios::binary|std::ios::ate);assert(f);const auto n=f.tellg();assert(n>0);std::vector<uint8_t>b(static_cast<std::size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);assert(f);return b;};
    const auto bytes=read("tests/font/977-ignorable-oracle.json");
    const auto oracle=Json::parse(std::string(bytes.begin(),bytes.end()));
    const auto cases=oracle.get_property("cases");
    std::size_t checks=0,failures=0,direct=0,public_cases=0;
    auto require=[&](bool ok){++checks;if(!ok)++failures;};
    auto& fr=FontRenderer::instance();
    struct Restore{FontRenderer& target;FontRenderer saved;explicit Restore(FontRenderer& f):target(f),saved(std::move(f)){f=saved;}~Restore(){target=std::move(saved);}}restore(fr);
    fr.clear_webfonts();fr.set_fallbacks({});
    for(const auto& c:cases.array_elements()){
        const auto before=failures;const auto label=c.get_property("font").to_string();
        const auto fontbytes=read("tests/font/977-"+label+".ttf");
        TrueTypeFont font;require(font.load_memory(fontbytes));
        std::vector<uint32_t> cps;for(const auto& v:c.get_property("codepoints").array_elements())cps.push_back(v.to_number());
        const bool visual=c.get_property("visual_rtl").is_truthy();
        const auto got=font.shape_glyphs(cps,true,visual);const auto rows=c.get_property("rows");
        ++direct;require(got.size()==rows.array_elements().size());
        for(std::size_t i=0;i<std::min(got.size(),rows.array_elements().size());++i){
            const auto& g=got[i];const auto& r=rows.array_elements()[i].array_elements();
            require(g.glyph==r[0].to_number());require(g.x_advance==r[1].to_number());require(g.y_advance==r[2].to_number());
            require(g.x_offset==r[3].to_number());require(g.y_offset==r[4].to_number());require(g.cluster==r[5].to_number());
        }
        if(before!=failures){std::cerr<<"Ignorable977 direct: "<<c.get_property("name").to_string()<<" got ";for(const auto& g:got)std::cerr<<g.glyph<<","<<g.x_advance<<","<<g.x_offset<<","<<g.y_offset<<","<<g.cluster<<";";std::cerr<<"\n";}
        if(!c.get_property("public").is_truthy())continue;
        const auto pb=failures;++public_cases;
        fr.clear_webfonts();fr.register_webfont("ignorable977",{[fontbytes]{return fontbytes;}});
        const auto text=c.get_property("text").to_string();
        std::vector<uint32_t> offsets;for(std::size_t k=0;k<text.size();++k)if((static_cast<unsigned char>(text[k])&0xc0)!=0x80)offsets.push_back(k);
        const auto shaped=fr.shape_text(text,20,400,"ignorable977",false,true,visual);
        require(shaped.size()==rows.array_elements().size());
        for(std::size_t i=0;i<std::min(shaped.size(),rows.array_elements().size());++i){
            const auto& g=shaped[i];const auto& r=rows.array_elements()[i].array_elements();
            require(g.face!=nullptr);require(g.face_owner.get()==g.face);require(g.glyph==r[0].to_number());
            require(std::fabs(g.advance-r[1].to_number()*.02)<.01);require(std::fabs(g.x_offset-r[3].to_number()*.02)<.01);require(std::fabs(g.y_offset-r[4].to_number()*.02)<.01);
            const auto cp=static_cast<std::size_t>(r[5].to_number());require(cp<offsets.size());if(cp<offsets.size())require(g.cluster==offsets[cp]);
        }
        fr.clear_webfonts();for(const auto& g:shaped)require(bool(g.face_owner));
        if(pb!=failures)std::cerr<<"Ignorable977 public: "<<c.get_property("name").to_string()<<"\n";
    }
    std::cout<<"Ignorable977: "<<direct<<" direct, "<<public_cases<<" public, "<<checks<<" checks, "<<failures<<" failures\n"<<std::flush;
    assert(failures==0);
}
