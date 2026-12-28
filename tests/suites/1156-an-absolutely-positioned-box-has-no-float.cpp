// Phase 1156, finding 1156: a box with `position: absolute` or `position:
// fixed` kept the `float` it declared. CSS 2.1 §9.7: "if 'position' has the
// value 'absolute' or 'fixed', the box is absolutely positioned, the computed
// value of 'float' is 'none'". On `main` three places held the float: the
// cascade left it on the style (`resolve_style`, `resolve_pseudo_element`,
// `src/css/StyleResolver.cpp`), the read path answered it from the
// declarations (`computed_longhand`, `src/js/DomStyleBindings.cpp`), and the
// inline formatting context placed every floated child first and made a float
// band of it (`src/layout/LayoutBox.cpp`, "2b. Floats that share this
// formatting context"), so the text beside an absolutely positioned box moved
// over as it does beside a float. `establishes_bfc`
// (`src/layout/FloatTableLayout.cpp`) gave an out-of-flow box a block
// formatting context only when it was floated too, so an absolutely
// positioned box did not hold the floats inside it.
//
// Now the cascade gives an out-of-flow box `float: none`, the read path
// answers `none` for the element and for its `::before`, the layout makes no
// float band of it, and an out-of-flow box holds the floats inside it whatever
// its computed float -- with a height of its own it keeps that height (CSS 2.1
// §10.6.4).
//
// The oracle is Chromium 158.0.0, the install `make diff-selectors` uses
// (`build/reference`), measured on 16 December 2026 at 800x600. Every number
// and every rectangle below is the browser's. `main` (`97d3ec4`) answers
// `left` for the computed `float` of an absolutely positioned element and of
// its `::before`, puts the word beside it at 40 where the browser has 0, and
// gives an absolutely positioned box that holds a 40x30 float a height of 0
// (20 with a word in it) where the browser has 30.
TEST(an_absolutely_positioned_box_has_no_float) {
    using namespace litebird;

    auto replace_all = [](std::string& text, const std::string& from, const std::string& to) {
        for (std::size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size()))
            text.replace(at, from.size(), to);
    };

    // --- 1. What the read path answers: `float`, `cssFloat`, the inline
    // style's own `float` (which stays what was written), and `display`.
    {
        TestPage page(TestPage::WithUrl{});
        JsInterpreter& js = page.load(R"html(<!doctype html><html><head><style>
              .a  { position: absolute; left: 300px; top: 40px; width: 40px; height: 30px }
              .f2 { float: left }
              .af { position: absolute; float: left; left: 300px; top: 40px; width: 40px; height: 30px }
              #p1::before { content: "x"; position: absolute; float: left; left: 300px; top: 40px; width: 40px; height: 30px }
              #p2::before { content: ""; position: absolute; float: left; left: 300px; top: 40px; width: 40px; height: 30px }
              #p3::before { content: "x"; float: left; position: absolute; left: 300px; top: 40px; width: 40px; height: 30px }
              #p4::before { content: "x"; position: fixed; float: right; left: 300px; top: 40px; width: 40px; height: 30px }
              #p5::before { content: "x"; position: relative; float: left; width: 40px; height: 30px }
              #p6::before { content: "x"; float: left; width: 40px; height: 30px }
              #p7::before { content: "x"; position: absolute; left: 300px; top: 40px; width: 40px; height: 30px }
              #p8 { float: right }
              #p8::before { content: "x"; position: absolute; float: inherit; left: 300px; top: 40px; width: 40px; height: 30px }
              #p9::before { content: "x"; position: absolute; float: left; display: inline-block; left: 300px; top: 40px; width: 40px; height: 30px }
              #p10::before { content: "x"; position: absolute; left: 300px; top: 40px; width: 40px; height: 30px }
              #p10::before { float: left }
            </style></head><body>
              <span id="e1" style="position:absolute;float:left"></span>
              <span id="e2" style="float:left;position:absolute"></span>
              <span id="e3" style="position:fixed;float:right"></span>
              <span id="e4" style="position:relative;float:left"></span>
              <span id="e5" style="position:sticky;float:left"></span>
              <span id="e6" style="float:left"></span>
              <span id="e7" style="position:absolute"></span>
              <div style="float:right"><span id="e8" style="position:absolute;float:inherit"></span></div>
              <span id="e9" style="position:absolute;float:initial"></span>
              <span id="e10" style="position:static;float:left"></span>
              <span id="e11" class="af"></span>
              <span id="e12" class="a" style="float:left"></span>
              <span id="e13" class="a f2"></span>
              <span id="e14" class="f2 a"></span>
              <span id="e15" style="position:absolute;float:left;display:inline-block"></span>
              <div id="p1"><b>word</b></div>
              <div id="p2"><b>word</b></div>
              <div id="p3"><b>word</b></div>
              <div id="p4"><b>word</b></div>
              <div id="p5"><b>word</b></div>
              <div id="p6"><b>word</b></div>
              <div id="p7"><b>word</b></div>
              <div id="p8"><b>word</b></div>
              <div id="p9"><b>word</b></div>
              <div id="p10"><b>word</b></div>
            </body></html>)html");

        auto read = [&](const char* id) {
            std::string script = "(function(){var e=document.getElementById('";
            script += id;
            script += "'),c=getComputedStyle(e);return [c.float,c.cssFloat,e.style.float||'-',c.display].join(' ');})()";
            return js.eval(script).to_string();
        };
        struct Read {
            const char* id;
            const char* expected;
        };
        const Read reads[] = {
            {"e1", "none none left block"},      // position: absolute; float: left
            {"e2", "none none left block"},      // float: left; position: absolute
            {"e3", "none none right block"},     // position: fixed; float: right
            {"e4", "left left left block"},      // position: relative keeps its float
            {"e5", "left left left block"},      // so does position: sticky
            {"e6", "left left left block"},      // and a float with no position
            {"e7", "none none - block"},         // position: absolute alone
            {"e8", "none none inherit block"},   // float: inherit from a floated parent
            {"e9", "none none initial block"},   // float: initial
            {"e10", "left left left block"},     // position: static keeps its float
            {"e11", "none none - block"},        // both in one rule
            {"e12", "none none left block"},     // the position in a rule, the float inline
            {"e13", "none none - block"},        // both in rules, the position first
            {"e14", "none none - block"},        // both in rules, the float first
            {"e15", "none none left block"},     // display: inline-block is blockified
        };
        for (const auto& r : reads) assert(read(r.id) == r.expected);

        auto read_before = [&](const char* id) {
            std::string script = "(function(){var p=getComputedStyle(document.getElementById('";
            script += id;
            script += "'),'::before');return [p.float,p.display,p.position].join(' ');})()";
            return js.eval(script).to_string();
        };
        const Read befores[] = {
            {"p1", "none block absolute"},    // content: "x"; position: absolute; float: left
            {"p2", "none block absolute"},    // content: ""; the same
            {"p3", "none block absolute"},    // float: left; position: absolute
            {"p4", "none block fixed"},       // position: fixed; float: right
            {"p5", "left block relative"},    // position: relative keeps its float
            {"p6", "left block static"},      // a float with no position
            {"p7", "none block absolute"},    // position: absolute alone
            {"p8", "none block absolute"},    // float: inherit from a floated host
            {"p9", "none block absolute"},    // display: inline-block is blockified
            {"p10", "none block absolute"},   // the position in one rule, the float in another
        };
        for (const auto& r : befores) assert(read_before(r.id) == r.expected);
    }

    // --- 2. What the layout does with the box: where the box stands, and
    // where the word after it begins. One host a case, 400x80 at the origin
    // of its own coordinates; the box is 40x30.
    {
        TestPage page(TestPage::WithUrl{});
        JsInterpreter& js = page.js;
        struct Case {
            std::string inner;
            std::string css;
            std::string expected;
        };
        const std::string at = "left:300px;top:40px;width:40px;height:30px";
        const std::string box = "position:absolute;float:left;" + at;
        const std::string far = "left:200px;top:40px;width:40px;height:30px";
        const std::string text = "aa bb cc dd ee ff gg hh ii jj kk ll mm nn oo pp qq rr ss tt uu vv ww xx yy zz";
        const Case cases[] = {
            // The box is not a float: the word begins at the host's left edge.
            {"<span style='position:fixed;float:left;" + at + "'></span><b id='b'>word</b>", "", "0 0"},
            {"<span id='o' style='" + box + "'></span><b id='b'>word</b>", "", "300 40 40 30 ; 0 0"},
            {"<span id='o' style='float:left;position:absolute;" + at + "'></span><b id='b'>word</b>", "", "300 40 40 30 ; 0 0"},
            {"<span id='o' style='" + box + ";margin-left:7px'></span><b id='b'>word</b>", "", "307 40 40 30 ; 0 0"},
            {"<span id='o' style='" + box + ";clear:both'></span><b id='b'>word</b>", "", "300 40 40 30 ; 0 0"},
            {"<span id='o' style='" + box + "'></span><span style='" + box +
                 ";left:360px'></span><b id='b'>word</b>", "", "300 40 40 30 ; 0 0"},
            // A float before it is a float still: the word begins beside that one.
            {"<i style='float:left;width:20px;height:20px'></i><span id='o' style='" + box + "'></span><b id='b'>word</b>", "", "300 40 40 30 ; 20 0"},
            // In every kind of host.
            {"<div style='display:inline-block;width:300px'><span id='o' style='position:absolute;float:left;" + far +
                 "'></span><b id='b'>word</b></div>", "", "200 40 40 30 ; 0 0"},
            {"<div style='display:table-cell;width:300px'><span id='o' style='position:absolute;float:left;" + far +
                 "'></span><b id='b'>word</b></div>", "", "200 40 40 30 ; 0 0"},
            {"<ul style='margin:0;padding:0;list-style:none'><li><span id='o' style='position:absolute;float:left;" + far +
                 "'></span><b id='b'>word</b></li></ul>", "", "200 40 40 30 ; 0 0"},
            {"<span><span id='o' style='position:absolute;float:left;" + far +
                 "'></span><b id='b'>word</b></span>", "", "200 40 40 30 ; 0 0"},
            // With no offsets the box stands where the flow would have put it.
            {"<span id='o' style='position:absolute;float:left;width:40px;height:30px'></span><b id='b'>word</b>", "", "0 0 40 30 ; 0 0"},
            // Long text wraps as if the box were not there: what comes after
            // it is on the second line, to the right of 300.
            {"<span id='o' style='position:absolute;float:left;" + far + "'></span><b id='b'>" + text +
                 "</b><i id='a'>after</i>", "", "200 40 40 30 ; 0 0 ; true 20"},
            // The controls: an absolutely positioned box with no float, and a
            // float with no position, which the word still begins beside.
            {"<span id='o' style='position:absolute;" + at + "'></span><b id='b'>word</b>", "", "300 40 40 30 ; 0 0"},
            {"<span id='o' style='float:left;width:40px;height:30px'></span><b id='b'>word</b>", "", "0 0 40 30 ; 40 0"},
            // A generated box does what the element does.
            {"<b id='b'>word</b>", "#w{N}::before{content:'x';position:absolute;float:left;" + at + "}", "0 0"},
            {"<b id='b'>word</b>", "#w{N}::before{content:'';position:absolute;float:left;" + at + "}", "0 0"},
            {"<b id='b'>word</b>", "#w{N}::after{content:'x';position:absolute;float:left;" + at + "}", "0 0"},
        };
        std::string body;
        std::string css;
        for (std::size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
            const std::string n = std::to_string(i + 1);
            std::string inner = cases[i].inner;
            replace_all(inner, "id='o'", "id='o" + n + "'");
            replace_all(inner, "id='b'", "id='b" + n + "'");
            replace_all(inner, "id='a'", "id='a" + n + "'");
            body += "<div class='w' id='w" + n + "'>" + inner + "</div>";
            std::string rule = cases[i].css;
            replace_all(rule, "{N}", n);
            css += rule;
        }
        js.load_page("<!doctype html><html><head><style>html,body{margin:0;padding:0}"
                     ".w{width:400px;height:80px;position:relative;overflow:hidden;font:16px/20px monospace}" +
                     css + "</style></head><body>" + body +
                     // One line of the same face, off the page: the content
                     // area the browser's monospace gives, which is the host's
                     // and not a number to write down (Phase 1253).
                     "<div style='font:16px/20px monospace'><span id='probe'>x</span></div>"
                     "</body></html>");
        js.notify_document_loaded();

        for (std::size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
            const std::string n = std::to_string(i + 1);
            const std::string got = js.eval(
                "(function(){var w=document.getElementById('w" + n + "').getBoundingClientRect(),"
                "o=document.getElementById('o" + n + "'),b=document.getElementById('b" + n + "').getBoundingClientRect(),"
                "a=document.getElementById('a" + n + "'),s='';"
                "if(o){var r=o.getBoundingClientRect();s+=[r.left-w.left,r.top-w.top,r.width,r.height].join(' ')+' ; ';}"
                // The inline box's content area stands half its leading down
                // the 20px line (CSS 2.1 §10.8.1, Phase 1253), so its top is
                // the face's own: an 18px content area (CI's monospace) is 1,
                // this host's 19px one is 0. Subtract the offset the face
                // gives, so the case still says where the *word* begins.
                "var off=Math.floor((20-document.getElementById('probe')"
                ".getBoundingClientRect().height)/2);"
                "s+=[b.left-w.left,b.top-w.top-off].join(' ');"
                "if(a){var q=a.getBoundingClientRect();s+=' ; '+(q.left-w.left>300)+' '+[q.top-w.top-off].join(' ');}"
                "return s;})()").to_string();
            assert(got == cases[i].expected);
        }
    }

    // --- 3. An out-of-flow box holds the floats inside it (CSS 2.1 §9.4.1):
    // the box's width and height, around a 40x30 float.
    {
        TestPage page(TestPage::WithUrl{});
        JsInterpreter& js = page.js;
        struct Case {
            const char* inner;
            const char* expected;
        };
        const Case cases[] = {
            {"<div id='o' style='position:absolute;left:10px;top:10px;width:200px'><div class='f'></div></div>", "200 30"},
            {"<div id='o' style='position:absolute;float:left;left:10px;top:10px;width:200px'><div class='f'></div></div>", "200 30"},
            {"<div id='o' style='position:fixed;left:10px;top:10px;width:200px'><div class='f'></div></div>", "200 30"},
            {"<div id='o' style='position:fixed;float:right;left:10px;top:10px;width:200px'><div class='f'></div></div>", "200 30"},
            {"<div id='o' style='position:absolute;left:10px;top:10px;width:200px'><div class='f'></div>word</div>", "200 30"},
            {"<div id='o' style='position:absolute;left:10px;top:10px;width:200px'><div class='f' style='float:right'></div></div>", "200 30"},
            // A height of its own is the box's height; the float overflows.
            {"<div id='o' style='position:absolute;left:10px;top:10px;width:200px;height:10px'><div class='f'></div></div>", "200 10"},
            {"<div id='o' style='position:absolute;float:left;overflow:hidden;left:10px;top:10px;width:200px'><div class='f'></div></div>", "200 30"},
            // The controls: a box that is not out of flow does not hold it
            // unless it establishes a block formatting context.
            {"<div id='o' style='position:relative;left:10px;top:10px;width:200px'><div class='f'></div></div>", "200 0"},
            {"<div id='o' style='width:200px'><div class='f'></div></div>", "200 0"},
            {"<div id='o' style='display:inline-block;width:200px'><div class='f'></div></div>", "200 30"},
        };
        std::string body;
        for (std::size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
            const std::string n = std::to_string(i + 1);
            std::string inner = cases[i].inner;
            replace_all(inner, "id='o'", "id='o" + n + "'");
            body += "<div class='w' id='w" + n + "'>" + inner + "</div>";
        }
        js.load_page("<!doctype html><html><head><style>html,body{margin:0;padding:0}"
                     ".w{width:400px;height:80px;position:relative;overflow:hidden;font:16px/20px monospace}"
                     ".f{float:left;width:40px;height:30px}"
                     "</style></head><body>" + body + "</body></html>");
        js.notify_document_loaded();

        for (std::size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
            const std::string n = std::to_string(i + 1);
            const std::string got = js.eval(
                "(function(){var o=document.getElementById('o" + n + "').getBoundingClientRect();"
                "return [o.width,o.height].join(' ');})()").to_string();
            assert(got == cases[i].expected);
        }
    }

    // --- 4. The picture: the box where its offsets put it, the word at the
    // left edge of its host and nowhere to the right of 40.
    {
        constexpr int kW = 800;
        constexpr int kH = 600;
        const Color page(1, 2, 3, 255);

        auto render = [&](const std::string& css, const std::string& body) {
            auto doc = HtmlParser::parse("<!doctype html><style>html,body{margin:0;background:rgb(1,2,3)}" + css +
                                         "</style>" + body);
            StyleResolver resolver = DocumentStyles::build_resolver(
                *doc, nullptr, static_cast<float>(kW), static_cast<float>(kH));
            auto root = LayoutTree::build(doc, resolver, static_cast<float>(kW), static_cast<float>(kH));
            assert(root);
            // Named, not iterated from a temporary (the sanitizer job's stack-use-after-scope).
            const DisplayList list = DisplayList::build(root);
            BitmapRenderer bmp(kW, kH);
            bmp.clear(page);
            bmp.render(list);
            return bmp;
        };
        auto is_red = [&](const Color& c) { return c.r > 200 && c.g < 80 && c.b < 80; };
        auto is_dark = [&](const Color& c) { return std::max({c.r, c.g, c.b}) < 90 && !(c == page); };
        // The red of the page is the rectangle (x, y, w, h) and nothing else.
        auto only_red = [&](const BitmapRenderer& bmp, int x, int y, int w, int h) {
            int count = 0;
            for (int j = 0; j < kH; ++j)
                for (int i = 0; i < kW; ++i)
                    if (is_red(bmp.get_pixel(i, j))) {
                        ++count;
                        if (i < x || i >= x + w || j < y || j >= y + h) return false;
                    }
            return count == w * h;
        };
        // Some pixel of the rectangle (x, y, w, h) is text, and none is.
        auto text_in = [&](const BitmapRenderer& bmp, int x, int y, int w, int h) {
            for (int j = y; j < y + h; ++j)
                for (int i = x; i < x + w; ++i)
                    if (is_dark(bmp.get_pixel(i, j))) return true;
            return false;
        };

        const std::string host = ".w{position:relative;width:400px;height:80px;font:16px/20px monospace}";
        const std::string box = "position:absolute;float:left;left:300px;top:40px;width:40px;height:30px;background:rgb(255,0,0)";
        const std::string word = "<div class=w><b>word</b></div>";

        // An element, and the three generated boxes.
        const BitmapRenderer element = render(host + ".w span{" + box + "}", "<div class=w><span></span><b>word</b></div>");
        const BitmapRenderer before_x = render(host + ".w::before{content:'x';color:transparent;" + box + "}", word);
        const BitmapRenderer before_empty = render(host + ".w::before{content:'';" + box + "}", word);
        const BitmapRenderer after_x = render(host + ".w::after{content:'x';color:transparent;" + box + "}", word);
        for (const BitmapRenderer* bmp : {&element, &before_x, &before_empty, &after_x}) {
            assert(only_red(*bmp, 300, 40, 40, 30));
            assert(text_in(*bmp, 0, 0, 40, 20));
            assert(!text_in(*bmp, 40, 0, 40, 20));
        }

        // The controls: a float with no position is at the left edge and the
        // word begins beside it; an absolutely positioned box with no float
        // is where its offsets put it.
        const BitmapRenderer floated = render(
            host + ".w span{float:left;width:40px;height:30px;background:rgb(255,0,0)}",
            "<div class=w><span></span><b>word</b></div>");
        assert(only_red(floated, 0, 0, 40, 30));
        assert(!text_in(floated, 0, 0, 40, 20));
        assert(text_in(floated, 40, 0, 40, 20));

        const BitmapRenderer positioned = render(
            host + ".w span{position:absolute;left:300px;top:40px;width:40px;height:30px;background:rgb(255,0,0)}",
            "<div class=w><span></span><b>word</b></div>");
        assert(only_red(positioned, 300, 40, 40, 30));
        assert(text_in(positioned, 0, 0, 40, 20));
        assert(!text_in(positioned, 40, 0, 40, 20));
    }
}
