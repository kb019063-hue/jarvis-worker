function OUT(s) { console.log(s); }
function say(k,v){ OUT(k+' => '+JSON.stringify(v)); }
function get(d){try{return d.cssText;}catch(e){return e.name;}}
var host=document.getElementById('host');
var styles=[getComputedStyle(host), getComputedStyle(host,'::before'), getComputedStyle(host,'::after')];
for (var i=0;i<styles.length;i++){
  say('computed '+i+' text',get(styles[i]));
  say('computed '+i+' custom',styles[i].getPropertyValue('--a'));
  var err='';try{styles[i].cssText='';}catch(e){err=e.name;}say('computed '+i+' empty setter',err);
}
var sheet=document.getElementById('rules').sheet;
var rule=sheet.cssRules[2].style, font=sheet.cssRules[0].style, keyframe=sheet.cssRules[1].cssRules[0].style;
say('element inline',host.style.cssText); say('rule text',rule.cssText); say('font face',font.cssText); say('keyframe',keyframe.cssText);
var descriptor=Object.getOwnPropertyDescriptor(CSSStyleDeclaration.prototype,'cssText');
say('getter exists',typeof descriptor.get); say('setter exists',typeof descriptor.set);
var getter=descriptor.get; var invalid='';try{getter.call({});}catch(e){invalid=e.name;}say('illegal receiver',invalid);
say('borrow computed',getter.call(styles[0])); say('borrow inline',getter.call(host.style)); say('borrow rule',getter.call(rule));
var fr=document.createElement('iframe');document.body.appendChild(fr);
var w=fr.contentWindow, d=fr.contentDocument, c=d.createElement('div');c.style.color='red';d.body.appendChild(c);
var own=w.getComputedStyle(c), external=getComputedStyle(c);
say('frame own before',getter.call(own));say('frame external before',getter.call(external));
fr.remove();say('frame own dead getter borrowed',getter.call(own));say('frame external dead',external.cssText);
say('end','reached');
