function OUT(s) { console.log(s); }
function say(label, value) { OUT(label + ' => ' + JSON.stringify(value)); }
function text(label, declaration) { say(label, declaration.cssText); }
function tryset(label, declaration, value) {
  var result = 'ok'; try { declaration.cssText = value; } catch (e) { result = e.name; }
  say(label, result);
}
var target = document.getElementById('target');
var style = getComputedStyle(target), pseudo = getComputedStyle(target, '::before');
text('computed initial', style); text('pseudo initial', pseudo);
say('computed color', style.color); say('computed margin', style.marginLeft);
say('computed has entries', style.length > 0); say('computed property', style.getPropertyValue('padding-left'));
tryset('computed assignment', style, 'color: red');
say('computed remains color', style.color); text('computed after refusal', style);
target.style.color = 'rgb(7, 8, 9)'; target.style.marginLeft = '12px';
text('computed after mutation live', style); text('pseudo after mutation live', pseudo);
say('computed color after mutation', style.color); say('computed margin after mutation', style.marginLeft);
target.remove(); text('computed after disconnect', style); say('disconnected color', style.color);
document.body.appendChild(target); text('computed after reconnect', style); say('reconnected color', style.color);
var detached = document.createElement('div'); detached.style.color = 'red';
text('detached computed', getComputedStyle(detached));
var doc = document.implementation.createHTMLDocument('x'), el = doc.createElement('div');
el.style.color = 'red'; doc.body.appendChild(el); var noView = getComputedStyle(el);
text('windowless computed', noView); document.body.appendChild(el); text('windowless adopted live', noView);
say('windowless adopted color', noView.color); doc.body.appendChild(el); text('windowless returned live', noView);
var svg = document.createElementNS('http://www.w3.org/2000/svg','svg');
svg.setAttribute('style','color: red'); document.body.appendChild(svg); text('svg computed', getComputedStyle(svg));
var host=document.createElement('div');document.body.appendChild(host);
var shadow=host.attachShadow({mode:'open'}), inside=document.createElement('span'); inside.style.color='red'; shadow.appendChild(inside);
text('shadow computed',getComputedStyle(inside));
var iframe = document.createElement('iframe'); document.body.appendChild(iframe);
var fd=iframe.contentDocument, fw=iframe.contentWindow, child=fd.createElement('div');
child.style.color='red';fd.body.appendChild(child);var fromParent=getComputedStyle(child), fromChild=fw.getComputedStyle(child);
text('frame parent computed',fromParent);text('frame own computed',fromChild);iframe.remove();
text('removed frame parent computed',fromParent);text('removed frame own computed',fromChild);
var inline=document.createElement('div').style; text('inline empty',inline);
inline.cssText='color: red; margin-left: 3px;';text('inline assigned',inline);
inline.setProperty('color','blue','important');text('inline mutated',inline);
var rule=document.getElementById('sheet').sheet.cssRules[0].style;text('rule initial',rule);
rule.cssText='color: red; margin-left: 3px;';text('rule assigned',rule);
rule.setProperty('color','blue','important');text('rule mutated',rule);
var readonly=''; try{style.setProperty('color','red');}catch(e){readonly=e.name;}say('computed method refusal',readonly);
say('end','reached');
