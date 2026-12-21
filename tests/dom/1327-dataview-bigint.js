function OUT(s) { console.log(s); }
function result(label, f) { try { OUT(label+' => '+f()); } catch(e) { OUT(label+' => '+e.name); } }
function bytes(d) { var a=[]; for(var i=0;i<d.byteLength;i++) a.push(d.getUint8(i)); return a.join(','); }
var vals = [0n,1n,-1n,9223372036854775807n,9223372036854775808n,18446744073709551615n,18446744073709551616n,-9223372036854775808n,-9223372036854775809n,90144042682896311822508713865n];
for (var i=0;i<vals.length;i++) for (var e=0;e<2;e++) {
  (function(i,e){ result('round/'+i+'/'+e,function(){var d=new DataView(new ArrayBuffer(8));d.setBigUint64(0,vals[i],!!e);return bytes(d)+'/'+d.getBigInt64(0,!!e)+'/'+d.getBigUint64(0,!!e);});})(i,e);
}
var values = [true,false,'42','-42','18446744073709551615','', 'bad', 0, 1, NaN, null, undefined, Symbol('x'), {valueOf:function(){return 7n;}}, {toString:function(){return '25';},valueOf:function(){return {};}}];
for(var j=0;j<values.length;j++) (function(j){result('convert/'+j,function(){var d=new DataView(new ArrayBuffer(8));d.setBigInt64(0,values[j]);return ''+d.getBigInt64(0);});})(j);
result('byte-offset', function(){var b=new ArrayBuffer(16);var d=new DataView(b,3,8);d.setBigInt64(0,-2n,true);return bytes(new DataView(b));});
result('offset-invalid',function(){return new DataView(new ArrayBuffer(8)).getBigInt64(1);});
result('offset-negative',function(){return new DataView(new ArrayBuffer(8)).getBigUint64(-1);});
result('missing-value',function(){return new DataView(new ArrayBuffer(8)).setBigInt64(0);});
result('getter-brand',function(){return DataView.prototype.getBigInt64.call({});});
result('setter-brand',function(){return DataView.prototype.setBigUint64.call({},0,1n);});
result('getter-name',function(){return DataView.prototype.getBigInt64.name+'/'+DataView.prototype.getBigInt64.length;});
result('setter-name',function(){return DataView.prototype.setBigUint64.name+'/'+DataView.prototype.setBigUint64.length;});
result('getter-construct',function(){return new DataView.prototype.getBigInt64();});
result('value-after-offset',function(){var a=[];var d=new DataView(new ArrayBuffer(8));try{d.setBigInt64({valueOf:function(){a.push('offset');return -1;}},{valueOf:function(){a.push('value');return 1n;}});}catch(e){a.push(e.name);}return a.join(',');});
result('detached-get',function(){var b=new ArrayBuffer(8);var d=new DataView(b);b.transfer();return d.getBigInt64(0);});
result('detached-set-order',function(){var b=new ArrayBuffer(8);var d=new DataView(b);b.transfer();var a=[];try{d.setBigInt64({valueOf:function(){a.push('offset');return 0;}},{valueOf:function(){a.push('value');return 1n;}});}catch(e){a.push(e.name);}return a.join(',');});
result('detach-during-value',function(){var b=new ArrayBuffer(8);var d=new DataView(b);return d.setBigInt64(0,{valueOf:function(){b.transfer();return 1n;}});});
result('shrink-during-offset',function(){var b=new ArrayBuffer(8,{maxByteLength:16});var d=new DataView(b);return d.getBigInt64({valueOf:function(){b.resize(4);return 0;}});});
// Control: prefixed BigInt parsing is already wrong in main for multi-limb
// values. The setter must use that shared conversion, not conceal it.
result('hex-parser-control',function(){return BigInt('0x123456789').toString();});
result('hex-through-setter',function(){var d=new DataView(new ArrayBuffer(8));d.setBigUint64(0,'0x123456789');return d.getBigUint64(0).toString();});
