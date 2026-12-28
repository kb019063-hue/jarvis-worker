// Phase 1227, finding 1227: an image's used size is what getComputedStyle
// reads when it is inline (the line's fragment rule had excluded it), and an
// image's auto horizontal margin reads back as the length the browser gives
// it: 80px in a block, 0px inline or floated. Chromium 158 gives the same answers
// (.scratch-1026/probe*.chrome). Open, and not asserted here: an auto margin of
// an absolutely positioned or flex-item picture, and a block <div>'s auto margins.
TEST(image_takes_its_used_size_and_auto_margins) {
    using namespace litebird;
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.js;
    js.load_page("<!doctype html><html><head><meta charset=\"utf-8\"><style>body{margin:0;font-size:0;line-height:0}</style></head><body>"
                 "<div style=\"width:200px\"><img id=a src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" width=\"30\"></div>"
                 "<div style=\"width:200px\"><img id=b src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"height:30px\"></div>"
                 "<div style=\"width:200px\"><img id=c src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"width:50%\"></div>"
                 "<div style=\"width:200px\"><img id=d src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"max-width:20px\"></div>"
                 "<div style=\"width:200px\"><img id=e src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"display:block;margin-left:auto;margin-right:auto\"></div>"
                 "<div style=\"width:200px\"><img id=f src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"width:30px;height:auto\"></div>"
                 "<div style=\"width:200px\"><img id=g src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"margin-left:auto;margin-right:auto\"></div>"
                 "<div style=\"width:200px\"><img id=h src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"float:left;margin-left:auto;margin-right:auto\"></div>"
                 "<div style=\"width:200px\"><img id=i src=\"data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACgAAAAUCAIAAABwJOjsAAAAJElEQVR4nO3NMQ0AAAwEofdvupVxCwk7uy3RrGKxWCwWi8WJB336HQ594lo5AAAAAElFTkSuQmCC\" style=\"display:block;margin-left:auto;margin-right:auto;width:30%\"></div>"
                 "</body></html>");
    js.notify_document_loaded();
    js.eval(R"JS(
        var failures = [];
        function eq(label, got, want) {
            if (String(got) !== String(want)) failures.push(label + ': ' + got + ' != ' + want);
        }
        function box(id) { return document.getElementById(id); }
        // Chromium 158 values (the probes of Phase 1227).
        eq('a rect', box('a').getBoundingClientRect().width + 'x' + box('a').getBoundingClientRect().height, '30x15');
        eq('a css', getComputedStyle(box('a')).width + ' ' + getComputedStyle(box('a')).height, '30px 15px');
        eq('b css', getComputedStyle(box('b')).width + ' ' + getComputedStyle(box('b')).height, '60px 30px');
        eq('c css', getComputedStyle(box('c')).width + ' ' + getComputedStyle(box('c')).height, '100px 50px');
        eq('d css', getComputedStyle(box('d')).width + ' ' + getComputedStyle(box('d')).height, '20px 10px');
        eq('e css', getComputedStyle(box('e')).width + ' ' + getComputedStyle(box('e')).height, '40px 20px');
        eq('e left', box('e').getBoundingClientRect().left, 80);
        eq('e margin-left', getComputedStyle(box('e')).marginLeft, '80px');
        eq('e margin-right', getComputedStyle(box('e')).marginRight, '80px');
        eq('f css', getComputedStyle(box('f')).width + ' ' + getComputedStyle(box('f')).height, '30px 15px');
        eq('g inline margin', getComputedStyle(box('g')).marginLeft + ' ' + getComputedStyle(box('g')).marginRight, '0px 0px');
        eq('h float margin', getComputedStyle(box('h')).marginLeft + ' ' + getComputedStyle(box('h')).marginRight, '0px 0px');
        eq('i css', getComputedStyle(box('i')).width + ' ' + getComputedStyle(box('i')).height, '60px 30px');
        eq('i margin-left', getComputedStyle(box('i')).marginLeft, '70px');
        eq('natural', box('e').naturalWidth + 'x' + box('e').naturalHeight, '40x20');
    )JS");
    auto failures = js.eval("failures.join('; ')").to_string();
    if (!failures.empty()) std::fprintf(stderr, "FAILURES: %s\n", failures.c_str());
    if (!failures.empty()) std::abort();
}
