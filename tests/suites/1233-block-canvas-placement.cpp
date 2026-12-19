// Phase 1006's replaced-element block classification also covers canvas.
TEST(block_canvases_stack_and_keep_their_painted_coordinates) {
    TestPage page(TestPage::WithUrl{});
    auto& js = page.load(R"HTML(<!doctype html><style>
        html,body{margin:0}canvas{display:block} #inline canvas{display:inline}
        </style><canvas id=a width=120 height=40></canvas><canvas id=b width=120 height=40></canvas>
        <div id=inline><canvas id=c width=70 height=30></canvas><canvas id=d width=70 height=30></canvas></div>)HTML");
    js.eval(R"JS(
        var a=document.getElementById('a'),b=document.getElementById('b');
        var c=document.getElementById('c'),d=document.getElementById('d');
        var x=a.getContext('2d');x.fillStyle='#ff0000';x.fillRect(0,0,120,40);
        x=b.getContext('2d');x.fillStyle='#0000ff';x.fillRect(0,0,120,40);
    )JS");
    assert(js.eval("var r=a.getBoundingClientRect();[r.left,r.top,r.width,r.height].join(',')").to_string()=="0,0,120,40");
    assert(js.eval("var r=b.getBoundingClientRect();[r.left,r.top,r.width,r.height].join(',')").to_string()=="0,40,120,40");
    assert(js.eval("var p=c.getBoundingClientRect(),q=d.getBoundingClientRect();q.left===p.right && q.top===p.top && p.width===70 && p.height===30").is_truthy());
    auto& document=page.document();
    auto resolver=DocumentStyles::build_resolver(document,nullptr,800.0f,600.0f);
    auto root=LayoutTree::build(document.shared_from_this(),resolver,800.0f,600.0f);
    assert(root);
    BitmapRenderer bmp(800,600);bmp.clear(Color::white());bmp.render(DisplayList::build(root));
    assert(bmp.get_pixel(1,1)==Color::red());
    assert(bmp.get_pixel(119,39)==Color::red());
    assert(bmp.get_pixel(1,40)==Color::blue());
    assert(bmp.get_pixel(119,79)==Color::blue());
    assert(bmp.get_pixel(120,0)==Color::white());
    assert(bmp.get_pixel(1,80)==Color::white());
}
