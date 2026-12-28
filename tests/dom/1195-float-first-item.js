function OUT(s) { console.log(s); }
var root=document.getElementById('root');
function ask(name, floats, content, extra) {
 var h=document.createElement('div');h.className='host';h.style.cssText=extra||'';h.innerHTML=floats+content;root.appendChild(h);
 var r=h.getBoundingClientRect(), x=h.querySelector('.target').getBoundingClientRect();
 OUT(name+' => '+Math.round((x.left-r.left)*100)/100+','+Math.round((x.top-r.top)*100)/100+','+Math.round(r.height*100)/100);
}
var fl='<i class="f"></i>';
ask('wide word',fl,'<span class=target>host</span>');
ask('short word',fl,'<span class=target>ho st</span>');
ask('atomic',fl,'<span class="target x"></span>');
ask('right float','<i class="f" style="float:right"></i>','<span class=target>host</span>');
ask('fit float','<i class="f" style="width:5px"></i>','<span class=target>host</span>');
ask('oversized',fl,'<span class=target>abcdefghij</span>');
ask('no float','','<span class=target>abcdefghij</span>');
ask('nowrap',fl,'<span class=target>host</span>','white-space:nowrap');
ask('negative indent',fl,'<span class=target>host</span>','text-indent:-40px');
ask('two floats','<i class="f" style="width:20px;height:12px"></i><i class="f" style="float:right;width:20px;height:35px"></i>','<span class=target>host</span>');
ask('pre',fl,'<span class=target>host</span>','white-space:pre');
ask('pre-wrap',fl,'<span class=target>host</span>','white-space:pre-wrap');
ask('fit 29px', '<i class="f" style="width:20px"></i>','<span class=target>ho st</span>');
ask('exact 47px',fl,'<span class="target x" style="width:3px"></span>');
ask('indent positive',fl,'<span class=target>host</span>','text-indent:10px');
ask('empty inline',fl,'<span></span><span class=target>host</span>');
ask('space before',fl,'   <span class=target>host</span>');
ask('small first letter',fl,'<span class=target>h</span><span>ost</span>');
ask('break-all',fl,'<span class=target>host</span>','word-break:break-all');
ask('word then longer','<i class="f" style="width:20px;height:35px"></i>','<span class=target>hi host</span>');
ask('second tall atomic','<i class="f" style="width:20px;height:35px"></i>','<span>hi </span><span class="target x"></span>');
ask('no-width float','<i class="f" style="width:0"></i>','<span class=target>host</span>');
ask('split word floats','<i class="f" style="width:20px;height:12px"></i>','<span class=target>h</span><span>ost</span>');
ask('split word nested','<i class="f" style="width:20px;height:12px"></i>','<span class=target>ho<b>st</b></span>');
ask('overflow-wrap','<i class="f" style="width:20px;height:12px"></i>','<span class=target>abcdefgh</span>','overflow-wrap:anywhere');
ask('wrap break-all wide','<i class="f" style="width:20px;height:12px"></i>','<span class=target>abcdefgh</span>','word-break:break-all');
ask('after line break',fl,'<br><span class=target>host</span>');
ask('nonzero text line','<i class="f" style="width:20px;height:35px"></i>','<span>hi </span><span class=target>host</span>');
OUT('end => reached');
