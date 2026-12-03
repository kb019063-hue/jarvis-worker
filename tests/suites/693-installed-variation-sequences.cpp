// Phase 693, finding 693: installed sequence coverage precedes nominal base fallback.
TEST(installed_variation_fallback_preserves_order_and_owned_faces) {
    std::size_t checks=0;
    auto require=[&](bool yes){++checks;if(!yes)std::cerr<<"installed sequence check "<<checks<<" failed\n";assert(yes);};
    auto equal=[&](float a,float b){require(std::fabs(a-b)<0.01f);};
    auto read=[](const std::string& path){std::ifstream f(path,std::ios::binary|std::ios::ate);assert(f);auto n=f.tellg();assert(n>0);std::vector<uint8_t>b(static_cast<std::size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);assert(f);return b;};
    auto plain=read("tests/font/686-plain.ttf"),variant=read("tests/font/686-variant.ttf");
    auto default_font=read("tests/font/686-default.ttf"),second=read("tests/font/693-second.ttf");
    auto bytes=read("tests/font/693-installed-oracle.json");auto oracle=Json::parse(std::string(bytes.begin(),bytes.end()));
    FontRenderer& fr=FontRenderer::instance();
    struct Restore{FontRenderer& target;FontRenderer saved;explicit Restore(FontRenderer& f):target(f),saved(std::move(f)){f=saved;}~Restore(){target=std::move(saved);}}restore(fr);
    fr.clear_webfonts();fr.set_fallbacks({});
    // Deterministic primary fixture, without adding a production test API.
    // These returned objects are non-const members; the cast is test-only.
    auto* primary=const_cast<TrueTypeFont*>(fr.face_for('X',400));
    require(primary || !fr.has_truetype_font());if(primary)require(primary->load_memory(plain));
    const std::string pair="X\xef\xb8\x8f",families="Plain693,Trap693";
    auto path_for=[&](const std::string& label){return "tests/font/"+oracle.get_property("fonts").get_property(label).get_property("path").to_string();};
    auto cases=oracle.get_property("cases");
    for(const auto& c:cases.array_elements()){
        fr.clear_webfonts();std::vector<std::string> paths;
        auto fallback_labels=c.get_property("fallbacks");
        for(const auto& label:fallback_labels.array_elements())paths.push_back(path_for(label.to_string()));
        fr.set_fallbacks(paths);int loads=0,trap=0;
        fr.register_webfont("Plain693",{[&]{++loads;return plain;}});
        fr.register_webfont("Trap693",{[&]{++trap;return variant;}},400,400,false,{{0xfe0f,0xfe0f}});
        std::string named=families;
        if(c.get_property("named_default").is_truthy()){
            fr.register_webfont("Default693",{[&]{return default_font;}});named="Plain693,Default693,Trap693";
        }
        auto text=c.get_property("text").to_string();auto actual=fr.shape_text(text,20,400,named,false);
        auto rows=c.get_property("rows");std::cerr<<"installed case "<<c.get_property("name").to_string()<<"\n";
        require(actual.size()==rows.array_elements().size());
        for(std::size_t i=0;i<actual.size();++i){const auto& g=actual[i];const auto& row=rows.array_elements()[i];
            require(g.glyph==row.get_property("glyph").to_number());equal(g.advance,row.get_property("advance").to_number());
            equal(g.x_offset,row.get_property("x_offset").to_number());equal(g.y_offset,row.get_property("y_offset").to_number());
            require(g.cluster==row.get_property("cluster").to_number());require(g.face!=nullptr);
            equal(g.face->glyph_advance('Q',20),oracle.get_property("fonts").get_property(row.get_property("font").to_string()).get_property("sentinel").to_number());
            require(bool(g.face_owner));
        }
        equal(fr.measure_text(text,20,400,named),c.get_property("advance").to_number());require(loads==1 && trap==0);
        // Reset releases the registry owners, but not the emitted glyphs.
        fr.set_fallbacks({});
        for(const auto& g:actual){require(g.face_owner.get()==g.face);if(g.advance>0)equal(fr.get_glyph_shaped(g,20,400).advance,g.advance);}
    }
    fr.clear_webfonts();fr.register_webfont("Plain693",{[&]{return plain;}});
    // Primary sequence support beats all discovered faces, even when an
    // earlier named family supports the base. A missing primary sequence
    // must not block later installed support. Preserve italic synthesis.
    std::vector<FontRenderer::ShapedGlyph> g;
    if(primary){
    require(primary->load_memory(variant));fr.set_fallbacks({path_for("default")});
    g=fr.shape_text(pair,20,400,"Plain693",true);require(g.size()==1);require(g[0].face==primary);require(!g[0].face_owner);require(g[0].shear);equal(g[0].advance,40);
    require(primary->load_memory(plain));fr.set_fallbacks({path_for("default")});
    g=fr.shape_text(pair,20,400,"Plain693",true);require(g.size()==1 && g[0].face_owner);require(g[0].shear);equal(g[0].advance,60);
    auto* bold_primary=const_cast<TrueTypeFont*>(fr.face_for('X',700));
    if(bold_primary && bold_primary!=primary){
        require(bold_primary->load_memory(variant));fr.set_fallbacks({path_for("default")});
        g=fr.shape_text(pair,20,700,"Plain693",false);require(g.size()==1 && g[0].face==bold_primary);equal(g[0].advance,40);
        g=fr.shape_text(pair,20,400,"Plain693",false);require(g.size()==1 && g[0].face!=bold_primary);equal(g[0].advance,60);
    }
    }
    // Installed fixtures still run on hosts without any primary system font.
    // Already-loaded nominal coverage is not enough for the next sequence.
    fr.set_fallbacks({path_for("second"),path_for("variant")});
    require(fr.face_for(0xe004,400)!=nullptr);
    g=fr.shape_text(pair,20,400,"Plain693",false);require(g.size()==1);equal(g[0].advance,40);
    // Lazy stop at a match: create the next file only AFTER the first query.
    std::filesystem::create_directories("build/693-suite");
    const std::string late="build/693-suite/late.ttf";std::filesystem::remove(late);
    fr.set_fallbacks({"build/693-suite/missing.ttf",path_for("variant"),late});
    equal(fr.measure_text(pair,20,400,"Plain693"),40);
    {std::ofstream f(late,std::ios::binary);f.write(reinterpret_cast<const char*>(second.data()),second.size());require(bool(f));}
    g=fr.shape_text("\xee\x80\x81\xef\xb8\x8f",20,400,"Plain693",false);require(g.size()==1);equal(g[0].advance,80);
    std::filesystem::remove(late); // Loaded bytes must remain usable.
    equal(fr.measure_text("\xee\x80\x81\xef\xb8\x8f",20,400,"Plain693"),80);
    {std::ofstream f("build/693-suite/bad.ttf");f<<"invalid";}
    fr.set_fallbacks({"build/693-suite/bad.ttf",path_for("variant")});equal(fr.measure_text(pair,20,400,"Plain693"),40);
    // Valid-face cap remains 24, failures do not consume it; reset starts over.
    std::vector<std::string> capped(FontRenderer::kMaxFallbackFaces,path_for("plain"));capped.push_back(path_for("variant"));
    fr.set_fallbacks(capped);equal(fr.measure_text(pair,20,400,"Plain693"),20);
    capped[FontRenderer::kMaxFallbackFaces-1]=path_for("variant");fr.set_fallbacks(capped);equal(fr.measure_text(pair,20,400,"Plain693"),40);
    fr.set_fallbacks({path_for("variant")});equal(fr.measure_text(pair,20,400,"Plain693"),40);
    // Ordinary fallback loading also retains stable owners across growth/reset.
    fr.set_fallbacks({path_for("second"),path_for("variant")});
    auto ordinary=fr.shape_text("\xee\x80\x84",20,400,"Plain693",false);require(ordinary.size()==1);require(bool(ordinary[0].face_owner));
    auto owner=ordinary[0].face_owner;equal(ordinary[0].advance,60);
    equal(fr.measure_text(pair,20,400,"Plain693"),40);fr.set_fallbacks({});
    require(ordinary[0].face==owner.get());equal(fr.get_glyph_shaped(ordinary[0],20,400).advance,60);
    // Actual CSS/layout enters the same sequence-aware fallback path.
    fr.set_fallbacks({path_for("variant")});std::string data="data:font/ttf,";const char* hex="0123456789ABCDEF";
    for(auto b:plain){data+='%';data+=hex[b>>4];data+=hex[b&15];}
    auto doc=HtmlParser::parse("<style>@font-face{font-family:Css693;src:url('"+data+"')}</style><div id=x style='font:20px Css693'>"+pair+"XX</div>");
    auto resolver=DocumentStyles::build_resolver(*doc,nullptr,400,100);auto root=LayoutTree::build(doc,resolver,400,100);auto el=doc->get_element_by_id("x");
    require(bool(root)&&bool(el));equal(laid_out_width(root,el->first_child()),80);
    std::cout<<"installed variation fallback: "<<checks<<" checks passed (fontTools/HarfBuzz runs, primary/order/cap/lazy/owners/layout)\n";
}
