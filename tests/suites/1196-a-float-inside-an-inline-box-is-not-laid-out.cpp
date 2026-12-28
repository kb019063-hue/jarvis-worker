// Phase 1196, finding 1196: a float that is a child of an inline box was
// placed by neither the block path (`layout_block`, which places the floats
// among its own children) nor the inline formatting context
// (`layout_inline_formatting_context`, step 2b, which places the floats among
// its own children), so it had no box: `<div style="display:inline-block">
// <span>one<i style="float:left;width:20px;height:10px"></i>two</span></div>`
// gave a float of 0px by 0px, and a generated box that floats in a `span`
// host was dropped the same way. CSS 2.1 §9.5: a float is placed in the block
// formatting context its box is in, whatever inline box holds it.
//
// Now the inline formatting context collects such a float as an item
// (`collect_items`), places it at the top of the line it comes on and shifts
// it down a line at a time while it does not fit beside what is on that line
// or beside the floats already there (CSS 2.1 §9.5.1), and breaks the lines
// again around the band it makes. A box that comes after the float in the
// source and does not fit beside it starts under it. `max_content_width`
// counts the float like an atomic inline and `min_content_width` takes it as
// a floor beside the words.
//
// The oracle is Chromium 158.0.8127.0, the install `make diff-selectors`
// uses (`build/reference`), measured on 18 December 2026 at 800x600. Every
// number below is the browser's; the engine is held to it within 0.06px, the
// width of the rounding between the two text measurements. A number that
// holds a word is written with the word (`20+one`, `aaaa+sp+bbbb`,
// `210-(one+two)/2`): the pixels are the browser's and the word is as wide
// as this host's face draws it, since a host's `monospace` is not every
// host's. The hosts ask for `DejaVu Sans Mono` first, the face the browser's
// `monospace` was here, and for `monospace` where a host has no such face;
// the 42 are run where the face is within 8.9px to 10px a character, which
// takes in every 0.6em monospace face, and a host with another one is told
// that they were not run. `main` (`e310ba64`) gives the float 0 by 0 in
// every case here: the first case is a host of 57.8 by 20 with the words at
// 0,0 and 28.9,0, where the browser has 77.81 by 20 and the words at 20,0
// and 48.91,0.
//
// What is not here is in the finding: a shrink-to-fit box whose words stand
// in separate inline elements with a space between them is too wide (the
// min-content width adds the words of neighbouring elements, with or without
// a float between them), and four narrow boxes where Chromium's float stands
// elsewhere than this one (a float taller than the line at the start of a
// line, a right float in a 40px box, and two boxes where the float follows
// text and a later line follows the float).
TEST(a_float_inside_an_inline_box_is_not_laid_out) {
    using namespace litebird;

    auto replace_all = [](std::string& text, const std::string& from, const std::string& to) {
        for (std::size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size()))
            text.replace(at, from.size(), to);
    };

    // The face the browser's `monospace` was here, asked for by name so that
    // a host with more faces measures the same text; `monospace` where the
    // host has no such face. A host that has the file at the path the
    // engine's own list of faces names, but did not walk to it (the walk
    // stops at 64 files), has it by name: `register_font_file` adds a family
    // to the registry, and changes nothing where it is there already.
    FontRenderer::instance().register_font_file("/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf");
    const std::string family = "\"DejaVu Sans Mono\", monospace";

    // --- 1. Where the float, the words and the host stand. One host a case,
    // `font: 16px/20px "DejaVu Sans Mono", monospace`; the float is 20x10
    // unless its style says otherwise. `host W H` is the host's border box,
    // `a`..`d` are the words (`left top`) and `f`, `g` the floats (`left top
    // width height`), all from the host's top left.
    {
        TestPage page(TestPage::WithUrl{});
        JsInterpreter& js = page.js;
        struct Case {
            const char* wrap;     // the block the host stands in
            const char* host;     // the host's own style, after `class='w'`
            const char* inner;    // the host's content
            const char* expected;
        };
        const Case cases[] = {
            // The row's case: an `inline-block` host in a wide block. The
            // float is at the top left of the host and the words beside it.
            {"", "display:inline-block;width:auto",
             "<span><b id='a'>one</b><i id='f'></i><b id='b'>two</b></span>",
             "host 20+one+two 20; a 20 0; b 20+one 0; f 0 0 20 10"},
            // A block host, 400px.
            {"", "",
             "<span><b id='a'>one</b><i id='f'></i><b id='b'>two</b></span>",
             "host 400 20; a 20 0; b 20+one 0; f 0 0 20 10"},
            // A word, a space and a word before the float: the float still
            // goes to the left edge of the line and the words are shifted.
            {"", "",
             "<span><b id='a'>a</b> <b id='b'>one</b><i id='f'></i><b id='c'>two</b></span>",
             "host 400 20; a 20 0; b 20+a+sp 0; c 20+a+sp+one 0; f 0 0 20 10"},
            // `float: right` is at the right edge of the line.
            {"", "",
             "<span><b id='a'>one</b><i id='f' style='float:right'></i><b id='b'>two</b></span>",
             "host 400 20; a 0 0; b one 0; f 380 0 20 10"},
            // Its margin is outside the band: 7px of margin, the words at 27.
            {"", "",
             "<span><b id='a'>one</b><i id='f' style='margin-left:7px'></i><b id='b'>two</b></span>",
             "host 400 20; a 27 0; b 27+one 0; f 7 0 20 10"},
            // After a `<br>` the float is on the second line.
            {"", "",
             "<span><b id='a'>one</b><br><i id='f'></i><b id='b'>two</b></span>",
             "host 400 40; a 0 0; b 20 20; f 0 20 20 10"},
            // A block-level floated box in the inline box is the same float.
            {"", "",
             "<span><b id='a'>one</b><div class='fl' id='f'></div><b id='b'>two</b></span>",
             "host 400 20; a 20 0; b 20+one 0; f 0 0 20 10"},
            // 100px: the float does not fit beside `aaaa bbbb cccc` (106px),
            // so it goes to the second line, where the word before it is
            // shifted and the word after it follows.
            {"", "width:100px",
             "<span><b id='a'>aaaa</b> <b id='b'>bbbb</b> <b id='c'>cccc</b><i id='f'></i><b id='d'>dddd</b></span>",
             "host 100 40; a 0 0; b aaaa+sp 0; c 20 20; d 20+cccc 20; f 0 20 20 10"},
            // Two floats: the second beside the first.
            {"", "",
             "<span><b id='a'>one</b><i id='f'></i><b id='b'>two</b><i id='g'></i><b id='c'>three</b></span>",
             "host 400 20; a 40 0; b 40+one 0; c 40+one+two 0; f 0 0 20 10; g 20 0 20 10"},
            // After a 10px block the float is 10px down.
            {"", "",
             "<div style='height:10px'></div><span><b id='a'>one</b><i id='f'></i><b id='b'>two</b></span>",
             "host 400 30; a 20 10; b 20+one 10; f 0 10 20 10"},
            // `text-align` moves the line, not the float.
            {"", "text-align:right",
             "<span><b id='a'>one</b><i id='f'></i><b id='b'>two</b></span>",
             "host 400 20; a 400-one-two 0; b 400-two 0; f 0 0 20 10"},
            {"", "text-align:center",
             "<span><b id='a'>one</b><i id='f'></i><b id='b'>two</b></span>",
             "host 400 20; a 210-(one+two)/2 0; b 210-(one+two)/2+one 0; f 0 0 20 10"},
            // A float of an automatic width is as wide as its text, and the
            // host is 9.64px wider than the words.
            {"", "display:inline-block;width:auto",
             "<span><b id='a'>one</b><i id='f' style='width:auto;height:auto'>F</i><b id='b'>two</b></span>",
             "host one+F+two 20; a F 0; b F+one 0; f 0 0 F 20"},
            // A float taller than the line: an `inline-block` host grows to
            // it, a block host does not.
            {"", "display:inline-block;width:auto",
             "<span><b id='a'>one</b><i id='f' style='height:60px'></i><b id='b'>two</b></span>",
             "host 20+one+two 60; a 20 0; b 20+one 0; f 0 0 20 60"},
            {"", "",
             "<span><b id='a'>one</b><i id='f' style='height:60px'></i><b id='b'>two</b></span>",
             "host 400 20; a 20 0; b 20+one 0; f 0 0 20 60"},
            // The words on both sides of the float are one word: they stay on
            // the float's line and overflow a line too narrow for them.
            {"", "width:60px",
             "<span><b id='a'>one</b><i id='f'></i><b id='b'>two</b></span>",
             "host 60 20; a 20 0; b 20+one 0; f 0 0 20 10"},
            {"", "width:50px",
             "<span><b id='a'>one</b><i id='f'></i><b id='b'>two</b></span>",
             "host 50 20; a 20 0; b 20+one 0; f 0 0 20 10"},
            {"", "width:70px",
             "<span><b id='a'>aaaa</b><i id='f'></i><b id='b'>bbbb</b></span>",
             "host 70 20; a 20 0; b 20+aaaa 0; f 0 0 20 10"},
            // A space after the float is a break: the word wraps.
            {"", "width:60px",
             "<span><b id='a'>one</b><i id='f'></i> <b id='b'>two</b></span>",
             "host 60 40; a 20 0; b 0 20; f 0 0 20 10"},
            {"", "width:60px",
             "<span><b id='a'>one</b> <i id='f'></i><b id='b'>two</b></span>",
             "host 60 40; a 20 0; b 0 20; f 0 0 20 10"},
            {"", "width:100px",
             "<span><b id='a'>aaaa</b> <b id='b'>bbbb</b><i id='f'></i> <b id='c'>cccc</b></span>",
             "host 100 40; a 0 0; b aaaa+sp 0; c 20 20; f 0 20 20 10"},
            // A float that does not fit after the words goes under them.
            {"", "width:40px",
             "<span><b id='a'>one</b> <b id='b'>two</b><i id='f'></i></span>",
             "host 40 40; a 0 0; b 0 20; f 0 40 20 10"},
            {"", "width:60px",
             "<span><b id='a'>one</b> <b id='b'>two</b><i id='f'></i> <b id='c'>three</b></span>",
             "host 60 60; a 0 0; b 20 20; c 0 40; f 0 20 20 10"},
            {"", "width:60px",
             "<span><b id='a'>one</b> <b id='b'>two</b><i id='f' style='height:60px'></i><b id='c'>three</b></span>",
             "host 60 40; a 0 0; b 20 20; c 20+two 20; f 0 20 20 60"},
            {"", "width:100px",
             "<span><b id='a'>one</b> <b id='b'>two</b><i id='f'></i></span>",
             "host 100 20; a 20 0; b 20+one+sp 0; f 0 0 20 10"},
            // A right float after two words of a 100px line: 86.7px of words,
            // then 80px, the right edge of the second line.
            {"", "width:100px",
             "<span><b id='a'>aaaa</b> <b id='b'>bbbb</b><i id='f' style='float:right'></i> <b id='c'>cccc</b></span>",
             "host 100 40; a 0 0; b aaaa+sp 0; c 0 20; f 80 20 20 10"},
            // A `<br>` between two floats: the second is on the next line.
            {"", "",
             "<span><b id='a'>one</b><i id='f'></i><b id='b'>two</b><br><i id='g'></i><b id='c'>three</b></span>",
             "host 400 40; a 20 0; b 20+one 0; c 20 20; f 0 0 20 10; g 0 20 20 10"},
            {"", "",
             "<span><b id='a'>one</b><i id='f'></i><br><b id='b'>two</b></span>",
             "host 400 40; a 20 0; b 0 20; f 0 0 20 10"},
            // A margin all round the float.
            {"", "",
             "<span><b id='a'>one</b><i id='f' style='margin:5px'></i><b id='b'>two</b></span>",
             "host 400 20; a 30 0; b 30+one 0; f 5 5 20 10"},
            // A 60px float: `aaaa` is shifted past it and `bbbb` overflows.
            {"", "width:100px",
             "<span><b id='a'>aaaa</b><i id='f' style='width:60px'></i><b id='b'>bbbb</b></span>",
             "host 100 20; a 60 0; b 60+aaaa 0; f 0 0 60 10"},
            {"", "width:100px",
             "<span><b id='a'>aaaa</b> <b id='b'>bbbb</b><i id='f' style='width:60px'></i> <b id='c'>cccc</b></span>",
             "host 100 40; a 0 0; b aaaa+sp 0; c 60 20; f 0 20 60 10"},
            // The shrink-to-fit widths, in a container too narrow for the
            // words: the min-content width is the widest run with no break in
            // it, and the float is a floor beside it.
            {"width:10px", "display:inline-block;width:auto",
             "<span><b id='a'>one</b><i id='f'></i><b id='b'>two</b></span>",
             "host one+two 20; a 20 0; b 20+one 0; f 0 0 20 10"},
            {"width:10px", "display:inline-block;width:auto",
             "<span><b id='a'>one</b><i id='f'></i><b id='b'>two</b><i id='g'></i><b id='c'>three</b></span>",
             "host one+two+three 20; a 40 0; b 40+one 0; c 40+one+two 0; f 0 0 20 10; g 20 0 20 10"},
            {"width:10px", "display:inline-block;width:auto",
             "<span><b id='a'>one</b><i id='f' style='width:60px'></i><b id='b'>two</b></span>",
             "host 60 30; a 0 0; b one 0; f 0 20 60 10"},
            {"width:10px", "display:inline-block;width:auto",
             "<span><b id='a'>one</b><i id='f' style='float:right'></i><b id='b'>two</b></span>",
             "host one+two 20; a 0 0; b one 0; f one+two-20 0 20 10"},
            {"width:40px", "display:inline-block;width:auto",
             "<span><b id='a'>one</b><i id='f'></i><b id='b'>two</b></span>",
             "host one+two 20; a 20 0; b 20+one 0; f 0 0 20 10"},
            {"width:40px", "display:inline-block;width:auto",
             "<span><b id='a'>one</b><i id='f'></i><i id='g'></i><b id='b'>two</b></span>",
             "host one+two 30; a 20 0; b 20+one 0; f 0 0 20 10; g 0 20 20 10"},
            // Nothing but the float: the host is the float's size.
            {"", "display:inline-block;width:auto",
             "<span><i id='f'></i></span>",
             "host 20 10; f 0 0 20 10"},
            // A word that comes after the float and does not fit beside it
            // starts under it: 28.91px of line, 20px of float.
            {"width:10px", "display:inline-block;width:auto",
             "<span><i id='f'></i><b id='a'>one</b></span>",
             "host one 30; a 0 10; f 0 0 20 10"},
            {"", "width:28.91px",
             "<span><i id='f'></i><b id='a'>one</b></span>",
             "host 28.91 30; a 0 10; f 0 0 20 10"},
            {"", "width:60px",
             "<span><i id='f'></i><b id='a'>one</b> <b id='b'>two</b></span>",
             "host 60 40; a 20 0; b 0 20; f 0 0 20 10"},
            // Two floats in a 60px line: the second does not fit after the
            // words that overflow beside the first, and goes under it.
            {"", "width:60px",
             "<span><b id='a'>one</b><i id='f'></i><b id='b'>two</b><i id='g'></i><b id='c'>three</b></span>",
             "host 60 20; a 20 0; b 20+one 0; c 20+one+two 0; f 0 0 20 10; g 0 20 20 10"},
        };

        std::string body;
        for (std::size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
            const std::string n = std::to_string(i + 1);
            std::string inner = cases[i].inner;
            for (const char* id : {"a", "b", "c", "d", "f", "g"})
                replace_all(inner, std::string("id='") + id + "'", std::string("id='") + id + n + "'");
            body += "<div style='" + std::string(cases[i].wrap) + "'><div class='w' id='w" + n + "' style='" +
                    std::string(cases[i].host) + "'>" + inner + "</div></div>";
        }
        js.load_page("<!doctype html><html><head><style>html,body{margin:0;padding:0}"
                     ".w{width:400px;position:relative;font:16px/20px " + family + "}"
                     "i,div.fl{float:left;width:20px;height:10px}"
                     "</style></head><body>" + body + "</body></html>");
        js.notify_document_loaded();

        // The browser's numbers, with the words in them as wide as this
        // host's face draws them: `20+one`, `aaaa+sp+bbbb`,
        // `210-(one+two)/2`. A host's `monospace` is not every host's -- the
        // engine takes the first family with `mono` in its name among the
        // `.ttf` files it walks to, and a runner has more of them than a
        // sandbox -- so this table in pixels held in the sandbox and failed
        // on the runner.
        FontRenderer& fonts = FontRenderer::instance();
        const std::map<std::string, double> widths = {
            {"one", fonts.measure_text("one", 16.0f, 400, family, false, true)},
            {"two", fonts.measure_text("two", 16.0f, 400, family, false, true)},
            {"three", fonts.measure_text("three", 16.0f, 400, family, false, true)},
            {"aaaa", fonts.measure_text("aaaa", 16.0f, 400, family, false, true)},
            {"bbbb", fonts.measure_text("bbbb", 16.0f, 400, family, false, true)},
            {"cccc", fonts.measure_text("cccc", 16.0f, 400, family, false, true)},
            {"dddd", fonts.measure_text("dddd", 16.0f, 400, family, false, true)},
            {"a", fonts.measure_text("a", 16.0f, 400, family, false, true)},
            {"F", fonts.measure_text("F", 16.0f, 400, family, false, true)},
            {"sp", fonts.measure_text(" ", 16.0f, 400, family, false, true)},
        };

        // The browser's face is 9.63px a character at 16px, and the table
        // holds for a face of 8.9px to 10px, which takes in every 0.6em
        // monospace face. A host with another one runs the painted pages
        // below and says that the 42 hosts were not run.
        const double advance = widths.at("a");
        if (advance <= 8.9 || advance > 10.0) {
            std::printf("1196: this host's face is %.2fpx a character at 16px, not the 9.63px the browser's was: "
                        "the 42 hosts are not run\n", advance);
        } else {
            // One number: pixels and words, with `+`, `-`, `/` and brackets.
            struct Sum {
                const std::map<std::string, double>& widths;
                const std::string& token;
                std::size_t at = 0;

                double factor() {
                    if (token[at] == '(') {
                        ++at;
                        const double inside = value();
                        assert(token[at] == ')');
                        ++at;
                        return inside;
                    }
                    const std::size_t start = at;
                    while (at < token.size() && ((token[at] >= '0' && token[at] <= '9') || (token[at] >= 'a' && token[at] <= 'z') ||
                                                 (token[at] >= 'A' && token[at] <= 'Z') || token[at] == '.'))
                        ++at;
                    const std::string word = token.substr(start, at - start);
                    if (word[0] >= '0' && word[0] <= '9') return std::stod(word);
                    const auto it = widths.find(word);
                    assert(it != widths.end());
                    return it->second;
                }
                double term() {
                    double sum = factor();
                    while (at < token.size() && token[at] == '/') {
                        ++at;
                        sum /= factor();
                    }
                    return sum;
                }
                double value() {
                    double sum = term();
                    while (at < token.size() && (token[at] == '+' || token[at] == '-')) {
                        const bool plus = token[at] == '+';
                        ++at;
                        sum = plus ? sum + term() : sum - term();
                    }
                    return sum;
                }
            };

            // `key number number; key number ...` to numbers by key.
            auto parse = [&widths](const std::string& text) {
                std::vector<std::pair<std::string, std::vector<double>>> out;
                std::size_t at = 0;
                while (at < text.size()) {
                    std::size_t end = text.find(';', at);
                    if (end == std::string::npos) end = text.size();
                    std::istringstream in(text.substr(at, end - at));
                    std::string key;
                    in >> key;
                    std::vector<double> numbers;
                    std::string token;
                    while (in >> token) {
                        Sum sum{widths, token};
                        const double number = sum.value();
                        assert(sum.at == token.size());
                        numbers.push_back(number);
                    }
                    out.emplace_back(key, numbers);
                    at = end + 1;
                }
                return out;
            };

            for (std::size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
                const std::string n = std::to_string(i + 1);
                const std::string got_text = js.eval(
                    "(function(){var w=document.getElementById('w" + n + "').getBoundingClientRect(),"
                    "s=['host '+w.width+' '+w.height],"
                    // An inline box's content area stands half its leading
                    // down the 20px line (CSS 2.1 §10.8.1, Phase 1253), so its
                    // top is the face's: an 18px area (CI's monospace) is 1
                    // down, this host's 19px one at the line's top. Take the
                    // offset off, so the case still says where the line put
                    // the box; an inline-block is not moved by the rule.
                    "add=function(k,e,n){if(!e)return;var r=e.getBoundingClientRect(),"
                    "off=getComputedStyle(e).display==='inline'?Math.floor((20-r.height)/2):0,"
                    "v=[r.left-w.left,r.top-w.top-off];"
                    "if(n)v.push(r.width,r.height);s.push(k+' '+v.join(' '));};"
                    "add('a',document.getElementById('a" + n + "'));"
                    "add('b',document.getElementById('b" + n + "'));"
                    "add('c',document.getElementById('c" + n + "'));"
                    "add('d',document.getElementById('d" + n + "'));"
                    "add('f',document.getElementById('f" + n + "'),1);"
                    "add('g',document.getElementById('g" + n + "'),1);"
                    "return s.join('; ');})()").to_string();
                const auto got = parse(got_text);
                const auto want = parse(cases[i].expected);
                assert(got.size() == want.size());
                for (const auto& entry : want) {
                    bool found = false;
                    for (const auto& have : got) {
                        if (have.first != entry.first) continue;
                        found = true;
                        assert(have.second.size() == entry.second.size());
                        for (std::size_t k = 0; k < entry.second.size(); ++k) {
                            if (std::abs(have.second[k] - entry.second[k]) < 0.06) continue;
                            // What a failure has to say: which case, which number.
                            std::fprintf(stderr, "1196: case %zu (%s | %s | %s): %s[%zu] is %.6f, the browser's %.6f\n",
                                         i + 1, cases[i].wrap, cases[i].host, cases[i].inner, entry.first.c_str(), k,
                                         have.second[k], entry.second[k]);
                            std::fflush(stderr);
                            assert(false);
                        }
                    }
                    assert(found);
                }
            }
        }
    }

    // --- 2. The picture: a float in an inline box is painted where it is
    // laid out, and no text is painted under it. An element's float, and the
    // three generated boxes a `span` host can float.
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

        const std::string host = ".w{position:relative;width:400px;height:80px;font:16px/20px " + family + "}";
        const std::string left = "display:block;float:left;width:20px;height:10px;background:rgb(255,0,0)";
        const std::string right = "display:block;float:right;width:20px;height:10px;background:rgb(255,0,0)";
        const std::string word = "<div class=w><span>one two</span></div>";

        // Left: the float at the top left of the line, the first word beside it.
        const BitmapRenderer element = render(host + ".w i{float:left;width:20px;height:10px;background:rgb(255,0,0)}",
                                              "<div class=w><span><i></i>one two</span></div>");
        const BitmapRenderer before_x = render(host + ".w span::before{content:'x';color:transparent;" + left + "}", word);
        const BitmapRenderer before_empty = render(host + ".w span::before{content:'';" + left + "}", word);
        for (const BitmapRenderer* bmp : {&element, &before_x, &before_empty}) {
            assert(only_red(*bmp, 0, 0, 20, 10));
            assert(!text_in(*bmp, 0, 0, 20, 20));
            assert(text_in(*bmp, 20, 0, 40, 20));
        }
        // Right: the float at the right edge of the line, the words at the left.
        const BitmapRenderer after_y = render(host + ".w span::after{content:'y';color:transparent;" + right + "}", word);
        assert(only_red(after_y, 380, 0, 20, 10));
        assert(!text_in(after_y, 380, 0, 20, 20));
        assert(text_in(after_y, 0, 0, 40, 20));

        // The control: a span with no float in it paints no red and the
        // first word at the left edge.
        const BitmapRenderer plain = render(host, word);
        for (int j = 0; j < kH; ++j)
            for (int i = 0; i < kW; ++i) assert(!is_red(plain.get_pixel(i, j)));
        assert(text_in(plain, 0, 0, 40, 20));
    }
}
