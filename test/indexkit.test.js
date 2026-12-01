const test = require('node:test');
const assert = require('node:assert');
const k = require('../src/pkjs/indexkit.js');
const d = require('../src/pkjs/destinations.js');

test('a bare clock time after "for" is the next one', () => {
  const now = new Date(2026, 10, 22, 14, 0);
  const r = k.reminder('Set a reminder for 4:05 to get the kids ready.');
  assert.equal(r.when, 'at 4:05');
  assert.equal(r.message, 'Get the kids ready');
  assert.equal(d.due(r.when, now).getHours(), 16);
  assert.equal(k.reminder('set a reminder for 5 pm to call mom').when, 'at 5 pm');
  assert.equal(k.reminder('set a reminder for Friday at 9 to pay rent').when, 'Friday at 9');
  assert.equal(k.reminder('remind me at 4:05 to stretch').when, 'at 4:05');
});

test('a period after the note trigger still saves just the note', () => {
  const cases = [
    ['New note. Oil change Saturday.', 'Oil change Saturday'],
    ['Take a note. Buy milk.', 'Buy milk'],
    ['Make a note. Buy milk.', 'Buy milk'],
    ['Make a note that. The gate code changed.', 'The gate code changed'],
    ['Note to self. Call the vet.', 'Call the vet'],
    ['Note. Buy milk.', 'Buy milk'],
    ['Jot down. Buy milk.', 'Buy milk'],
    ['Write down. Buy milk.', 'Buy milk'],
    ['Write this down. Buy milk.', 'Buy milk'],
    ['Create a note saying. Buy milk.', 'Buy milk'],
    ['Create a note. Buy milk. Then eggs.', 'Buy milk. Then eggs'],
  ];
  for (const [said, saved] of cases) assert.deepEqual(k.note(said), { text: saved }, said);
});

test('the note triggers without a period still work', () => {
  assert.equal(k.note('Take a note, buy milk').text, 'Buy milk');
  assert.equal(k.note('Take a note: buy milk').text, 'Buy milk');
  assert.equal(k.note('Make a note that the gate code changed').text, 'The gate code changed');
  assert.equal(k.note('Note to self, call the vet').text, 'Call the vet');
  assert.equal(k.note('Jot down buy milk').text, 'Buy milk');
  assert.equal(k.note('Create a note saying buy milk').text, 'Buy milk');
  assert.equal(k.note('Take a note.'), null);
  assert.equal(k.note('Notes buy milk'), null);
});
