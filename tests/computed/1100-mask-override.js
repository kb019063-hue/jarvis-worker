function OUT(s) { console.log(s); }
// Phase 1100: a `mask` declaration and a longhand written after it, through
// the style attribute and through the style object -- 1,078 cases, one for
// each value and override and door. Run it as
//   tools/watch/try.sh --cases ' | ' tests/computed/1100-mask-override
// The question of a line is the case: `mask [value, [property, override], door]`.
var V=["none", "repeat", "space", "round", "no-repeat", "repeat-x", "repeat-y", "repeat no-repeat", "none space", "none, none", "none, space", "space, none", "none, none, none", "url(a.png)", "url(a.png) no-repeat", "url(a.png), none", "linear-gradient(red, blue)", "linear-gradient(red, blue) repeat-x", "url(a.png) center / cover no-repeat", "none right bottom / 10px 20px repeat-x border-box", "none luminance", "none alpha", "none no-clip", "none border-box no-clip", "none intersect", "initial", "inherit", "unset", "revert", "revert-layer", "var(--m)", "var(--m, none)", "none none", "repeat-x round", "cover", "none / cover", "none center / cover contain", "none center /", "none left right top bottom", "url(a.png) url(b.png)", "none,", "/", "none !important", "", "0", "auto", "1px", "center"],O=[["none", ""], ["mask", "none"], ["mask-image", "none"], ["mask-image", "none, none"], ["mask-image", "url(b.png)"], ["mask-repeat", "no-repeat"], ["mask-repeat", "space, round"], ["mask-repeat", "inherit"], ["mask-repeat", ""], ["mask", "space"], ["color", "red"]],P=["mask", "mask-image", "mask-repeat", "color", "line-height"],h=document.getElementById('host');
for(var i=0;i<V.length;i++)for(var j=0;j<O.length;j++)for(var door=0;door<2;door++){
 h.innerHTML='<div></div>';var x=h.firstChild;
 if(door===0){x.setAttribute('style','mask: '+V[i]);if(O[j][0]!=='none')x.style.setProperty(O[j][0],O[j][1]);}
 else {x.style.setProperty('mask',V[i]);if(O[j][0]!=='none')x.style.setProperty(O[j][0],O[j][1]);}
 var key=JSON.stringify([V[i],O[j],door]),s=getComputedStyle(x);
 OUT('mask '+key+' | cssText => '+x.style.cssText);
 for(var k=0;k<P.length;k++){OUT('mask '+key+' | specified '+P[k]+' => '+x.style.getPropertyValue(P[k]));OUT('mask '+key+' | computed '+P[k]+' => '+s.getPropertyValue(P[k]));}
}
OUT('mask the end => reached');
