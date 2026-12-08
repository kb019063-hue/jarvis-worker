// Phase 932, finding 932: a calc() in a declaration is echoed in the folded,
// sorted form that jsdom 31.0.0 and Chromium 158.0 both write. Every value
// below was measured in both references, and the two agree on each one. Like
// terms fold (`2em + 2em` is `4em`), an absolute length is px (`1in` is `96px`),
// a product with a number is distributed (`2 * (1px + 2em)` is `4em + 2px`), a
// subtraction is a sum of negatives (`10px - 2em` is `-2em + 10px`), the terms
// sort by unit with % first (`em`, `px`, `vh`; `ch` before `ex`), and a number
// reads to six significant digits. The computed value is the same length as
// before the echo changed: the echo is the text, and the cascade's length is
// the same number.
//
// min(), max() and clamp() are folded the same way: an all-px one is a length,
// and any other keeps its name with its arguments folded. Not pinned here, and
// why: a division by zero (the references write `infinity`), a number of 1e6
// or more or under 1e-4 (the references disagree about its exponent form),
// `min(1px, 2em, 3px)` (the references disagree about it), `calc(min(10px,
// 2em) * 2)` (the references write `calc(2 * min(10px, 2em))`, not measured in
// that form), and the forms the references refuse outright (`10px+2em`). Those
// are left as they were written; their rows are open in
// docs/tasks/907-a-calc-in-a-declaration-is-echoed-as-written.md.
TEST(a_calc_in_a_declaration_is_echoed_in_canonical_form) {
    using namespace litebird;

    auto cs = [](JsInterpreter& js, const char* id, const char* property) {
        std::string script = "getComputedStyle(document.getElementById('";
        script += id;
        script += "')).getPropertyValue('";
        script += property;
        script += "')";
        return js.eval(script).to_string();
    };
    auto decl = [](JsInterpreter& js, const char* id, const char* property) {
        std::string script = "document.getElementById('";
        script += id;
        script += "').style.getPropertyValue('";
        script += property;
        script += "')";
        return js.eval(script).to_string();
    };

    // The table of the task: one sum of two units, the same sum in another
    // order, a like-term fold, and the scalar products.
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>932</title></head><body>"
        "<div id=a style='width: calc(10px + 2em)'></div>"
        "<div id=b style='width: calc(10px + 2em + 3px)'></div>"
        "<div id=c style='width: calc(10px + 2em + 3vh)'></div>"
        "<div id=d style='width: calc(2em + 2em)'></div>"
        "<div id=e style='width: calc(10px * 2)'></div>"
        "<div id=f style='width: calc(2em*2)'></div>"
        "<div id=g style='width: calc(0px - 5px)'></div>"
        "<div id=h style='width: calc(10px - 2em)'></div>"
        "<div id=i style='width: calc(2em + 10px)'></div>"
        "<div id=j style='width: calc(2em - 10px)'></div>"
        "</body></html>");
    js.notify_document_loaded();

    assert(decl(js, "a", "width") == "calc(2em + 10px)");
    assert(decl(js, "b", "width") == "calc(2em + 13px)");
    assert(decl(js, "c", "width") == "calc(2em + 10px + 3vh)");
    assert(decl(js, "d", "width") == "calc(4em)");
    assert(decl(js, "e", "width") == "calc(20px)");
    assert(decl(js, "f", "width") == "calc(4em)");
    assert(decl(js, "g", "width") == "calc(-5px)");
    assert(decl(js, "h", "width") == "calc(-2em + 10px)");
    // Already in order, and a subtraction of a term that sorts after: as written.
    assert(decl(js, "i", "width") == "calc(2em + 10px)");
    assert(decl(js, "j", "width") == "calc(2em - 10px)");

    // The computed value is the length the echo stands for.
    assert(cs(js, "a", "width") == "42px");
    assert(cs(js, "b", "width") == "45px");
    assert(cs(js, "d", "width") == "64px");
    }

    // One term, and the spellings of one term that read back the same.
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>932</title></head><body>"
        "<div id=a style='width: calc(1px)'></div>"
        "<div id=b style='width: calc( 1px )'></div>"
        "<div id=c style='width: CALC(1px)'></div>"
        "<div id=d style='width: calc(1px + 0px)'></div>"
        "<div id=e style='width: calc(calc(1px))'></div>"
        "<div id=f style='width: calc(1px + 1px) '></div>"
        "<div id=g style='width: calc(1px * 0)'></div>"
        "</body></html>");
    js.notify_document_loaded();

    assert(decl(js, "a", "width") == "calc(1px)");
    assert(decl(js, "b", "width") == "calc(1px)");
    assert(decl(js, "c", "width") == "calc(1px)");
    assert(decl(js, "d", "width") == "calc(1px)");
    assert(decl(js, "e", "width") == "calc(1px)");
    assert(decl(js, "f", "width") == "calc(2px)");
    assert(decl(js, "g", "width") == "calc(0px)");
    }

    // The sort: % first, then the units in the order of their names, and a
    // zero that folds to nothing keeps its place where its unit sorts.
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>932</title></head><body>"
        "<div id=a style='width: calc(10px + 2em + 3vh + 1%)'></div>"
        "<div id=b style='width: calc(1px + 10%)'></div>"
        "<div id=c style='width: calc(1px + 2%)'></div>"
        "<div id=d style='width: calc(1vh + 1em)'></div>"
        "<div id=e style='width: calc(1vw + 1vh)'></div>"
        "<div id=f style='width: calc(1px + 1vw)'></div>"
        "<div id=g style='width: calc(1rem + 1em)'></div>"
        "<div id=h style='width: calc(1ex + 1ch)'></div>"
        "<div id=i style='width: calc(1px + 0em)'></div>"
        "<div id=j style='width: calc(3em + 1px - 3em)'></div>"
        "<div id=k style='width: calc(100% - 10px - 2em)'></div>"
        "<div id=l style='width: calc(100% / 3 - 2px)'></div>"
        "<div id=m style='width: calc(1dvh + 1px)'></div>"
        "<div id=n style='width: calc(1vmin + 1vmax)'></div>"
        "</body></html>");
    js.notify_document_loaded();

    assert(decl(js, "a", "width") == "calc(1% + 2em + 10px + 3vh)");
    assert(decl(js, "b", "width") == "calc(10% + 1px)");
    assert(decl(js, "c", "width") == "calc(2% + 1px)");
    assert(decl(js, "d", "width") == "calc(1em + 1vh)");
    assert(decl(js, "e", "width") == "calc(1vh + 1vw)");
    assert(decl(js, "f", "width") == "calc(1px + 1vw)");
    assert(decl(js, "g", "width") == "calc(1em + 1rem)");
    assert(decl(js, "h", "width") == "calc(1ch + 1ex)");
    assert(decl(js, "i", "width") == "calc(0em + 1px)");
    assert(decl(js, "j", "width") == "calc(0em + 1px)");
    assert(decl(js, "k", "width") == "calc(100% - 2em - 10px)");
    assert(decl(js, "l", "width") == "calc(33.3333% - 2px)");
    assert(decl(js, "m", "width") == "calc(1dvh + 1px)");
    assert(decl(js, "n", "width") == "calc(1vmax + 1vmin)");
    }

    // Absolute lengths are px, and a number reads to six significant digits.
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>932</title></head><body>"
        "<div id=a style='width: calc(1in + 1px)'></div>"
        "<div id=b style='width: calc(1in)'></div>"
        "<div id=c style='width: calc(1in + 2em)'></div>"
        "<div id=d style='width: calc(1px + 1pt)'></div>"
        "<div id=e style='width: calc(1q + 1em)'></div>"
        "<div id=f style='width: calc(1cm + 1mm + 1in)'></div>"
        "<div id=g style='width: calc(1pc + 1px)'></div>"
        "<div id=h style='width: calc(1.123456789px)'></div>"
        "<div id=i style='width: calc(0.1px + 0.2px)'></div>"
        "<div id=j style='width: calc(1px * 0.0001)'></div>"
        "<div id=k style='width: calc(1e1px + 1px)'></div>"
        "</body></html>");
    js.notify_document_loaded();

    assert(decl(js, "a", "width") == "calc(97px)");
    assert(decl(js, "b", "width") == "calc(96px)");
    assert(decl(js, "c", "width") == "calc(2em + 96px)");
    assert(decl(js, "d", "width") == "calc(2.33333px)");
    assert(decl(js, "e", "width") == "calc(1em + 0.944882px)");
    assert(decl(js, "f", "width") == "calc(137.575px)");
    assert(decl(js, "g", "width") == "calc(17px)");
    assert(decl(js, "h", "width") == "calc(1.12346px)");
    assert(decl(js, "i", "width") == "calc(0.3px)");
    assert(decl(js, "j", "width") == "calc(0.0001px)");
    assert(decl(js, "k", "width") == "calc(11px)");
    assert(cs(js, "a", "width") == "97px");
    }

    // Products and nested calc() distribute and fold the way the sums do.
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>932</title></head><body>"
        "<div id=a style='width: calc((10px + 2em) * 2)'></div>"
        "<div id=b style='width: calc(2 * (1px + 2em))'></div>"
        "<div id=c style='width: calc((1px + 2em) / 2)'></div>"
        "<div id=d style='width: calc(calc(1px + 2em) + 3px)'></div>"
        "<div id=e style='width: calc(1px + calc(2em))'></div>"
        "<div id=f style='width: calc(-1 * (1px + 2em))'></div>"
        "<div id=g style='width: calc(1px * (2 + 3))'></div>"
        "<div id=h style='width: calc(10px / 2 + 1px)'></div>"
        "</body></html>");
    js.notify_document_loaded();

    assert(decl(js, "a", "width") == "calc(4em + 20px)");
    assert(decl(js, "b", "width") == "calc(4em + 2px)");
    assert(decl(js, "c", "width") == "calc(1em + 0.5px)");
    assert(decl(js, "d", "width") == "calc(2em + 4px)");
    assert(decl(js, "e", "width") == "calc(2em + 1px)");
    assert(decl(js, "f", "width") == "calc(-2em - 1px)");
    assert(decl(js, "g", "width") == "calc(5px)");
    assert(decl(js, "h", "width") == "calc(6px)");
    }

    // The same forms in margin-left, which takes a negative length.
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>932</title></head><body>"
        "<div id=a style='margin-left: calc(10px - 2em)'></div>"
        "<div id=b style='margin-left: calc(0px - 5px)'></div>"
        "</body></html>");
    js.notify_document_loaded();

    assert(decl(js, "a", "margin-left") == "calc(-2em + 10px)");
    assert(decl(js, "b", "margin-left") == "calc(-5px)");
    }

    // min(), max() and clamp(): an all-px one is a length; any other keeps its
    // name with its arguments folded; beside units a min() sorts last.
    {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page(
        "<!DOCTYPE html><html><head><title>932</title></head><body>"
        "<div id=a style='width: min(10px, 2em)'></div>"
        "<div id=b style='width: min(1px, 2px)'></div>"
        "<div id=c style='width: min(2px + 1px, 4em)'></div>"
        "<div id=d style='width: clamp(1px + 1px, 2em + 1em, 3px)'></div>"
        "<div id=e style='width: calc(min(10px, 2em) + 1px)'></div>"
        "<div id=f style='width: min(1em, 2em)'></div>"
        "<div id=g style='width: calc(min(10px, 2em))'></div>"
        "<div id=h style='width: min(1px + 1em, 2px)'></div>"
        "<div id=i style='width: max(1px, 2px + 1em)'></div>"
        "<div id=j style='width: calc(1em + min(10px, 2em) + 1px)'></div>"
        "<div id=k style='width: clamp(1px, 2px, 3px)'></div>"
        "<div id=l style='width: calc(1px + 1q)'></div>"
        "</body></html>");
    js.notify_document_loaded();

    assert(decl(js, "a", "width") == "min(10px, 2em)");
    assert(decl(js, "b", "width") == "calc(1px)");
    assert(decl(js, "c", "width") == "min(3px, 4em)");
    assert(decl(js, "d", "width") == "clamp(2px, 3em, 3px)");
    assert(decl(js, "e", "width") == "calc(1px + min(10px, 2em))");
    assert(decl(js, "f", "width") == "min(1em, 2em)");
    assert(decl(js, "g", "width") == "min(10px, 2em)");
    assert(decl(js, "h", "width") == "min(1em + 1px, 2px)");
    assert(decl(js, "i", "width") == "max(1px, 1em + 2px)");
    assert(decl(js, "j", "width") == "calc(1em + 1px + min(10px, 2em))");
    assert(decl(js, "k", "width") == "calc(2px)");
    assert(decl(js, "l", "width") == "calc(1.94488px)");
    }
}
