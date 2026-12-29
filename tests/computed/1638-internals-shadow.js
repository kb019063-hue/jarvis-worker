function OUT(s) { console.log(s); }
function roots1638(){
 var result=[];function line(q,v){result.push(q+' => '+JSON.stringify(v));}
 function attempt(f){try{return f();}catch(e){return 'THROW:'+e.name;}}
 var desc=Object.getOwnPropertyDescriptor(ElementInternals.prototype,'shadowRoot');
 line('descriptor',desc?[typeof desc.get,typeof desc.set,desc.enumerable,desc.configurable]:null);
 class RootHost1638 extends HTMLElement{}
 customElements.define('root-host-1638',RootHost1638);
 var first=null,firstRoot=null;
 ['open','closed'].forEach(function(mode){
  var host=new RootHost1638();document.body.appendChild(host);var i=host.attachInternals();
  line(mode+' initially null',i.shadowRoot===null);line(mode+' initially own',i.hasOwnProperty('shadowRoot'));
  var root=host.attachShadow({mode:mode});root.innerHTML='<p id="inside">text</p><slot></slot>';
  line(mode+' matches root',i.shadowRoot===root);
  line(mode+' public visibility',[host.shadowRoot===root,host.shadowRoot===null]);
  line(mode+' root details',i.shadowRoot?[i.shadowRoot instanceof ShadowRoot,i.shadowRoot.host===host,i.shadowRoot.mode,Object.prototype.toString.call(i.shadowRoot)]:null);
  line(mode+' stable identity',i.shadowRoot===i.shadowRoot);
  line(mode+' contents',i.shadowRoot?i.shadowRoot.querySelector('#inside').textContent:null);
  line(mode+' ordinary and composed root',i.shadowRoot?[i.shadowRoot.firstChild.getRootNode()===root,i.shadowRoot.firstChild.getRootNode({composed:true})===document]:null);
  if(i.shadowRoot)i.shadowRoot.firstChild.textContent='changed';line(mode+' write through root',root.firstChild.textContent);
  host.remove();line(mode+' detached identity',i.shadowRoot===root);
  var fragment=document.createDocumentFragment();fragment.appendChild(host);line(mode+' fragment identity',i.shadowRoot===root);
  document.body.appendChild(host);line(mode+' reconnected identity',i.shadowRoot===root);
  var ordinary=document.implementation.createHTMLDocument('other');ordinary.adoptNode(host);line(mode+' adopted identity',[i.shadowRoot===root,root.ownerDocument===ordinary]);
  document.body.appendChild(host);line(mode+' adoption back identity',[i.shadowRoot===root,root.ownerDocument===document]);
  if(typeof gc==='function')gc();line(mode+' GC identity',i.shadowRoot===root);
  line(mode+' strict write',attempt(function(){'use strict';i.shadowRoot=null;return 'accepted';}));
  line(mode+' Reflect.set',Reflect.set(i,'shadowRoot',null));
  line(mode+' readonly unchanged',[i.shadowRoot===root,i.hasOwnProperty('shadowRoot')]);
  line(mode+' duplicate attachShadow',attempt(function(){host.attachShadow({mode:mode});return 'accepted';}));
  line(mode+' duplicate cannot replace',[i.shadowRoot===root,root.firstChild.textContent]);
  var clone=host.cloneNode(true),ci=clone.attachInternals();line(mode+' clone has no root',[ci.shadowRoot===null,clone.shadowRoot===null]);
  var cloneRoot=clone.attachShadow({mode:mode});line(mode+' clone own root',[ci.shadowRoot===cloneRoot,ci.shadowRoot===i.shadowRoot]);
  if(first){line('different hosts do not alias',[i!==first,i.shadowRoot!==firstRoot]);}
  else {first=i;firstRoot=root;}
  line(mode+' host getter remains private',host.shadowRoot===null);
 });
 [null,{},document,new RootHost1638(),firstRoot,Object.create(ElementInternals.prototype)].forEach(function(v,n){line('getter brand '+n,attempt(function(){return desc?desc.get.call(v):'missing';}));});
 line('getter no args required',attempt(function(){return desc?desc.get.call(first,1,2,3)===firstRoot:'missing';}));
 Object.defineProperty(first,'shadowRoot',{value:'expando',configurable:true});
 line('own property shadows not state',[first.shadowRoot,desc?desc.get.call(first)===firstRoot:false]);delete first.shadowRoot;line('delete own restores getter',first.shadowRoot===firstRoot);
 ['open','closed'].forEach(function(mode,n){
  class Before1638 extends HTMLElement{constructor(){super();this.root1638=this.attachShadow({mode:mode});this.i1638=this.attachInternals();this.seen1638=this.i1638.shadowRoot===this.root1638;}}
  customElements.define('before-shadow-1638-'+n,Before1638);var e=new Before1638();line(mode+' root before internals',[e.seen1638,e.i1638.shadowRoot===e.root1638]);
  class After1638 extends HTMLElement{constructor(){super();this.i1638=this.attachInternals();this.before1638=this.i1638.shadowRoot===null;this.root1638=this.attachShadow({mode:mode});this.seen1638=this.i1638.shadowRoot===this.root1638;}}
  customElements.define('after-shadow-1638-'+n,After1638);var e2=document.createElement('after-shadow-1638-'+n);line(mode+' root after internals',[e2.before1638,e2.seen1638,e2.i1638.shadowRoot===e2.root1638]);
  var late=document.createElement('late-shadow-1638-'+n);var lateRoot=late.attachShadow({mode:mode});document.body.appendChild(late);
  class Late1638 extends HTMLElement{constructor(){super();this.i1638=this.attachInternals();this.seen1638=this.i1638.shadowRoot===lateRoot;}}
  customElements.define('late-shadow-1638-'+n,Late1638);line(mode+' root before upgrade',[late instanceof Late1638,late.seen1638,late.i1638.shadowRoot===lateRoot,late.i1638.shadowRoot===null,late.shadowRoot===lateRoot]);
  var fresh=document.createElement('fresh-upgrade-shadow-1638-'+n);document.body.appendChild(fresh);
  class Fresh1638 extends HTMLElement{constructor(){super();this.i1638=this.attachInternals();this.before1638=this.i1638.shadowRoot===null;this.root1638=this.attachShadow({mode:mode});this.seen1638=this.i1638.shadowRoot===this.root1638;}}
  customElements.define('fresh-upgrade-shadow-1638-'+n,Fresh1638);line(mode+' root during upgrade',[fresh instanceof Fresh1638,fresh.before1638,fresh.seen1638,fresh.i1638.shadowRoot===fresh.root1638]);
 });
 first.role='button';first.ariaLabel='unchanged';line('ARIA defaults preserved',[first.role,first.ariaLabel,first.shadowRoot===firstRoot]);
 return result;
}
roots1638().forEach(OUT);
