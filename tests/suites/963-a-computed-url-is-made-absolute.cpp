// Phase 963: a computed `url()` reads back as the absolute address it resolves
// to, and a `cursor` with a `url()` keeps it rather than computing to `auto`.
// These exact strings are Chromium 158's, and jsdom 31 agrees on each one.
TEST(a_computed_url_is_made_absolute_and_a_cursor_keeps_its_url) {
    using namespace litebird;
    // The page is at http://example.test/dir/index.html, so a relative address resolves
    // against /dir/ as it does on the measured page.
    TestPage page(TestPage::Built([](litebird::Document& d) {
        d.set_url("http://example.test/dir/index.html");
    }));
    page.load("<!doctype html><html><head><style>"
              "#bg {background-image: url(a.png)}"
              "#li {list-style-image: url(l.png)}"
              "#bi {border-image-source: url(b.png)}"
              "#cur {cursor: url(c.png), auto}"
              "#hot {cursor: url(Hand.CUR) 2 3, url(b.png), pointer}"
              "#nokw {cursor: url(c.png)}"
              "#badhot {cursor: url(c.png) 2, pointer}"
              "#badkw {cursor: url(c.png), bogus}"
              "#space {background-image: url(\"x y.png\")}"
              "#multi {background-image: url(a.png), url(http://o.test/b.png)}"
              "#abs {background-image: url(http://other.test/z.png)}"
              "#data {background-image: url(data:image/png;base64,AAAA)}"
              "#clip {clip-path: url(#clip)}"
              "#frag {background-image: url(#frag)}"
              "#empty {background-image: url()}"
              "#fragbg {background: url(#frag) red; background-color: blue}"
              "#filter {filter: url(#frag)}"
              "</style></head><body>"
              "<div id='bg'></div><div id='li'></div><div id='bi'></div><div id='cur'></div>"
              "<div id='hot'></div><div id='nokw'></div><div id='badhot'></div><div id='badkw'></div>"
              "<div id='space'></div><div id='multi'></div><div id='abs'></div><div id='data'></div>"
              "<div id='clip'></div>"
              "<div id='frag'></div><div id='empty'></div><div id='fragbg'></div><div id='filter'></div>"
              "<div id='attr' style='background: url(../e.png)'></div>"
              "<div id='lattr' style='list-style: url(m.png) square'></div>"
              "</body></html>");
    auto read = [&](const char* id, const char* property) {
        return page.js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                            "')).getPropertyValue('" + property + "')").to_string();
    };
    // The five lines measured in docs/tasks/947-a-computed-url-is-not-made-absolute.md.
    assert(read("bg", "background-image") == "url(\"http://example.test/dir/a.png\")");
    assert(read("li", "list-style-image") == "url(\"http://example.test/dir/l.png\")");
    assert(read("bi", "border-image-source") == "url(\"http://example.test/dir/b.png\")");
    assert(read("attr", "background") == "rgba(0, 0, 0, 0) url(\"http://example.test/e.png\") repeat scroll 0% 0% / auto padding-box border-box");
    assert(read("cur", "cursor") == "url(\"http://example.test/dir/c.png\"), auto");
    // A hot spot, a list of cursors, and the keyword after them.
    assert(read("hot", "cursor") == "url(\"http://example.test/dir/Hand.CUR\") 2 3, url(\"http://example.test/dir/b.png\"), pointer");
    // A cursor with no keyword after its url, an invalid hot spot, or an unknown keyword is refused.
    assert(read("nokw", "cursor") == "auto");
    assert(read("badhot", "cursor") == "auto");
    assert(read("badkw", "cursor") == "auto");
    // A space in the address is encoded; several images keep their order.
    assert(read("space", "background-image") == "url(\"http://example.test/dir/x%20y.png\")");
    assert(read("multi", "background-image") == "url(\"http://example.test/dir/a.png\"), url(\"http://o.test/b.png\")");
    // An address that is already absolute, and a data: address, are unchanged.
    assert(read("abs", "background-image") == "url(\"http://other.test/z.png\")");
    assert(read("data", "background-image") == "url(\"data:image/png;base64,AAAA\")");
    // `clip-path` is not one of the properties whose url is made absolute.
    assert(read("clip", "clip-path") == "url(\"#clip\")");
    // A fragment on its own and an empty url() name the document, or nothing, and
    // are kept as written, not resolved against the base: resolving them gives the page's address.
    assert(read("frag", "background-image") == "url(\"#frag\")");
    assert(read("empty", "background-image") == "url(\"\")");
    assert(read("fragbg", "background") == "rgb(0, 0, 255) url(\"#frag\") repeat scroll 0% 0% / auto padding-box border-box");
    assert(read("filter", "filter") == "url(\"#frag\")");
    assert(read("lattr", "list-style") == "outside url(\"http://example.test/dir/m.png\") square");
    // The declared value is what the author wrote; only the computed value is absolute.
    assert(page.js.eval("document.getElementById('attr').style.getPropertyValue('background')").to_string()
           == "url(\"../e.png\")");
}
