// Phase 673 — form submission navigation (GET/POST, multipart, file, dialog, cancel)
TEST(form_submission_navigation) {
    // 1. GET builds query and preserves fragment
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            document.body.innerHTML = '<form id="f" action="/submit#frag" method="get">'
                + '<input name="user" value="ann">'
                + '<input type="checkbox" name="c" value="on" checked>'
                + '<input name="empty" value="">'
                + '<button id="go" type="submit" name="action" value="save">go</button>'
                + '</form>';
            var f = document.getElementById('f');
            var go = document.getElementById('go');
            window.__lastFormSubmission = null;
            f.requestSubmit(go);
        )JS");
        std::string href = js.eval("location.href").to_string();
        assert(href.find("/submit?") != std::string::npos);
        assert(href.find("user=ann") != std::string::npos);
        assert(href.find("c=on") != std::string::npos);
        assert(href.find("action=save") != std::string::npos);
        assert(href.find("#frag") != std::string::npos);
        std::string search = js.eval("location.search").to_string();
        assert(search.find("user=ann") != std::string::npos);
        std::string method = js.eval("window.__lastFormSubmission.method").to_string();
        assert(method == "GET");
    }
    // 2. POST urlencoded
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            document.body.innerHTML = '<form id="f" action="https://example.test/post" method="post" enctype="application/x-www-form-urlencoded">'
                + '<input name="a" value="1">'
                + '<input name="b" value="hello world">'
                + '<button id="go" type="submit">go</button></form>';
            document.getElementById('f').requestSubmit();
        )JS");
        std::string method = js.eval("window.__lastFormSubmission.method").to_string();
        std::string ct = js.eval("window.__lastFormSubmission.contentType").to_string();
        std::string body = js.eval("window.__lastFormSubmission.body").to_string();
        assert(method == "POST");
        assert(ct == "application/x-www-form-urlencoded");
        assert(body.find("a=1") != std::string::npos);
        assert(body.find("b=hello+world") != std::string::npos || body.find("b=hello%20world") != std::string::npos);
    }
    // 3. POST multipart
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            document.body.innerHTML = '<form id="f" action="https://example.test/upload" method="post" enctype="multipart/form-data">'
                + '<input name="user" value="ann">'
                + '<input type="file" name="up">'
                + '<button id="go" type="submit">go</button></form>';
            document.getElementById('f').requestSubmit();
        )JS");
        std::string ct = js.eval("window.__lastFormSubmission.contentType").to_string();
        std::string body = js.eval("window.__lastFormSubmission.body").to_string();
        assert(ct.rfind("multipart/form-data; boundary=", 0) == 0);
        std::string boundary = ct.substr(std::string("multipart/form-data; boundary=").size());
        assert(!boundary.empty());
        assert(body.find("name=\"user\"") != std::string::npos);
        assert(body.find("ann") != std::string::npos);
        assert(body.find("name=\"up\"") != std::string::npos);
        assert(body.find("filename=\"blob\"") != std::string::npos);
        assert(body.find("Content-Type: application/octet-stream") != std::string::npos);
        assert(body.rfind("--" + boundary, 0) == 0);
        assert(body.find("--" + boundary + "--") != std::string::npos);
    }
    // 4. POST text/plain
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            document.body.innerHTML = '<form id="f" action="https://example.test/plain" method="post" enctype="text/plain">'
                + '<input name="a" value="1"><input name="b" value="2">'
                + '<button type="submit">go</button></form>';
            document.getElementById('f').requestSubmit();
        )JS");
        std::string ct = js.eval("window.__lastFormSubmission.contentType").to_string();
        std::string body = js.eval("window.__lastFormSubmission.body").to_string();
        assert(ct == "text/plain");
        assert(body == "a=1\r\nb=2\r\n");
    }
    // 5. formdata event can mutate
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            document.body.innerHTML = '<form id="f" action="/submit" method="get"><input name="a" value="1"><button type="submit">go</button></form>';
            var f = document.getElementById('f');
            f.addEventListener('formdata', function(e) {
                e.formData.append('added', 'yes');
                e.formData.set('a', 'replaced');
            });
            f.requestSubmit();
        )JS");
        std::string href = js.eval("location.href").to_string();
        assert(href.find("a=replaced") != std::string::npos);
        assert(href.find("added=yes") != std::string::npos);
        assert(href.find("a=1") == std::string::npos);
    }
    // 6. per-submitter overrides
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            document.body.innerHTML = '<form id="f" action="/default" method="get">'
                + '<input name="x" value="1">'
                + '<button id="b1" type="submit" formaction="/override" formmethod="post" formenctype="text/plain">one</button>'
                + '<button id="b2" type="submit">two</button></form>';
            document.getElementById('b1').click();
        )JS");
        std::string url1 = js.eval("location.href").to_string();
        std::string method1 = js.eval("window.__lastFormSubmission.method").to_string();
        std::string ct1 = js.eval("window.__lastFormSubmission.contentType").to_string();
        assert(url1.find("/override") != std::string::npos);
        assert(method1 == "POST");
        assert(ct1 == "text/plain");
        js.eval(R"JS(
            history.replaceState(null, "", "/page.html");
            window.__lastFormSubmission = null;
            document.getElementById('b2').click();
        )JS");
        std::string url2 = js.eval("location.href").to_string();
        std::string method2 = js.eval("window.__lastFormSubmission.method").to_string();
        assert(url2.find("/default") != std::string::npos);
        assert(method2 == "GET");
    }
    // 7. dialog closes
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            document.body.innerHTML = '<dialog id="d"><form id="f" method="dialog"><button id="go" value="confirmed">close</button></form></dialog>';
            var d = document.getElementById('d');
            var f = document.getElementById('f');
            var go = document.getElementById('go');
            var closed = false;
            d.addEventListener('close', function(){ closed = true; });
            f.requestSubmit(go);
            window.__dialogClosed = closed;
            window.__returnValue = d.returnValue || d.getAttribute('returnvalue') || '';
        )JS");
        assert(js.eval("window.__dialogClosed").is_truthy());
        std::string rv = js.eval("window.__returnValue").to_string();
        assert(rv == "confirmed");
    }
    // 8. canceled does not navigate
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            document.body.innerHTML = '<form id="f" action="/submit" method="get"><input name="a" value="1"><button type="submit">go</button></form>';
            var f = document.getElementById('f');
            f.addEventListener('submit', function(e){ e.preventDefault(); });
            var before = location.href;
            window.__before = before;
            window.__lastFormSubmission = null;
            f.requestSubmit();
            window.__after = location.href;
        )JS");
        std::string before = js.eval("window.__before").to_string();
        std::string after = js.eval("window.__after").to_string();
        assert(before == after);
        assert(js.eval("window.__lastFormSubmission").is_nullish());
    }
}
