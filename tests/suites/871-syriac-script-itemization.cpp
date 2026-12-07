// Phase 871, finding 871: block membership does not imply Script=Syriac.
TEST(syriac_uses_script_not_block_membership) {
    std::size_t checks=0;
    auto require=[&](bool ok){++checks;if(!ok)std::cerr<<"Syriac check "<<checks<<" failed\n";assert(ok);};
    auto equal=[&](float a,float b){if(std::fabs(a-b)>=0.01f)std::cerr<<"equal mismatch "<<a<<" vs "<<b<<"\n";require(std::fabs(a-b)<0.01f);};
    auto read=[](const std::string& path){std::ifstream f(path,std::ios::binary|std::ios::ate);assert(f);auto n=f.tellg();assert(n>0);std::vector<uint8_t>b(static_cast<std::size_t>(n));f.seekg(0);f.read(reinterpret_cast<char*>(b.data()),n);assert(f);return b;};
    auto base=read("tests/font/871-base.ttf"),whole=read("tests/font/871-whole.ttf"),features=read("tests/font/871-features.ttf");
    auto bytes=read("tests/font/871-syriac-script-oracle.json");auto oracle=Json::parse(std::string(bytes.begin(),bytes.end()));
    auto utf8=[](uint32_t cp){std::string s;if(cp<0x80)s+=char(cp);else if(cp<0x800){s+=char(0xc0|(cp>>6));s+=char(0x80|(cp&63));}else if(cp<0x10000){s+=char(0xe0|(cp>>12));s+=char(0x80|((cp>>6)&63));s+=char(0x80|(cp&63));}else{s+=char(0xf0|(cp>>18));s+=char(0x80|((cp>>12)&63));s+=char(0x80|((cp>>6)&63));s+=char(0x80|(cp&63));}return s;};
    auto& fr=FontRenderer::instance();
    struct Restore{FontRenderer& target;FontRenderer saved;explicit Restore(FontRenderer& f):target(f),saved(std::move(f)){f=saved;}~Restore(){target=std::move(saved);}}restore(fr);
    fr.clear_webfonts();fr.set_fallbacks({});auto* primary=const_cast<TrueTypeFont*>(fr.face_for('X',400));if(primary)require(primary->load_memory(base));
    auto* bold=const_cast<TrueTypeFont*>(fr.face_for('X',700));if(bold&&bold!=primary)require(bold->load_memory(base));
    auto cases=oracle.get_property("cases");
    for(const auto& c:cases.array_elements()){
        std::cerr<<"Syriac case "<<c.get_property("name").to_string()<<"\n";
        std::vector<std::string> paths;auto installed=c.get_property("installed");for(const auto& p:installed.array_elements())paths.push_back("tests/font/871-"+p.to_string()+".ttf");
        fr.clear_webfonts();fr.set_fallbacks(paths);int full_loads=0;
        fr.register_webfont("base",{[&]{return base;}});fr.register_webfont("trap",{[&]{return base;}},400,400,false,{{0xe000,0xe000}});
        if(paths.empty())fr.register_webfont("whole",{[&]{++full_loads;return whole;}});
        fr.register_webfont("features",{[&]{return features;}});
        const auto text=c.get_property("text").to_string(),families=c.get_property("families").to_string();
        auto g=fr.shape_text(text,20,400,families,false);auto rows=c.get_property("rows");require(g.size()==rows.array_elements().size());
        for(std::size_t i=0;i<g.size();++i){const auto& x=g[i];const auto& r=rows.array_elements()[i];require(x.face!=nullptr);require(x.face_owner.get()==x.face);require(x.glyph!=0);require(x.glyph==r.get_property("glyph").to_number());equal(x.advance,r.get_property("advance").to_number());equal(x.x_offset,r.get_property("x_offset").to_number());equal(x.y_offset,r.get_property("y_offset").to_number());require(x.cluster==r.get_property("cluster").to_number());equal(x.face->glyph_advance('Q',20),r.get_property("font").to_string()=="base"?20:40);}
        equal(fr.measure_text(text,20,400,families),c.get_property("advance").to_number());
        require(full_loads==(families=="base,whole"&&c.get_property("name").to_string()!="ordinary"?1:0));
        // Matchers retain owners across resets; widths address emitted glyphs.
        fr.clear_webfonts();fr.set_fallbacks({});for(const auto& x:g){require(bool(x.face_owner));equal(fr.get_glyph_shaped(x,20,400).advance,x.advance);}
    }
    const std::string unit=utf8(0x710)+utf8(0x301);
    // Same script is still a requirement: Latin + a strong Greek mark must
    // not become a newly accepted cross-script matching unit.
    fr.clear_webfonts();fr.set_fallbacks({});fr.register_webfont("base",{[&]{return base;}});fr.register_webfont("whole",{[&]{return whole;}});
    auto different=fr.shape_text("A"+utf8(0x1d242)+"X",20,400,"base,whole",false,true,false);require(!different.empty());equal(different[0].advance,20);require(different[0].face->glyph_advance('Q',20)==20);
    // Full physical-member range, slant/weight selection and source ordering
    // retain the same semantics now the script boundary no longer hides it.
    for(int mode=0;mode<7;++mode){
        fr.clear_webfonts();fr.set_fallbacks({});int first=0,later=0;
        fr.register_webfont("base",{[&]{return base;}});fr.register_webfont("first",{[&]{return base;}});
        std::vector<std::pair<uint32_t,uint32_t>> ranges={{0,0x10ffff}};
        if(mode==2)ranges={{0x710,0x710}};
        if(mode==3)ranges={{0x301,0x301}};
        if(mode==4)ranges={{0x710,0x710},{0x301,0x301}};
        fr.register_webfont("first",{[&]{++first;return whole;}},mode==0?700:400,mode==0?700:400,mode==1,ranges);
        if(mode==5)fr.register_webfont("first",{[&]{++first;return base;}});
        if(mode==6)fr.register_webfont("first",{[&]{++first;return std::vector<uint8_t>{};}});
        fr.register_webfont("later",{[&]{++later;return whole;}});
        auto g=fr.shape_text(unit+"X",20,400,"base,first,later",false,true,false);require(!g.empty());equal(g[0].advance,40);require(first==(mode<4?0:mode>=5?2:1));require(later==(mode<4?1:0));
        fr.shape_text(unit,20,400,"base,first,later",false,true,false);require(first==(mode<4?0:mode>=5?2:1));
    }
    fr.clear_webfonts();fr.set_fallbacks({});fr.register_webfont("base",{[&]{return base;}});fr.register_webfont("whole",{[&]{return whole;}});
    // New script labels cannot consume excluded continuation prefixes or
    // over-bound units, and cannot override nominal cmap lookup.
    for(uint32_t excluded:{0x34fu,0x200cu,0x200du,0xfe0fu,0xe0100u,0x1f3fbu}){
        auto g=fr.shape_text(unit+utf8(excluded)+"X",20,400,"base,whole",false,true,false);require(!g.empty());equal(g[0].advance,20);
    }
    std::string boundary=utf8(0x710);for(int i=0;i<31;++i)boundary+=utf8(0x301);
    auto at=fr.shape_text(boundary+"X",20,400,"base,whole",false,true,false);require(!at.empty());equal(at[0].advance,40);
    auto over=fr.shape_text(boundary+utf8(0x301)+"X",20,400,"base,whole",false,true,false);require(!over.empty());equal(over[0].advance,20);
    auto held=at[0];for(int i=0;i<12;++i){auto name="evict871-"+std::to_string(i);fr.register_webfont(name,{[&]{return whole;}});require(fr.face_for(0x710,400,fr.family_id_for(name))!=nullptr);}
    require(bool(held.face_owner));equal(fr.get_glyph_shaped(held,20,400).advance,40);
    fr.clear_webfonts();fr.register_webfont("base",{[&]{return base;}});fr.set_fallbacks({"/not/a/font871","tests/font/871-base.ttf","tests/font/871-whole.ttf"});
    auto installed=fr.shape_text(unit+"X",20,400,"base",true,true,false);require(!installed.empty());equal(installed[0].advance,40);require(installed[0].shear);fr.set_fallbacks({});equal(fr.get_glyph_shaped(installed[0],20,400).advance,40);
    std::vector<std::string> capped(24,"tests/font/871-base.ttf");capped.push_back("tests/font/871-whole.ttf");fr.set_fallbacks(capped);auto miss=fr.shape_text(unit+"X",20,400,"base",false,true,false);require(!miss.empty());equal(miss[0].advance,20);
    fr.set_fallbacks({});fr.register_webfont("whole",{[&]{return whole;}});require(fr.face_for(0x710,400,fr.family_id_for("base"))!=fr.face_for(0x301,400,fr.family_id_for("whole")));
    auto supplementary=fr.shape_text(utf8(0x710)+utf8(0x1f600)+"X",20,400,"whole",false,true,false);require(supplementary.size()==3);require(supplementary[1].cluster==2&&supplementary[2].cluster==6);
    std::string definitions;const char* hex="0123456789ABCDEF";for(int i=0;i<2;++i){const auto& font=i?whole:base;std::string data="data:font/ttf,";for(auto b:font){data+='%';data+=hex[b>>4];data+=hex[b&15];}definitions+="@font-face{font-family:"+std::string(i?"whole":"base")+";src:url('"+data+"')}";}
    auto doc=HtmlParser::parse("<style>"+definitions+"</style><div id=x style='font:20px base,whole'>"+unit+"XX</div>");auto resolver=DocumentStyles::build_resolver(*doc,nullptr,400,100);auto root=LayoutTree::build(doc,resolver,400,100);auto el=doc->get_element_by_id("x");require(bool(root)&&bool(el));
    // Bidi splits the source text into visual fragments; the old LTR helper
    // looks for one unchanged fragment and cannot measure this paragraph.
    auto find_box=[&](auto&& self,const std::shared_ptr<LayoutBox>& box)->std::shared_ptr<LayoutBox>{
        if(!box)return {};if(box->node==el)return box;
        for(const auto& child:box->children)if(auto found=self(self,child))return found;
        return {};
    };
    auto paragraph=find_box(find_box,root);require(bool(paragraph));
    require(paragraph->line_boxes.size()==1);float width=0;bool saw_rtl=false;
    for(const auto& fragment:paragraph->line_boxes[0].fragments){width+=fragment.rect.width;saw_rtl|=fragment.is_rtl_visual;}
    require(saw_rtl);equal(width,80);
    std::cout<<"Syriac: "<<checks<<" checks, "<<oracle.get_property("extensions").array_elements().size()<<" Unicode17 Syriac scalars + "<<cases.array_elements().size()<<" expected runs passed\n";
}
