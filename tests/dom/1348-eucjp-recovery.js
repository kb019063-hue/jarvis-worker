function OUT(s) { console.log(s); }
function text(s){return JSON.stringify(s).replace(/\x7f/g, '\\u007f');}
function one(label, config){
 var d=new TextDecoder(config.enc || 'euc-jp',{fatal:config.fatal!==false});
 var calls=config.calls;
 for(var i=0;i<calls.length;i++){
  var c=calls[i];
  try {var v=c.bytes===null?d.decode():d.decode(new Uint8Array(c.bytes),{stream:c.stream});OUT(label+'/'+i+' => '+text(v));}
  catch(e){OUT(label+'/'+i+' => '+e.name);}
 }
}
var cases = [
 [[0x8f,0xa2,0x20], [0xa1,0xa1]],
 [[0x8f,0xa2,0x41,0x42,0x43], [0xa1,0xa1]],
 [[0x8f,0xa2,0x00,0x5a], []],
 [[0x8f,0xa2,0x7f,0x21], []],
 [[0xa1,0x20,0x41], []],
 [[0x8e,0x20,0x41], []],
 [[0x8f,0x20,0x41], []],
 [[0xff,0x41,0x42], []],
 [[0x8f,0xa1,0xff,0x41], [0x42]],
 [[0x8f,0xa1,0xa1,0x41], [0x42]],
 [[0x8f,0xa2,0x20,0x8f,0xa2,0x21,0x58], [0x59]],
 [[0x8f,0xa2,0x20,0xa1], [0xa1]],
 [[0x8f,0xa2], [0x20,0x58]],
 [[0x8f], [0xa2,0x20,0x58]],
 [[0xa1], [0x20,0x58]],
 [[0x8e], [0x20,0x58]]
];
for(var i=0;i<cases.length;i++){
 one('fatal-stream/'+i,{calls:[{bytes:cases[i][0],stream:true},{bytes:cases[i][1],stream:true},{bytes:null}]});
 one('fatal-once/'+i,{calls:[{bytes:cases[i][0],stream:false},{bytes:cases[i][1],stream:false},{bytes:null}]});
 one('replace/'+i,{fatal:false,calls:[{bytes:cases[i][0],stream:true},{bytes:cases[i][1],stream:true},{bytes:null}]});
}
for(var k=0;k<3;k++){
 var second = k===0 ? {bytes:null} : {bytes:[0x5a],stream:k===1};
 one('followup/'+k,{calls:[{bytes:[0x8f,0xa2,0x20,0x41,0x42],stream:true},second,{bytes:[0x43],stream:false},{bytes:null}]});
}
one('utf8-control',{enc:'utf-8',calls:[{bytes:[0xff,0x41],stream:true},{bytes:[0x42],stream:true},{bytes:null}]});
for(var v=0;v<128;v++){
 one('ascii-'+v,{calls:[{bytes:[0x8f,0xa2,v,0x58],stream:true},{bytes:[0xa1,0xa1],stream:false},{bytes:null}]});
}
one('two-errors',{calls:[{bytes:[0xa1,0x20,0x58],stream:true},{bytes:[0x8e,0x21,0x59],stream:true},{bytes:[0x5a],stream:false},{bytes:null}]});
