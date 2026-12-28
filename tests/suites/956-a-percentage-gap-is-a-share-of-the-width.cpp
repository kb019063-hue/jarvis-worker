// Phase 956, finding 956: a flex container's percentage `gap` is a share
// of its width, and an item of a flex container that is itself a flex
// item is stretched to it.
//
// Box Alignment 3 §8.3 resolves a percentage gap against the content box
// in the gap's own axis: `gap: 5%` of a container 400px wide is 20px in
// both references, where this engine sent the raw number `parse_length`
// had to leave behind — 5px, as if of 100. And a flex item that is
// itself a flex container is laid out at its hypothetical size first, so
// without a re-flow at the stretched size its own items read the height
// 0 that an auto height gave it: Chromium's `#c` below is 20 tall, this
// engine's was 0. Both boxes were measured against Chromium 158 on
// 8 December 2026 (row 89 of the table).
TEST(a_percentage_gap_is_a_share_of_the_width_and_a_nested_item_is_stretched) {
    using namespace litebird;

    TestPage page;
    const std::string result = page.js.eval(R"JS(
        (function () {
            var out = [];
            function rect(el, origin) {
                var r = el.getBoundingClientRect();
                return [r.left - origin.left, r.top - origin.top,
                        r.width, r.height].map(Math.round).join(' ');
            }

            // `gap: 5%` of the 400px container is 20px, so the second
            // 50px item starts at 70; a `5px` gap is still 5.
            var wrap = document.createElement('div');
            wrap.style.width = '400px';
            var flex = document.createElement('div');
            flex.style.display = 'flex';
            flex.style.height = '20px';
            flex.style.gap = '5%';
            var a = document.createElement('div');
            a.style.width = '50px';
            var b = document.createElement('div');
            b.id = 'b';
            b.style.width = '50px';
            flex.appendChild(a);
            flex.appendChild(b);
            wrap.appendChild(flex);
            document.body.appendChild(wrap);
            out.push(rect(b, flex.getBoundingClientRect()));

            var wrap2 = document.createElement('div');
            wrap2.style.width = '400px';
            var flex2 = document.createElement('div');
            flex2.style.display = 'flex';
            flex2.style.height = '20px';
            var inner = document.createElement('div');
            inner.style.display = 'flex';
            inner.style.width = '200px';
            var c = document.createElement('div');
            c.id = 'c';
            c.style.marginLeft = '10%';
            c.style.width = '20px';
            inner.appendChild(c);
            flex2.appendChild(inner);
            wrap2.appendChild(flex2);
            document.body.appendChild(wrap2);
            // The inner container is stretched to 20px, and `#c` is
            // stretched to it in turn: 20 left (10% of 200), 20 tall.
            out.push(rect(c, inner.getBoundingClientRect()));
            out.push(rect(inner, flex2.getBoundingClientRect()));

            var wrap3 = document.createElement('div');
            wrap3.style.width = '400px';
            var flex3 = document.createElement('div');
            flex3.style.display = 'flex';
            flex3.style.height = '20px';
            flex3.style.gap = '5px';
            var a3 = document.createElement('div');
            a3.style.width = '50px';
            var b3 = document.createElement('div');
            b3.style.width = '50px';
            flex3.appendChild(a3);
            flex3.appendChild(b3);
            wrap3.appendChild(flex3);
            document.body.appendChild(wrap3);
            out.push(rect(b3, flex3.getBoundingClientRect()));

            return out.join('|');
        })()
    )JS").to_string();
    assert(result ==
           "70 0 50 20"
           "|20 0 20 20"
           "|0 0 200 20"
           "|55 0 50 20");
}
