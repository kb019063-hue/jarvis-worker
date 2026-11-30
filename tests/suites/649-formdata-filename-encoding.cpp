// Phase 649, finding 649: FormData names and filenames carry UTF-8 in the
// multipart headers; unpaired UTF-16 surrogates become U+FFFD before encoding.
TEST(formdata_non_ascii_names_remain_utf8) {
    TestPage page;
    JsInterpreter& js = page.js;
    js.eval(R"JS(
        var failures = [];
        var capturedBody = '';
        var done = false;
        function ok(label, condition) {
            if (!condition) failures.push(label + ': not truthy');
        }

        var fd = new FormData();
        fd.append('café', new File(['accent'], 'résumé-😀.txt'));
        fd.append('bad\uD800', new File(['replacement'], 'file\uD800.txt'));
        var req = new Request('https://upload.example/unicode', { method: 'POST', body: fd });
        req.text().then(function (body) {
            capturedBody = body;
            ok('non-ASCII field and filename stay UTF-8',
                body.indexOf('name="café"; filename="résumé-😀.txt"') !== -1);
            ok('unpaired FormData name becomes U+FFFD', body.indexOf('name="bad�"') !== -1);
            ok('unpaired File name becomes U+FFFD', body.indexOf('filename="file�.txt"') !== -1);
            ok('multipart does not add a filename* parameter', body.indexOf('filename*=') === -1);
            done = true;
        }, function (error) {
            failures.push('request body rejected: ' + error);
            done = true;
        });
    )JS");
    EventLoop::default_loop().run_microtasks();
    assert(js.eval("done").is_truthy());
    const std::string failed = js.eval("failures.join('\\n')").to_string();
    if (!failed.empty()) std::cerr << failed << "\n" << js.eval("JSON.stringify(capturedBody)").to_string() << "\n";
    assert(failed.empty());
}
