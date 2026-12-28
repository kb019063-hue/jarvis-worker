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

// Decimal strings avoid the separately measured nondecimal parsing fault.
var corpus=["-597999977983", "392804478371777750737560", "1004277158727362371026509219551242631", "-541538936700703782529238964265632353643951432899", "210490578084", "1086472846523963889303526", "-123364411712268066986512042731472136", "1004088341647505487324968522365768046330399493771", "508670260355", "-1171742617709888958008862", "626484325953145977444162877253372267", "1365801248159956224210987781614698155068931544017", "-662890758549", "1055176070601192010650413", "1218172941589450655563572687609919904", "-68530219485492711736394549889971758929565269265", "739032712426", "259274907430842237144679", "-410780602796398872862293913984181935", "1016206509935040343397322770831332596939505104768", "767170365903", "-844581035088482161754153", "958082997614673431411841101946062387", "384334189371818393347450281876369672728232062916", "-362698303444", "352402798051227837776589", "1173579679550994199237899542268169904", "-127393583015570693692098828723975514970830123837", "281653520232", "367293647623954152280273", "-1110556645958982118535559360209528851", "749112450618847743952253060344749389582968359437", "349696208072", "-436705714736694298847667", "699708147261614007186518714580611529", "249001206637201078014945698649287449649402624124", "-18140923488", "643692734236056119916365", "1318123709387851887641798036271306583", "-1168161587561674087351798395287568970662915905731", "247558278032", "970461188875865101984496", "-192077052326276174266214408036018049", "616477847659915071293748101197484990517911456311", "379922671639", "-431817217853696385196704", "1017507615286859535033385861154760876", "684777814677995860840125057811472803162368031541", "-142444340579", "1098563763422969397936325", "878412415980277803821202790658548777", "-730013867884777095183098677075803802426258098044", "103714456036", "756209599081821551018546", "-733420761071825172071606194685823201", "779684984963518536137159408704594850250023541095", "188471538387", "-129993816386300481071529", "1278120859196541401731803105224652401", "1329245056981552342434484111765096396892194525697", "-252441386424", "949009766323911913071798", "310148631211104089475529362518229502", "-1275556143980202321373099331700049586126159968912", "1001311167937", "396918121304192787634569", "-322723891068379998910765756916200117", "1294008488230560498205027250934540871536084350307", "147430784872", "-505916737716522756573861", "830061414247448146129186268152572521", "1028112632520655054622834259017929224032624436533", "-167100369575", "300179348768951938397549", "90390405578096741329904509745823620", "-1352807271113053126396067312354678311715148857912", "771911709595", "526662469056934116222095", "-798179721078596073989383102108900193", "386622045984845430404670930358714313999195591901"];
for(var k=0;k<corpus.length;k++) for(var endian=0;endian<2;endian++) (function(k,endian){
 result('corpus/'+k+'/'+endian,function(){
  var d=new DataView(new ArrayBuffer(10),1,8);d.setBigInt64(0,BigInt(corpus[k]),!!endian);
  return bytes(d)+'/'+d.getBigInt64(0,!!endian)+'/'+d.getBigUint64(0,!!endian);
 });
})(k,endian);
