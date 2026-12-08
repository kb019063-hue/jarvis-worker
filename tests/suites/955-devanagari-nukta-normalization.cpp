// Phase 955, finding 955: Indic normalization is font-aware, not nominal NFC.
TEST(devanagari_nukta_normalization_uses_font_coverage) {
    auto read=[](const std::string& path){std::ifstream f(path,std::ios::binary|std::ios::ate);assert(f);auto n=f.tellg();assert(n>0);std::vector<uint8_t>b(static_cast<std::size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);assert(f);return b;};
    auto bytes=read("tests/font/955-nukta-oracle.json");
    auto oracle=Json::parse(std::string(bytes.begin(),bytes.end()));
    std::size_t checks=0, failures=0, cases=0;
    auto require=[&](bool ok){++checks;if(!ok)++failures;};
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
    std::cout<<"Nukta955: "<<cases<<" cases, "<<checks<<" checks, "<<failures<<" failures\n";
    assert(failures==0);
}
