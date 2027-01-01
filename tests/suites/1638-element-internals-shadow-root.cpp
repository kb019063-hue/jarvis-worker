// Phase 1638: independent Chromium 158 shadow-root identity and availability.
TEST(element_internals_reads_its_eligible_shadow_root) {
    TestPage page;
    page.load("<!doctype html><html><body></body></html>");
    const std::string actual = page.js.eval(R"JS(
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
roots1638().join('\n');
)JS").to_string();
    const std::string expected = R"EXPECTED(descriptor => ["function","undefined",true,true]
open initially null => true
open initially own => false
open matches root => true
open public visibility => [true,false]
open root details => [true,true,"open","[object ShadowRoot]"]
open stable identity => true
open contents => "text"
open ordinary and composed root => [true,true]
open write through root => "changed"
open detached identity => true
open fragment identity => true
open reconnected identity => true
open adopted identity => [true,true]
open adoption back identity => [true,true]
open GC identity => true
open strict write => "THROW:TypeError"
open Reflect.set => false
open readonly unchanged => [true,false]
open duplicate attachShadow => "THROW:NotSupportedError"
open duplicate cannot replace => [true,"changed"]
open clone has no root => [true,true]
open clone own root => [true,false]
open host getter remains private => false
closed initially null => true
closed initially own => false
closed matches root => true
closed public visibility => [false,true]
closed root details => [true,true,"closed","[object ShadowRoot]"]
closed stable identity => true
closed contents => "text"
closed ordinary and composed root => [true,true]
closed write through root => "changed"
closed detached identity => true
closed fragment identity => true
closed reconnected identity => true
closed adopted identity => [true,true]
closed adoption back identity => [true,true]
closed GC identity => true
closed strict write => "THROW:TypeError"
closed Reflect.set => false
closed readonly unchanged => [true,false]
closed duplicate attachShadow => "THROW:NotSupportedError"
closed duplicate cannot replace => [true,"changed"]
closed clone has no root => [true,true]
closed clone own root => [true,false]
different hosts do not alias => [true,true]
closed host getter remains private => true
getter brand 0 => "THROW:TypeError"
getter brand 1 => "THROW:TypeError"
getter brand 2 => "THROW:TypeError"
getter brand 3 => "THROW:TypeError"
getter brand 4 => "THROW:TypeError"
getter brand 5 => "THROW:TypeError"
getter no args required => true
own property shadows not state => ["expando",true]
delete own restores getter => true
open root before internals => [true,true]
open root after internals => [true,true,true]
open root before upgrade => [true,false,false,true,true]
open root during upgrade => [true,true,true,true]
closed root before internals => [true,true]
closed root after internals => [true,true,true]
closed root before upgrade => [true,false,false,true,false]
closed root during upgrade => [true,true,true,true]
ARIA defaults preserved => ["button","unchanged",true])EXPECTED";
    if (actual != expected) std::cerr << "internals shadow snapshots:\n" << actual << "\n";
    assert(actual == expected);

    // A root with availability false is not exposed even if its host later
    // becomes custom. Nor does the getter cache an earlier null or root.
    {
        JsValue target = page.js.eval("document.createElement('root-host-1638')");
        auto element = std::static_pointer_cast<Element>(target.object_val->dom_node);
        JsValue internals = target.get_property("attachInternals").call_with_this(target, {});
        auto root = element->attach_shadow("closed");
        assert(!root->available_to_element_internals());
        assert(internals.get_property("shadowRoot").is_nullish());
        root->set_available_to_element_internals(true);
        JsValue exposed = internals.get_property("shadowRoot");
        assert(exposed.object_val && exposed.object_val->dom_node == root);
        root->set_available_to_element_internals(false);
        assert(internals.get_property("shadowRoot").is_nullish());
        auto* home = dom::realm_if_any(*element);
        assert(home);
        element->set_custom_state(CustomElementState::FailedUpgrade);
        assert(!dom::custom_element_has_internals_state(*home, *element));
        element->set_custom_state(CustomElementState::Custom);
        assert(dom::custom_element_has_internals_state(*home, *element));
        assert(internals.get_property("shadowRoot").is_nullish());
    }
    // Internals retains target -> closed root through collector tracing, but
    // dropping the last script handle releases both, without native cycles.
    std::weak_ptr<Node> weak_host, weak_root;
    JsValue held;
    {
        JsValue target = page.js.eval("(function(){var e=document.createElement('root-host-1638');e.attachShadow({mode:'closed'});return e;})()");
        weak_host = target.object_val->dom_node;
        held = target.get_property("attachInternals").call_with_this(target, {});
        JsValue root = held.get_property("shadowRoot");
        weak_root = root.object_val->dom_node;
    }
    auto& heap = Heap::default_heap();
    heap.register_root(&held);
    heap.collect_garbage();
    assert(!weak_host.expired() && !weak_root.expired());
    held = JsValue::make_undefined();
    heap.unregister_root(&held);
    heap.collect_garbage();
    assert(weak_host.expired() && weak_root.expired());
}
