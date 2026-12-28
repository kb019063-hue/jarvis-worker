// Phase 652, finding 652: WOFF 1 restores the independently decoded SFNT,
// rejects malformed/bomb containers, and reaches CSS font selection/layout.
TEST(woff1_webfonts_decode_safely_and_reach_layout) {
    auto read = [](const char* name) {
        std::ifstream f(name, std::ios::binary | std::ios::ate);
        assert(f);
        const auto size = f.tellg();
        assert(size > 0);
        std::vector<uint8_t> b(static_cast<std::size_t>(size));
        f.seekg(0); f.read(reinterpret_cast<char*>(b.data()), size); assert(f);
        return b;
    };
    auto get32 = [](const std::vector<uint8_t>& b, std::size_t p) {
        return (uint32_t(b[p]) << 24) | (uint32_t(b[p+1]) << 16) | (uint32_t(b[p+2]) << 8) | b[p+3];
    };
    auto set32 = [](std::vector<uint8_t>& b, std::size_t p, uint32_t v) {
        b[p]=uint8_t(v>>24); b[p+1]=uint8_t(v>>16); b[p+2]=uint8_t(v>>8); b[p+3]=uint8_t(v);
    };
    const auto packed = read("tests/font/652-ahem.woff");
    const auto raw = read("tests/font/652-ahem-raw.woff");
    const auto oracle = read("tests/font/652-ahem-decoded.ttf");
    std::size_t checks = 0;
    auto require = [&](bool yes) { ++checks; if (!yes) std::cerr << "WOFF check " << checks << " failed\n"; assert(yes); };
    auto reject = [&](const std::vector<uint8_t>& bytes) {
        std::vector<uint8_t> out{1,2,3};
        require(!decode_woff1(bytes, out) && out.empty());
    };
    for (const auto* input : {&packed, &raw}) {
        std::vector<uint8_t> out;
        require(decode_woff1(*input, out));
        require(out == oracle); // independent fontTools/zlib byte-for-byte oracle
        TrueTypeFont a, b;
        require(a.load_memory(*input) && b.load_memory(oracle));
        for (uint32_t cp : {32u, 65u, 88u, 120u, 0xa0u}) {
            require(a.glyph_index(cp) == b.glyph_index(cp));
            require(a.glyph_advance(cp, 20) == b.glyph_advance(cp, 20));
            const auto ga = a.rasterize_glyph(cp, 20), gb = b.rasterize_glyph(cp, 20);
            require(ga.width == gb.width && ga.height == gb.height && ga.coverage == gb.coverage);
        }
    }
    // Every incomplete header and every truncation of a real container fails.
    for (std::size_t n = 0; n < packed.size(); ++n) reject(std::vector<uint8_t>(packed.begin(), packed.begin()+n));
    for (auto field : {0u, 8u, 16u, 24u, 28u, 36u, 40u}) {
        auto b=packed; set32(b,field,0xffffffffu); reject(b);
    }
    for (auto field : {12u, 14u}) {auto b=packed;b[field]=255;b[field+1]=255;reject(b);}
    {auto b=packed;b[12]=b[13]=0;reject(b);}
    {auto b=packed;set32(b,16,get32(b,16)+4);reject(b);}
    {auto b=packed;b.push_back(0);set32(b,8,uint32_t(b.size()));reject(b);}
    {auto b=packed;set32(b,24,0);reject(b);}
    {auto b=packed;set32(b,36,0);reject(b);}
    {auto b=raw;set32(b,28,1);reject(b);}
    {auto b=raw;set32(b,32,1);reject(b);}
    {auto b=raw;set32(b,40,1);reject(b);}
    const std::size_t count = (std::size_t(packed[12])<<8)|packed[13];
    std::size_t compressed_entry=0, padding=0;
    for (std::size_t i=0;i<count;++i) {
        const auto p=44+i*20;
        const auto length=get32(packed,p+8);
        if (length < get32(packed,p+12)) compressed_entry=p;
        if (length%4) padding=get32(packed,p+4)+length;
    }
    assert(compressed_entry && padding);
    {auto b=packed;b[padding]=1;reject(b);}
    for (auto field : {4u,8u,12u}) {auto b=packed;set32(b,compressed_entry+field,0xffffffffu);reject(b);}
    {auto b=packed;set32(b,44+20+4,get32(b,44+4));reject(b);} // overlapping tables
    {auto b=packed;set32(b,44+20,get32(b,44));reject(b);} // duplicate tags
    {auto b=packed;set32(b,44+4,get32(b,44+4)+1);reject(b);} // unaligned table
    {auto b=packed;b[44+16]^=1;reject(b);} // incorrect uncompressed checksum
    {auto b=raw;b[get32(b,44+4)]^=1;reject(b);} // raw-table corruption
    {auto b=packed;b[get32(b,compressed_entry+4)]^=1;reject(b);} // zlib header
    {auto b=packed;auto p=compressed_entry;b[get32(b,p+4)+get32(b,p+8)-1]^=1;reject(b);} // Adler32
    {auto b=packed;auto p=compressed_entry;set32(b,p+12,get32(b,p+12)-4);set32(b,16,get32(b,16)-4);reject(b);} // inflate cap/length
    {auto b=packed;auto p=compressed_entry;set32(b,p+12,get32(b,p+12)+4);set32(b,16,get32(b,16)+4);reject(b);} // short output
    // A zlib stream followed by a padding byte is not one longer stream.
    for (std::size_t i=0;i<count;++i) {
        auto p=44+i*20; auto n=get32(packed,p+8);
        if (n%4 && n<get32(packed,p+12)) {
            auto b=packed;set32(b,p+8,n+1);reject(b);break;
        }
    }
    // Deterministic payload/directory mutations exercise successful validation
    // and late decompression failures under the canonical sanitizer as well.
    uint32_t rng=652;
    for (std::size_t i=0;i<1200;++i) {
        rng=rng*1664525u+1013904223u;
        auto b=(i%2)?packed:raw;
        b[rng%b.size()]^=uint8_t(1u<<((rng>>16)%8));
        std::vector<uint8_t> out{7};
        const bool ok=decode_woff1(b,out);
        require(ok ? (!out.empty()&&out.size()<=32u*1024u*1024u) : out.empty());
    }
    // Tight input/output budgets are enforced even when the file is valid.
    {std::vector<uint8_t> out{1};require(!decode_woff1(packed,out,100)&&out.empty());}
    {std::vector<uint8_t> out;require(!decode_woff1(packed,out,oracle.size()-1)&&out.empty());}
    {std::vector<uint8_t> out;require(decode_woff1(packed,out,oracle.size())&&out==oracle);}
    // Directory order need not be trusted; output is always sorted by tag.
    {auto b=packed;for(std::size_t i=0;i<20;++i)std::swap(b[44+i],b[64+i]);std::vector<uint8_t> out;require(decode_woff1(b,out)&&out==oracle);}
    // Metadata is informational: corrupt zlib/XML and enormous metadata
    // original length must not affect font use, or allocate those lengths.
    for (uint32_t length : {0u, 0xffffffffu}) {
        auto b=packed;b[get32(b,24)]^=255;set32(b,32,length);
        std::vector<uint8_t> out;require(decode_woff1(b,out)&&out==oracle);
    }
    {auto b=packed;set32(b,20,0xffffffffu);std::vector<uint8_t> out;require(decode_woff1(b,out)&&out==oracle);} // version is informational
    // WOFF container decoding is separate from outline support.
    {auto b=packed;set32(b,4,0x4f54544f);std::vector<uint8_t> out;require(decode_woff1(b,out));TrueTypeFont face;require(!face.load_memory(b));}
    {TrueTypeFont face;require(face.load_memory(packed));auto b=packed;b[0]=0;require(!face.load_memory(b)&&!face.is_loaded());require(face.load_memory(raw));}

    // CSS uses real WOFF bytes, not a .ttf merely mislabeled as WOFF. The
    // independently known Ahem X advance is exactly 1em (4 X at20px=80px).
    FontRenderer& fr=FontRenderer::instance();
    // clear_webfonts deliberately keeps family ids stable (empty family names
    // remain). Restore the whole singleton, not merely its active webfonts,
    // so this standalone suite cannot alter later registry baseline tests.
    struct RestoreFonts {
        FontRenderer& target;
        FontRenderer saved;
        explicit RestoreFonts(FontRenderer& f) : target(f), saved(std::move(f)) { f=saved; }
        ~RestoreFonts() { target=std::move(saved); }
    } restore(fr);
    fr.clear_webfonts();
    auto url=[](const std::vector<uint8_t>& b){
        std::string s="data:font/woff,";
        const char* hex="0123456789ABCDEF";
        for(auto c:b){s+='%';s+=hex[c>>4];s+=hex[c&15];}
        return s;
    };
    const auto good=url(packed), invalid=std::string("data:font/woff,broken");
    auto doc=HtmlParser::parse("<style>"
        "@font-face{font-family:Woff652;src:url('"+good+"') format('woff')}"
        "@font-face{font-family:Sniff652;src:url('"+good+"')}"
        "@font-face{font-family:Fallback652;src:url('"+invalid+"') format('woff'),url('"+good+"') format('woff')}"
        "@font-face{font-family:Skip652;src:url('"+good+"') format('embedded-opentype')}"
        "</style><div id=x style='font:20px Woff652'>XXXX</div>");
    auto resolver=DocumentStyles::build_resolver(*doc,nullptr,300,100);
    for(const char* family:{"Woff652","Sniff652","Fallback652"}) {
        require(fr.family_id_for(family)!=FontRenderer::kDefaultFamily);
        require(std::fabs(fr.measure_text("XXXX",20,400,family)-80)<0.01f);
    }
    // A format() hint the engine cannot read is skipped without fetching.
    // (format('woff2') became readable in Phase 801 and is asserted there.)
    require(fr.family_id_for("Skip652")==FontRenderer::kDefaultFamily);
    auto root=LayoutTree::build(doc,resolver,300,100);
    auto el=doc->get_element_by_id("x");require(bool(root)&&bool(el));
    require(std::fabs(laid_out_width(root,el->first_child())-80)<0.01f);
    fr.clear_webfonts();
    std::cout << "WOFF 1: " << checks << " checks passed (fontTools SFNT, raster, CSS/layout, malformed containers)\n";
}
