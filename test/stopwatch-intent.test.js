const test = require('node:test');
const assert = require('node:assert');
const intent = require('../src/pkjs/intent.js');

const sw = (action, label) => ({ kind: 'stopwatch', action, label: label || '' });
const parse = (t, names) => intent.parse(t, new Date(2026, 11, 12, 9, 0), names);

test('a timer with no length is a stopwatch; with a length it stays a countdown', () => {
  assert.deepEqual(parse('Start a timer.'), sw('start'));
  assert.deepEqual(parse('Hey Bucky, start a timer'), sw('start'));
  assert.deepEqual(parse('Start a stopwatch'), sw('start'));
  assert.deepEqual(parse('Start a stop watch'), sw('start'));
  assert.deepEqual(parse('Start a timer called run'), sw('start', 'Run'));
  assert.deepEqual(parse('Start the run timer'), sw('start', 'Run'));
  assert.equal(parse('Start a timer for 10 minutes').kind, 'timer');
  assert.equal(parse('Start a 10 minute timer').kind, 'timer');
  assert.equal(parse('Set a timer').kind, 'unclear');
  assert.equal(parse('Start a timer for 4:05').kind, 'didyoumean');
});

test('laps', () => {
  assert.deepEqual(parse('Mark lap'), sw('lap'));
  assert.deepEqual(parse('Mark a lap.'), sw('lap'));
  assert.deepEqual(parse('Lap'), sw('lap'));
  assert.deepEqual(parse('Split'), sw('lap'));
  assert.deepEqual(parse('Take a split'), sw('lap'));
  assert.deepEqual(parse('Lap run'), sw('lap', 'Run'));
  assert.deepEqual(parse('Mark lap on run'), sw('lap', 'Run'));
  assert.deepEqual(parse('Lap the run stopwatch'), sw('lap', 'Run'));
  assert.equal(parse('Split the bill with Sam').kind, 'agent');
  assert.equal(parse('Lap swimming tips for beginners please').kind, 'agent');
});

test('stop, resume, delete and list', () => {
  assert.deepEqual(parse('Stop the stopwatch'), sw('stop'));
  assert.deepEqual(parse('Pause the stopwatch'), sw('stop'));
  assert.deepEqual(parse('Pause the timer'), sw('stop'));
  assert.deepEqual(parse('Resume the stopwatch'), sw('resume'));
  assert.deepEqual(parse('Resume the timer'), sw('resume'));
  assert.deepEqual(parse('Delete the run stopwatch'), sw('delete', 'Run'));
  assert.deepEqual(parse('Reset the stopwatch'), sw('delete'));
  assert.deepEqual(parse('Show my stopwatches'), { kind: 'list', which: 'stopwatch' });
  // A countdown's stop is still a cancel (the watch pauses a stopwatch if no countdown runs).
  assert.equal(parse('Stop the timer').kind, 'cancel_timer');
  assert.equal(parse('Cancel the timer').kind, 'cancel_timer');
});

test('a stopwatch by its name alone only when one was started with that name', () => {
  assert.deepEqual(parse('Stop run', ['Run']), sw('stop', 'Run'));
  assert.deepEqual(parse('Pause run', ['Run']), sw('stop', 'Run'));
  assert.deepEqual(parse('Resume run', ['Run']), sw('resume', 'Run'));
  assert.equal(parse('Stop run', []).kind, 'agent');
  assert.equal(parse('Stop the music', ['Run']).kind, 'agent');
  assert.equal(parse('Tell Claude to start a stopwatch').kind, 'agent');
});
