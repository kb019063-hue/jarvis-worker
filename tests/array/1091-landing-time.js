function OUT(s) { console.log(s); }
function T(label, f) { var t = Date.now(), r; try { r = f(); } catch (e) { r = "threw " + e.name; } OUT("t1091 " + label + " => " + r + " in " + (Date.now() - t) + " ms"); }
T("one array pushed to 1,500,000", function () { var a = []; for (var i = 0; i < 1500000; i++) a.push(i); return a.length; });
T("300,000 arrays of three, all kept", function () { var a = []; for (var i = 0; i < 300000; i++) a.push([i, i + 1, i + 2]); return a.length + a[299999][2]; });
T("600,000 arrays of sixteen, none kept", function () { var n = 0; for (var i = 0; i < 600000; i++) { var t = [i, i, i, i, i, i, i, i, i, i, i, i, i, i, i, i]; n += t[5] & 1; } return n; });
T("200,000 arrays kept, then 600,000 of sixteen none kept", function () { var keep = []; for (var i = 0; i < 200000; i++) keep.push([i, i]); var n = 0; for (var j = 0; j < 600000; j++) { var t = [j, j, j, j, j, j, j, j, j, j, j, j, j, j, j, j]; n += t[5] & 1; } return n + keep.length; });
T("map, filter and slice of 200,000, ten times", function () { var a = []; for (var i = 0; i < 200000; i++) a.push(i); var n = 0; for (var k = 0; k < 10; k++) n += a.map(function (v) { return v + 1; }).filter(function (v) { return v & 1; }).slice(10).length; return n; });
T("split and join of 300,000 words, three times", function () { var w = []; for (var i = 0; i < 300000; i++) w.push("w" + (i % 97)); var s = w.join(" "), n = 0; for (var k = 0; k < 3; k++) n += s.split(" ").join("-").length; return n; });
T("300,000 objects kept, no array but the one that holds them", function () { var a = []; for (var i = 0; i < 300000; i++) a.push({i: i, j: i + 1}); return a.length + a[299999].j; });
T("40,000 elements made and appended, their children listed", function () { var d = document.createElement("div"); for (var i = 0; i < 40000; i++) d.appendChild(document.createElement("i")); return Array.prototype.slice.call(d.children).length; });
OUT("t1091 the end => reached");
