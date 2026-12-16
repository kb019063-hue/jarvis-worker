// Phase 1118, finding 1118: a <template>'s content belongs to its owner's
// associated inert template document across every HTML/XML/DOM entry point,
// and an <img> in a windowless document never loads or paints.
TEST(a_templates_content_has_its_own_document) {
    TestPage page(TestPage::WithUrl{});
    JsInterpreter& js = page.load(R"HTML(<!doctype html>
<head>
  <template id="head_tpl"><span id="head_span">h</span></template>
</head>
<body>
  <template id="t1"><img id="ti_markup" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAFklEQVR4nAXBAQEAAACAEP9PFyIJhQZA0Qb6h/GnRgAAAABJRU5ErkJggg=="><img id="ti_script"><template id="t_nested"><img id="ti_nested"><template id="t_deep"><span id="s_deep">d</span></template></template></template>
  <template id="t2"><x-inert-1118 id="xin"></x-inert-1118></template>
  <template id="t_move_out"><img id="ti_move_out" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAFklEQVR4nAXBAQEAAACAEP9PFyIJhQZA0Qb6h/GnRgAAAABJRU5ErkJggg=="></template>
  <template id="t_import_out"><img id="ti_import_out" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAFklEQVR4nAXBAQEAAACAEP9PFyIJhQZA0Qb6h/GnRgAAAABJRU5ErkJggg=="></template>
  <select id="sel"><button><selectedcontent id="selc"></selectedcontent></button><option value="1"><template id="opt_tpl"><img id="opt_img"></template>Opt</option></select>
  <iframe id="fr1" srcdoc="<!doctype html><template id='ft1'><img id='fi1'></template><body></body>"></iframe>
  <iframe id="fr2" srcdoc="<body></body>"></iframe>
  <div id="host"></div>
</body>)HTML");

    // 1. Parsed <template> identity, sharing, idempotence, nesting, and inertness.
    js.eval(R"JS(
        var PNG = 'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAFklEQVR4nAXBAQEAAACAEP9PFyIJhQZA0Qb6h/GnRgAAAABJRU5ErkJggg==';
        var HTMLNS = 'http://www.w3.org/1999/xhtml';
        var SVGNS = 'http://www.w3.org/2000/svg';
        var inertUpgraded = 0;
        class XInert1118 extends HTMLElement {
            constructor() { super(); inertUpgraded++; }
        }
        customElements.define('x-inert-1118', XInert1118);

        var TDoc = document.createElement('template').content.ownerDocument;
        var headTpl = document.getElementById('head_tpl');
        var t1 = document.getElementById('t1');
        var t2 = document.getElementById('t2');
        var tn = t1.content.getElementById('t_nested');
        var td = tn.content.getElementById('t_deep');
    )JS");
    assert(js.eval("TDoc !== document").is_truthy());
    assert(js.eval("headTpl.ownerDocument === document && headTpl.content.ownerDocument === TDoc").is_truthy());
    assert(js.eval("headTpl.content.firstChild.ownerDocument === TDoc").is_truthy());
    assert(js.eval("t1.ownerDocument === document && t1.content.ownerDocument === TDoc").is_truthy());
    assert(js.eval("t2.content.ownerDocument === TDoc").is_truthy());
    assert(js.eval("t1.content.getElementById('ti_markup').ownerDocument === TDoc").is_truthy());
    assert(js.eval("tn.ownerDocument === TDoc && tn.content.ownerDocument === TDoc").is_truthy());
    assert(js.eval("td.ownerDocument === TDoc && td.content.ownerDocument === TDoc").is_truthy());
    assert(js.eval("td.content.firstChild.ownerDocument === TDoc").is_truthy());
    assert(js.eval("TDoc.createElement('template').content.ownerDocument === TDoc").is_truthy());
    assert(js.eval("TDoc.contentType === 'text/html' && TDoc.compatMode === 'CSS1Compat'").is_truthy());
    assert(js.eval("TDoc.URL === 'about:blank' && TDoc.defaultView === null && TDoc.location === null").is_truthy());
    assert(js.eval("TDoc.doctype === null && TDoc.documentElement === null").is_truthy());
    assert(js.eval("TDoc.createElement('DIV').tagName === 'DIV'").is_truthy());
    assert(js.eval("inertUpgraded === 0 && !(t2.content.firstChild instanceof XInert1118)").is_truthy());
    assert(js.eval("document.importNode(t2.content.firstChild, true) instanceof XInert1118").is_truthy());

    // 2. Quirks mode, XML/XHTML/SVG, DOMParser, new Document(), and document.cloneNode(true).
    assert(js.eval(R"JS(
        var DQ = new DOMParser().parseFromString('<template id="qt"><img id="qi"></template>', 'text/html');
        var QTDoc = DQ.getElementById('qt').content.ownerDocument;
        DQ.compatMode === 'BackCompat' && QTDoc.compatMode === 'CSS1Compat' &&
            QTDoc.contentType === 'text/html' && QTDoc !== DQ &&
            DQ.getElementById('qt').content.firstChild.ownerDocument === QTDoc
    )JS").is_truthy());

    assert(js.eval(R"JS(
        [document.implementation.createDocument(null, 'r', null),
         document.implementation.createDocument(HTMLNS, 'html', null),
         document.implementation.createDocument(SVGNS, 'svg', null),
         new Document()].every(function (xd) {
            var xt = xd.createElementNS(HTMLNS, 'template');
            var xtd = xt.content.ownerDocument;
            return xtd !== xd && xtd !== TDoc && xtd.contentType === 'application/xml' &&
                   xtd.compatMode === 'CSS1Compat' && xtd.createElement('DIV').tagName === 'DIV' &&
                   xtd.createElementNS(HTMLNS, 'template').content.ownerDocument === xtd;
        })
    )JS").is_truthy());

    assert(js.eval(R"JS(
        ['text/xml', 'application/xml', 'application/xhtml+xml', 'image/svg+xml'].every(function (mime) {
            var xd = new DOMParser().parseFromString('<r><template xmlns="http://www.w3.org/1999/xhtml"><template><span/></template></template></r>', mime);
            var xt = xd.querySelector('template');
            var xtd = xt.content.ownerDocument;
            var inner = xt.content.firstChild;
            return xtd !== xd && xtd.contentType === 'application/xml' &&
                   inner.ownerDocument === xtd && inner.content.ownerDocument === xtd &&
                   inner.content.firstChild.ownerDocument === xtd;
        })
    )JS").is_truthy());

    assert(js.eval(R"JS(
        var docClone = document.cloneNode(true);
        var dcTpl = docClone.getElementById('t1');
        var dcTDoc = dcTpl.content.ownerDocument;
        dcTpl.ownerDocument === docClone && dcTDoc !== docClone && dcTDoc !== TDoc &&
            dcTDoc === docClone.createElement('template').content.ownerDocument &&
            dcTpl.content.firstChild.ownerDocument === dcTDoc &&
            dcTpl.content.getElementById('t_nested').content.ownerDocument === dcTDoc
    )JS").is_truthy());

    // 3. Fragment parsing doors: innerHTML, template.innerHTML, insertAdjacentHTML,
    //    Range.createContextualFragment, shadowRoot.innerHTML, and <selectedcontent>.
    assert(js.eval(R"JS(
        var fragHost = document.createElement('div');
        fragHost.innerHTML = '<template><img><template><span></span></template></template>';
        var tplInner = document.createElement('template');
        tplInner.innerHTML = '<img><template><span></span></template>';
        var adjHost = document.createElement('div');
        adjHost.insertAdjacentHTML('beforeend', '<template><img></template>');
        var rng = document.createRange();
        rng.selectNodeContents(document.body);
        var rcf = rng.createContextualFragment('<template><img></template>');
        var shHost = document.createElement('div');
        var sh = shHost.attachShadow({ mode: 'open' });
        sh.innerHTML = '<template><img></template>';
        var selcTpl = document.getElementById('selc').querySelector('template');

        fragHost.firstChild.ownerDocument === document &&
            fragHost.firstChild.content.ownerDocument === TDoc &&
            fragHost.firstChild.content.firstChild.ownerDocument === TDoc &&
            fragHost.firstChild.content.lastChild.content.ownerDocument === TDoc &&
            fragHost.firstChild.content.lastChild.content.firstChild.ownerDocument === TDoc &&
            tplInner.content.ownerDocument === TDoc &&
            tplInner.content.firstChild.ownerDocument === TDoc &&
            tplInner.content.lastChild.ownerDocument === TDoc &&
            tplInner.content.lastChild.content.ownerDocument === TDoc &&
            tplInner.content.lastChild.content.firstChild.ownerDocument === TDoc &&
            adjHost.firstChild.content.ownerDocument === TDoc &&
            adjHost.firstChild.content.firstChild.ownerDocument === TDoc &&
            rcf.firstChild.content.ownerDocument === TDoc &&
            rcf.firstChild.content.firstChild.ownerDocument === TDoc &&
            sh.firstChild.content.ownerDocument === TDoc &&
            sh.firstChild.content.firstChild.ownerDocument === TDoc &&
            selcTpl.ownerDocument === document &&
            selcTpl.content.ownerDocument === TDoc &&
            selcTpl.content.firstChild.ownerDocument === TDoc
    )JS").is_truthy());

    // 4. cloneNode, importNode, adoptNode, and custom element adoptedCallback order.
    assert(js.eval(R"JS(
        var D1 = document.implementation.createHTMLDocument('');
        var D1_TDoc = D1.createElement('template').content.ownerDocument;
        var cShallow = t1.cloneNode(false), cDeep = t1.cloneNode(true);
        var impShallow = D1.importNode(t1, false), impDeep = D1.importNode(t1, true);

        cShallow.ownerDocument === document && cShallow.content.ownerDocument === TDoc &&
            cShallow.content.childNodes.length === 0 &&
            cDeep.ownerDocument === document && cDeep.content.ownerDocument === TDoc &&
            cDeep.content.firstChild.ownerDocument === TDoc &&
            cDeep.content.lastChild.content.ownerDocument === TDoc &&
            impShallow.ownerDocument === D1 && impShallow.content.ownerDocument === D1_TDoc &&
            impShallow.content.childNodes.length === 0 &&
            impDeep.ownerDocument === D1 && impDeep.content.ownerDocument === D1_TDoc &&
            impDeep.content.firstChild.ownerDocument === D1_TDoc &&
            impDeep.content.lastChild.content.ownerDocument === D1_TDoc
    )JS").is_truthy());

    assert(js.eval(R"JS(
        var adoptSeq = [];
        function defAdopt(tag, label) {
            customElements.define(tag, class extends HTMLElement {
                adoptedCallback(o, n) {
                    var on = o === document ? 'doc' : o === TDoc ? 'TDoc' : o === D1 ? 'D1' : o === D1_TDoc ? 'D1_TDoc' : 'other';
                    var nn = n === document ? 'doc' : n === TDoc ? 'TDoc' : n === D1 ? 'D1' : n === D1_TDoc ? 'D1_TDoc' : 'other';
                    adoptSeq.push(label + ':' + on + '->' + nn + ':' + (this.ownerDocument === n));
                }
            });
        }
        defAdopt('x-ad-outer', 'outer');
        defAdopt('x-ad-shadow', 'shadow');
        defAdopt('x-ad-tpl1', 'tpl1');
        defAdopt('x-ad-tpl2', 'tpl2');
        defAdopt('x-ad-after', 'after');
        var adOuter = document.createElement('x-ad-outer');
        adOuter.attachShadow({ mode: 'open' }).appendChild(document.createElement('x-ad-shadow'));
        var adTpl1 = document.createElement('template');
        var adIn1 = document.createElement('x-ad-tpl1');
        var adTpl2 = document.createElement('template');
        var adIn2 = document.createElement('x-ad-tpl2');
        adTpl2.content.appendChild(adIn2);
        adTpl1.content.appendChild(adIn1);
        adTpl1.content.appendChild(adTpl2);
        adOuter.appendChild(adTpl1);
        adOuter.appendChild(document.createElement('x-ad-after'));
        adoptSeq.length = 0;
        D1.adoptNode(adOuter);
        adoptSeq.join(',') ===
            'outer:doc->D1:true,shadow:doc->D1:true,tpl1:TDoc->D1_TDoc:true,tpl2:TDoc->D1_TDoc:true,after:doc->D1:true' &&
            adTpl1.ownerDocument === D1 && adTpl1.content.ownerDocument === D1_TDoc &&
            adTpl2.ownerDocument === D1_TDoc && adTpl2.content.ownerDocument === D1_TDoc
    )JS").is_truthy());

    // 5. GC wrapper preservation: TDoc's JS wrapper survives GC while its host Document lives.
    js.eval("TDoc.expando1118 = 'kept'; TDoc = null;");
    Heap::default_heap().collect_garbage();
    assert(js.eval("document.createElement('template').content.ownerDocument.expando1118 === 'kept'").is_truthy());
    js.eval("var TDoc = document.createElement('template').content.ownerDocument;");

    // 6. drawImage Web IDL overload & numeric argument conversion on windowless <img>.
    assert(js.eval(R"JS(
        var wImg = D1.createElement('img');
        wImg.src = PNG;
        var cv = document.createElement('canvas'); cv.width = 4; cv.height = 4;
        var cx = cv.getContext('2d');
        var oc = new OffscreenCanvas(4, 4);
        var ox = oc.getContext('2d');
        [cx, ox].every(function (x) {
            var badCounts = [0, 1, 2, 4, 6, 7, 8].every(function (n) {
                var a = [];
                for (var j = 0; j < n; j++) a.push(j === 0 ? wImg : 0);
                try { x.drawImage.apply(x, a); return false; } catch (e) { return e.name === 'TypeError'; }
            });
            var convOk = [3, 5, 9, 10].every(function (n) {
                var want = n >= 9 ? 8 : n - 1;
                var seen = 0;
                var a = [wImg];
                for (var j = 1; j < n; j++) {
                    (function (idx) {
                        a.push({ valueOf: function () { seen++; if (idx === want) throw new RangeError('stop'); return 1; } });
                    })(j);
                }
                try { x.drawImage.apply(x, a); return false; }
                catch (e) { return e.name === 'RangeError' && seen === want; }
            });
            return badCounts && convOk;
        })
    )JS").is_truthy());

    // 7. Windowless vs window-bearing image loading across drawImage (3/5/9-arg),
    //    OffscreenCanvas, createPattern, createImageBitmap, and LayoutTree.
    js.eval(R"JS(
        var D2 = new DOMParser().parseFromString('<body><img id="dp" src="' + PNG + '"></body>', 'text/html');
        var DX = document.implementation.createDocument(null, 'r', null);
        var DN = new Document();
        var DC = document.cloneNode(false);
        var FR1 = document.getElementById('fr1');
        var FR2 = document.getElementById('fr2');

        function mk(doc) { var i = doc.createElement('img'); i.src = PNG; return i; }
        t1.content.getElementById('ti_script').src = PNG;
        tn.content.getElementById('ti_nested').src = PNG;
        FR1.contentDocument.body.innerHTML = '<template id="ft1"><img id="fi1"></template>';
        FR1.contentDocument.getElementById('ft1').content.firstChild.src = PNG;

        var movedOut = document.getElementById('t_move_out').content.firstChild;
        document.getElementById('host').appendChild(movedOut);
        var importedOut = document.importNode(document.getElementById('t_import_out').content, true).firstChild;
        var movedToTpl = mk(document);
        t1.content.appendChild(movedToTpl);
        var adoptedToD1 = mk(document);
        D1.adoptNode(adoptedToD1);
        var frRemovedImg = mk(FR2.contentDocument);
        FR2.remove();

        var windowlessImgs = [
            t1.content.getElementById('ti_markup'),
            t1.content.getElementById('ti_script'),
            tn.content.getElementById('ti_nested'),
            mk(TDoc),
            (function () { var d = document.createElement('div'); d.innerHTML = '<template><img src="' + PNG + '"></template>'; return d.firstChild.content.firstChild; })(),
            mk(D1),
            D2.getElementById('dp'),
            mk(D2),
            (function () { var i = DX.createElementNS(HTMLNS, 'img'); i.src = PNG; return i; })(),
            (function () { var i = DN.createElementNS(HTMLNS, 'img'); i.src = PNG; return i; })(),
            (function () { var i = DC.createElementNS(HTMLNS, 'img'); i.src = PNG; return i; })(),
            movedToTpl,
            adoptedToD1,
            FR1.contentDocument.getElementById('ft1').content.getElementById('fi1')
        ];
        var loadedImgs = [
            mk(document),
            (function () { var i = new Image(); i.src = PNG; return i; })(),
            movedOut,
            importedOut,
            frRemovedImg
        ];

        function checkSource(img, expectLoaded) {
            var c3 = document.createElement('canvas'); c3.width = 2; c3.height = 2; var x3 = c3.getContext('2d'); x3.drawImage(img, 0, 0);
            var c5 = document.createElement('canvas'); c5.width = 2; c5.height = 2; var x5 = c5.getContext('2d'); x5.drawImage(img, 0, 0, 2, 2);
            var c9 = document.createElement('canvas'); c9.width = 2; c9.height = 2; var x9 = c9.getContext('2d'); x9.drawImage(img, 0, 0, 2, 2, 0, 0, 2, 2);
            var oc = new OffscreenCanvas(2, 2); var ox = oc.getContext('2d'); ox.drawImage(img, 0, 0);
            var wantA = expectLoaded ? 255 : 0;
            if (x3.getImageData(0, 0, 1, 1).data[3] !== wantA) return false;
            if (x5.getImageData(0, 0, 1, 1).data[3] !== wantA) return false;
            if (x9.getImageData(0, 0, 1, 1).data[3] !== wantA) return false;
            if (ox.getImageData(0, 0, 1, 1).data[3] !== wantA) return false;

            for (var r of ['repeat', 'no-repeat', '', null]) {
                var pc = document.createElement('canvas'); pc.width = 2; pc.height = 2; var px = pc.getContext('2d');
                var p = px.createPattern(img, r);
                var poc = new OffscreenCanvas(2, 2); var pox = poc.getContext('2d');
                var op = pox.createPattern(img, r);
                if (!expectLoaded) {
                    if (p !== null || op !== null) return false;
                } else {
                    if (!p || !op) return false;
                    px.fillStyle = p; px.fillRect(0, 0, 2, 2);
                    pox.fillStyle = op; pox.fillRect(0, 0, 2, 2);
                    if (px.getImageData(0, 0, 1, 1).data[0] !== 255 || pox.getImageData(0, 0, 1, 1).data[0] !== 255) return false;
                }
            }
            var bad1 = false, bad2 = false;
            try { x3.createPattern(img, 'bogus'); } catch (e) { bad1 = e.name === 'SyntaxError'; }
            try { ox.createPattern(img, 'bogus'); } catch (e) { bad2 = e.name === 'SyntaxError'; }
            return bad1 && bad2;
        }

        var bitmapLog = [];
        Promise.all(
            windowlessImgs.map(function (i) {
                return createImageBitmap(i).then(function () { return 'unexpected'; }, function (e) { return e.name; });
            }).concat(loadedImgs.map(function (i) {
                return createImageBitmap(i).then(function (b) { return b.width + 'x' + b.height; }, function (e) { return 'err:' + e.name; });
            }))
        ).then(function (res) { bitmapLog = res; });
    )JS");

    assert(js.eval("windowlessImgs.every(function (i) { return checkSource(i, false); })").is_truthy());
    assert(js.eval("loadedImgs.every(function (i) { return checkSource(i, true); })").is_truthy());
    EventLoop::default_loop().run_microtasks();
    assert(js.eval("bitmapLog.length === windowlessImgs.length + loadedImgs.length").is_truthy());
    assert(js.eval("bitmapLog.slice(0, windowlessImgs.length).every(function (s) { return s === 'InvalidStateError'; })").is_truthy());
    assert(js.eval("bitmapLog.slice(windowlessImgs.length).every(function (s) { return s === '2x2'; })").is_truthy());

    // 8. C++ LayoutTree directly over a windowless Document vs a normal Document.
    {
        const char* markup =
            "<!doctype html><body><img id='im' src='data:image/png;base64,"
            "iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAFklEQVR4nAXBAQEAAACAEP9PFyIJhQZA0Qb6h/GnRgAAAABJRU5ErkJggg=='></body>";
        std::function<const LayoutBox*(const LayoutBox*)> find_img = [&](const LayoutBox* box) -> const LayoutBox* {
            if (!box) return nullptr;
            if (box->box_type == BoxType::ImageNode) return box;
            for (const auto& child : box->children) {
                if (const LayoutBox* hit = find_img(child.get())) return hit;
            }
            return nullptr;
        };

        HtmlParser parser;
        auto windowless_doc = parser.parse(markup);
        windowless_doc->set_windowless(true);
        StyleResolver resolver;
        auto windowless_root = LayoutTree::build(windowless_doc, resolver, 200.0f, 100.0f);
        const LayoutBox* windowless_img = find_img(windowless_root.get());
        assert(windowless_img != nullptr);
        assert(windowless_img->image == nullptr);
        assert(windowless_img->dimensions.content.width == 0.0f && windowless_img->dimensions.content.height == 0.0f);

        auto normal_doc = parser.parse(markup);
        auto normal_root = LayoutTree::build(normal_doc, resolver, 200.0f, 100.0f);
        const LayoutBox* normal_img = find_img(normal_root.get());
        assert(normal_img != nullptr);
        assert(normal_img->image != nullptr);
        assert(normal_img->dimensions.content.width == 2.0f && normal_img->dimensions.content.height == 2.0f);
    }
}
