// Phase 1779: a computed `mask-image` (and the `mask` shorthand composed from
// it) reads back with its url() made absolute, as Chromium 158's computed
// value gives it — the same rule Phase 963 measured for `background-image`,
// `list-style-image`, `border-image-source` and `cursor`, whose table simply
// never gained the mask family. The declared (specified) value keeps the
// address as written. The sibling residuals of that phase's task file were
// re-measured on this tree: the multi-layer `background` shorthand composes
// with absolute urls (Phase 1000) and `border-image` reads back in full
// (Phase 1522); both are pinned at the end as the record of that check.
TEST(a_computed_mask_url_is_made_absolute) {
    using namespace litebird;
    // The page is at http://example.test/dir/index.html, so a relative address
    // resolves against /dir/ as it does on the measured pages of Phase 963.
    TestPage page(TestPage::Built([](litebird::Document& d) {
        d.set_url("http://example.test/dir/index.html");
    }));
    page.load("<!doctype html><html><head><style>"
              "#img {mask-image: url(m.png)}"
              "#multi {mask-image: url(a.png), url(http://o.test/b.png)}"
              "#short {mask: url(m.png) no-repeat center / contain}"
              "#wk {-webkit-mask-image: url(w.png)}"
              "#grad {mask-image: linear-gradient(red, blue)}"
              "#data {mask-image: url(data:image/png;base64,AAAA)}"
              "#frag {mask-image: url(#m)}"
              "#empty {mask-image: url()}"
              "#space {mask-image: url(\"x y.png\")}"
              "#bg {background: url(x.png), url(y.png) red}"
              "#bi {border-image: url(img.png) 30 round}"
              "</style></head><body>"
              "<div id='img'></div><div id='multi'></div><div id='short'></div><div id='wk'></div>"
              "<div id='grad'></div><div id='data'></div><div id='frag'></div><div id='empty'></div>"
              "<div id='space'></div><div id='bg'></div><div id='bi'></div>"
              "<div id='attr' style='mask: url(m.png) no-repeat center / contain'></div>"
              "<div id='biattr' style='border-image: url(img.png) 30 round'></div>"
              "</body></html>");
    auto read = [&](const char* id, const char* property) {
        return page.js.eval(std::string("getComputedStyle(document.getElementById('") + id +
                            "')).getPropertyValue('" + property + "')").to_string();
    };
    auto specified = [&](const char* id, const char* property) {
        return page.js.eval(std::string("document.getElementById('") + id +
                            "').style.getPropertyValue('" + property + "')").to_string();
    };
    // The mask family: the longhand, a list of images, the shorthand composed
    // from its longhands, the -webkit- alias, and the same values declared in
    // a style attribute all read with absolute urls.
    assert(read("img", "mask-image") == "url(\"http://example.test/dir/m.png\")");
    assert(read("multi", "mask-image") ==
           "url(\"http://example.test/dir/a.png\"), url(\"http://o.test/b.png\")");
    assert(read("short", "mask") == "url(\"http://example.test/dir/m.png\") 50% 50% / contain no-repeat");
    assert(read("short", "mask-image") == "url(\"http://example.test/dir/m.png\")");
    assert(read("wk", "mask-image") == "url(\"http://example.test/dir/w.png\")");
    assert(read("attr", "mask") == "url(\"http://example.test/dir/m.png\") 50% 50% / contain no-repeat");
    assert(read("attr", "mask-image") == "url(\"http://example.test/dir/m.png\")");
    // A gradient carries no url to resolve, a data: address is its own, a
    // fragment names the document and stays, and an empty reference stays
    // empty — each as Phase 963 pinned them for the other families.
    assert(read("grad", "mask-image") == "linear-gradient(rgb(255, 0, 0), rgb(0, 0, 255))");
    assert(read("data", "mask-image") == "url(\"data:image/png;base64,AAAA\")");
    assert(read("frag", "mask-image") == "url(\"#m\")");
    assert(read("empty", "mask-image") == "url(\"\")");
    assert(read("space", "mask-image") == "url(\"http://example.test/dir/x%20y.png\")");
    // The declared value is what the author wrote; only the computed value is
    // absolute (Phase 963's rule, on the mask family too).
    assert(specified("attr", "mask-image") == "url(\"m.png\")");
    // The two residuals of docs/tasks/947-… are already whole on this tree and
    // stay pinned here as the record: the layered `background` shorthand
    // composes with absolute urls (Phase 1000), and `border-image` reads back
    // in full in both forms (Phase 1522).
    assert(read("bg", "background") ==
           "url(\"http://example.test/dir/x.png\") repeat scroll 0% 0% / auto padding-box border-box, "
           "rgb(255, 0, 0) url(\"http://example.test/dir/y.png\") repeat scroll 0% 0% / auto padding-box border-box");
    assert(read("bi", "border-image") == "url(\"http://example.test/dir/img.png\") 30 / 1 / 0 round");
    assert(specified("biattr", "border-image") == "url(\"img.png\") 30 / 1 / 0 round");
}
