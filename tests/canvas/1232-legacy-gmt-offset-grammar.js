function OUT(s) { console.log(s); }
var base = Date.parse('Wed, 09 Aug 1995 00:00:00 GMT');
var zones = ['GMT', 'UTC', 'UT'];
var offsets = [
    '', '+0', '+1', '+01', '+001', '+0001', '+00001', '+000001',
    '+999', '+9999', '+12345', '+01000', '+999999',
    '-0', '-1', '-01', '-001', '-0001', '-00001',
    '+0:0', '+1:0', '+1:00', '+01:00', '+0100:00', '+01:000', '+01:0000',
    '+01:000000', '+000100:00', '+000001:00', '+000000:00',
    '+01:05', '+01:59', '+01:60', '+01:123',
    '+01:00:00', '+01:', '+01::00', '+01:00:'
];
for (var z = 0; z < zones.length; ++z) {
    for (var i = 0; i < offsets.length; ++i) {
        var text = 'Wed, 09 Aug 1995 00:00:00 ' + zones[z] + offsets[i];
        var value = Date.parse(text);
        OUT(zones[z] + offsets[i] + ' => ' +
            (Number.isNaN(value) ? 'NaN' : String((base - value) / 60000)));
    }
}
OUT('end => reached');
