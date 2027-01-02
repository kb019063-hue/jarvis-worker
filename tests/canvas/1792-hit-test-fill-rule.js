function OUT(s) { console.log(s); }
function ask(label, f) { try { OUT(label + ' => ' + String(f())); } catch (e) { OUT(label + ' => throw ' + e.name); } }
function setup(kind, removed) {
  var frame = document.createElement('iframe'); document.body.appendChild(frame);
  var c = kind === 'html' ? frame.contentWindow.document.createElement('canvas') : new frame.contentWindow.OffscreenCanvas(32, 32);
  var x = c.getContext('2d'), p = new Path2D();
  p.rect(2,2,12,12); p.rect(5,5,3,3); x.rect(2,2,12,12); x.rect(5,5,3,3);
  if (removed) frame.remove();
  return {frame:frame, x:x, p:p};
}
['html','offscreen'].forEach(function(kind) {
  ['live','removed'].forEach(function(state) {
    ['path','current'].forEach(function(overload) {
      var h = setup(kind,state === 'removed'), x = h.x, p = h.p;
      function hit(a,b,r) { return overload === 'path' ? x.isPointInPath(p,a,b,r) : x.isPointInPath(a,b,r); }
      var pre = kind+' '+state+' '+overload+' ';
      [undefined,'nonzero','evenodd','invalid','',null,true,42].forEach(function(rule) {
        ask(pre+'rule '+String(rule), function(){return hit(6,6,rule);});
      });
      ask(pre+'boxed evenodd',function(){return hit(6,6,new String('evenodd'));});
      ask(pre+'symbol',function(){return hit(3,3,Symbol());});
      ask(pre+'object evenodd',function(){var seen='';var r={toString:function(){seen+='r';return 'evenodd';}};var v=hit(6,6,r);return seen+','+v;});
      ask(pre+'object invalid',function(){var seen='';var r={toString:function(){seen+='r';return 'invalid';}};try{return seen+','+hit(3,3,r);}catch(e){return seen+','+e.name;}});
      ask(pre+'ordered coercion',function(){var seen='';var a={valueOf:function(){seen+='x';return 3;}},b={valueOf:function(){seen+='y';return 3;}},r={toString:function(){seen+='r';return 'nonzero';}};var v=hit(a,b,r);return seen+','+v;});
      ask(pre+'invalid after nonfinite',function(){var seen='';var a={valueOf:function(){seen+='x';return NaN;}},b={valueOf:function(){seen+='y';return 3;}},r={toString:function(){seen+='r';return 'invalid';}};try{hit(a,b,r);}catch(e){return seen+','+e.name;}return seen+',none';});
      ask(pre+'throws from rule',function(){var seen='',marker={};var r={toString:function(){seen+='r';throw marker;}};try{hit(3,3,r);}catch(e){return seen+','+(e===marker);}return seen+',none';});
      ask(pre+'throw in x skips y and rule',function(){var seen='',marker={};try{hit({valueOf:function(){seen+='x';throw marker;}},{valueOf:function(){seen+='y';return 3;}},{toString:function(){seen+='r';return 'nonzero';}});}catch(e){return seen+','+(e===marker);}return seen+',none';});
      ask(pre+'throw in y skips rule',function(){var seen='',marker={};try{hit({valueOf:function(){seen+='x';return 3;}},{valueOf:function(){seen+='y';throw marker;}},{toString:function(){seen+='r';return 'nonzero';}});}catch(e){return seen+','+(e===marker);}return seen+',none';});
      ask(pre+'removal during rule',function(){var r={toString:function(){h.frame.remove();return 'nonzero';}};return hit(3,3,r);});
    });
  });
});
ask('end',function(){return 'reached';});
