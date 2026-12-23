// Phase 1394, finding 1394: real input reaches the three November holdout interactions.
TEST(holdout_interactions_reach_their_controls) {
    using namespace litebird;

    // TodoMVC puts a transparent positioned checkbox before an unassociated
    // block label. The checkbox paints and hits above that later sibling.
    {
        BrowserShell shell(400, 300);
        assert(shell.navigate_to(std::string("data:text/html,") +
            "<!doctype html><body style='margin:0'><div style='position:relative;width:200px;height:60px'>"
            "<div style='width:200px;height:60px'>"
            "<input id='check' type='checkbox' style='position:absolute;left:0;top:0;bottom:0;"
            "width:40px;height:auto;margin:auto 0;border:0;opacity:0'>"
            "<label id='label' style='display:block;height:60px;padding-left:60px'>Buy mangoes</label>"
            "</div></div><script>window.log=[];"
            "label.addEventListener('click',function(){log.push('label')});"
            "check.addEventListener('change',function(){log.push('change:'+check.checked)});"
            "</script></body>"));
        auto input = shell.document()->get_element_by_id("check");
        auto label = shell.document()->get_element_by_id("label");
        auto center = [](const std::shared_ptr<Element>& el) {
            const Rect r = el->bounding_box();
            assert(r.width > 0 && r.height > 0);
            return Point(r.x + r.width / 2, r.y + r.height / 2);
        };
        const Point hit = center(input);
        assert(hit.x < label->bounding_box().width);
        assert(hit.y < label->bounding_box().height);
        assert(shell.element_at(hit.x, hit.y) == input);
        assert(shell.click_at(hit.x, hit.y));
        assert(input->checked());
        assert(shell.js_engine()->eval("log.join(',')").to_string() == "change:true");
        const Point text = center(label);
        assert(shell.element_at(text.x, text.y) == label);
        assert(shell.click_at(text.x, text.y));
        assert(input->checked());
        assert(shell.js_engine()->eval("log.join(',')").to_string() == "change:true,label");
    }

    // Stacking order is independent of DOM order; explicit z-index and
    // non-positioned flow still differ from positioned auto/zero.
    {
        BrowserShell shell(400, 300);
        assert(shell.navigate_to(std::string("data:text/html,") +
            "<!doctype html><body style='margin:0'>"
            "<div style='position:relative;width:160px;height:80px'>"
            "<div id='auto' style='position:absolute;left:0;top:0;width:80px;height:80px'></div>"
            "<div id='flow' style='width:160px;height:80px'></div>"
            "<div id='top' style='position:absolute;left:0;top:0;width:60px;height:80px;z-index:1'></div>"
            "</div></body>"));
        auto get = [&](const char* id) { return shell.document()->get_element_by_id(id); };
        assert(shell.element_at(20, 20) == get("top"));
        assert(shell.element_at(70, 20) == get("auto"));
        assert(shell.element_at(100, 20) == get("flow"));
    }
}
