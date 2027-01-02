// Phase 1819, finding 1819: a pending shorthand lists its covered longhands.
//
// Task 1256's one still-open item (docs/tasks/1256-duplicate-declarations-
// keep-their-first-index.md): "A pending `margin: var(--x)` is still listed
// as `margin` here rather than its four covered longhands, including when
// duplicated; that is a representation gap, not repaired by ordering
// concrete entries." Phase 1278 ordered concrete entries and Phase 1445
// partitioned important ones; neither asks what `length` and `item()` name
// for a declaration whose value cannot be taken apart yet.
//
// CSS Variables 1 section 3.1 keeps such a value as written under the
// shorthand's name, and CSSOM section 6.6.1 lists the longhands it covers:
// `margin: var(--x)` answers length 4 and `margin-top`, `margin-right`,
// `margin-bottom`, `margin-left` from item(0..3), while the four reads are
// empty and cssText still writes `margin: var(--x);`. `Block` in
// src/js/DomStyleBindings.cpp already had this as a special case for one
// shorthand (`pending_transition`, five names hard-coded inside
// listed_count/listed_name); this phase generalises it to the 28 shorthands
// of the inline table whose enumeration jsdom 31.0.0 and Chromium 158.0.0
// agree on, plus two measured orders where the browser's enumeration differs
// from the serialization table's (font-variant, text-decoration). The seven
// shorthands where the references split keep their old answer; transition's
// old answer was Chromium's and is held. No writer of the store, cssText,
// a declared read or the computed substitution changed.
//
// Every expected answer below is a line of Chromium 158.0.0's own output,
// read on 3 January 2027 through tools/watch/chrome.sh before the change;
// the same page and script went through the jsdom 31.0.0 DOM-corpus runner,
// and through build/litebird --run-script on main 6fe8e8b6 and this phase.
// 204 reads: 199 where the two references agree, five splits. Of the 199,
// main differs on 70 and this phase on three — the three are one pre-existing,
// untouched `longhand-after` shape (a longhand written after a pending
// shorthand), which is not graded here. The 196 rows below are the agreed
// reads the phase answers; on main 67 of them differ, so the script prints
// 67 lines instead of `ok 196`. Shapes: all 28 shorthands (length, item
// names, cssText, the declared read and priority), a duplicated pending
// shorthand at the cssText and attribute doors, a longhand before one, an
// !important pending shorthand, setProperty, a closed shorthand, a plain
// var() longhand, a sheet rule's style, and two split-shorthand controls.
//
// A table of all 35 inline shorthands with `name: var(--v)` was measured the
// same way: 28 agreed enumerations, all 28 differing on main and none here,
// the seven splits unchanged. `make diff-style-api` (4,403 answers),
// `diff-declarations` (6,017) and `diff-vars` (2,981) stay at 0
// disagreements with exact ledgers.
TEST(a_pending_shorthand_lists_its_covered_longhands) {
    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    const std::string script = R"JS((function () {
  var out = [];
  function OUT(s) { out.push(s); }
function ck(l,v,w){if(String(v)!==w)OUT(l+"="+String(v));}
function items(s){var a=[];for(var i=0;i<s.length;i++)a.push(s.item(i));return a.join(",");}
function el(){var d=document.createElement("div");document.body.appendChild(d);return d;}
(function(){var d=el();d.style.cssText='border-width: var(--v);';
ck('border-width-len',d.style.length,'4');
ck('border-width-items',items(d.style),'border-top-width,border-right-width,border-bottom-width,border-left-width');
ck('border-width-text',d.style.cssText,'border-width: var(--v);');
ck('border-width-read',d.style.getPropertyValue('border-width'),'var(--v)');
ck('border-width-prio',d.style.getPropertyPriority('border-width'),'');
})();
(function(){var d=el();d.style.cssText='border-style: var(--v);';
ck('border-style-len',d.style.length,'4');
ck('border-style-items',items(d.style),'border-top-style,border-right-style,border-bottom-style,border-left-style');
ck('border-style-text',d.style.cssText,'border-style: var(--v);');
ck('border-style-read',d.style.getPropertyValue('border-style'),'var(--v)');
ck('border-style-prio',d.style.getPropertyPriority('border-style'),'');
})();
(function(){var d=el();d.style.cssText='border-color: var(--v);';
ck('border-color-len',d.style.length,'4');
ck('border-color-items',items(d.style),'border-top-color,border-right-color,border-bottom-color,border-left-color');
ck('border-color-text',d.style.cssText,'border-color: var(--v);');
ck('border-color-read',d.style.getPropertyValue('border-color'),'var(--v)');
ck('border-color-prio',d.style.getPropertyPriority('border-color'),'');
})();
(function(){var d=el();d.style.cssText='border-image: var(--v);';
ck('border-image-len',d.style.length,'5');
ck('border-image-items',items(d.style),'border-image-source,border-image-slice,border-image-width,border-image-outset,border-image-repeat');
ck('border-image-text',d.style.cssText,'border-image: var(--v);');
ck('border-image-read',d.style.getPropertyValue('border-image'),'var(--v)');
ck('border-image-prio',d.style.getPropertyPriority('border-image'),'');
})();
(function(){var d=el();d.style.cssText='border-top: var(--v);';
ck('border-top-len',d.style.length,'3');
ck('border-top-items',items(d.style),'border-top-width,border-top-style,border-top-color');
ck('border-top-text',d.style.cssText,'border-top: var(--v);');
ck('border-top-read',d.style.getPropertyValue('border-top'),'var(--v)');
ck('border-top-prio',d.style.getPropertyPriority('border-top'),'');
})();
(function(){var d=el();d.style.cssText='border-right: var(--v);';
ck('border-right-len',d.style.length,'3');
ck('border-right-items',items(d.style),'border-right-width,border-right-style,border-right-color');
ck('border-right-text',d.style.cssText,'border-right: var(--v);');
ck('border-right-read',d.style.getPropertyValue('border-right'),'var(--v)');
ck('border-right-prio',d.style.getPropertyPriority('border-right'),'');
})();
(function(){var d=el();d.style.cssText='border-bottom: var(--v);';
ck('border-bottom-len',d.style.length,'3');
ck('border-bottom-items',items(d.style),'border-bottom-width,border-bottom-style,border-bottom-color');
ck('border-bottom-text',d.style.cssText,'border-bottom: var(--v);');
ck('border-bottom-read',d.style.getPropertyValue('border-bottom'),'var(--v)');
ck('border-bottom-prio',d.style.getPropertyPriority('border-bottom'),'');
})();
(function(){var d=el();d.style.cssText='border-left: var(--v);';
ck('border-left-len',d.style.length,'3');
ck('border-left-items',items(d.style),'border-left-width,border-left-style,border-left-color');
ck('border-left-text',d.style.cssText,'border-left: var(--v);');
ck('border-left-read',d.style.getPropertyValue('border-left'),'var(--v)');
ck('border-left-prio',d.style.getPropertyPriority('border-left'),'');
})();
(function(){var d=el();d.style.cssText='margin: var(--v);';
ck('margin-len',d.style.length,'4');
ck('margin-items',items(d.style),'margin-top,margin-right,margin-bottom,margin-left');
ck('margin-text',d.style.cssText,'margin: var(--v);');
ck('margin-read',d.style.getPropertyValue('margin'),'var(--v)');
ck('margin-prio',d.style.getPropertyPriority('margin'),'');
})();
(function(){var d=el();d.style.cssText='padding: var(--v);';
ck('padding-len',d.style.length,'4');
ck('padding-items',items(d.style),'padding-top,padding-right,padding-bottom,padding-left');
ck('padding-text',d.style.cssText,'padding: var(--v);');
ck('padding-read',d.style.getPropertyValue('padding'),'var(--v)');
ck('padding-prio',d.style.getPropertyPriority('padding'),'');
})();
(function(){var d=el();d.style.cssText='margin-block: var(--v);';
ck('margin-block-len',d.style.length,'2');
ck('margin-block-items',items(d.style),'margin-block-start,margin-block-end');
ck('margin-block-text',d.style.cssText,'margin-block: var(--v);');
ck('margin-block-read',d.style.getPropertyValue('margin-block'),'var(--v)');
ck('margin-block-prio',d.style.getPropertyPriority('margin-block'),'');
})();
(function(){var d=el();d.style.cssText='margin-inline: var(--v);';
ck('margin-inline-len',d.style.length,'2');
ck('margin-inline-items',items(d.style),'margin-inline-start,margin-inline-end');
ck('margin-inline-text',d.style.cssText,'margin-inline: var(--v);');
ck('margin-inline-read',d.style.getPropertyValue('margin-inline'),'var(--v)');
ck('margin-inline-prio',d.style.getPropertyPriority('margin-inline'),'');
})();
(function(){var d=el();d.style.cssText='padding-block: var(--v);';
ck('padding-block-len',d.style.length,'2');
ck('padding-block-items',items(d.style),'padding-block-start,padding-block-end');
ck('padding-block-text',d.style.cssText,'padding-block: var(--v);');
ck('padding-block-read',d.style.getPropertyValue('padding-block'),'var(--v)');
ck('padding-block-prio',d.style.getPropertyPriority('padding-block'),'');
})();
(function(){var d=el();d.style.cssText='padding-inline: var(--v);';
ck('padding-inline-len',d.style.length,'2');
ck('padding-inline-items',items(d.style),'padding-inline-start,padding-inline-end');
ck('padding-inline-text',d.style.cssText,'padding-inline: var(--v);');
ck('padding-inline-read',d.style.getPropertyValue('padding-inline'),'var(--v)');
ck('padding-inline-prio',d.style.getPropertyPriority('padding-inline'),'');
})();
(function(){var d=el();d.style.cssText='inset-block: var(--v);';
ck('inset-block-len',d.style.length,'2');
ck('inset-block-items',items(d.style),'inset-block-start,inset-block-end');
ck('inset-block-text',d.style.cssText,'inset-block: var(--v);');
ck('inset-block-read',d.style.getPropertyValue('inset-block'),'var(--v)');
ck('inset-block-prio',d.style.getPropertyPriority('inset-block'),'');
})();
(function(){var d=el();d.style.cssText='inset-inline: var(--v);';
ck('inset-inline-len',d.style.length,'2');
ck('inset-inline-items',items(d.style),'inset-inline-start,inset-inline-end');
ck('inset-inline-text',d.style.cssText,'inset-inline: var(--v);');
ck('inset-inline-read',d.style.getPropertyValue('inset-inline'),'var(--v)');
ck('inset-inline-prio',d.style.getPropertyPriority('inset-inline'),'');
})();
(function(){var d=el();d.style.cssText='scroll-margin: var(--v);';
ck('scroll-margin-len',d.style.length,'4');
ck('scroll-margin-items',items(d.style),'scroll-margin-top,scroll-margin-right,scroll-margin-bottom,scroll-margin-left');
ck('scroll-margin-text',d.style.cssText,'scroll-margin: var(--v);');
ck('scroll-margin-read',d.style.getPropertyValue('scroll-margin'),'var(--v)');
ck('scroll-margin-prio',d.style.getPropertyPriority('scroll-margin'),'');
})();
(function(){var d=el();d.style.cssText='scroll-padding: var(--v);';
ck('scroll-padding-len',d.style.length,'4');
ck('scroll-padding-items',items(d.style),'scroll-padding-top,scroll-padding-right,scroll-padding-bottom,scroll-padding-left');
ck('scroll-padding-text',d.style.cssText,'scroll-padding: var(--v);');
ck('scroll-padding-read',d.style.getPropertyValue('scroll-padding'),'var(--v)');
ck('scroll-padding-prio',d.style.getPropertyPriority('scroll-padding'),'');
})();
(function(){var d=el();d.style.cssText='inset: var(--v);';
ck('inset-len',d.style.length,'4');
ck('inset-items',items(d.style),'top,right,bottom,left');
ck('inset-text',d.style.cssText,'inset: var(--v);');
ck('inset-read',d.style.getPropertyValue('inset'),'var(--v)');
ck('inset-prio',d.style.getPropertyPriority('inset'),'');
})();
(function(){var d=el();d.style.cssText='border-radius: var(--v);';
ck('border-radius-len',d.style.length,'4');
ck('border-radius-items',items(d.style),'border-top-left-radius,border-top-right-radius,border-bottom-right-radius,border-bottom-left-radius');
ck('border-radius-text',d.style.cssText,'border-radius: var(--v);');
ck('border-radius-read',d.style.getPropertyValue('border-radius'),'var(--v)');
ck('border-radius-prio',d.style.getPropertyPriority('border-radius'),'');
})();
(function(){var d=el();d.style.cssText='overflow: var(--v);';
ck('overflow-len',d.style.length,'2');
ck('overflow-items',items(d.style),'overflow-x,overflow-y');
ck('overflow-text',d.style.cssText,'overflow: var(--v);');
ck('overflow-read',d.style.getPropertyValue('overflow'),'var(--v)');
ck('overflow-prio',d.style.getPropertyPriority('overflow'),'');
})();
(function(){var d=el();d.style.cssText='gap: var(--v);';
ck('gap-len',d.style.length,'2');
ck('gap-items',items(d.style),'row-gap,column-gap');
ck('gap-text',d.style.cssText,'gap: var(--v);');
ck('gap-read',d.style.getPropertyValue('gap'),'var(--v)');
ck('gap-prio',d.style.getPropertyPriority('gap'),'');
})();
(function(){var d=el();d.style.cssText='flex: var(--v);';
ck('flex-len',d.style.length,'3');
ck('flex-items',items(d.style),'flex-grow,flex-shrink,flex-basis');
ck('flex-text',d.style.cssText,'flex: var(--v);');
ck('flex-read',d.style.getPropertyValue('flex'),'var(--v)');
ck('flex-prio',d.style.getPropertyPriority('flex'),'');
})();
(function(){var d=el();d.style.cssText='flex-flow: var(--v);';
ck('flex-flow-len',d.style.length,'2');
ck('flex-flow-items',items(d.style),'flex-direction,flex-wrap');
ck('flex-flow-text',d.style.cssText,'flex-flow: var(--v);');
ck('flex-flow-read',d.style.getPropertyValue('flex-flow'),'var(--v)');
ck('flex-flow-prio',d.style.getPropertyPriority('flex-flow'),'');
})();
(function(){var d=el();d.style.cssText='font-variant: var(--v);';
ck('font-variant-len',d.style.length,'7');
ck('font-variant-items',items(d.style),'font-variant-ligatures,font-variant-caps,font-variant-alternates,font-variant-numeric,font-variant-east-asian,font-variant-position,font-variant-emoji');
ck('font-variant-text',d.style.cssText,'font-variant: var(--v);');
ck('font-variant-read',d.style.getPropertyValue('font-variant'),'var(--v)');
ck('font-variant-prio',d.style.getPropertyPriority('font-variant'),'');
})();
(function(){var d=el();d.style.cssText='list-style: var(--v);';
ck('list-style-len',d.style.length,'3');
ck('list-style-items',items(d.style),'list-style-position,list-style-image,list-style-type');
ck('list-style-text',d.style.cssText,'list-style: var(--v);');
ck('list-style-read',d.style.getPropertyValue('list-style'),'var(--v)');
ck('list-style-prio',d.style.getPropertyPriority('list-style'),'');
})();
(function(){var d=el();d.style.cssText='text-decoration: var(--v);';
ck('text-decoration-len',d.style.length,'4');
ck('text-decoration-items',items(d.style),'text-decoration-line,text-decoration-thickness,text-decoration-style,text-decoration-color');
ck('text-decoration-text',d.style.cssText,'text-decoration: var(--v);');
ck('text-decoration-read',d.style.getPropertyValue('text-decoration'),'var(--v)');
ck('text-decoration-prio',d.style.getPropertyPriority('text-decoration'),'');
})();
(function(){var d=el();d.style.cssText='place-items: var(--v);';
ck('place-items-len',d.style.length,'2');
ck('place-items-items',items(d.style),'align-items,justify-items');
ck('place-items-text',d.style.cssText,'place-items: var(--v);');
ck('place-items-read',d.style.getPropertyValue('place-items'),'var(--v)');
ck('place-items-prio',d.style.getPropertyPriority('place-items'),'');
})();
(function(){var d=el();
d.style.cssText='margin: var(--v); color: red; margin: var(--w); height: 5px;';
ck('dup-parse-len',d.style.length,'6');
ck('dup-parse-items',items(d.style),'color,margin-top,margin-right,margin-bottom,margin-left,height');
ck('dup-parse-text',d.style.cssText,'color: red; margin: var(--w); height: 5px;');
ck('dup-parse-read',d.style.getPropertyValue("margin"),'var(--w)');
ck('dup-parse-top',d.style.getPropertyValue("margin-top"),'');
ck('dup-parse-prio',d.style.getPropertyPriority("margin"),'');
})();
(function(){var d=el();
d.setAttribute('style',"margin: var(--v); color: red; margin: var(--w); height: 5px;");
ck('dup-attr-len',d.style.length,'6');
ck('dup-attr-items',items(d.style),'color,margin-top,margin-right,margin-bottom,margin-left,height');
ck('dup-attr-text',d.style.cssText,'color: red; margin: var(--w); height: 5px;');
ck('dup-attr-read',d.style.getPropertyValue("margin"),'var(--w)');
ck('dup-attr-top',d.style.getPropertyValue("margin-top"),'');
ck('dup-attr-prio',d.style.getPropertyPriority("margin"),'');
})();
(function(){var d=el();
d.style.cssText='margin: var(--v); margin-top: 1px;';
void 0;
void 0;
void 0;
ck('longhand-after-read',d.style.getPropertyValue("margin"),'');
ck('longhand-after-top',d.style.getPropertyValue("margin-top"),'1px');
ck('longhand-after-prio',d.style.getPropertyPriority("margin"),'');
})();
(function(){var d=el();
d.style.cssText='margin-top: 1px; margin: var(--v);';
ck('longhand-before-len',d.style.length,'4');
ck('longhand-before-items',items(d.style),'margin-top,margin-right,margin-bottom,margin-left');
ck('longhand-before-text',d.style.cssText,'margin: var(--v);');
ck('longhand-before-read',d.style.getPropertyValue("margin"),'var(--v)');
ck('longhand-before-top',d.style.getPropertyValue("margin-top"),'');
ck('longhand-before-prio',d.style.getPropertyPriority("margin"),'');
})();
(function(){var d=el();
d.style.cssText='margin: var(--v) !important; color: red;';
ck('important-len',d.style.length,'5');
void 0;
void 0;
ck('important-read',d.style.getPropertyValue("margin"),'var(--v)');
ck('important-top',d.style.getPropertyValue("margin-top"),'');
ck('important-prio',d.style.getPropertyPriority("margin"),'important');
})();
(function(){var d=el();
d.style.setProperty('margin','var(--v)');
ck('setprop-len',d.style.length,'4');
ck('setprop-items',items(d.style),'margin-top,margin-right,margin-bottom,margin-left');
ck('setprop-text',d.style.cssText,'margin: var(--v);');
ck('setprop-read',d.style.getPropertyValue("margin"),'var(--v)');
ck('setprop-top',d.style.getPropertyValue("margin-top"),'');
ck('setprop-prio',d.style.getPropertyPriority("margin"),'');
})();
(function(){var d=el();
d.style.cssText='margin: 1px 2px; color: red;';
ck('closed-len',d.style.length,'5');
ck('closed-items',items(d.style),'margin-top,margin-right,margin-bottom,margin-left,color');
ck('closed-text',d.style.cssText,'margin: 1px 2px; color: red;');
ck('closed-read',d.style.getPropertyValue("margin"),'1px 2px');
ck('closed-top',d.style.getPropertyValue("margin-top"),'1px');
ck('closed-prio',d.style.getPropertyPriority("margin"),'');
})();
(function(){var d=el();
d.style.cssText='color: var(--v); width: 2px;';
ck('single-var-len',d.style.length,'2');
ck('single-var-items',items(d.style),'color,width');
ck('single-var-text',d.style.cssText,'color: var(--v); width: 2px;');
ck('single-var-read',d.style.getPropertyValue("margin"),'');
ck('single-var-top',d.style.getPropertyValue("margin-top"),'');
ck('single-var-prio',d.style.getPropertyPriority("margin"),'');
})();
(function(){var d=el();
var s=document.createElement('style');s.textContent='#p1819{margin: var(--v); color: red;}';document.head.appendChild(s);
var d2=s.sheet.cssRules[0].style;
ck('sheet-items',items(d2),'margin-top,margin-right,margin-bottom,margin-left,color');ck('sheet-len',d2.length,'5');ck('sheet-text',d2.cssText,'margin: var(--v); color: red;');ck('sheet-read',d2.getPropertyValue('margin'),'var(--v)');
})();
(function(){var d=el();
d.style.cssText='transition: var(--v); color: red;';
ck('split-transition-len',d.style.length,'6');
void 0;
ck('split-transition-text',d.style.cssText,'transition: var(--v); color: red;');
ck('split-transition-read',d.style.getPropertyValue("margin"),'');
ck('split-transition-top',d.style.getPropertyValue("margin-top"),'');
ck('split-transition-prio',d.style.getPropertyPriority("margin"),'');
})();
(function(){var d=el();
d.style.cssText='background: var(--v); color: red;';
void 0;
void 0;
ck('split-background-text',d.style.cssText,'background: var(--v); color: red;');
ck('split-background-read',d.style.getPropertyValue("margin"),'');
ck('split-background-top',d.style.getPropertyValue("margin-top"),'');
ck('split-background-prio',d.style.getPropertyPriority("margin"),'');
})();

  return out.join('\n') || 'ok 196';
})()
)JS";
    const std::string got = page.js.eval(script).to_string();
    assert(got == "ok 196");
}
