// The cases `tests/suites/1578-intl-segmenter-segments-sentences.cpp` holds,
// with the answers Node v22.22.3 gives them. Run this file with Node to
// regenerate the expectations:
//
//   node tests/computed/1578-sentence-cases.js
//
// Each line is `<case name>\t<answer>`; the suite asserts the engine prints the
// same line. `sentence:...` asks the sentence granularity, `word:` and
// `grapheme:` the other two (the boundaries this change must not move), and
// `api:` the small answers around the interface.
const cases = [
  ['sentence:empty', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('')],
  ['sentence:one-word', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('Hello')],
  ['sentence:three', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('Hello there. How are you? I am fine!')],
  ['sentence:abbreviation', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('Dr. Smith went home. He slept.')],
  ['sentence:initials', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('The U.S.A. is big. Really.')],
  ['sentence:close-before-space', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('etc.) The end.')],
  ['sentence:quoted', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('He said "hi." Then left.')],
  ['sentence:parentheses', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('(He left.) She stayed.')],
  ['sentence:paragraph-separator', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('One line\nTwo lines. Three.')],
  ['sentence:newlines-only', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('\n\nA\n\nB\n\n')],
  ['sentence:spaces-around-newline', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('Hi.  \n  Bye.')],
  ['sentence:lower-after-stop', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('a.b')],
  ['sentence:lower-after-space', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('a. b')],
  ['sentence:upper-initials', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('A. B. C')],
  ['sentence:no-space-after-sterm', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('x!y')],
  ['sentence:ellipsis', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('Wait... what? Yes!')],
  ['sentence:two-abbreviations', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('e.g. this and i.e. that. Ok.')],
  ['sentence:number-after-abbreviation', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('See Fig. 3 for details. Then stop.')],
  ['sentence:decimal-point', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('Price is 3.14 dollars. Fine.')],
  ['sentence:digits-both-sides', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('1.5 a. 2')],
  ['sentence:tab-after-stop', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('No.\tYes.')],
  ['sentence:spanish', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('\u00a1Hola! \u00bfQu\u00e9 tal? Bien.')],
  ['sentence:cyrillic', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('\u041c\u043e\u0441\u043a\u0432\u0430. \u0421\u0442\u043e\u043b\u0438\u0446\u0430. \u0420\u043e\u0441\u0441\u0438\u044f!')],
  ['sentence:cjk', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('\u6771\u4eac\u306b\u884c\u3063\u305f\u3002\u697d\u3057\u304b\u3063\u305f\uff01')],
  ['sentence:arabic', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('\u0645\u0631\u062d\u0628\u0627. \u0643\u064a\u0641 \u062d\u0627\u0644\u0643\u061f')],
  ['sentence:combining-on-close', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('etc.)\u0301 The end.')],
  ['sentence:word-joiner', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('\u2060e\u2060t\u2060c\u2060.\u2060 T\u2060h\u2060e')],
  ['sentence:trailing-space', () => new Intl.Segmenter('en', {granularity: 'sentence'}).segment('Ends with a stop. ')],
  ['word:not-moved', () => new Intl.Segmenter('en', {granularity: 'word'}).segment('The quick brown fox. Jumps!')],
  ['word:is-word-like', () => new Intl.Segmenter('en', {granularity: 'word'}).segment('a b')],
  ['grapheme:not-moved', () => new Intl.Segmenter('en', {granularity: 'grapheme'}).segment('e\u0301\u{1F600}x')],
];

function answer(name, makeSegments) {
  const [kind, ...rest] = name.split(':');
  const segments = makeSegments();
  if (kind === 'api') return segments;
  const parts = [];
  for (const part of segments) {
    const entry = [part.segment, part.index];
    if (kind === 'word') entry.push('isWordLike' in part ? part.isWordLike : 'absent');
    parts.push(entry);
  }
  return JSON.stringify(parts);
}

for (const [name, make] of cases) {
  console.log(name + '\t' + answer(name, make));
}

// ---- the interface, asked of Node the same way ---------------------------
console.log('api:resolved\t' + JSON.stringify(new Intl.Segmenter('en', {granularity: 'sentence'}).resolvedOptions().granularity));
console.log('api:bad-granularity\t' + (function () {
  try {
    new Intl.Segmenter('en', {granularity: 'sentences'});
    return 'no throw';
  } catch (e) {
    return e.name + ': ' + e.message;
  }
})());
console.log('api:sentence-has-is-word-like\t' + (function () {
  const seg = new Intl.Segmenter('en', {granularity: 'sentence'});
  for (const part of seg.segment('One. Two.')) return 'isWordLike' in part;
  return 'no segments';
})());
console.log('api:default-granularity\t' + new Intl.Segmenter('en').resolvedOptions().granularity);
