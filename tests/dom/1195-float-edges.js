function OUT(s) { console.log(s); }
var root=document.getElementById('root');
var floats=['<i class=f style="margin:3px"></i>','<i class=f style="margin-bottom:8px"></i>','<i class=f style="height:0"></i>','<i class=f style="position:relative;top:20px"></i>','<i class=f style="width:20px;height:12px"></i><i class=f style="width:20px;height:35px;float:right"></i>','<i class=f style="width:47px;height:12px;float:right"></i>'];
var contents=['<span class=target>host</span>','<span class="target x"></span>','<span class=target>hi there</span>'];
for(var f=0;f<floats.length;f++)for(var c=0;c<contents.length;c++){
 var h=document.createElement('div');h.className='host';h.innerHTML=floats[f]+contents[c];root.appendChild(h);
 var clear=document.createElement('div');clear.style.clear='both';root.appendChild(clear);
 var a=h.getBoundingClientRect(),b=h.querySelector('.target').getBoundingClientRect();
 OUT('f'+f+'c'+c+' => '+Math.round(b.left-a.left)+','+Math.round(b.top-a.top)+','+Math.round(a.height));
}
OUT('end => reached');
