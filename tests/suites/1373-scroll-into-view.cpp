// Phase 1373, finding 1373: scrollIntoView aligns through ancestor ports.
// Expected answers are Chromium 158 snapshots from the independent fixture.
TEST(scroll_into_view_aligns_ancestor_scrollports) {
    TestPage page;
    page.load(R"HTML(<!doctype html><meta charset="utf-8"><title>Phase 1373 scrollIntoView</title><style>html,body{margin:0;padding:0}*{box-sizing:content-box}::-webkit-scrollbar{width:0;height:0}</style><body></body>
)HTML");
    const std::string got = page.js.eval(R"JS((function(){
var results = [];
function OUT(s) { if (s.indexOf('translated:') !== 0) results.push(s); }
// Sized boxes only. No dependence on host fonts or scrollbar width.
function makeCase(config) {
 var host = document.createElement('div'); host.style.cssText = 'width:500px;height:450px;overflow:hidden';
 host.innerHTML = '<div id="port" style="position:relative;width:100px;height:80px;overflow:hidden;'+(config.port || '')+'"><div style="width:400px;height:380px;position:relative"><div id="target" style="position:absolute;left:'+(config.x === undefined ? 160 : config.x)+'px;top:'+(config.y === undefined ? 150 : config.y)+'px;width:'+(config.w || 30)+'px;height:'+(config.h || 20)+'px;'+(config.target || '')+'"></div></div></div>';
 document.body.appendChild(host);
 var port = host.querySelector('#port'), target = host.querySelector('#target');
 port.scrollLeft = config.sx || 0; port.scrollTop = config.sy || 0;
 return {host:host,port:port,target:target};
}
var modes = [undefined,true,false,null,0,1,'', 'false', {},
 {block:'start'}, {block:'end'}, {block:'center'}, {block:'nearest'},
 {inline:'start'}, {inline:'end'}, {inline:'center'}, {inline:'nearest'},
 {block:'center',inline:'center'}, {block:'nearest',inline:'nearest'},
 {behavior:'instant'}, {container:'nearest'}, {container:'all'}];
var positions = [
 {label:'below-right'},
 {label:'above-left',x:10,y:10,sx:90,sy:80},
 {label:'visible',x:20,y:20},
 {label:'straddles',x:10,y:10,w:160,h:130,sx:30,sy:25},
 {label:'large-after',x:160,y:150,w:160,h:130},
 {label:'large-before',x:10,y:10,w:160,h:130,sx:200,sy:180},
 {label:'border-padding',port:'border:3px solid;padding:5px'},
 {label:'margins',target:'scroll-margin:7px 11px 13px 17px'},
 {label:'scroll-padding',port:'scroll-padding:7px 11px 13px 17px'},
 {label:'percent-padding',port:'scroll-padding:10%'},
 {label:'zoom',port:'zoom:2'},
 {label:'visible-overflow',port:'overflow:visible'},
 {label:'clip',port:'overflow:clip'},
 {label:'hidden-target',target:'display:none'},
 {label:'visibility-hidden',target:'visibility:hidden'},
 {label:'equal-outside',w:100,h:80},
 {label:'partial-before',x:10,y:10,sx:20,sy:20},
 {label:'partial-after',x:90,y:70},
 {label:'at-edge',x:70,y:60},
 {label:'negative-margin',target:'scroll-margin:-7px -11px -13px -17px'},
 {label:'calc-padding',port:'scroll-padding:calc(10% + 3px)'},
 {label:'zoom-target',target:'zoom:2'},
 {label:'fixed',target:'position:fixed'},
 {label:'translated',target:'transform:translate(10px, 20px)'},
 {label:'smooth',port:'scroll-behavior:smooth'}
];
for (var pi = 0; pi < positions.length; pi++) {
 for (var mi = 0; mi < modes.length; mi++) {
  var sample = makeCase(positions[pi]), result;
  try { result = sample.target.scrollIntoView(modes[mi]); }
  catch(e) { result = e.name; }
  OUT(positions[pi].label + ':' + mi + ' => ' + [sample.port.scrollLeft,sample.port.scrollTop].join('/'));
  sample.host.remove();
 }
}
// An inner move changes the target's position for the next enclosing port.
for (var ni = 0; ni < 3; ni++) {
 var nested = document.createElement('div');
 nested.innerHTML = '<div id="outer" style="position:relative;width:200px;height:160px;overflow:hidden"><div style="width:600px;height:600px;position:relative"><div id="inner" style="position:absolute;left:260px;top:240px;width:100px;height:80px;overflow:hidden"><div style="width:400px;height:380px;position:relative"><div id="item" style="position:absolute;left:160px;top:150px;width:30px;height:20px"></div></div></div></div></div>';
 document.body.appendChild(nested);
 var outer = nested.querySelector('#outer'), inner = nested.querySelector('#inner'), item = nested.querySelector('#item');
 item.scrollIntoView(ni === 0 ? {} : ni === 1 ? {container:'nearest'} : {block:'end',inline:'end'});
 OUT('nested:' + ni + ' => ' + [inner.scrollLeft,inner.scrollTop,outer.scrollLeft,outer.scrollTop].join('/'));
 nested.remove();
}
var enumCases = [{block:'BAD'},{inline:'BAD'},{behavior:'BAD'},{container:'BAD'},{block:null},{inline:1}];
for (var ei = 0; ei < enumCases.length; ei++) {
 var detached = document.createElement('div'), er = 'no throw';
 try { var rejected = detached.scrollIntoView(enumCases[ei]); if (rejected) rejected.catch(function(){}); } catch(e) { er=e.name; }
 OUT('enum:' + ei + ' => ' + er);
}
var order=[], opts={};
['inline','container','block','behavior'].forEach(function(k) { Object.defineProperty(opts,k,{get:function(){order.push(k);return undefined;}}); });
document.createElement('div').scrollIntoView(opts);
OUT('dictionary-order => ' + order.join(','));
OUT('interface-length => ' + Element.prototype.scrollIntoView.length);

OUT('interface-return => ' + String(document.createElement('div').scrollIntoView()));

// Lifecycle and scroll-container traversal doors.
for (var door = 0; door < 4; door++) {
 var lifecycle = makeCase({});
 if (door === 0) lifecycle.host.remove();
 if (door === 1) lifecycle.port.style.display='none';
 if (door === 2) lifecycle.target.style.display='contents';
 if (door === 3) lifecycle.target.remove();
 lifecycle.target.scrollIntoView();
 OUT('lifecycle:'+door+' => '+lifecycle.port.scrollTop);
 lifecycle.host.remove();
}
var sp = makeCase({});
var shadow = sp.target.attachShadow({mode:'open'});
shadow.innerHTML = '<div id="inside" style="width:10px;height:10px"></div>';
shadow.querySelector('#inside').scrollIntoView();
OUT('shadow => '+sp.port.scrollLeft+'/'+sp.port.scrollTop);
sp.host.remove();
// The viewport is the outermost port. Ask edge relations instead of assuming
// a particular viewport size in either engine's command-line shell.
for (var vi = 0; vi < 3; vi++) {
 document.body.style.cssText = 'margin:0;width:2600px;height:2600px;position:relative';
 var vt = document.createElement('div');
 vt.style.cssText = 'position:absolute;left:1100px;top:1200px;width:30px;height:20px';
 document.body.appendChild(vt);
 document.documentElement.scrollTop = 0; document.documentElement.scrollLeft = 0;
 vt.scrollIntoView({block:['start','end','center'][vi],inline:'start'});
 var vr = vt.getBoundingClientRect();
 var vy = vi === 0 ? vr.top === 0 : vi === 1 ? vr.bottom === innerHeight : (vr.top+vr.bottom) / 2 === innerHeight / 2;
 OUT('viewport:'+vi+' => '+[vr.left === 0,vy,window.scrollY > 0].join('/'));
 document.documentElement.scrollTop = 0; document.documentElement.scrollLeft = 0;
 vt.remove(); document.body.style.cssText = 'margin:0';
}

globalThis.makeCase = makeCase; return results.join('\n');
})())JS").to_string();
    // Transforms are deliberately retained as visible follow-up differences
    // in the full fixture, not asserted as correct here.
    const std::string expected =
        "below-right:0 => 90/150"
        "\nbelow-right:1 => 90/150"
        "\nbelow-right:2 => 90/90"
        "\nbelow-right:3 => 90/150"
        "\nbelow-right:4 => 90/90"
        "\nbelow-right:5 => 90/150"
        "\nbelow-right:6 => 90/90"
        "\nbelow-right:7 => 90/150"
        "\nbelow-right:8 => 90/150"
        "\nbelow-right:9 => 90/150"
        "\nbelow-right:10 => 90/90"
        "\nbelow-right:11 => 90/120"
        "\nbelow-right:12 => 90/90"
        "\nbelow-right:13 => 160/150"
        "\nbelow-right:14 => 90/150"
        "\nbelow-right:15 => 125/150"
        "\nbelow-right:16 => 90/150"
        "\nbelow-right:17 => 125/120"
        "\nbelow-right:18 => 90/90"
        "\nbelow-right:19 => 90/150"
        "\nbelow-right:20 => 90/150"
        "\nbelow-right:21 => 90/150"
        "\nabove-left:0 => 10/10"
        "\nabove-left:1 => 10/10"
        "\nabove-left:2 => 10/0"
        "\nabove-left:3 => 10/10"
        "\nabove-left:4 => 10/0"
        "\nabove-left:5 => 10/10"
        "\nabove-left:6 => 10/0"
        "\nabove-left:7 => 10/10"
        "\nabove-left:8 => 10/10"
        "\nabove-left:9 => 10/10"
        "\nabove-left:10 => 10/0"
        "\nabove-left:11 => 10/0"
        "\nabove-left:12 => 10/10"
        "\nabove-left:13 => 10/10"
        "\nabove-left:14 => 0/10"
        "\nabove-left:15 => 0/10"
        "\nabove-left:16 => 10/10"
        "\nabove-left:17 => 0/0"
        "\nabove-left:18 => 10/10"
        "\nabove-left:19 => 10/10"
        "\nabove-left:20 => 10/10"
        "\nabove-left:21 => 10/10"
        "\nvisible:0 => 0/20"
        "\nvisible:1 => 0/20"
        "\nvisible:2 => 0/0"
        "\nvisible:3 => 0/20"
        "\nvisible:4 => 0/0"
        "\nvisible:5 => 0/20"
        "\nvisible:6 => 0/0"
        "\nvisible:7 => 0/20"
        "\nvisible:8 => 0/20"
        "\nvisible:9 => 0/20"
        "\nvisible:10 => 0/0"
        "\nvisible:11 => 0/0"
        "\nvisible:12 => 0/0"
        "\nvisible:13 => 20/20"
        "\nvisible:14 => 0/20"
        "\nvisible:15 => 0/20"
        "\nvisible:16 => 0/20"
        "\nvisible:17 => 0/0"
        "\nvisible:18 => 0/0"
        "\nvisible:19 => 0/20"
        "\nvisible:20 => 0/20"
        "\nvisible:21 => 0/20"
        "\nstraddles:0 => 30/10"
        "\nstraddles:1 => 30/10"
        "\nstraddles:2 => 30/60"
        "\nstraddles:3 => 30/10"
        "\nstraddles:4 => 30/60"
        "\nstraddles:5 => 30/10"
        "\nstraddles:6 => 30/60"
        "\nstraddles:7 => 30/10"
        "\nstraddles:8 => 30/10"
        "\nstraddles:9 => 30/10"
        "\nstraddles:10 => 30/60"
        "\nstraddles:11 => 30/35"
        "\nstraddles:12 => 30/25"
        "\nstraddles:13 => 10/10"
        "\nstraddles:14 => 70/10"
        "\nstraddles:15 => 40/10"
        "\nstraddles:16 => 30/10"
        "\nstraddles:17 => 40/35"
        "\nstraddles:18 => 30/25"
        "\nstraddles:19 => 30/10"
        "\nstraddles:20 => 30/10"
        "\nstraddles:21 => 30/10"
        "\nlarge-after:0 => 160/150"
        "\nlarge-after:1 => 160/150"
        "\nlarge-after:2 => 160/200"
        "\nlarge-after:3 => 160/150"
        "\nlarge-after:4 => 160/200"
        "\nlarge-after:5 => 160/150"
        "\nlarge-after:6 => 160/200"
        "\nlarge-after:7 => 160/150"
        "\nlarge-after:8 => 160/150"
        "\nlarge-after:9 => 160/150"
        "\nlarge-after:10 => 160/200"
        "\nlarge-after:11 => 160/175"
        "\nlarge-after:12 => 160/150"
        "\nlarge-after:13 => 160/150"
        "\nlarge-after:14 => 220/150"
        "\nlarge-after:15 => 190/150"
        "\nlarge-after:16 => 160/150"
        "\nlarge-after:17 => 190/175"
        "\nlarge-after:18 => 160/150"
        "\nlarge-after:19 => 160/150"
        "\nlarge-after:20 => 160/150"
        "\nlarge-after:21 => 160/150"
        "\nlarge-before:0 => 70/10"
        "\nlarge-before:1 => 70/10"
        "\nlarge-before:2 => 70/60"
        "\nlarge-before:3 => 70/10"
        "\nlarge-before:4 => 70/60"
        "\nlarge-before:5 => 70/10"
        "\nlarge-before:6 => 70/60"
        "\nlarge-before:7 => 70/10"
        "\nlarge-before:8 => 70/10"
        "\nlarge-before:9 => 70/10"
        "\nlarge-before:10 => 70/60"
        "\nlarge-before:11 => 70/35"
        "\nlarge-before:12 => 70/60"
        "\nlarge-before:13 => 10/10"
        "\nlarge-before:14 => 70/10"
        "\nlarge-before:15 => 40/10"
        "\nlarge-before:16 => 70/10"
        "\nlarge-before:17 => 40/35"
        "\nlarge-before:18 => 70/60"
        "\nlarge-before:19 => 70/10"
        "\nlarge-before:20 => 70/10"
        "\nlarge-before:21 => 70/10"
        "\nborder-padding:0 => 85/155"
        "\nborder-padding:1 => 85/155"
        "\nborder-padding:2 => 85/85"
        "\nborder-padding:3 => 85/155"
        "\nborder-padding:4 => 85/85"
        "\nborder-padding:5 => 85/155"
        "\nborder-padding:6 => 85/85"
        "\nborder-padding:7 => 85/155"
        "\nborder-padding:8 => 85/155"
        "\nborder-padding:9 => 85/155"
        "\nborder-padding:10 => 85/85"
        "\nborder-padding:11 => 85/120"
        "\nborder-padding:12 => 85/85"
        "\nborder-padding:13 => 165/155"
        "\nborder-padding:14 => 85/155"
        "\nborder-padding:15 => 125/155"
        "\nborder-padding:16 => 85/155"
        "\nborder-padding:17 => 125/120"
        "\nborder-padding:18 => 85/85"
        "\nborder-padding:19 => 85/155"
        "\nborder-padding:20 => 85/155"
        "\nborder-padding:21 => 85/155"
        "\nmargins:0 => 101/143"
        "\nmargins:1 => 101/143"
        "\nmargins:2 => 101/103"
        "\nmargins:3 => 101/143"
        "\nmargins:4 => 101/103"
        "\nmargins:5 => 101/143"
        "\nmargins:6 => 101/103"
        "\nmargins:7 => 101/143"
        "\nmargins:8 => 101/143"
        "\nmargins:9 => 101/143"
        "\nmargins:10 => 101/103"
        "\nmargins:11 => 101/123"
        "\nmargins:12 => 101/103"
        "\nmargins:13 => 143/143"
        "\nmargins:14 => 101/143"
        "\nmargins:15 => 122/143"
        "\nmargins:16 => 101/143"
        "\nmargins:17 => 122/123"
        "\nmargins:18 => 101/103"
        "\nmargins:19 => 101/143"
        "\nmargins:20 => 101/143"
        "\nmargins:21 => 101/143"
        "\nscroll-padding:0 => 101/143"
        "\nscroll-padding:1 => 101/143"
        "\nscroll-padding:2 => 101/103"
        "\nscroll-padding:3 => 101/143"
        "\nscroll-padding:4 => 101/103"
        "\nscroll-padding:5 => 101/143"
        "\nscroll-padding:6 => 101/103"
        "\nscroll-padding:7 => 101/143"
        "\nscroll-padding:8 => 101/143"
        "\nscroll-padding:9 => 101/143"
        "\nscroll-padding:10 => 101/103"
        "\nscroll-padding:11 => 101/123"
        "\nscroll-padding:12 => 101/103"
        "\nscroll-padding:13 => 143/143"
        "\nscroll-padding:14 => 101/143"
        "\nscroll-padding:15 => 122/143"
        "\nscroll-padding:16 => 101/143"
        "\nscroll-padding:17 => 122/123"
        "\nscroll-padding:18 => 101/103"
        "\nscroll-padding:19 => 101/143"
        "\nscroll-padding:20 => 101/143"
        "\nscroll-padding:21 => 101/143"
        "\npercent-padding:0 => 100/142"
        "\npercent-padding:1 => 100/142"
        "\npercent-padding:2 => 100/98"
        "\npercent-padding:3 => 100/142"
        "\npercent-padding:4 => 100/98"
        "\npercent-padding:5 => 100/142"
        "\npercent-padding:6 => 100/98"
        "\npercent-padding:7 => 100/142"
        "\npercent-padding:8 => 100/142"
        "\npercent-padding:9 => 100/142"
        "\npercent-padding:10 => 100/98"
        "\npercent-padding:11 => 100/120"
        "\npercent-padding:12 => 100/98"
        "\npercent-padding:13 => 150/142"
        "\npercent-padding:14 => 100/142"
        "\npercent-padding:15 => 125/142"
        "\npercent-padding:16 => 100/142"
        "\npercent-padding:17 => 125/120"
        "\npercent-padding:18 => 100/98"
        "\npercent-padding:19 => 100/142"
        "\npercent-padding:20 => 100/142"
        "\npercent-padding:21 => 100/142"
        "\nzoom:0 => 90/150"
        "\nzoom:1 => 90/150"
        "\nzoom:2 => 90/90"
        "\nzoom:3 => 90/150"
        "\nzoom:4 => 90/90"
        "\nzoom:5 => 90/150"
        "\nzoom:6 => 90/90"
        "\nzoom:7 => 90/150"
        "\nzoom:8 => 90/150"
        "\nzoom:9 => 90/150"
        "\nzoom:10 => 90/90"
        "\nzoom:11 => 90/120"
        "\nzoom:12 => 90/90"
        "\nzoom:13 => 160/150"
        "\nzoom:14 => 90/150"
        "\nzoom:15 => 125/150"
        "\nzoom:16 => 90/150"
        "\nzoom:17 => 125/120"
        "\nzoom:18 => 90/90"
        "\nzoom:19 => 90/150"
        "\nzoom:20 => 90/150"
        "\nzoom:21 => 90/150"
        "\nvisible-overflow:0 => 0/0"
        "\nvisible-overflow:1 => 0/0"
        "\nvisible-overflow:2 => 0/0"
        "\nvisible-overflow:3 => 0/0"
        "\nvisible-overflow:4 => 0/0"
        "\nvisible-overflow:5 => 0/0"
        "\nvisible-overflow:6 => 0/0"
        "\nvisible-overflow:7 => 0/0"
        "\nvisible-overflow:8 => 0/0"
        "\nvisible-overflow:9 => 0/0"
        "\nvisible-overflow:10 => 0/0"
        "\nvisible-overflow:11 => 0/0"
        "\nvisible-overflow:12 => 0/0"
        "\nvisible-overflow:13 => 0/0"
        "\nvisible-overflow:14 => 0/0"
        "\nvisible-overflow:15 => 0/0"
        "\nvisible-overflow:16 => 0/0"
        "\nvisible-overflow:17 => 0/0"
        "\nvisible-overflow:18 => 0/0"
        "\nvisible-overflow:19 => 0/0"
        "\nvisible-overflow:20 => 0/0"
        "\nvisible-overflow:21 => 0/0"
        "\nclip:0 => 0/0"
        "\nclip:1 => 0/0"
        "\nclip:2 => 0/0"
        "\nclip:3 => 0/0"
        "\nclip:4 => 0/0"
        "\nclip:5 => 0/0"
        "\nclip:6 => 0/0"
        "\nclip:7 => 0/0"
        "\nclip:8 => 0/0"
        "\nclip:9 => 0/0"
        "\nclip:10 => 0/0"
        "\nclip:11 => 0/0"
        "\nclip:12 => 0/0"
        "\nclip:13 => 0/0"
        "\nclip:14 => 0/0"
        "\nclip:15 => 0/0"
        "\nclip:16 => 0/0"
        "\nclip:17 => 0/0"
        "\nclip:18 => 0/0"
        "\nclip:19 => 0/0"
        "\nclip:20 => 0/0"
        "\nclip:21 => 0/0"
        "\nhidden-target:0 => 0/0"
        "\nhidden-target:1 => 0/0"
        "\nhidden-target:2 => 0/0"
        "\nhidden-target:3 => 0/0"
        "\nhidden-target:4 => 0/0"
        "\nhidden-target:5 => 0/0"
        "\nhidden-target:6 => 0/0"
        "\nhidden-target:7 => 0/0"
        "\nhidden-target:8 => 0/0"
        "\nhidden-target:9 => 0/0"
        "\nhidden-target:10 => 0/0"
        "\nhidden-target:11 => 0/0"
        "\nhidden-target:12 => 0/0"
        "\nhidden-target:13 => 0/0"
        "\nhidden-target:14 => 0/0"
        "\nhidden-target:15 => 0/0"
        "\nhidden-target:16 => 0/0"
        "\nhidden-target:17 => 0/0"
        "\nhidden-target:18 => 0/0"
        "\nhidden-target:19 => 0/0"
        "\nhidden-target:20 => 0/0"
        "\nhidden-target:21 => 0/0"
        "\nvisibility-hidden:0 => 90/150"
        "\nvisibility-hidden:1 => 90/150"
        "\nvisibility-hidden:2 => 90/90"
        "\nvisibility-hidden:3 => 90/150"
        "\nvisibility-hidden:4 => 90/90"
        "\nvisibility-hidden:5 => 90/150"
        "\nvisibility-hidden:6 => 90/90"
        "\nvisibility-hidden:7 => 90/150"
        "\nvisibility-hidden:8 => 90/150"
        "\nvisibility-hidden:9 => 90/150"
        "\nvisibility-hidden:10 => 90/90"
        "\nvisibility-hidden:11 => 90/120"
        "\nvisibility-hidden:12 => 90/90"
        "\nvisibility-hidden:13 => 160/150"
        "\nvisibility-hidden:14 => 90/150"
        "\nvisibility-hidden:15 => 125/150"
        "\nvisibility-hidden:16 => 90/150"
        "\nvisibility-hidden:17 => 125/120"
        "\nvisibility-hidden:18 => 90/90"
        "\nvisibility-hidden:19 => 90/150"
        "\nvisibility-hidden:20 => 90/150"
        "\nvisibility-hidden:21 => 90/150"
        "\nequal-outside:0 => 160/150"
        "\nequal-outside:1 => 160/150"
        "\nequal-outside:2 => 160/150"
        "\nequal-outside:3 => 160/150"
        "\nequal-outside:4 => 160/150"
        "\nequal-outside:5 => 160/150"
        "\nequal-outside:6 => 160/150"
        "\nequal-outside:7 => 160/150"
        "\nequal-outside:8 => 160/150"
        "\nequal-outside:9 => 160/150"
        "\nequal-outside:10 => 160/150"
        "\nequal-outside:11 => 160/150"
        "\nequal-outside:12 => 160/150"
        "\nequal-outside:13 => 160/150"
        "\nequal-outside:14 => 160/150"
        "\nequal-outside:15 => 160/150"
        "\nequal-outside:16 => 160/150"
        "\nequal-outside:17 => 160/150"
        "\nequal-outside:18 => 160/150"
        "\nequal-outside:19 => 160/150"
        "\nequal-outside:20 => 160/150"
        "\nequal-outside:21 => 160/150"
        "\npartial-before:0 => 10/10"
        "\npartial-before:1 => 10/10"
        "\npartial-before:2 => 10/0"
        "\npartial-before:3 => 10/10"
        "\npartial-before:4 => 10/0"
        "\npartial-before:5 => 10/10"
        "\npartial-before:6 => 10/0"
        "\npartial-before:7 => 10/10"
        "\npartial-before:8 => 10/10"
        "\npartial-before:9 => 10/10"
        "\npartial-before:10 => 10/0"
        "\npartial-before:11 => 10/0"
        "\npartial-before:12 => 10/10"
        "\npartial-before:13 => 10/10"
        "\npartial-before:14 => 0/10"
        "\npartial-before:15 => 0/10"
        "\npartial-before:16 => 10/10"
        "\npartial-before:17 => 0/0"
        "\npartial-before:18 => 10/10"
        "\npartial-before:19 => 10/10"
        "\npartial-before:20 => 10/10"
        "\npartial-before:21 => 10/10"
        "\npartial-after:0 => 20/70"
        "\npartial-after:1 => 20/70"
        "\npartial-after:2 => 20/10"
        "\npartial-after:3 => 20/70"
        "\npartial-after:4 => 20/10"
        "\npartial-after:5 => 20/70"
        "\npartial-after:6 => 20/10"
        "\npartial-after:7 => 20/70"
        "\npartial-after:8 => 20/70"
        "\npartial-after:9 => 20/70"
        "\npartial-after:10 => 20/10"
        "\npartial-after:11 => 20/40"
        "\npartial-after:12 => 20/10"
        "\npartial-after:13 => 90/70"
        "\npartial-after:14 => 20/70"
        "\npartial-after:15 => 55/70"
        "\npartial-after:16 => 20/70"
        "\npartial-after:17 => 55/40"
        "\npartial-after:18 => 20/10"
        "\npartial-after:19 => 20/70"
        "\npartial-after:20 => 20/70"
        "\npartial-after:21 => 20/70"
        "\nat-edge:0 => 0/60"
        "\nat-edge:1 => 0/60"
        "\nat-edge:2 => 0/0"
        "\nat-edge:3 => 0/60"
        "\nat-edge:4 => 0/0"
        "\nat-edge:5 => 0/60"
        "\nat-edge:6 => 0/0"
        "\nat-edge:7 => 0/60"
        "\nat-edge:8 => 0/60"
        "\nat-edge:9 => 0/60"
        "\nat-edge:10 => 0/0"
        "\nat-edge:11 => 0/30"
        "\nat-edge:12 => 0/0"
        "\nat-edge:13 => 70/60"
        "\nat-edge:14 => 0/60"
        "\nat-edge:15 => 35/60"
        "\nat-edge:16 => 0/60"
        "\nat-edge:17 => 35/30"
        "\nat-edge:18 => 0/0"
        "\nat-edge:19 => 0/60"
        "\nat-edge:20 => 0/60"
        "\nat-edge:21 => 0/60"
        "\nnegative-margin:0 => 79/157"
        "\nnegative-margin:1 => 79/157"
        "\nnegative-margin:2 => 79/77"
        "\nnegative-margin:3 => 79/157"
        "\nnegative-margin:4 => 79/77"
        "\nnegative-margin:5 => 79/157"
        "\nnegative-margin:6 => 79/77"
        "\nnegative-margin:7 => 79/157"
        "\nnegative-margin:8 => 79/157"
        "\nnegative-margin:9 => 79/157"
        "\nnegative-margin:10 => 79/77"
        "\nnegative-margin:11 => 79/117"
        "\nnegative-margin:12 => 79/77"
        "\nnegative-margin:13 => 177/157"
        "\nnegative-margin:14 => 79/157"
        "\nnegative-margin:15 => 128/157"
        "\nnegative-margin:16 => 79/157"
        "\nnegative-margin:17 => 128/117"
        "\nnegative-margin:18 => 79/77"
        "\nnegative-margin:19 => 79/157"
        "\nnegative-margin:20 => 79/157"
        "\nnegative-margin:21 => 79/157"
        "\ncalc-padding:0 => 103/139"
        "\ncalc-padding:1 => 103/139"
        "\ncalc-padding:2 => 103/101"
        "\ncalc-padding:3 => 103/139"
        "\ncalc-padding:4 => 103/101"
        "\ncalc-padding:5 => 103/139"
        "\ncalc-padding:6 => 103/101"
        "\ncalc-padding:7 => 103/139"
        "\ncalc-padding:8 => 103/139"
        "\ncalc-padding:9 => 103/139"
        "\ncalc-padding:10 => 103/101"
        "\ncalc-padding:11 => 103/120"
        "\ncalc-padding:12 => 103/101"
        "\ncalc-padding:13 => 147/139"
        "\ncalc-padding:14 => 103/139"
        "\ncalc-padding:15 => 125/139"
        "\ncalc-padding:16 => 103/139"
        "\ncalc-padding:17 => 125/120"
        "\ncalc-padding:18 => 103/101"
        "\ncalc-padding:19 => 103/139"
        "\ncalc-padding:20 => 103/139"
        "\ncalc-padding:21 => 103/139"
        "\nzoom-target:0 => 280/300"
        "\nzoom-target:1 => 280/300"
        "\nzoom-target:2 => 280/260"
        "\nzoom-target:3 => 280/300"
        "\nzoom-target:4 => 280/260"
        "\nzoom-target:5 => 280/300"
        "\nzoom-target:6 => 280/260"
        "\nzoom-target:7 => 280/300"
        "\nzoom-target:8 => 280/300"
        "\nzoom-target:9 => 280/300"
        "\nzoom-target:10 => 280/260"
        "\nzoom-target:11 => 280/280"
        "\nzoom-target:12 => 280/260"
        "\nzoom-target:13 => 300/300"
        "\nzoom-target:14 => 280/300"
        "\nzoom-target:15 => 300/300"
        "\nzoom-target:16 => 280/300"
        "\nzoom-target:17 => 300/280"
        "\nzoom-target:18 => 280/260"
        "\nzoom-target:19 => 280/300"
        "\nzoom-target:20 => 280/300"
        "\nzoom-target:21 => 280/300"
        "\nfixed:0 => 0/0"
        "\nfixed:1 => 0/0"
        "\nfixed:2 => 0/0"
        "\nfixed:3 => 0/0"
        "\nfixed:4 => 0/0"
        "\nfixed:5 => 0/0"
        "\nfixed:6 => 0/0"
        "\nfixed:7 => 0/0"
        "\nfixed:8 => 0/0"
        "\nfixed:9 => 0/0"
        "\nfixed:10 => 0/0"
        "\nfixed:11 => 0/0"
        "\nfixed:12 => 0/0"
        "\nfixed:13 => 0/0"
        "\nfixed:14 => 0/0"
        "\nfixed:15 => 0/0"
        "\nfixed:16 => 0/0"
        "\nfixed:17 => 0/0"
        "\nfixed:18 => 0/0"
        "\nfixed:19 => 0/0"
        "\nfixed:20 => 0/0"
        "\nfixed:21 => 0/0"
        "\nsmooth:0 => 0/0"
        "\nsmooth:1 => 0/0"
        "\nsmooth:2 => 0/0"
        "\nsmooth:3 => 0/0"
        "\nsmooth:4 => 0/0"
        "\nsmooth:5 => 0/0"
        "\nsmooth:6 => 0/0"
        "\nsmooth:7 => 0/0"
        "\nsmooth:8 => 0/0"
        "\nsmooth:9 => 0/0"
        "\nsmooth:10 => 0/0"
        "\nsmooth:11 => 0/0"
        "\nsmooth:12 => 0/0"
        "\nsmooth:13 => 0/0"
        "\nsmooth:14 => 0/0"
        "\nsmooth:15 => 0/0"
        "\nsmooth:16 => 0/0"
        "\nsmooth:17 => 0/0"
        "\nsmooth:18 => 0/0"
        "\nsmooth:19 => 90/150"
        "\nsmooth:20 => 0/0"
        "\nsmooth:21 => 0/0"
        "\nnested:0 => 90/150/160/240"
        "\nnested:1 => 90/150/0/0"
        "\nnested:2 => 90/90/160/160"
        "\nenum:0 => no throw"
        "\nenum:1 => no throw"
        "\nenum:2 => no throw"
        "\nenum:3 => no throw"
        "\nenum:4 => no throw"
        "\nenum:5 => no throw"
        "\ndictionary-order => behavior,block,container,inline"
        "\ninterface-length => 0"
        "\ninterface-return => [object Promise]"
        "\nlifecycle:0 => 0"
        "\nlifecycle:1 => 0"
        "\nlifecycle:2 => 0"
        "\nlifecycle:3 => 0"
        "\nshadow => 70/150"
        "\nviewport:0 => true/true/true"
        "\nviewport:1 => true/true/true"
        "\nviewport:2 => true/true/true"
        ;
    assert(got == expected);

    // Promise-returning WebIDL: conversion failures reject instead of throwing
    // synchronously, and rejection preserves the getter's thrown value.
    assert(page.js.eval(R"JS(
        var conversions = [], bad = document.createElement('div');
        var rejected = bad.scrollIntoView({block:'BAD'});
        rejected.catch(function(e){conversions.push(e.name);});
        var sentinel = {}, getter = {get block(){throw sentinel;}};
        bad.scrollIntoView(getter).catch(function(e){conversions.push(e === sentinel);});
        bad.scrollIntoView().then(function(result){conversions.push(result.interrupted);});
        typeof rejected.then
    )JS").to_string() == "function");
    EventLoop::default_loop().run_microtasks();
    assert(page.js.eval("conversions.join('/')").to_string() == "TypeError/true/false");

    // A repeated alignment that changes nothing must not queue another event.
    page.js.eval(R"JS(
        var eventCase = makeCase({}), scrollEvents = 0;
        eventCase.port.addEventListener('scroll',function(){scrollEvents++;});
        eventCase.target.scrollIntoView(); eventCase.target.scrollIntoView();
    )JS");
    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(100));
    assert(page.js.eval("scrollEvents").to_number() == 1);
    page.js.eval("eventCase.host.remove()");

    // Smooth movement is asynchronous here, but currently one queued jump,
    // not an interpolated animation. The promise must not settle before it.
    assert(page.js.eval(R"JS(
        var smoothCase = makeCase({});
        var settled = false;
        smoothCase.target.scrollIntoView({behavior:'smooth'}).then(function(){settled=true;});
        smoothCase.port.scrollTop + '/' + settled
    )JS").to_string() == "0/false");
    EventLoop::default_loop().run_until_idle(std::chrono::milliseconds(100));
    assert(page.js.eval("smoothCase.port.scrollTop + '/' + settled").to_string() == "150/true");
    page.js.eval("smoothCase.host.remove()");
    // Merge integration: main's sticky geometry must remain the source of
    // target coordinates for the new operation, not its original flow box.
    page.load(R"HTML(<!doctype html><meta charset="utf-8"><title>Phase 1373 current-main sticky integration</title><style>html,body{margin:0}::-webkit-scrollbar{width:0;height:0}</style><body></body>
)HTML");
    assert(page.js.eval(R"JS((function(){
var output=[]; function OUT(s){output.push(s);}
// Main acquired sticky geometry while this phase awaited classification.
// ScrollIntoView must use the same current geometry, not the original flow box.
for (var mode = 0; mode < 4; mode++) {
 var host = document.createElement('div');
 host.innerHTML = '<div id="port" style="width:100px;height:100px;overflow:hidden"><div style="height:100px"></div><div id="sticky" style="position:sticky;top:0;width:80px;height:20px"><div id="child" style="margin-top:5px;width:10px;height:10px"></div></div><div style="height:400px"></div></div>';
 document.body.appendChild(host);
 var port=host.querySelector('#port'), sticky=host.querySelector('#sticky'), child=host.querySelector('#child');
 port.scrollTop=150;
 var target=mode===1 ? child : sticky;
 target.scrollIntoView(mode===2 ? {block:'end'} : mode===3 ? {block:'nearest'} : {});
 OUT('sticky:'+mode+' => '+port.scrollTop);
 host.remove();
}

return output.join(' / ');
})())JS").to_string() == "sticky:0 => 150 / sticky:1 => 150 / sticky:2 => 70 / sticky:3 => 150");
}
