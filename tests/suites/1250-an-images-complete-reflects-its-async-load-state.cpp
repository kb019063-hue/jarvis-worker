// Phase 1250, finding 1250: HTMLImageElement.prototype.complete tracks
// the asynchronous image request state (HTML §4.8.4.3 / §4.8.4.3.7) across
// active, windowless, parsed, cloned, imported, adopted, and fragment images,
// queues async load/error tasks, updates Window available_images, delays
// window.onload while active requests are pending, and keeps GC roots alive.
TEST(an_images_complete_reflects_its_async_load_state) {
    auto run_tasks = []() {
        EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(500));
    };
    auto expect = [](JsInterpreter& js, const char* what, const char* expr, const std::string& want) {
        const std::string got = js.eval(expr).to_string();
        if (got != want) {
            std::fprintf(stderr, "      [1250] %s\n        got:  %s\n        want: %s\n",
                         what, got.c_str(), want.c_str());
        }
        assert(got == want);
    };

    // Block 1: Parser-inserted active, template, windowless, adoption, importNode,
    // iframe, removed iframe, and document parser timing (pld + Chromium probes).
    {
        TestPage page(TestPage::WithUrl{});
        JsInterpreter& js = page.load(R"HTML(<!doctype html>
<body>
  <script>
    window.log1250 = [];
  </script>
  <img id="parsed_png" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAEUlEQVR4nGP4z8DwH4QZYAwAR8oH+WdZbrcAAAAASUVORK5CYII="
       onload="window.log1250.push('parsed_png:load')" onerror="window.log1250.push('parsed_png:error')">
  <img id="parsed_bad" src="data:image/png;base64,AAAA"
       onload="window.log1250.push('parsed_bad:load')" onerror="window.log1250.push('parsed_bad:error')">
  <img id="parsed_empty" src=""
       onload="window.log1250.push('parsed_empty:load')" onerror="window.log1250.push('parsed_empty:error')">
  <img id="parsed_none"
       onload="window.log1250.push('parsed_none:load')" onerror="window.log1250.push('parsed_none:error')">
  <img id="http_slow" src="http://127.0.0.1:1/never.png"
       onload="window.log1250.push('http:load')" onerror="window.log1250.push('http:error')">
  <template id="tpl"><img id="tpl_img" src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAEUlEQVR4nGP4z8DwH4QZYAwAR8oH+WdZbrcAAAAASUVORK5CYII="></template>
  <iframe id="fr" srcdoc="<img id='fimg' src='data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAEUlEQVR4nGP4z8DwH4QZYAwAR8oH+WdZbrcAAAAASUVORK5CYII='>"></iframe>
  <script>
    window.inlineSnap = [
      document.getElementById('parsed_png').complete,
      document.getElementById('parsed_bad').complete,
      document.getElementById('parsed_empty').complete,
      document.getElementById('parsed_none').complete,
      document.getElementById('http_slow').complete,
      document.getElementById('tpl').content.querySelector('img').complete
    ].join(',');
    document.addEventListener('DOMContentLoaded', function () {
      window.log1250.push('dcl:' + document.getElementById('parsed_png').complete +
        ',' + document.getElementById('http_slow').complete);
    });
    window.addEventListener('load', function () {
      window.log1250.push('winload:' + document.getElementById('http_slow').complete +
        ':' + document.getElementById('parsed_png').complete +
        ':' + document.getElementById('parsed_bad').complete);
    });
  </script>
</body>)HTML");

        expect(js, "inline script snapshot matches Chromium", "window.inlineSnap",
               "true,true,true,true,false,true");

        run_tasks();

        // http_slow must fire its error BEFORE window.onload runs and be complete===true inside window.onload.
        expect(js, "parse and load event order", "window.log1250.join('|')",
               "dcl:true,false|parsed_png:load|parsed_bad:error|parsed_empty:error|http:error|winload:true:true:true");

        // All parsed and windowless documents answer complete === true and natural 0x0 on windowless.
        js.eval(R"JS(
            var PNG = 'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAEUlEQVR4nGP4z8DwH4QZYAwAR8oH+WdZbrcAAAAASUVORK5CYII=';
            var PNG2 = 'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg==';
            var SVG2 = 'data:image/svg+xml,' + encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="2" height="2"><rect width="2" height="2" fill="red"/></svg>');
            var BAD = 'data:image/png;base64,AAAA';

            var tpl = document.getElementById('tpl');
            var tplCreated = tpl.content.ownerDocument.createElement('img');
            tplCreated.src = PNG2;

            var d1 = document.implementation.createHTMLDocument('d1');
            var d1Img = d1.createElement('img');
            var d1Ev = [];
            d1Img.onload = function () { d1Ev.push('load'); };
            d1Img.onerror = function () { d1Ev.push('error'); };
            d1Img.src = PNG2;

            var d1Bad = d1.createElement('img');
            d1Bad.src = BAD;

            var dp = new DOMParser().parseFromString('<img src="' + PNG2 + '"><img src="' + BAD + '">', 'text/html');
            var dpImgs = dp.querySelectorAll('img');

            var xdoc = document.implementation.createDocument('http://www.w3.org/1999/xhtml', 'html', null);
            var xImg = xdoc.createElementNS('http://www.w3.org/1999/xhtml', 'img');
            xImg.setAttribute('src', PNG2);
            xdoc.documentElement.appendChild(xImg);

            var noSrc1 = document.createElement('img');
            var noSrc2 = new Image();
            var fr = document.getElementById('fr');
            var frImg = fr.contentDocument.getElementById('fimg');
            var frBeforeRemove = frImg.complete;
            fr.remove();
            var frAfterRemove = frImg.complete;

            window.windowlessSync = [
              tpl.content.querySelector('img').complete,
              tplCreated.complete,
              d1Img.complete, d1Img.naturalWidth,
              d1Bad.complete,
              dpImgs[0].complete, dpImgs[1].complete,
              xImg.complete,
              noSrc1.complete, noSrc2.complete,
              frBeforeRemove, frAfterRemove
            ].join(',');
        )JS");
        run_tasks();
        expect(js, "windowless/inactive docs report complete===true, 0x0, and no events",
               "window.windowlessSync + ':' + d1Ev.join(',')",
               "true,true,true,0,true,true,true,true,true,true,true,true:");
    }

    // Block 2: Synchronous complete===false -> asynchronous true + load/error, available_images cache,
    // empty src="", removeAttribute("src"), srcset-only fallback, and rapid src replacement.
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var PNG = 'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAEUlEQVR4nGP4z8DwH4QZYAwAR8oH+WdZbrcAAAAASUVORK5CYII=';
            var PNG2 = 'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg==';
            var SVG2 = 'data:image/svg+xml,' + encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="2" height="2"><rect width="2" height="2" fill="blue"/></svg>');
            var BAD = 'data:image/png;base64,AAAA';

            var log = [];
            var iPng = new Image();
            iPng.onload = function () { log.push('png:load:' + iPng.complete + ':' + iPng.naturalWidth + 'x' + iPng.naturalHeight); };
            iPng.onerror = function () { log.push('png:error'); };
            iPng.src = PNG;
            var syncPng = iPng.complete;

            // Uncached URL while iPng is still loading must also start complete===false.
            var iPngPeer = new Image();
            iPngPeer.src = PNG;
            var syncPeer = iPngPeer.complete;

            var iBad = new Image();
            iBad.onerror = function () { log.push('bad:error:' + iBad.complete + ':' + iBad.naturalWidth); };
            iBad.src = BAD;
            var syncBad = iBad.complete;

            var iBlank = new Image();
            iBlank.onerror = function () { log.push('blank:error:' + iBlank.complete); };
            iBlank.src = '   ';
            var syncBlank = iBlank.complete;

            // Present empty src="" (no srcset): synchronous complete===true AND async error event.
            var iEmpty = new Image();
            iEmpty.onerror = function () { log.push('empty:error:' + iEmpty.complete); };
            iEmpty.src = '';
            var syncEmpty = iEmpty.complete;

            // Present empty src="" cancelled by removeAttribute('src') before task runs.
            var iEmptyCancel = new Image();
            iEmptyCancel.onerror = function () { log.push('cancel:error'); };
            iEmptyCancel.src = '';
            iEmptyCancel.removeAttribute('src');
            var syncEmptyCancel = iEmptyCancel.complete;

            // srcset-only fallback without src attribute.
            var iSrcset = new Image();
            iSrcset.onload = function () { log.push('srcset:load:' + iSrcset.complete); };
            iSrcset.srcset = PNG2 + ' 1x, ' + SVG2 + ' 2x';
            var syncSrcset = iSrcset.complete;

            // Rapid src changes: first URL must be superseded cleanly.
            var iRapid = new Image();
            iRapid.onload = function () { log.push('rapid:load:' + iRapid.complete); };
            iRapid.onerror = function () { log.push('rapid:error'); };
            iRapid.src = BAD;
            iRapid.src = SVG2;
            var syncRapid = iRapid.complete;

            // Microtask still sees complete === false for in-flight image.
            var microComplete = 'unset';
            Promise.resolve().then(function () { microComplete = String(iPng.complete); });

            window.syncChecks = [
              syncPng, syncPeer, syncBad, syncBlank, syncEmpty,
              syncEmptyCancel, syncSrcset, syncRapid
            ].join(',');
        )JS");
        run_tasks();
        expect(js, "sync checks on src/srcset/empty mutations", "window.syncChecks + '|' + microComplete",
               "false,false,false,false,true,true,false,false|false");
        expect(js, "async load/error transitions", "log.join('|')",
               "png:load:true:2x2|bad:error:true:0|blank:error:true|empty:error:true|srcset:load:true|rapid:load:true");

        // Second wave: available_images cache, setting src to empty/new/same, crossOrigin state-change rules,
        // and no infinite loop when onload assigns same crossOrigin value.
        js.eval(R"JS(
            log.length = 0;
            var cached = new Image();
            cached.onload = function () { log.push('cached:load'); };
            cached.src = PNG;
            var cachedSync = cached.complete;

            // Broken URLs do not enter available_images.
            var uncachedBad = new Image();
            uncachedBad.onerror = function () { log.push('uncachedBad:error'); };
            uncachedBad.src = BAD;
            var uncachedBadSync = uncachedBad.complete;

            // Already-loaded image: changing src to another available image stays complete===true + fires load;
            // changing src to an uncached image turns complete===false -> async complete===true.
            iPng.onload = function () { log.push('reused:load:' + iPng.complete); };
            iPng.src = SVG2;
            var toCachedSync = iPng.complete;

            // Same-URL self-assignment stays complete===true and queues async load.
            iPngPeer.onload = function () { log.push('self:load'); };
            iPngPeer.src = iPngPeer.src;
            var selfSync = iPngPeer.complete;

            // crossOrigin before src is a no-op; on loaded data: image, changing CORS state
            // keeps complete===true and fires load once (setting same state again does NOT re-fire).
            var iCors = new Image();
            iCors.crossOrigin = 'anonymous';
            var corsBeforeSrc = iCors.complete;
            var corsCount = 0;
            iCors.onload = function () {
              corsCount++;
              iCors.crossOrigin = 'anonymous'; // same state -> must not loop!
              if (corsCount === 2) {
                iCors.crossOrigin = 'use-credentials'; // state change -> fires 3rd load, then stops
              }
            };
            iCors.src = PNG; // initially NoCors? No, corsBeforeSrc already set Anonymous!
            var iCorsChange = new Image();
            var corsChangeEvents = 0;
            iCorsChange.onload = function () {
              corsChangeEvents++;
              iCorsChange.crossOrigin = 'anonymous';
            };
            iCorsChange.src = PNG;
        )JS");
        run_tasks();
        expect(js, "available_images and crossOrigin state machine",
               "[cachedSync,uncachedBadSync,toCachedSync,selfSync,corsBeforeSrc,corsCount,corsChangeEvents,iCorsChange.complete].join(',') + '|' + log.join('|')",
               "true,false,true,true,true,1,2,true|cached:load|uncachedBad:error|reused:load:true|self:load");

        // Loaded image set back to empty src="" turns complete===true sync + queues error,
        // and removeAttribute('src') turns complete===true sync + no events.
        js.eval(R"JS(
            log.length = 0;
            cached.onload = function () { log.push('unexpected:load'); };
            cached.onerror = function () { log.push('cleared_empty:error:' + cached.complete); };
            cached.src = '';
            var clearedEmptySync = cached.complete;

            iPngPeer.onload = function () { log.push('unexpected2:load'); };
            iPngPeer.onerror = function () { log.push('unexpected2:error'); };
            iPngPeer.removeAttribute('src');
            var removedSrcSync = iPngPeer.complete;
        )JS");
        run_tasks();
        expect(js, "clearing src on loaded image",
               "clearedEmptySync + ',' + removedSrcSync + '|' + log.join('|')",
               "true,true|cleared_empty:error:true");
    }

    // Block 3: Fragments (innerHTML, insertAdjacentHTML, Range.createContextualFragment, ShadowRoot.innerHTML),
    // adoptNode active<->windowless, importNode, cloneNode (cached & while-loading), and GC root retention.
    {
        TestPage page;
        JsInterpreter& js = page.js;
        js.eval(R"JS(
            var PNG_A = 'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAEUlEQVR4nGP4z8DwH4QZYAwAR8oH+WdZbrcAAAAASUVORK5CYII=';
            var PNG_B = 'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mP8z8BQDwAEhQGAhKmMIQAAAABJRU5ErkJggg==';
            var PNG_C = 'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAMAAAACCAIAAAASFvFNAAAAD0lEQVR4nGNg+M8ARXAWADvYBfuy4lFgAAAAAElFTkSuQmCC';
            var SVG_D = 'data:image/svg+xml,' + encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="3" height="2"><rect width="3" height="2" fill="green"/></svg>');
            var SVG_E = 'data:image/svg+xml,' + encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" width="4" height="2"><rect width="4" height="2" fill="navy"/></svg>');

            var ev = [];
            // Disconnected div.innerHTML
            var detDiv = document.createElement('div');
            detDiv.innerHTML = '<img id="m1" src="' + PNG_A + '">';
            var m1 = detDiv.querySelector('img');
            m1.onload = function () { ev.push('m1'); };
            var syncM1 = m1.complete;

            // insertAdjacentHTML + Range.createContextualFragment + ShadowRoot.innerHTML
            var host = document.createElement('div');
            host.insertAdjacentHTML('beforeend', '<img src="' + PNG_B + '">');
            var m2 = host.querySelector('img');
            m2.onload = function () { ev.push('m2'); };
            var syncM2 = m2.complete;

            var range = document.createRange();
            range.selectNodeContents(document.body);
            var frag = range.createContextualFragment('<img src="' + PNG_C + '">');
            var m3 = frag.querySelector('img');
            m3.onload = function () { ev.push('m3'); };
            var syncM3 = m3.complete;

            var shHost = document.createElement('div');
            var sh = shHost.attachShadow({ mode: 'open' });
            sh.innerHTML = '<img src="' + SVG_D + '">';
            var m4 = sh.querySelector('img');
            m4.onload = function () { ev.push('m4'); };
            var syncM4 = m4.complete;

            // Template innerHTML must stay inert
            var tpl2 = document.createElement('template');
            tpl2.innerHTML = '<img src="' + SVG_E + '">';
            var tplImg = tpl2.content.querySelector('img');
            tplImg.onload = function () { ev.push('tpl:unexpected'); };
            var syncTpl2 = tplImg.complete;

            // importNode & adoptNode from windowless to active
            var d1 = document.implementation.createHTMLDocument('w');
            var w1 = d1.createElement('img');
            w1.src = SVG_E;
            var imp1 = document.importNode(w1, true);
            imp1.onload = function () { ev.push('imp1'); };
            var syncImp1 = imp1.complete;

            var w2 = d1.createElement('img');
            w2.setAttribute('src', 'http://127.0.0.1:1/adopt.png');
            document.adoptNode(w2);
            w2.onerror = function () { ev.push('adopt_in:error'); };
            var syncAdoptIn = w2.complete;

            // Pending load cancelled when adopted OUT to windowless document
            var pOut = new Image();
            pOut.onload = function () { ev.push('pOut:unexpected'); };
            pOut.onerror = function () { ev.push('pOut:err_unexpected'); };
            pOut.src = 'http://127.0.0.1:1/out.png';
            var syncOutBefore = pOut.complete;
            d1.adoptNode(pOut);
            var syncOutAfter = pOut.complete;

            // Drop strong JS reference to a pending Image and collect garbage repeatedly.
            var gcFired = false;
            (function () {
                var orphan = new Image();
                orphan.onload = function () { gcFired = orphan.complete && orphan.naturalWidth === 2; };
                orphan.src = PNG_A;
            })();
            gc();
            gc();
        )JS");
        run_tasks();
        expect(js, "fragment sync complete values",
               "[syncM1,syncM2,syncM3,syncM4,syncTpl2,syncImp1,syncAdoptIn,syncOutBefore,syncOutAfter].join(',')",
               "false,false,false,false,true,false,false,false,true");
        expect(js, "fragment/adopt/import/GC async completion",
               "ev.join(',') + '|gc=' + gcFired",
               "m1,m2,m3,m4,imp1,adopt_in:error|gc=true");

        // cloneNode cached vs cloneNode while loading (PNG_B is now cached, uncached URL stays Loading)
        js.eval(R"JS(
            var cachedImg = new Image();
            cachedImg.src = PNG_B; // cached in available_images
            var cloneCached = cachedImg.cloneNode(true);

            var loadingImg = new Image();
            loadingImg.src = 'http://127.0.0.1:1/clone.png';
            var cloneLoading = loadingImg.cloneNode(true);
            var cloneEv = [];
            loadingImg.onerror = function () { cloneEv.push('orig'); };
            cloneLoading.onerror = function () { cloneEv.push('clone'); };
            window.cloneSync = [cachedImg.complete, cloneCached.complete, loadingImg.complete, cloneLoading.complete].join(',');
        )JS");
        run_tasks();
        expect(js, "cloneNode cached vs while-loading",
               "window.cloneSync + '|' + cloneEv.join(',') + '|after=' + loadingImg.complete + ',' + cloneLoading.complete",
               "true,true,false,false|orig,clone|after=true,true");
    }
}
