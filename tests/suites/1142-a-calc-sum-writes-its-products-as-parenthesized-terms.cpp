// Phase 1142, finding 1142: a calc() whose sum holds a product writes that
// product as a parenthesized term with the folded scalar first, after the
// plain terms, and a sum that holds a function stays whole inside its
// product — jsdom 31.0.0 and Chromium 158.0 agree on every value below
// (measured, three ways). A value both references refuse is no declaration:
// the echo is empty, not the text. The plain terms keep the order Phase 932
// pinned; the two pairs that round left unmeasured (rem against px, dvh
// against vmin) are measured here.
//
// Not pinned here, and why: a number an exponent would write (the references
// disagree: `1.23457e+06px` against `1000000px`), `min(1px, 2em, 3px)`
// (jsdom drops the third argument, Chromium keeps it — the engine writes
// Chromium's), a division by zero (Phase 1057 keeps the text: the echo is
// laid out, and an infinite length is not in the engine), and `abs()` and
// `sign()` (both references fold them — `calc(abs(1px))` is `calc(1px)` —
// measured, and not in this row's list). Those are left as written; the row
// is docs/tasks/907-a-calc-in-a-declaration-is-echoed-as-written.md.
TEST(a_calc_sum_writes_its_products_as_parenthesized_terms) {
    using namespace litebird;

    auto decl = [](JsInterpreter& js, const char* id, const char* property) {
        std::string script = "document.getElementById('";
        script += id;
        script += "').style.getPropertyValue('";
        script += property;
        script += "')";
        return js.eval(script).to_string();
    };

    // A product is a term of a sum: parentheses, the scalar folded and first,
    // a division written as the product of the reciprocal, and the plain
    // terms sorted before every one of them.
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>1142</title></head><body>"
        "<div id=a style='width: calc(min(10px, 2em) * 2 + 1px)'></div>"
        "<div id=b style='width: calc(1px + min(10px, 2em) * 2)'></div>"
        "<div id=c style='width: calc(1px - min(10px, 2em) * 2)'></div>"
        "<div id=d style='width: calc(min(10px, 2em) * 2 - 1px)'></div>"
        "<div id=e style='width: calc(min(10px, 2em) / 2 + 1px)'></div>"
        "<div id=f style='width: calc(1px + min(10px, 2em) / 2)'></div>"
        "<div id=g style='width: calc(2 * 3 * min(10px, 2em) + 1px)'></div>"
        "<div id=h style='width: calc(min(10px, 2em) * 2 * 3 + 1px)'></div>"
        "<div id=i style='width: calc(min(10px, 2em) * 0 + 1px)'></div>"
        "<div id=j style='width: calc(clamp(1px, 2em, 3px) * 2 + 1px)'></div>"
        "<div id=k style='width: calc(50% + min(10px, 2em) * 2)'></div>"
        "<div id=l style='width: calc(min(10px, 2em) * 2 + 1px + 3rem)'></div>"
        "</body></html>");
    js.notify_document_loaded();

    assert(decl(js, "a", "width") == "calc(1px + (2 * min(10px, 2em)))");
    assert(decl(js, "b", "width") == "calc(1px + (2 * min(10px, 2em)))");
    assert(decl(js, "c", "width") == "calc(1px - (2 * min(10px, 2em)))");
    assert(decl(js, "d", "width") == "calc(-1px + (2 * min(10px, 2em)))");
    assert(decl(js, "e", "width") == "calc(1px + (0.5 * min(10px, 2em)))");
    assert(decl(js, "f", "width") == "calc(1px + (0.5 * min(10px, 2em)))");
    assert(decl(js, "g", "width") == "calc(1px + (6 * min(10px, 2em)))");
    assert(decl(js, "h", "width") == "calc(1px + (6 * min(10px, 2em)))");
    assert(decl(js, "i", "width") == "calc(1px + (0 * min(10px, 2em)))");
    assert(decl(js, "j", "width") == "calc(1px + (2 * clamp(1px, 2em, 3px)))");
    assert(decl(js, "k", "width") == "calc(50% + (2 * min(10px, 2em)))");
    // The plain terms sort among themselves: px before rem.
    assert(decl(js, "l", "width") == "calc(1px + 3rem + (2 * min(10px, 2em)))");
    }

    // Two products keep the order they were written in, a bare function
    // beside a product keeps its own, and a product of a number and a sum
    // that holds a function is kept whole.
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>1142</title></head><body>"
        "<div id=a style='width: calc(3 * max(1px, 2em) + 2 * min(10px, 2em))'></div>"
        "<div id=b style='width: calc(2 * min(10px, 2em) + 3 * max(1px, 2em))'></div>"
        "<div id=c style='width: calc(1px + min(10px, 2em) + max(1px, 2em) * 2)'></div>"
        "<div id=d style='width: calc(min(10px, 2em) + min(1px, 2em) * 2)'></div>"
        "<div id=e style='width: calc(min(1px, 2em) * 2 + min(10px, 2em))'></div>"
        "<div id=f style='width: calc(2 * (1px + min(10px, 2em)) + 1rem)'></div>"
        "<div id=g style='width: calc(2 * (min(10px, 2em) + max(1px, 2em)))'></div>"
        "<div id=h style='width: calc(-2 * min(10px, 2em))'></div>"
        "<div id=i style='width: calc(min(10px, 2em) * 1 + 1px)'></div>"
        "<div id=j style='width: calc(min(10px, 2em) * 1)'></div>"
        "</body></html>");
    js.notify_document_loaded();

    assert(decl(js, "a", "width") == "calc((3 * max(1px, 2em)) + (2 * min(10px, 2em)))");
    assert(decl(js, "b", "width") == "calc((2 * min(10px, 2em)) + (3 * max(1px, 2em)))");
    assert(decl(js, "c", "width") == "calc(1px + min(10px, 2em) + (2 * max(1px, 2em)))");
    assert(decl(js, "d", "width") == "calc(min(10px, 2em) + (2 * min(1px, 2em)))");
    assert(decl(js, "e", "width") == "calc((2 * min(1px, 2em)) + min(10px, 2em))");
    assert(decl(js, "f", "width") == "calc(1rem + (2 * (1px + min(10px, 2em))))");
    assert(decl(js, "g", "width") == "calc(2 * (min(10px, 2em) + max(1px, 2em)))");
    assert(decl(js, "h", "width") == "calc(-2 * min(10px, 2em))");
    // A coefficient of one is no product.
    assert(decl(js, "i", "width") == "calc(1px + min(10px, 2em))");
    assert(decl(js, "j", "width") == "min(10px, 2em)");
    }

    // The unit order the first round left unmeasured: rem against px, dvh
    // against vmin, and the % pairs — each reference writes the same text.
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>1142</title></head><body>"
        "<div id=a style='width: calc(1rem + 1px)'></div>"
        "<div id=b style='width: calc(1px + 1rem)'></div>"
        "<div id=c style='width: calc(1dvh + 1vmin)'></div>"
        "<div id=d style='width: calc(1vmin + 1dvh)'></div>"
        "<div id=e style='width: calc(100% - 10px)'></div>"
        "<div id=f style='width: calc(10px - 100%)'></div>"
        "</body></html>");
    js.notify_document_loaded();

    assert(decl(js, "a", "width") == "calc(1px + 1rem)");
    assert(decl(js, "b", "width") == "calc(1px + 1rem)");
    assert(decl(js, "c", "width") == "calc(1dvh + 1vmin)");
    assert(decl(js, "d", "width") == "calc(1dvh + 1vmin)");
    assert(decl(js, "e", "width") == "calc(100% - 10px)");
    assert(decl(js, "f", "width") == "calc(-100% + 10px)");
    }

    // A value both references refuse is no declaration: the property is not
    // there at all, and the style keeps neither the text nor a name.
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>1142</title></head><body>"
        "<div id=a style='width: calc(1px + )'></div>"
        "<div id=b style='width: calc(1px * 2em)'></div>"
        "<div id=c style='width: calc(2)'></div>"
        "<div id=d style='width: calc(1px + 2)'></div>"
        "<div id=e style='width: calc(1px + 1s)'></div>"
        "<div id=f style='width: calc(1s)'></div>"
        "<div id=g style='width: calc(1deg)'></div>"
        "<div id=h style='width: clamp(1px, 2px)'></div>"
        "<div id=i style='width: min(1px, 1s)'></div>"
        "<div id=j style='width: min(1, 2px)'></div>"
        "<div id=k style='width: calc(2 + min(10px, 2em))'></div>"
        "<div id=l style='width: calc(1 / 1px)'></div>"
        "<div id=m style='width: calc(10px / 2em)'></div>"
        "<div id=n style='width: calc(min(10px, 2em) * (1px + 2em))'></div>"
        "<div id=o style='width: calc(1s + 1deg)'></div>"
        "<div id=p style='width: calc(50% + 1s)'></div>"
        "<div id=q style='width: calc(min(10px, 2em) * 2 + 1s)'></div>"
        "<div id=r style='width: calc(1px * 2em + 1rem)'></div>"
        "</body></html>");
    js.notify_document_loaded();

    assert(decl(js, "a", "width") == "");
    assert(decl(js, "b", "width") == "");
    assert(decl(js, "c", "width") == "");
    assert(decl(js, "d", "width") == "");
    assert(decl(js, "e", "width") == "");
    assert(decl(js, "f", "width") == "");
    assert(decl(js, "g", "width") == "");
    assert(decl(js, "h", "width") == "");
    assert(decl(js, "i", "width") == "");
    assert(decl(js, "j", "width") == "");
    assert(decl(js, "k", "width") == "");
    assert(decl(js, "l", "width") == "");
    assert(decl(js, "m", "width") == "");
    assert(decl(js, "n", "width") == "");
    assert(decl(js, "o", "width") == "");
    assert(decl(js, "p", "width") == "");
    assert(decl(js, "q", "width") == "");
    assert(decl(js, "r", "width") == "");

    // An unresolved variable keeps its text, and a setProperty door agrees
    // with the attribute.
    assert(decl(js, "a", "width") == "");
    std::string script =
        "var d = document.getElementById('a'); d.style.setProperty('width', 'calc(var(--a) * 2 + 1px)');"
        "d.style.getPropertyValue('width')";
    assert(js.eval(script).to_string() == "calc(var(--a) * 2 + 1px)");
    }

    // The send-back's two kinds (Lander's cx, 16 December): a calculation
    // that is a number in a property that takes a number — kept, written
    // `calc(<n>)` — and the constants of CSS Values 4 section 12 in a
    // length: pi and e fold to the number both references write, infinity
    // and NaN keep their text. Chromium 158 and jsdom 31.0.0 agree on every
    // line (measured, three ways).
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>1142</title></head><body>"
        "<div id=a style='line-height: calc(2)'></div>"
        "<div id=b style='line-height: calc(1 + 1)'></div>"
        "<div id=c style='line-height: min(1, 2)'></div>"
        "<div id=d style='line-height: clamp(0, 0.5, 1)'></div>"
        "<div id=e style='line-height: calc(10px / 2em)'></div>"
        "<div id=f style='line-height: calc(1s)'></div>"
        "<div id=g style='width: calc(1px * pi)'></div>"
        "<div id=h style='width: calc(e * 1px)'></div>"
        "<div id=i style='width: calc(infinity * 1px)'></div>"
        "<div id=j style='width: calc(-infinity * 1px)'></div>"
        "<div id=k style='width: calc(NaN * 1px)'></div>"
        "<div id=l style='letter-spacing: calc(1px * pi)'></div>"
        "</body></html>");
    js.notify_document_loaded();

    assert(decl(js, "a", "line-height") == "calc(2)");
    assert(decl(js, "b", "line-height") == "calc(2)");
    assert(decl(js, "c", "line-height") == "calc(1)");
    assert(decl(js, "d", "line-height") == "calc(0.5)");
    assert(decl(js, "e", "line-height") == "calc(10px / 2em)");
    assert(decl(js, "f", "line-height") == "");
    assert(decl(js, "g", "width") == "calc(3.14159px)");
    assert(decl(js, "h", "width") == "calc(2.71828px)");
    assert(decl(js, "i", "width") == "calc(infinity * 1px)");
    assert(decl(js, "j", "width") == "calc(-infinity * 1px)");
    assert(decl(js, "k", "width") == "calc(NaN * 1px)");
    assert(decl(js, "l", "letter-spacing") == "calc(3.14159px)");
    }
}
