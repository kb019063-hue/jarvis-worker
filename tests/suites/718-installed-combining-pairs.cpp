// Phase 718, finding 718: installed pair support before nominal base fallback.
TEST(installed_combining_pairs_preserve_priority_cap_and_owners) {
    std::size_t checks=0;
    auto require=[&](bool yes){++checks;if(!yes)std::cerr<<"installed pair check "<<checks<<" failed\n";assert(yes);};
    auto equal=[&](float a,float b){require(std::fabs(a-b)<0.01f);};
    auto read=[](const std::string& path){std::ifstream f(path,std::ios::binary|std::ios::ate);assert(f);auto n=f.tellg();assert(n>0);std::vector<uint8_t>b(static_cast<std::size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);assert(f);return b;};
    auto base=read("tests/font/707-base.ttf"),whole=read("tests/font/707-whole.ttf");
    auto composite=read("tests/font/707-composite.ttf"),second=read("tests/font/718-second.ttf");
    auto bytes=read("tests/font/718-installed-pair-oracle.json");auto oracle=Json::parse(std::string(bytes.begin(),bytes.end()));
    FontRenderer& fr=FontRenderer::instance();
    struct Restore{FontRenderer& target;FontRenderer saved;explicit Restore(FontRenderer& f):target(f),saved(std::move(f)){f=saved;}~Restore(){target=std::move(saved);}}restore(fr);
    fr.clear_webfonts();fr.set_fallbacks({});
    // Test-only deterministic primaries through existing public objects.
    // Their absence on bitmap-only hosts does not skip installed fixtures.
    auto* primary=const_cast<TrueTypeFont*>(fr.face_for('X',400));
    auto* bold_primary=const_cast<TrueTypeFont*>(fr.face_for('X',700));
    require(primary || !fr.has_truetype_font());
    if(primary)require(primary->load_memory(base));
    if(bold_primary && bold_primary!=primary)require(bold_primary->load_memory(base));
    auto path_for=[&](const std::string& label){return "tests/font/"+oracle.get_property("fonts").get_property(label).get_property("path").to_string();};
    const std::string pair="A\xcc\x8a",private_pair="\xee\x80\x81\xcc\x81";
    std::vector<FontRenderer::ShapedGlyph> g;
    auto cases=oracle.get_property("cases");
    for(const auto& c:cases.array_elements()) {
        fr.clear_webfonts();std::vector<std::string> paths;
        auto fallback_labels=c.get_property("fallbacks");
        for(const auto& label:fallback_labels.array_elements())paths.push_back(path_for(label.to_string()));
        fr.set_fallbacks(paths);int loads=0,trap=0,named=0;
        fr.register_webfont("Base718",{[&]{++loads;return base;}});
        fr.register_webfont("Trap718",{[&]{++trap;return whole;}},400,400,false,{{0x301,0x301}});
        std::string families="Base718,Trap718";
        const auto label=c.get_property("named").to_string();
        if(!label.empty()){
            fr.register_webfont("Named718",{[&]{++named;return label=="whole"?whole:composite;}});
            families="Base718,Named718,Trap718";
        }
        const auto text=c.get_property("text").to_string();
        const auto actual=fr.shape_text(text,20,400,families,false);
        auto rows=c.get_property("rows");std::cerr<<"installed pair case "<<c.get_property("name").to_string()<<"\n";
        require(actual.size()==rows.array_elements().size());
        for(std::size_t i=0;i<actual.size();++i){const auto& glyph=actual[i];const auto& row=rows.array_elements()[i];
            require(glyph.glyph==row.get_property("glyph").to_number());equal(glyph.advance,row.get_property("advance").to_number());
            equal(glyph.x_offset,row.get_property("x_offset").to_number());equal(glyph.y_offset,row.get_property("y_offset").to_number());
            require(glyph.cluster==row.get_property("cluster").to_number());require(glyph.face!=nullptr);require(glyph.face_owner.get()==glyph.face);
            equal(glyph.face->glyph_advance('Q',20),oracle.get_property("fonts").get_property(row.get_property("font").to_string()).get_property("sentinel").to_number());
        }
        equal(fr.measure_text(text,20,400,families),c.get_property("advance").to_number());require(loads==1&&trap==0);require(named==(label.empty()?0:1));
        fr.clear_webfonts();fr.set_fallbacks({});
        for(const auto& glyph:actual){require(bool(glyph.face_owner));if(glyph.advance>0)equal(fr.get_glyph_shaped(glyph,20,400).advance,glyph.advance);}
    }
    fr.clear_webfonts();fr.register_webfont("Base718",{[&]{return base;}});
    // Requested primary wins installed search; named pair support still wins
    // over primary pair support. Installed italic uses existing synthesis.
    if(primary) {
        require(primary->load_memory(whole));fr.set_fallbacks({path_for("composite")});
        g=fr.shape_text(pair,20,400,"Base718",true);require(g.size()==1&&g[0].face==primary);require(!g[0].face_owner);require(g[0].shear);equal(g[0].advance,40);
        fr.register_webfont("Named718",{[&]{return composite;}});
        g=fr.shape_text(pair,20,400,"Base718,Named718",false);require(g.size()==1&&g[0].face!=primary);equal(g[0].advance,60);
        require(primary->load_memory(base));fr.clear_webfonts();fr.register_webfont("Base718",{[&]{return base;}});
        fr.set_fallbacks({path_for("composite")});g=fr.shape_text(pair,20,400,"Base718",true);
        require(g.size()==1&&bool(g[0].face_owner));require(g[0].shear);equal(g[0].advance,60);
        if(bold_primary&&bold_primary!=primary){
            require(bold_primary->load_memory(whole));
            g=fr.shape_text(pair,20,700,"Base718",false);require(g.size()==1&&g[0].face==bold_primary);equal(g[0].advance,40);
            g=fr.shape_text(pair,20,400,"Base718",false);require(g.size()==1&&g[0].face!=bold_primary);equal(g[0].advance,60);
            require(bold_primary->load_memory(base));
        }
    }
    // Preloading a font for ordinary nominal coverage must not terminate the
    // search when that loaded face lacks the requested pair.
    fr.set_fallbacks({path_for("second"),path_for("whole")});
    require(fr.face_for(0xe004,400)!=nullptr);
    g=fr.shape_text(pair,20,400,"Base718",false);require(g.size()==1);equal(g[0].advance,40);
    std::filesystem::create_directories("build/718-suite");
    const std::string late="build/718-suite/late.ttf",bad="build/718-suite/bad.ttf";
    std::filesystem::remove(late);{std::ofstream f(bad);f<<"invalid";}
    // Lazy stopping: an unvisited path can appear later and still be loaded.
    fr.set_fallbacks({"build/718-suite/missing.ttf",bad,path_for("whole"),late});
    equal(fr.measure_text(pair,20,400,"Base718"),40);
    {std::ofstream f(late,std::ios::binary);f.write(reinterpret_cast<const char*>(second.data()),second.size());require(bool(f));}
    g=fr.shape_text(private_pair,20,400,"Base718",false);require(g.size()==2);equal(g[0].advance,80);equal(g[1].advance,0);
    auto saved=g;std::filesystem::remove(late);fr.set_fallbacks({});
    require(saved[0].face_owner.get()==saved[0].face);equal(fr.get_glyph_shaped(saved[0],20,400).advance,80);
    // Full nominal miss remains nominal; 24 valid faces, not failed paths,
    // consume the cap. Reset restarts discovery; successful named support
    // must not consume any of those slots.
    std::vector<std::string> capped(FontRenderer::kMaxFallbackFaces,path_for("base"));capped.insert(capped.begin(),bad);capped.push_back(path_for("whole"));
    fr.set_fallbacks(capped);g=fr.shape_text(pair,20,400,"Base718",false);require(!g.empty());equal(g[0].advance,20);
    capped[FontRenderer::kMaxFallbackFaces]=path_for("whole");fr.set_fallbacks(capped);equal(fr.measure_text(pair,20,400,"Base718"),40);
    fr.set_fallbacks({path_for("whole")});equal(fr.measure_text(pair,20,400,"Base718"),40);
    fr.register_webfont("Named718",{[&]{return whole;}});
    fr.set_fallbacks({late,path_for("whole")});equal(fr.measure_text(pair,20,400,"Base718,Named718"),40);
    {std::ofstream f(late,std::ios::binary);f.write(reinterpret_cast<const char*>(second.data()),second.size());require(bool(f));}
    equal(fr.measure_text(private_pair,20,400,"Base718"),80);std::filesystem::remove(late);
    // Do not select a pair face for the prefix of a larger cluster.
    // Nominal mark fallback can still visit paths: this is not a general
    // segmentation or discovery-suppression contract.
    for(const auto& text:std::vector<std::string>{pair+"\xcc\x81\xcc\x95",pair+"\xef\xb8\x8f","\xe2\x80\x8d"+pair,pair+"\xe2\x80\x8c"}){
        fr.set_fallbacks({path_for("whole")});g=fr.shape_text(text,20,400,"Base718",false);
        const auto* nominal=fr.face_for('A',400,fr.family_id_for("Base718"));bool found=false;
        for(const auto& glyph:g)if(glyph.face==nominal&&glyph.glyph==nominal->glyph_index('A')&&std::fabs(glyph.advance-20)<0.01f)found=true;
        require(found);
    }
    // Phase 734: installed full multi-mark support now precedes nominal base.
    fr.set_fallbacks({path_for("whole")});
    auto multiple=fr.shape_text(pair+"\xcc\x81",20,400,"Base718",false);
    require(!multiple.empty());equal(multiple[0].advance,40);
    // One-codepoint API never substitutes the installed canonical composite.
    fr.set_fallbacks({path_for("composite")});require(fr.face_for('A',400,fr.family_id_for("Base718"))->glyph_advance('Q',20)==20);
    fr.set_fallbacks({path_for("whole")});std::string data="data:font/ttf,";const char* hex="0123456789ABCDEF";
    for(auto b:base){data+='%';data+=hex[b>>4];data+=hex[b&15];}
    auto doc=HtmlParser::parse("<style>@font-face{font-family:Css718;src:url('"+data+"')}</style><div id=x style='font:20px Css718'>"+pair+"XX</div>");
    auto resolver=DocumentStyles::build_resolver(*doc,nullptr,400,100);auto root=LayoutTree::build(doc,resolver,400,100);auto el=doc->get_element_by_id("x");
    require(bool(root)&&bool(el));equal(laid_out_width(root,el->first_child()),80);
    std::cout<<"installed combining pairs: "<<checks<<" checks passed (fontTools/NFC/HarfBuzz, primary/order/cap/lazy/owners/layout)\n";
}
