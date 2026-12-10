function OUT(s) { console.log(s); }
var a=document.getElementById('outer'),p=document.getElementById('parent'),c=document.getElementById('child');var props=['-webkit-text-fill-color','-webkit-box-orient','-webkit-line-clamp','-webkit-tap-highlight-color'];var given=['red','vertical','3','red'];var kws=['','inherit','initial','unset','revert','revert-layer'];
for(var t=0;t<4;t++)for(var i=0;i<kws.length;i++)for(var j=0;j<kws.length;j++){
 a.style.cssText='color: rgb(10,20,30)';p.style.cssText='color: rgb(40,50,60)';c.style.cssText='color: rgb(70,80,90)';
 a.style.setProperty(props[t],given[t]);if(kws[i])p.style.setProperty(props[t],kws[i]);if(kws[j])c.style.setProperty(props[t],kws[j]);
 OUT('case '+t+' '+i+' '+j+' => '+JSON.stringify(getComputedStyle(c).getPropertyValue(props[t])));
}
