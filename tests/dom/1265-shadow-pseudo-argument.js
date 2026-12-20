function OUT(s) { console.log(s); }
var e=document.getElementById('x');
var names=['::part(x)','::PART(x)','::part()','::part(foo bar)','::part(*)','::part( x )','::part(x) ','::part(x)::before','::slotted(p)','::SLOTTED(*)','::slotted()','::slotted(div span)','::slotted(.a)','::slotted( p )','::slotted(*) ','::slotted(p)::before','::before','::after','::backdrop','::first-line','::cue','::particular','::slottedness','part(x)',' ::part(x)'];
for(var i=0;i<names.length;i++){
 var s=getComputedStyle(e,names[i]);
 OUT(JSON.stringify(names[i])+' color => '+s.color);
 OUT(JSON.stringify(names[i])+' content => '+s.content);
 OUT(JSON.stringify(names[i])+' display => '+s.display);
 OUT(JSON.stringify(names[i])+' custom => '+s.getPropertyValue('--foo'));
}
var held = getComputedStyle(e,'::part(x)'), heldSlot = getComputedStyle(e,'::slotted(*)');
function snapshot(label,s) {
 OUT(label+' color => '+s.color);
 OUT(label+' custom => '+s.getPropertyValue('--foo'));
 OUT(label+' length => '+s.length);
 OUT(label+' item => '+s.item(0));
 OUT(label+' text => '+s.cssText);
}
snapshot('part initial',held); snapshot('slotted initial',heldSlot);
e.style.color='red'; e.style.setProperty('--foo','changed');
snapshot('part mutated',held); snapshot('slotted mutated',heldSlot);
e.remove(); snapshot('part detached',held); snapshot('slotted detached',heldSlot);
document.body.appendChild(e); snapshot('part reattached',held); snapshot('slotted reattached',heldSlot);
var failure='';try { held.setProperty('color','red'); } catch(err) { failure=err.name; }
OUT('read-only => '+failure); OUT('element color after => '+getComputedStyle(e).color);
