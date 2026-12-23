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

    // Text editing commits once on blur or Enter, never for script writes
    // alone, and never a second time if the same focus has already committed.
    {
        BrowserShell shell(400, 300);
        assert(shell.navigate_to(std::string("data:text/html,") +
            "<!doctype html><body style='margin:0'><input id='first' value='0' style='width:100px;height:30px'>"
            "<input id='second' value='0' style='width:100px;height:30px'><script>"
            "var first=document.getElementById('first'),second=document.getElementById('second'),log=[];"
            "[first,second].forEach(function(e){['input','change','blur','focus'].forEach(function(t){"
            "e.addEventListener(t,function(){log.push(e.id+':'+t+':'+e.value);});});});</script></body>"));
        auto read = [&](const char* expression) { return shell.js_engine()->eval(expression).to_string(); };
        auto focus = [&](const char* id) {
            auto el = shell.document()->get_element_by_id(id);
            const Rect r = el->bounding_box();
            assert(shell.click_at(r.x + r.width / 2, r.y + r.height / 2));
        };
        focus("first");
        assert(shell.type_text("6"));
        assert(read("log.join(',')") == "first:focus:0,first:input:06");
        assert(shell.handle_key("Tab"));
        assert(read("log.join(',')") == "first:focus:0,first:input:06,first:change:06,first:blur:06,second:focus:0");
        assert(shell.type_text("7"));
        assert(shell.handle_key("Enter"));
        assert(read("log[log.length-1]") == "second:change:07");
        assert(shell.handle_key("Tab"));
        assert(read("log.filter(function(e){return e.indexOf('change')>=0;}).join(',')") == "first:change:06,second:change:07");
        focus("second");
        shell.js_engine()->eval("second.value='8'");
        focus("first");
        assert(read("log.filter(function(e){return e.indexOf('change')>=0;}).join(',')") == "first:change:06,second:change:07");
        focus("second");
        assert(shell.type_text("9"));
        assert(shell.handle_key("Backspace"));
        focus("first");
        assert(read("log.filter(function(e){return e.indexOf('change')>=0;}).join(',')") == "first:change:06,second:change:07");
    }

    // The worker runs in another agent. The shell must give its reply a turn
    // after `change`, so an immediate read after Tab sees the DOM update.
    {
        BrowserShell shell(400, 300);
        assert(shell.navigate_to(std::string("data:text/html,") +
            "<!doctype html><body style='margin:0'><input id='one' value='0' style='width:100px;height:30px'>"
            "<input id='two' value='0' style='width:100px;height:30px'><p id='output'>-1</p><script>"
            "var one=document.getElementById('one'),two=document.getElementById('two'),"
            "output=document.getElementById('output'),ready=false;"
            "var worker=new Worker('data:text/javascript,'+encodeURIComponent('postMessage(\"ready\");"
            "onmessage=function(e){postMessage(e.data[0]*e.data[1]);};'));"
            "worker.onmessage=function(e){if(e.data==='ready')ready=true;else output.textContent=e.data;};"
            "[one,two].forEach(function(e){e.onchange=function(){worker.postMessage([one.value,two.value]);};});"
            "</script></body>"));
        auto read = [&](const char* expression) { return shell.js_engine()->eval(expression).to_string(); };
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (read("ready") != "true" && std::chrono::steady_clock::now() < deadline) {
            EventLoop::default_loop().tick();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        assert(read("ready") == "true");
        auto focus = [&](const char* id) {
            auto el = shell.document()->get_element_by_id(id);
            const Rect r = el->bounding_box();
            assert(shell.click_at(r.x + r.width / 2, r.y + r.height / 2));
        };
        focus("one");
        assert(shell.handle_key("6"));
        assert(shell.handle_key("Tab"));
        assert(read("output.textContent") == "0");
        focus("two");
        assert(shell.handle_key("7"));
        assert(shell.handle_key("Tab"));
        assert(read("output.textContent") == "42");
        shell.js_engine()->eval("worker.terminate()");
    }

    // The popover is hidden in layout and CSSOM from the outset. The two
    // declarative buttons must change live state, not just paint a visible div.
    {
        BrowserShell shell(400, 300);
        assert(shell.navigate_to(std::string("data:text/html,") +
            "<!doctype html><head><style>button{display:block;width:100px;height:30px}"
            "div:popover-open{color:rgb(1,2,3)}</style></head><body style='margin:0'>"
            "<button id='show' popovertarget='panel' popovertargetaction='show'>Show</button>"
            "<button id='hide' popovertarget='panel' popovertargetaction='hide'>Hide</button>"
            "<div id='panel' popover>Popover content</div><script>"
            "var panel=document.getElementById('panel'),showButton=document.getElementById('show'),"
            "hideButton=document.getElementById('hide');</script></body>"));
        auto get = [&](const char* id) { return shell.document()->get_element_by_id(id); };
        auto click = [&](const char* id) {
            const Rect r = get(id)->bounding_box();
            assert(r.width > 0 && r.height > 0);
            return shell.click_at(r.x + r.width / 2, r.y + r.height / 2);
        };
        auto read = [&](const char* expression) { return shell.js_engine()->eval(expression).to_string(); };
        assert(read("panel.popover") == "auto");
        assert(read("showButton.popoverTargetAction") == "show");
        assert(read("hideButton.popoverTargetAction") == "hide");
        assert(read("getComputedStyle(panel).display") == "none");
        assert(read("panel.matches(':popover-open')") == "false");
        assert(read("panel.getBoundingClientRect().width") == "0");
        assert(click("show"));
        assert(read("panel.matches(':popover-open')") == "true");
        assert(read("document.querySelector(':popover-open')===panel") == "true");
        assert(read("getComputedStyle(panel).display") == "block");
        assert(read("getComputedStyle(panel).color") == "rgb(1, 2, 3)");
        assert(read("panel.getBoundingClientRect().width>0") == "true");
        assert(click("hide"));
        assert(read("panel.matches(':popover-open')") == "false");
        assert(read("getComputedStyle(panel).display") == "none");
        assert(read("panel.getBoundingClientRect().width") == "0");
        shell.js_engine()->eval("showButton.addEventListener('click',function(e){e.preventDefault()},{once:true})");
        assert(click("show"));
        assert(read("panel.matches(':popover-open')") == "false");
        shell.js_engine()->eval("panel.addEventListener('beforetoggle',function(e){e.preventDefault()},{once:true});panel.showPopover()");
        assert(read("panel.matches(':popover-open')") == "false");
        assert(read("panel.togglePopover()") == "true");
        assert(read("panel.togglePopover(true)") == "true");
        assert(read("panel.togglePopover(false)") == "false");
        assert(read("panel.matches(':popover-open')") == "false");
        shell.js_engine()->eval("var transitions=[];panel.addEventListener('beforetoggle',function(e){"
            "transitions.push(e.type+':'+e.oldState+':'+e.newState+':'+e.cancelable);});"
            "panel.addEventListener('toggle',function(e){transitions.push(e.type+':'+e.oldState+':'+e.newState);});"
            "panel.showPopover();panel.hidePopover();");
        assert(read("transitions.join(',')") == "beforetoggle:closed:open:true,beforetoggle:open:closed:false");
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(50));
        assert(read("transitions.join(',')") == "beforetoggle:closed:open:true,beforetoggle:open:closed:false,toggle:closed:closed");
        shell.js_engine()->eval("var span=document.createElement('span');span.setAttribute('popover','');document.body.appendChild(span);");
        assert(read("getComputedStyle(span).display") == "none");
        shell.js_engine()->eval("span.showPopover()");
        assert(read("getComputedStyle(span).display") == "block");
    }
}
