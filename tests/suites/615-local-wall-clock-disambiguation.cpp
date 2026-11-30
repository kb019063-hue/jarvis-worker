// Phase 615, finding 615: a local wall clock the zone skips or repeats.
//
// Converting local time to UTC guessed the offset by reading the wall clock as
// though it were an instant and correcting once. That fixed-point search lands
// on the *later* instant of a repeated wall clock and on the *earlier* one for
// a wall clock that does not exist, where ECMA-262 §21.4.1.9 says the opposite
// for both, and names the two cases: "1:30 AM on 5 November 2017 in
// America/New_York is repeated twice (fall backward), but it must be
// interpreted as 1:30 AM UTC-04 instead of 1:30 AM UTC-05" and "2:30 AM on 12
// March 2017 in America/New_York does not exist, but it must be interpreted as
// 2:30 AM UTC-05 (equivalent to 3:30 AM UTC-04)".
//
// The suite pins the process to a zone with both transitions — a zone without
// them would let every case here pass without measuring anything — and finds
// the transitions from the engine's own getTimezoneOffset rather than from a
// table, so the expectations hold for any year the zone defines. Offsets are
// minutes *west* of UTC, as getTimezoneOffset reports them, so an instant `t`
// reads as the wall clock `t - offset * 60000`, and a transition at `at` moves
// the wall clocks between `at - max(from, to) * 60000` and
// `at - min(from, to) * 60000` forward (skipped) or backward (repeated).
TEST(date_local_wall_clock_takes_the_offset_from_before_a_transition) {
    const char* previous_zone = std::getenv("TZ");
    const std::string saved_zone = previous_zone ? previous_zone : "";
    const bool had_zone = previous_zone != nullptr;
    setenv("TZ", "America/New_York", 1);
    tzset();

    TestPage page;
    JsValue result = page.js.eval(R"JS(
        (function () {
            var failures = [], checks = 0;
            function check(name, fn) {
                checks++;
                try { if (fn() !== true) failures.push(name + ': wrong result'); }
                catch (e) { failures.push(name + ': unexpected ' + (e && e.name)); }
            }
            var MINUTE = 60000, HOUR = 3600000, DAY = 86400000;
            function offsetAt(t) { return new Date(t).getTimezoneOffset(); }
            // The wall clock an instant reads as, in UTC milliseconds.
            function wallOf(t) { return t - offsetAt(t) * MINUTE; }
            // The fields of a wall clock, for asking a constructor for it.
            function fields(wall) {
                var d = new Date(wall);
                return { year: d.getUTCFullYear(), month: d.getUTCMonth(), day: d.getUTCDate(),
                         hour: d.getUTCHours(), minute: d.getUTCMinutes(), second: d.getUTCSeconds(),
                         ms: d.getUTCMilliseconds() };
            }
            function construct(f) {
                return new Date(f.year, f.month, f.day, f.hour, f.minute, f.second, f.ms).getTime();
            }
            function two(n) { return (n < 10 ? '0' : '') + n; }
            function text(f) {
                return f.year + '-' + two(f.month + 1) + '-' + two(f.day) +
                    'T' + two(f.hour) + ':' + two(f.minute) + ':' + two(f.second);
            }

            // Every offset change of 2020, found by halving the hour it happens in.
            var year = 2020, transitions = [], previous = offsetAt(Date.UTC(year, 0, 1));
            var start = Date.UTC(year, 0, 1), end = Date.UTC(year + 1, 0, 1);
            for (var t = start + HOUR; t < end; t += HOUR) {
                var now = offsetAt(t);
                if (now !== previous) {
                    var lo = t - HOUR, hi = t;
                    while (hi - lo > 1) {
                        var mid = lo + Math.floor((hi - lo) / 2);
                        if (offsetAt(mid) === previous) lo = mid; else hi = mid;
                    }
                    transitions.push({ at: hi, from: previous, to: now });
                    previous = now;
                }
            }
            var forward = null, backward = null;
            transitions.forEach(function (tr) { if (tr.to < tr.from) forward = tr; else backward = tr; });
            check('the zone skips one wall clock and repeats another in 2020', function () {
                return forward !== null && backward !== null;
            });
            if (forward === null || backward === null) return failures.join('; ');

            // The wall clocks a transition skips or repeats, and the earlier of
            // the two instants that read as each of them.
            function edge(tr) {
                return { low: tr.at - Math.max(tr.from, tr.to) * MINUTE,
                         high: tr.at - Math.min(tr.from, tr.to) * MINUTE };
            }
            check('the skip and the repeat are one hour long', function () {
                return edge(forward).high - edge(forward).low === 60 * MINUTE &&
                    edge(backward).high - edge(backward).low === 60 * MINUTE;
            });

            // A skipped wall clock has no instant at all: every one of them takes
            // the offset in effect before the transition, which is `from`.
            check('a skipped wall clock takes the offset from before it', function () {
                var e = edge(forward), wrong = 0, sampled = 0;
                for (var wall = e.low; wall < e.high; wall += 5 * MINUTE) {
                    sampled++;
                    if (construct(fields(wall)) !== wall + forward.from * MINUTE) wrong++;
                }
                sampled++;
                if (construct(fields(e.high - 1)) !== e.high - 1 + forward.from * MINUTE) wrong++;
                return sampled > 8 && wrong === 0;
            });
            check('the wall clocks at either end of the skip are unchanged', function () {
                var e = edge(forward);
                return construct(fields(e.low - 1)) === e.low - 1 + forward.from * MINUTE &&
                    construct(fields(e.high)) === e.high + forward.to * MINUTE &&
                    wallOf(construct(fields(e.high))) === e.high;
            });

            // A repeated wall clock has two instants; the specification takes the
            // earlier, which is the one at the offset from before the transition.
            check('a repeated wall clock takes the earlier instant', function () {
                var e = edge(backward), wrong = 0, sampled = 0;
                for (var wall = e.low; wall < e.high; wall += 5 * MINUTE) {
                    sampled++;
                    var want = wall + backward.from * MINUTE;
                    if (construct(fields(wall)) !== want) wrong++;
                    if (offsetAt(want + 0) !== backward.from) wrong++;
                    if (offsetAt(want + (backward.to - backward.from) * MINUTE) !== backward.to) wrong++;
                }
                sampled++;
                if (construct(fields(e.high - 1)) !== e.high - 1 + backward.from * MINUTE) wrong++;
                return sampled > 8 && wrong === 0;
            });
            // Both instants of a repeated wall clock read back as that same
            // wall clock; the one the constructor answers with is the earlier.
            check('a repeated wall clock answers with the first of its two instants', function () {
                var e = edge(backward);
                var asked = e.low + 30 * MINUTE, want = asked + backward.from * MINUTE;
                var got = construct(fields(asked));
                return got === want && wallOf(got) === asked &&
                    wallOf(want + (backward.to - backward.from) * MINUTE) === asked &&
                    new Date(got).getTimezoneOffset() === backward.from;
            });

            // The two examples §21.4.1.9 writes out, by name.
            check('2017-03-12 02:30 is 03:30 EDT', function () {
                var t = new Date(2017, 2, 12, 2, 30, 0, 0);
                return t.getTime() === Date.UTC(2017, 2, 12, 7, 30) &&
                    t.getUTCHours() === 7 && t.getUTCMinutes() === 30 && t.getTimezoneOffset() === 240;
            });
            check('2017-11-05 01:30 is 01:30 EDT', function () {
                var t = new Date(2017, 10, 5, 1, 30, 0, 0);
                return t.getTime() === Date.UTC(2017, 10, 5, 5, 30) &&
                    t.getUTCHours() === 5 && t.getUTCMinutes() === 30 && t.getTimezoneOffset() === 240;
            });

            // Every entry point reaches the same inverse: the field
            // constructor, Date.parse of an offset-less form, and the local
            // setters. `instantOf` is the ordinary wall-clock conversion, which
            // is what a setter's starting point needs to be.
            function instantOf(wall) { return wall + offsetAt(wall) * MINUTE; }
            var skipped = edge(forward).low + 30 * MINUTE;      // 02:30, which never happens
            var skippedAnswer = skipped + forward.from * MINUTE; // the instant asked for
            var repeated = edge(backward).low + 30 * MINUTE;     // 01:30, which happens twice
            var repeatedAnswer = repeated + backward.from * MINUTE;
            check('the two cases are the ones the transition makes', function () {
                return wallOf(skippedAnswer) === skipped + (forward.from - forward.to) * MINUTE &&
                    wallOf(repeatedAnswer) === repeated &&
                    wallOf(repeatedAnswer + (backward.to - backward.from) * MINUTE) === repeated;
            });
            check('Date.parse of a skipped form takes the earlier offset', function () {
                return Date.parse(text(fields(skipped))) === skippedAnswer &&
                    Date.parse(text(fields(wallOf(skippedAnswer)))) === skippedAnswer;
            });
            check('Date.parse of a repeated form takes the earlier instant', function () {
                return Date.parse(text(fields(repeated))) === repeatedAnswer &&
                    Date.parse(text(fields(wallOf(repeatedAnswer + (backward.to - backward.from) * MINUTE))))
                        === repeatedAnswer;
            });
            // A local setter only changes the fields it is given, so the way into
            // a skipped or repeated wall clock is to start a day earlier, where
            // that clock time exists, and step the date onto it.
            check('setDate takes the earlier offset of a skipped clock', function () {
                var f = fields(skipped);
                var date = new Date(instantOf(skipped - DAY));
                date.setDate(f.day);
                return date.getTime() === skippedAnswer;
            });
            check('setHours reaches the repeated clock from an ordinary hour', function () {
                var f = fields(repeated);
                var date = new Date(instantOf(Date.UTC(f.year, f.month, f.day, 0, f.minute)));
                date.setHours(f.hour);
                return date.getTime() === repeatedAnswer;
            });
            check('setMinutes reaches the repeated clock from the hour before', function () {
                var f = fields(repeated);
                var date = new Date(instantOf(Date.UTC(f.year, f.month, f.day, f.hour, 0)));
                date.setMinutes(f.minute);
                return date.getTime() === repeatedAnswer;
            });
            check('setMonth crosses the transition the same way', function () {
                var f = fields(repeated);
                var date = new Date(instantOf(Date.UTC(f.year, 0, f.day, f.hour, f.minute)));
                date.setMonth(f.month);
                return date.getTime() === repeatedAnswer;
            });
            check('setFullYear crosses the transition the same way', function () {
                var f = fields(skipped);
                var date = new Date(instantOf(Date.UTC(f.year - 1, f.month, f.day, f.hour, f.minute)));
                date.setFullYear(f.year);
                return date.getTime() === skippedAnswer;
            });

            // Ordinary wall clocks are the naive answer, unchanged by this phase,
            // and every one of them reads back as itself.
            check('ordinary wall clocks are unchanged', function () {
                var wrong = 0;
                [[2000, 0, 1, 0, 0], [2000, 6, 1, 12, 0], [2038, 0, 1, 0, 0],
                 [1969, 11, 31, 23, 59], [2100, 6, 4, 9, 30], [2024, 11, 25, 8, 15]].forEach(function (c) {
                    var wall = Date.UTC(c[0], c[1], c[2], c[3], c[4]);
                    var got = construct(fields(wall));
                    if (got !== wall + offsetAt(wall) * MINUTE) wrong++;
                    if (wallOf(got) !== wall) wrong++;
                });
                return wrong === 0;
            });
            check('a day either side of a transition still round-trips', function () {
                var wrong = 0;
                [forward, backward].forEach(function (tr) {
                    [-2, 2].forEach(function (sign) {
                        [0, 5, 23].forEach(function (hour) {
                            var wall = tr.at + sign * DAY - ((tr.at + sign * DAY) % DAY) + hour * HOUR;
                            if (wallOf(construct(fields(wall))) !== wall) wrong++;
                        });
                    });
                });
                return wrong === 0;
            });
            check('every minute of an ordinary day round-trips', function () {
                var day = Date.UTC(year, 5, 15), wrong = 0;
                for (var minute = 0; minute < 24 * 60; minute += 17) {
                    var wall = day + minute * MINUTE;
                    if (wallOf(construct(fields(wall))) !== wall) wrong++;
                }
                return wrong === 0;
            });
            check('invalid dates stay NaN', function () {
                return isNaN(new Date(NaN, 0, 1, 0, 0).getTime()) &&
                    isNaN(new Date(0, 0, NaN, 0, 0).getTime()) &&
                    isNaN(new Date(0, 0, 1, Infinity, 0).getTime());
            });
            return failures.length ? failures.join('; ') : 'ok ' + checks;
        })();
    )JS");

    if (had_zone) setenv("TZ", saved_zone.c_str(), 1);
    else unsetenv("TZ");
    tzset();

    assert(result.type == JsType::String);
    const std::string answer = result.string_val.str();
    if (answer.rfind("ok ", 0) != 0) std::cerr << answer << '\n';
    assert(answer.rfind("ok ", 0) == 0);
}
