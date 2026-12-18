// Phase 1190, finding 1190: a CSS table makes ONE anonymous cell around a
// block-level improper child and the raw text beside it, not one cell each.
//
// The row this suite comes from says the opposite ("A table wraps a block-level
// child and its raw text in one anonymous cell", with `16.5px` against
// Chromium's `18.0625px`). Measured against Chromium 158.0.8127.0
// (`build/reference`, `tests/reference/corpus/table-block-and-text.html`, 13
// boxes, 0 disagreeing) the row's own number is the one this engine already
// has: the cell is as wide as the text's line, the block is as wide as the
// table, and the text is an anonymous block under it. `16.5px` is the 0.55em a
// byte estimate of three letters, which `main` stopped using as the width when
// it held the estimate under the measured max-content width.
//
// The numbers, in `font: 10px/12px monospace` (the engine's own letter is
// 6.02051px against Chromium's 6.03125px, and that is the only difference on
// the page):
//
//   t1  block `x` then text `one`   18.0615 x 24   block (0,0) 18.0615 x 12
//   t2  text `one` then block `x`   18.0615 x 24   block (0,12) 18.0615 x 12
//   t3  two blocks                  6.0205 x 24    (0,0) and (0,12)
//   t4  text alone                  18.0615 x 12
//   t5  t1 with border-spacing 5px  28.0615 x 34   block (5,5) 18.0615 x 12
//   t6  t3 with border-spacing 5px  16.0205 x 34   (5,5) and (5,17)
//
// t5 and t6 are the two cases that can see the difference from outside, and
// they are why the suite is worth having: one cell is 34px high (5 + 12 + 12 +
// 5) where two anonymous rows would be 39 (5 + 12 + 5 + 12 + 5), and the
// block's cell is 18.0615 wide (the table's 28.0615 minus the two spacings)
// where a cell of its own beside the text's would be 6.0205 and would make the
// table 24.09 wide. A tree of one cell per child fails both lines and passes
// every other one.
//
// Chromium's numbers for the same page, from `build/reference`:
// t1 18.0625 x 24, a1 18.0625 x 12 at (0,0), t2 18.0625 x 24 with a2 at (0,12),
// t3 6.0313 x 24, t4 18.0625 x 12, t5 28.0625 x 34 with a5 18.0625 x 12 at
// (5,5), t6 16.0313 x 34.
TEST(a_table_wraps_a_block_child_and_text_in_one_cell) {
    using namespace litebird;

    TestPage page(TestPage::Built([](litebird::Document& d) { d.set_url("https://example.test/"); }));
    page.load(R"HTML(<!doctype html>
<style>
  html, body { margin: 0; }
  body { font: 10px/12px monospace; }
  .t { display: table; }
  .r { display: table-row; }
  .b { display: block; }
</style>
<div id="t1" class="t"><i id="a1" class="b">x</i>one</div>
<div id="t2" class="t">one<i id="a2" class="b">x</i></div>
<div id="t3" class="t"><i id="a3" class="b">x</i><i id="a4" class="b">y</i></div>
<div id="t4" class="t">one</div>
<div id="t5" class="t" style="border-spacing: 5px"><i id="a5" class="b">x</i>one</div>
<div id="t6" class="t" style="border-spacing: 5px"><i id="a6" class="b">x</i><i id="a7" class="b">y</i></div>
<div id="t7" class="t"><div id="r7" class="r"><i id="a8" class="b">x</i>one</div></div>
</body></html>)HTML");

    auto num = [&page](const std::string& expr) {
        return static_cast<float>(page.js.eval(expr).to_number());
    };
    auto assert_near = [](float got, float want, const char* what) {
        if (got < want - 0.01f || got > want + 0.01f) {
            std::cerr << what << ": got " << got << ", want " << want << "\n";
            assert(false);
        }
    };
    // `getBoundingClientRect` and not `offsetWidth`: every width here is a
    // fraction of a pixel and the offset is rounded to one.
    auto check = [&](const char* id, float w, float h, const char* parent,
                     float x, float y, float cw, float ch) {
        const std::string base = "document.getElementById('" + std::string(id) + "')";
        assert_near(num(base + ".getBoundingClientRect().width"), w, id);
        assert_near(num(base + ".getBoundingClientRect().height"), h, id);
        const std::string expr =
            "(function(){ var c = " + base + ", p = document.getElementById('" + parent + "');"
            " var cb = c.getBoundingClientRect(), pb = p.getBoundingClientRect();"
            " return [cb.left - pb.left, cb.top - pb.top, cb.width, cb.height]; })()";
        assert_near(num(expr + "[0]"), x, id);
        assert_near(num(expr + "[1]"), y, id);
        assert_near(num(expr + "[2]"), cw, id);
        assert_near(num(expr + "[3]"), ch, id);
    };

    // A block-level child and the text beside it share one cell: the table is
    // as wide as the text, and the block is as wide as the table and 12px high.
    check("a1", 18.0615f, 12, "t1", 0, 0, 18.0615f, 12);
    check("t1", 18.0615f, 24, "t1", 0, 0, 18.0615f, 24);
    // The same with the text first: the block is the second block in the cell.
    check("a2", 18.0615f, 12, "t2", 0, 12, 18.0615f, 12);
    check("t2", 18.0615f, 24, "t2", 0, 0, 18.0615f, 24);
    // Two blocks, one cell the width of a letter, stacked.
    check("t3", 6.0205f, 24, "t3", 0, 0, 6.0205f, 24);
    check("a3", 6.0205f, 12, "t3", 0, 0, 6.0205f, 12);
    check("a4", 6.0205f, 12, "t3", 0, 12, 6.0205f, 12);
    // The text alone is one anonymous cell of one anonymous row.
    check("t4", 18.0615f, 12, "t4", 0, 0, 18.0615f, 12);

    // One cell and not two: 5 + 12 + 12 + 5 is 34, where two anonymous rows
    // would be 39, and the block is in a cell the table's width and not a
    // column of its own.
    check("t5", 28.0615f, 34, "t5", 0, 0, 28.0615f, 34);
    check("a5", 18.0615f, 12, "t5", 5, 5, 18.0615f, 12);
    check("t6", 16.0205f, 34, "t6", 0, 0, 16.0205f, 34);
    check("a6", 6.0205f, 12, "t6", 5, 5, 6.0205f, 12);
    check("a7", 6.0205f, 12, "t6", 5, 17, 6.0205f, 12);

    // A `display: table-row` host takes the same fixup: its block-level child
    // and its text are one cell of the row, and the row is 24px high.
    check("r7", 18.0615f, 24, "t7", 0, 0, 18.0615f, 24);
    check("a8", 18.0615f, 12, "t7", 0, 0, 18.0615f, 12);
}
