function OUT(s) { console.log(s); }
function ask(q,f){try{OUT(q+' => '+String(f()))}catch(e){OUT(q+' => threw '+e.name)}}
function fresh(){var c=document.createElement('canvas');c.width=8;c.height=8;return c.getContext('2d')}
function initial(n){return n==='lineWidth'?4:n==='globalCompositeOperation'?'copy':'rgba(255, 0, 0, 0.5)'}
function changed(n){return n==='lineWidth'?2:n==='globalCompositeOperation'?'source-over':'#0000ff'}
for(var ni=0;ni<4;ni++)for(var mode=0;mode<4;mode++){(function(n,mode){
 var x=fresh(),calls=0,p=Object.getPrototypeOf(x),old=Object.getOwnPropertyDescriptor(p,n),q=n+'/'+mode;
 x[n]=initial(n);x.save();x[n]=changed(n);
 if(mode===0)Object.defineProperty(x,n,{value:'author',writable:true,configurable:true});
 if(mode===1)Object.defineProperty(x,n,{get:function(){calls++;return 'author'},set:function(v){calls++;},configurable:true});
 if(mode===2)Object.defineProperty(p,n,{value:'author',writable:true,configurable:true});
 if(mode===3)Object.defineProperty(p,n,{get:function(){return 'author'},set:function(v){calls++;},configurable:true});
 x[n]='assignment';
 ask(q+'/assigned',function(){return x[n]});ask(q+'/calls',function(){return calls});
 if(mode<2)delete x[n];else if(old)Object.defineProperty(p,n,old);else delete p[n];
 ask(q+'/shadow-deleted',function(){return x[n]});
 x.restore();
 ask(q+'/restored',function(){return x[n]});ask(q+'/calls-after',function(){return calls});
 Object.defineProperty(x,n,{value:'after',writable:true,configurable:true});delete x[n];
 ask(q+'/own-after-restore',function(){return x[n]});
})(['fillStyle','strokeStyle','lineWidth','globalCompositeOperation'][ni],mode)}
for(var mode=0;mode<3;mode++){(function(mode){
 var x=fresh(),n='fillStyle',q='reset/'+mode;x[n]='red';x.save();x[n]='blue';
 if(mode===0)Object.defineProperty(x,n,{value:'author',writable:true,configurable:true});
 if(mode===1)Object.defineProperty(x,n,{get:function(){return 'author'},configurable:true});
 if(mode===2)Object.defineProperty(x,n,{value:'author',writable:false,configurable:false});
 if(mode!==2)x.canvas.width=8;else x.reset();
 ask(q+'/reset',function(){return x[n]});delete x[n];
 ask(q+'/deleted',function(){return x[n]});
})(mode)}
OUT('the end => reached');
