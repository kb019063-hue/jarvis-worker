function OUT(s) { console.log(s); }
// The page realm's event family, before and after Phase 997: what main had
// right, the browser agrees with, and the worker realm (held to these answers
// by tests/suites/997-a-worker-realm-exposes-the-event-family.cpp) must not
// disturb.
OUT('typeofs => ' + [typeof Event, typeof EventTarget, typeof MessageEvent, typeof CustomEvent, typeof ErrorEvent, typeof CloseEvent, typeof PromiseRejectionEvent].join(','));
OUT('event ping => ' + (function(){var e=new Event('ping');return e.type+','+e.bubbles+','+e.cancelable;})());
OUT('preventDefault => ' + (function(){var e=new Event('x',{cancelable:true});e.preventDefault();return String(e.defaultPrevented);})());
OUT('custom detail => ' + new CustomEvent('x',{detail:'d'}).detail);
OUT('message => ' + (function(){var m=new MessageEvent('m',{data:'p',origin:'o'});return m.data+','+m.origin;})());
OUT('dispatch => ' + (function(){var t=new EventTarget();var r='';t.addEventListener('tick',function(){r='ran';});t.dispatchEvent(new Event('tick'));return r;})());
OUT('ws chain => ' + (function(){try{return String(Object.getPrototypeOf(WebSocket.prototype)===EventTarget.prototype);}catch(e){return 'ERR';}})());
OUT('ws instanceof => ' + (function(){try{var w=new WebSocket('ws://127.0.0.1:1/');var a=String(w instanceof EventTarget);w.onerror=function(){};w.close();return a;}catch(e){return 'ERR';}})());
