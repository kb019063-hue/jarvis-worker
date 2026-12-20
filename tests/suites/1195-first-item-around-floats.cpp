// Phase 1195: an empty line may have to move below a float to fit its first
// item. Values are independently measured in tests/dom/1195-float-first-item.
TEST(first_inline_item_moves_below_floats) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    auto& js = page.load("<!doctype html><style>body{margin:0}.h{width:50px;font:16px/20px monospace}.f{float:left;width:47px;height:12px}.x{display:inline-block;width:38px;height:10px;vertical-align:top}</style><div id=r></div>");
    js.eval(R"JS(
        // An inline box's content area stands half its leading down the 20px
        // line (CSS 2.1 §10.8.1, Phase 1253), so its top is the face's own: a
        // 19px area at the line's top here, an 18px one (CI's monospace) 1
        // down. The probe subtracts it, so every expectation still says where
        // the *line* put the box; an inline-block is not moved and takes no
        // offset.
        function probeOffset(el){var st=getComputedStyle(el);
            if(st.display!=='inline') return 0;
            return Math.floor((20-el.getBoundingClientRect().height)/2);}
        function probe(f,c,extra){var h=document.createElement('div');h.className='h';h.style.cssText=extra||'';h.innerHTML=f+c;document.getElementById('r').appendChild(h);var a=h.getBoundingClientRect(),b=h.querySelector('.target').getBoundingClientRect();return [Math.round(b.left-a.left),Math.round(b.top-a.top-probeOffset(h.querySelector('.target'))),Math.round(a.height)].join(',');}
        var fl='<i class="f"></i>', word='<span class="target">host</span>';
    )JS");
    auto check = [&](const char* expr, const char* expected) {
        const auto got = js.eval(expr).to_string();
        if (got != expected) std::fprintf(stderr, "%s: expected %s, got %s\n", expr, expected, got.c_str());
        assert(got == expected);
    };
    check("probe(fl,word)", "0,12,32");
    check("probe(fl,'<span class=target>ho st</span>')", "0,12,32");
    check("probe(fl,'<span class=\"target x\"></span>')", "0,12,32");
    check("probe('<i class=\"f\" style=\"float:right\"></i>',word)", "0,12,32");
    check("probe('<i class=\"f\" style=\"width:5px\"></i>',word)", "5,0,20");
    check("probe(fl,'<span class=target>abcdefghij</span>')", "0,12,32");
    check("probe('','<span class=target>abcdefghij</span>')", "0,0,20");
    check("probe(fl,word,'white-space:nowrap')", "47,0,20");
    check("probe(fl,word,'white-space:pre')", "47,0,20");
    check("probe(fl,word,'white-space:pre-wrap')", "0,12,32");
    check("probe(fl,word,'text-indent:-40px')", "7,0,20");
    check("probe(fl,word,'text-indent:10px')", "10,12,32");
    check("probe('<i class=\"f\" style=\"width:20px\"></i>','<span class=target>h</span><span>ost</span>')", "0,12,32");
    check("probe('<i class=\"f\" style=\"width:20px\"></i>','<span class=target>ho<b>st</b></span>')", "0,12,32");
    check("probe('<i class=\"f\" style=\"width:20px;height:12px\"></i><i class=\"f\" style=\"float:right;width:20px;height:35px\"></i>',word)", "0,35,55");
}
