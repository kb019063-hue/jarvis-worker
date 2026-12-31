// Phase 1531, finding 1531: an author can suppress native checkbox/radio chrome
// without removing the positioned control from hit testing.
TEST(checkbox_appearance_and_opacity_control_both_painters) {
    using namespace litebird;

    constexpr int kW = 400;
    constexpr int kH = 160;
    const Color white(255, 255, 255, 255);
    auto count = [](const auto& pixel, int x, int y, int w, int h) {
        int total = 0;
        for (int yy = y; yy < y + h; ++yy) {
            for (int xx = x; xx < x + w; ++xx) {
                if (pixel(xx, yy) != Color::white()) ++total;
            }
        }
        return total;
    };
    auto capture = [&](BrowserShell& shell) {
        const auto png = shell.render_png_frame();
        auto image = ImageDecoder::decode_png(png.data(), png.size());
        assert(image && image->width == kW && image->height == kH);
        return image;
    };
    auto ordinary = [&](BrowserShell& shell) {
        BitmapRenderer bitmap(kW, kH);
        bitmap.clear(white);
        bitmap.render(DisplayList::build(shell.layout_root()));
        return bitmap;
    };

    BrowserShell shell(kW, kH);
    assert(shell.navigate_to(std::string("data:text/html,") + R"html(
        <!doctype html><style>
        html,body{margin:0;background:rgb(255,255,255)}
        input{position:absolute;margin:0;padding:0;border:0;width:40px;height:40px}
        [id=default-check]{left:10px;top:10px}
        [id=default-radio]{left:70px;top:10px}
        [id=none-check]{left:130px;top:10px;appearance:none}
        [id=none-radio]{left:190px;top:10px;-webkit-appearance:none}
        [id=transparent-check]{left:250px;top:10px;opacity:0}
        [id=transparent-radio]{left:310px;top:10px;opacity:0}
        [id=half-check]{left:10px;top:70px;opacity:0.5}
        [id=half-radio]{left:70px;top:70px;opacity:0.5}
        [id=ancestor]{position:absolute;left:130px;top:70px;width:40px;height:40px;opacity:0}
        [id=ancestor-check]{left:0;top:0}
        [id=legacy-check]{left:190px;top:70px;appearance:button}
        [id=legacy-radio]{left:250px;top:70px;appearance:checkbox}
        </style>
        <input id=default-check type=checkbox>
        <input id=default-radio type=radio name=default>
        <input id=none-check type=checkbox checked>
        <input id=none-radio type=radio name=none checked>
        <input id=transparent-check type=checkbox checked>
        <input id=transparent-radio type=radio name=transparent checked>
        <input id=half-check type=checkbox checked>
        <input id=half-radio type=radio name=half checked>
        <div id=ancestor><input id=ancestor-check type=checkbox checked></div>
        <input id=legacy-check type=checkbox>
        <input id=legacy-radio type=radio name=legacy>
    )html"));
    auto get = [&](const char* id) { return shell.document()->get_element_by_id(id); };
    auto read = [&](const std::string& expression) { return shell.js_engine()->eval(expression).to_string(); };

    // The default native checkbox and radio still paint in the shell, including
    // their checked indicators after real pointer activation.
    auto frame = capture(shell);
    auto pixel = [&](int x, int y) { return frame->get_pixel_color(x, y); };
    assert(count(pixel, 10, 10, 40, 40) > 0);
    assert(count(pixel, 70, 10, 40, 40) > 0);
    assert(count(pixel, 190, 70, 40, 40) > 0);
    assert(count(pixel, 250, 70, 40, 40) > 0);
    assert(shell.element_at(30, 30) == get("default-check"));
    assert(shell.click_at(30, 30));
    assert(get("default-check")->checked());
    frame = capture(shell);
    assert(pixel(30, 10).b > 200 && pixel(30, 10).r < 100);
    assert(shell.element_at(90, 30) == get("default-radio"));
    assert(shell.click_at(90, 30));
    assert(get("default-radio")->checked());
    frame = capture(shell);
    assert(count(pixel, 80, 20, 20, 20) > 0);

    // Appearance suppression has to reach the ordinary display list as well:
    // it contains the terminal's synthetic [x]/(*) text and, unlike the shell,
    // does not have a native white fill to hide it.
    auto bitmap = ordinary(shell);
    auto ordinary_pixel = [&](int x, int y) { return bitmap.get_pixel(x, y); };
    assert(count(ordinary_pixel, 130, 10, 40, 40) == 0);
    assert(count(ordinary_pixel, 190, 10, 40, 40) == 0);
    assert(count(ordinary_pixel, 250, 10, 40, 40) == 0);
    assert(count(ordinary_pixel, 310, 10, 40, 40) == 0);

    // Neither an unchecked nor a checked appearance:none control paints chrome,
    // including when focused. Opacity also suppresses native chrome separately.
    assert(count(pixel, 130, 10, 40, 40) == 0);
    assert(count(pixel, 190, 10, 40, 40) == 0);
    assert(count(pixel, 250, 10, 40, 40) == 0);
    assert(count(pixel, 310, 10, 40, 40) == 0);
    assert(count(pixel, 130, 70, 40, 40) == 0);
    assert(shell.element_at(150, 30) == get("none-check"));
    assert(shell.click_at(150, 30));
    assert(!get("none-check")->checked());
    frame = capture(shell);
    assert(count(pixel, 130, 10, 40, 40) == 0);
    assert(shell.element_at(210, 30) == get("none-radio"));
    assert(shell.click_at(210, 30));
    frame = capture(shell);
    assert(count(pixel, 190, 10, 40, 40) == 0);

    // Fractional opacity composites the whole chrome once, including its edge;
    // ancestor opacity is not inherited, but applies to this overlay too.
    assert(pixel(30, 70) != white);
    assert(pixel(30, 70).r >= 150 && pixel(30, 70).r <= 210);
    assert(pixel(90, 70) != white);
    assert(pixel(90, 70).r >= 150 && pixel(90, 70).r <= 210);

    // The CSSOM's initial, alias and legacy values agree with the painted style.
    assert(read("getComputedStyle(document.getElementById('default-check')).appearance") == "auto");
    assert(read("getComputedStyle(document.getElementById('default-radio')).appearance") == "auto");
    assert(read("getComputedStyle(document.getElementById('none-check')).appearance") == "none");
    assert(read("getComputedStyle(document.getElementById('none-radio')).appearance") == "none");
    assert(read("getComputedStyle(document.getElementById('legacy-check')).appearance") == "button");
    assert(read("getComputedStyle(document.getElementById('legacy-radio')).appearance") == "checkbox");
    assert(read("getComputedStyle(document.getElementById('default-check')).display") == "block");
    assert(read("getComputedStyle(document.getElementById('default-radio')).display") == "block");

    // CSS-wide keywords and the prefixed alias share the same cascade value.
    auto set_style = [&](const char* id, const char* value) {
        get(id)->set_attribute("style", value);
        shell.relayout();
        frame = capture(shell);
    };
    set_style("none-check", "appearance:initial");
    assert(read("getComputedStyle(document.getElementById('none-check')).appearance") == "none");
    assert(count(pixel, 130, 10, 40, 40) == 0);
    set_style("none-check", "appearance:revert");
    assert(read("getComputedStyle(document.getElementById('none-check')).appearance") == "auto");
    assert(count(pixel, 130, 10, 40, 40) > 0);
    set_style("none-check", "appearance:unset");
    assert(count(pixel, 130, 10, 40, 40) == 0);
    set_style("none-check", "appearance:var(--missing)");
    assert(read("getComputedStyle(document.getElementById('none-check')).appearance") == "none");
    assert(count(pixel, 130, 10, 40, 40) == 0);
    set_style("none-check", "-webkit-appearance:none;appearance:auto");
    assert(count(pixel, 130, 10, 40, 40) > 0);
    set_style("none-check", "appearance:auto;-webkit-appearance:none");
    assert(count(pixel, 130, 10, 40, 40) == 0);
    set_style("none-check", "appearance:none;background:rgb(255,0,0)");
    assert(pixel(150, 30) == Color(255, 0, 0, 255));
    set_style("none-check", "appearance:none");

    // Explicit opacity:inherit copies the parent's computed opacity; the group
    // then applies it again as an ancestor, so the native edge is one quarter.
    set_style("ancestor", "opacity:0.5");
    set_style("ancestor-check", "opacity:inherit");
    assert(pixel(150, 70) != white);
    assert(pixel(150, 70).r >= 205 && pixel(150, 70).r <= 225);

    // Without a declared size, removing native appearance also removes the
    // synthetic text's intrinsic box. Explicit dimensions and opacity alone
    // retain their boxes (the latter still has native appearance).
    BrowserShell sizes(kW, kH);
    assert(sizes.navigate_to(std::string("data:text/html,") + R"html(
        <!doctype html><style>html,body{margin:0}input{margin:0;padding:0;border:0}</style>
        <input id=none type=checkbox style='appearance:none'>
        <input id=radio type=radio style='appearance:none'>
        <input id=fixed type=checkbox style='appearance:none;width:20px;height:20px'>
        <input id=auto type=checkbox>
    )html"));
    auto size_of = [&](const char* id) { return sizes.document()->get_element_by_id(id)->bounding_box(); };
    assert(size_of("none").width == 0.0f && size_of("none").height == 0.0f);
    assert(size_of("radio").width == 0.0f && size_of("radio").height == 0.0f);
    assert(size_of("fixed").width == 20.0f && size_of("fixed").height == 20.0f);
    assert(size_of("auto").width > 0.0f && size_of("auto").height > 0.0f);

    // TodoMVC's input is earlier than its sibling label, but positioned and
    // stretched from top and bottom. It must still own its center and toggle.
    BrowserShell todo(kW, kH);
    assert(todo.navigate_to(std::string("data:text/html,") + R"html(
        <!doctype html><style>html,body{margin:0;background:rgb(255,255,255)}</style>
        <div style='position:relative;width:200px;height:60px'>
        <div style='width:200px;height:60px'>
        <input id=toggle type=checkbox style='appearance:none;opacity:0;position:absolute;left:0;top:0;bottom:0;width:40px;height:auto;margin:auto 0;border:none'>
        <label id=label style='display:block;height:60px;padding-left:60px'></label>
        </div></div><script>window.log=[];
        document.getElementById('toggle').addEventListener('change',function(){log.push(this.checked)});
        document.getElementById('label').addEventListener('click',function(){log.push('label')});</script>
    )html"));
    auto toggle = todo.document()->get_element_by_id("toggle");
    auto label = todo.document()->get_element_by_id("label");
    assert(toggle && label);
    assert(toggle->bounding_box().width == 40.0f);
    assert(toggle->bounding_box().height == 60.0f);
    assert(todo.element_at(20, 30) == toggle);
    assert(todo.element_at(100, 30) == label);
    auto todo_frame = capture(todo);
    auto todo_pixel = [&](int x, int y) { return todo_frame->get_pixel_color(x, y); };
    assert(count(todo_pixel, 0, 0, 40, 60) == 0);
    assert(todo.click_at(20, 30));
    assert(toggle->checked());
    assert(todo.js_engine()->eval("log.join(',')").to_string() == "true");
    todo_frame = capture(todo);
    assert(count(todo_pixel, 0, 0, 40, 60) == 0);
    assert(todo.click_at(100, 30));
    assert(toggle->checked());
    assert(todo.js_engine()->eval("log.join(',')").to_string() == "true,label");
}
