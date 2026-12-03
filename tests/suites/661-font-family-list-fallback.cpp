// Phase 661, finding 661: exhaust CSS's named families before installed fallback.
TEST(font_family_lists_keep_each_named_character_fallback_and_full_cache_identity) {
    std::size_t checks=0;
    auto require=[&](bool yes){++checks;if(!yes)std::cerr<<"family-list check "<<checks<<" failed\n";assert(yes);};
    auto equal=[&](float actual,float expected){require(std::fabs(actual-expected)<0.01f);};
    auto read=[](const char* path){
        std::ifstream f(path,std::ios::binary|std::ios::ate);assert(f);auto n=f.tellg();assert(n>0);
        std::vector<uint8_t> bytes(static_cast<std::size_t>(n));f.seekg(0);
        f.read(reinterpret_cast<char*>(bytes.data()),n);assert(f);return bytes;
    };
    const auto first=read("tests/font/661-first.ttf"),second=read("tests/font/661-second.ttf"),third=read("tests/font/661-third.ttf");
    TrueTypeFont a,b,c;
    require(a.load_memory(first)&&b.load_memory(second)&&c.load_memory(third));
    require(a.has_glyph('X')&&!a.has_glyph('Y'));
    require(!b.has_glyph('X')&&b.has_glyph('Y'));
    equal(a.glyph_advance('X',20),20);equal(b.glyph_advance('Y',20),40);equal(c.glyph_advance('Z',20),60);
    require(a.has_glyph(0x1f600)&&!b.has_glyph(0x1f600));
    FontRenderer& fr=FontRenderer::instance();
    struct Restore{
        FontRenderer& target;FontRenderer saved;
        explicit Restore(FontRenderer& f):target(f),saved(std::move(f)){f=saved;}
        ~Restore(){target=std::move(saved);}
    }restore(fr);
    fr.clear_webfonts();
    auto add=[&](std::string family,const std::vector<uint8_t>& bytes,int& loads,int weight=400){
        return fr.register_webfont(std::move(family),{[&bytes,&loads]{++loads;return bytes;}},weight,weight);
    };
    int loads_a=0,loads_b=0,loads_c=0;
    const int id_a=add("First661",first,loads_a),id_b=add("Second661",second,loads_b);
    add("Third661",third,loads_c);
    // Stable introspection is not the private text-matching list identity.
    require(fr.family_id_for("First661, Second661")==id_a);
    require(fr.family_id_for("Second661, First661")==id_b);
    require(fr.family_id_for("Absent661, First661, Second661")==id_a);
    equal(fr.glyph_advance_px('X',20,400,"First661, Second661"),20);
    require(loads_a==1&&loads_b==0&&loads_c==0);
    equal(fr.glyph_advance_px('Y',20,400,"First661, Second661"),40);
    require(loads_b==1&&loads_c==0);
    equal(fr.measure_text("XYX",20,400,"First661, Second661"),80);
    equal(fr.measure_text("XYZ",20,400,"First661, Second661, Third661"),120);
    require(loads_c==1);
    equal(fr.measure_text("XYX",20,400,"First661, Third661"),100);
    equal(fr.measure_text("XYX",20,400,"Third661, First661"),180);
    equal(fr.measure_text("XYX",20,400,"Second661, First661"),80);
    equal(fr.measure_text("XYX",20,400,"First661, First661, Second661"),80);
    equal(fr.measure_text("XYX",20,400,"Absent661, First661, Second661"),80);
    equal(fr.measure_text("\xF0\x9F\x98\x80Y\xF0\x9F\x98\x80",20,400,"Second661, First661"),80);
    equal(fr.measure_text("\xD7\x90\xD7\x91\xD7\x90",20,400,"First661, Second661"),80);
    int bold_loads=0;add("First661",third,bold_loads,700);
    equal(fr.measure_text("XYX",20,400,"First661, Second661"),80);require(bold_loads==0);
    equal(fr.measure_text("XYX",20,700,"First661, Second661"),180);require(bold_loads==1);
    int bad_loads=0;const std::vector<uint8_t> invalid{0,1,2};
    add("Broken661",invalid,bad_loads);
    equal(fr.glyph_advance_px('Y',20,400,"Broken661, Second661"),40);require(bad_loads==1);
    int comma_loads=0;const int comma_id=add("First, Part661",first,comma_loads);
    require(fr.family_id_for("'First, Part661', Second661")==comma_id);
    equal(fr.measure_text("XYX",20,400,"'First, Part661', Second661"),80);
    require(comma_loads==1);
    auto shaped=fr.shape_text("XYZ",20,400,"First661, Second661, Third661",false);
    require(shaped.size()==3);
    equal(shaped[0].advance,20);equal(shaped[1].advance,40);equal(shaped[2].advance,60);
    require(shaped[0].face!=shaped[1].face&&shaped[1].face!=shaped[2].face);
    require(shaped[0].cluster==0&&shaped[1].cluster==1&&shaped[2].cluster==2);
    for(const auto& glyph:shaped)require(!fr.get_glyph_shaped(glyph,20,400).coverage.empty());
    fr.draw_text(0,0,"XYX",20,400,[](int,int,uint8_t){},"First661, Second661");
    require(loads_b>=1);
    equal(fr.kerning_px('X','Y',20,400,"First661, Second661"),0);
    uint32_t seed=661;
    const std::vector<std::vector<int>> orders{{0,1,2},{0,2,1},{1,0,2},{1,2,0},{2,0,1},{2,1,0}};
    const char* names[]={"First661","Second661","Third661"};
    for(int trial=0;trial<240;++trial){
        const auto& order=orders[trial%orders.size()];std::string list,text;float expected=0;
        for(int id:order){if(!list.empty())list+=',';list+=names[id];}
        for(int j=0;j<12;++j){
            seed=seed*1664525u+1013904223u;const uint32_t cp=(seed>>16)%4;
            text+=cp==3?"\xF0\x9F\x98\x80":std::string(1,char('X'+cp));
            for(int id:order){
                const bool covers=(id==0&&(cp==0||cp==3))||(id==1&&cp==1)||(id==2&&cp<3);
                if(covers){expected+=20.0f*(id+1);break;}
            }
        }
        equal(fr.measure_text(text,20,400,list),expected);
    }
    // Installed named families and generics take part in the same list.
    const int installed_a=fr.register_font_file("tests/font/661-first.ttf");
    const int installed_b=fr.register_font_file("tests/font/661-second.ttf");
    require(installed_a!=FontRenderer::kNoFamily&&installed_b!=FontRenderer::kNoFamily);
    require(fr.family_id_for("ListFirst661, ListSecond661")==installed_a);
    equal(fr.measure_text("XYX",20,400,"ListFirst661, ListSecond661"),80);
    require(!fr.face_path("ListFirst661, ListSecond661").empty());
    require(!fr.family_face_facts("First661, Second661").empty());
    for(const char* generic:{"serif","sans-serif","monospace","system-ui"}){
        const std::string list=std::string("First661, ")+generic;
        equal(fr.measure_text("Y",20,400,list),fr.measure_text("Y",20,400,generic));
        equal(fr.measure_text("X",20,400,list),20);
        if(fr.generic_family_id(generic)!=FontRenderer::kNoFamily){
            require(fr.family_id_for(std::string(generic)+", First661")==fr.family_id_for(generic));
        }
    }
    // Deterministic folded-pointer collision: two live fonts exactly 1MiB
    // apart used to share the shaped key's 16-bit pointer field.
    constexpr std::size_t stride=1u<<20;
    static_assert(sizeof(TrueTypeFont)<stride);
    std::vector<std::max_align_t> arena((stride+sizeof(TrueTypeFont)+sizeof(std::max_align_t)-1)/sizeof(std::max_align_t));
    auto* p=std::construct_at(reinterpret_cast<TrueTypeFont*>(arena.data()));
    auto* q=std::construct_at(reinterpret_cast<TrueTypeFont*>(reinterpret_cast<uint8_t*>(arena.data())+stride));
    require(p->load_memory(first)&&q->load_memory(third));
    FontRenderer::ShapedGlyph gp,gq;gp.face=p;gq.face=q;gp.glyph=p->glyph_index('X');gq.glyph=q->glyph_index('X');
    require(gp.glyph==gq.glyph);
    equal(fr.get_glyph_shaped(gp,20,400).advance,20);
    equal(fr.get_glyph_shaped(gq,20,400).advance,60);
    equal(fr.get_glyph_shaped(gp,20,400).advance,20);
    std::destroy_at(q);std::destroy_at(p);
    // More than 8192 actual family ids: previously the legacy key masked
    // those bits, even with both faces already loaded in the cache.
    int many_loads=0;
    const int low=add("CacheLow661",first,many_loads);
    int high=low;
    for(int i=1;i<=8192;++i)high=add("CacheHigh661_"+std::to_string(i),i==8192?third:first,many_loads);
    require(high-low==8192);
    require(fr.face_for('X',400,low)!=nullptr&&fr.face_for('X',400,high)!=nullptr);
    equal(fr.get_glyph('X',20,400,low).advance,20);
    equal(fr.get_glyph('X',20,400,high).advance,60);
    equal(fr.get_glyph('X',20,400,low).advance,20);
    require(many_loads==2);
    // Actual CSS/layout and supplementary bytes use the full list too.
    auto url=[](const std::vector<uint8_t>& bytes){
        std::string value="data:font/ttf,";const char* hex="0123456789ABCDEF";
        for(auto ch:bytes){value+='%';value+=hex[ch>>4];value+=hex[ch&15];}return value;
    };
    auto doc=HtmlParser::parse("<style>@font-face{font-family:A661;src:url('"+url(first)+"')}"
        "@font-face{font-family:B661;src:url('"+url(second)+"')}"
        "</style><div id=x style='font:20px A661,B661'>XYX</div>");
    auto resolver=DocumentStyles::build_resolver(*doc,nullptr,400,100);
    auto root=LayoutTree::build(doc,resolver,400,100);auto el=doc->get_element_by_id("x");
    require(bool(root)&&bool(el));equal(laid_out_width(root,el->first_child()),80);
    // Clearing a page's webfonts cannot leave a private list pointing at
    // vanished faces instead of the still-present installed named families.
    fr.clear_webfonts();
    equal(fr.measure_text("XYX",20,400,"First661, ListFirst661, ListSecond661"),80);
    require(fr.family_id_for("First661, ListFirst661, ListSecond661")==installed_a);
    std::cout<<"font-family list: "<<checks<<" checks passed (fontTools cmap/metrics, ordered fallback, full cache identities, layout)\n";
}
