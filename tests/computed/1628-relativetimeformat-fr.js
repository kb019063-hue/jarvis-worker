function OUT(s) { console.log(s); }
(function () {
    var styles = ['long', 'short', 'narrow'];
    var numerics = ['always', 'auto'];
    var units = ['second', 'minute', 'hour', 'day', 'week', 'month', 'quarter', 'year'];
    var values = [['-3', -3], ['-2', -2], ['-1', -1], ['-0', -0], ['0', 0], ['1', 1], ['2', 2], ['3', 3], ['0.5', 0.5], ['1.5', 1.5], ['2.5', 2.5], ['1234.5', 1234.5], ['1e21', 1e21]];
    var edges = [['0.0004', 0.0004], ['0.0005', 0.0005], ['0.0025', 0.0025], ['0.005', 0.005], ['0.995', 0.995], ['1.0005', 1.0005], ['1.005', 1.005], ['1.995', 1.995], ['1.9995', 1.9995], ['2.005', 2.005], ['1e18', 1e18], ['1.1e18', 1.1e18], ['2e18', 2e18]];
    var partsValues = [['-2', -2], ['-0', -0], ['0', 0], ['1', 1], ['1.5', 1.5], ['1234.5', 1234.5]];
    function safe(f) { try { return f(); } catch (e) { return e.name + ': ' + e.message; } }
    function emit(label, value) { OUT(label + ' => ' + JSON.stringify(value)); }
    function formatter(locale, style, numeric) { return new Intl.RelativeTimeFormat(locale, {style: style, numeric: numeric}); }
    for (var l = 0; l < 2; l++) {
        var locale = l === 0 ? 'fr' : 'fr-FR';
        emit(locale + ' default', safe(function () { return new Intl.RelativeTimeFormat(locale).resolvedOptions(); }));
        for (var s = 0; s < styles.length; s++) for (var n = 0; n < numerics.length; n++) {
            var style = styles[s], numeric = numerics[n];
            emit(locale + ' ' + style + ' ' + numeric + ' options', safe(function () { return formatter(locale, style, numeric).resolvedOptions(); }));
            for (var u = 0; u < units.length; u++) {
                var unit = units[u];
                var selected = locale === 'fr' ? values : [['-2', -2], ['1', 1]];
                for (var v = 0; v < selected.length; v++) {
                    (function (value) {
                        var label = locale + ' ' + style + ' ' + numeric + ' ' + unit + ' ' + value[0];
                        emit(label + ' format', safe(function () { return formatter(locale, style, numeric).format(value[1], unit); }));
                    })(selected[v]);
                }
                if (locale === 'fr') for (var p = 0; p < partsValues.length; p++) {
                    (function (value) {
                        var label = locale + ' ' + style + ' ' + numeric + ' ' + unit + ' ' + value[0];
                        emit(label + ' parts', safe(function () { return formatter(locale, style, numeric).formatToParts(value[1], unit); }));
                    })(partsValues[p]);
                }
                if (locale === 'fr' && (unit === 'second' || unit === 'year')) for (var e = 0; e < edges.length; e++) {
                    (function (value) {
                        var label = locale + ' ' + style + ' ' + numeric + ' ' + unit + ' ' + value[0];
                        emit(label + ' edge', safe(function () { return formatter(locale, style, numeric).format(value[1], unit); }));
                    })(edges[e]);
                }
            }
        }
    }
    emit('fr-FR grouped parts', safe(function () { return formatter('fr-FR', 'short', 'always').formatToParts(1234.5, 'second'); }));
    emit('fr grouped past parts', safe(function () { return formatter('fr', 'long', 'always').formatToParts(-1234.5, 'second'); }));
    emit('fr-FR narrow negative zero parts', safe(function () { return formatter('fr-FR', 'narrow', 'always').formatToParts(-0, 'day'); }));
    emit('fr canonical tag', safe(function () { return new Intl.RelativeTimeFormat('FR-fr').resolvedOptions().locale; }));
    emit('fr first locale', safe(function () { return new Intl.RelativeTimeFormat(['fr', 'en']).resolvedOptions().locale; }));
    emit('fr-FR first locale', safe(function () { return new Intl.RelativeTimeFormat(['fr-FR', 'en']).resolvedOptions().locale; }));
    var huge = [['999999', 999999], ['1e6', 1e6], ['1e17', 1e17], ['1e18+128', 1e18 + 128], ['1e18+1e6', 1e18 + 1e6], ['9e18', 9e18], ['1e19', 1e19], ['1e22', 1e22], ['1e100', 1e100]];
    for (var h = 0; h < huge.length; h++) (function (value) {
        emit('fr large operand ' + value[0], safe(function () { return formatter('fr', 'long', 'always').format(value[1], 'second'); }));
    })(huge[h]);
    emit('en control', safe(function () { return formatter('en-US', 'long', 'auto').format(-1, 'day'); }));
    emit('en-GB control', safe(function () { return formatter('en-GB', 'narrow', 'always').format(2, 'second'); }));
    emit('de control', safe(function () { return formatter('de-DE', 'short', 'auto').format(-1, 'day'); }));
})();
