// Stopwatches that count up, with laps. They keep counting while the app is closed,
// since each one only remembers when it last started and how much it had counted before.
#pragma once
#include <pebble.h>

#define STOPWATCH_MAX 5
#define STOPWATCH_LAPS 30
#define STOPWATCH_LABEL_LEN 20

// 152 bytes, one persist slot each.
typedef struct {
  int32_t start_s;     // when it last started running (seconds and ms since the epoch)
  uint16_t start_ms;
  uint8_t running;
  uint8_t lap_count;
  uint32_t paused_ms;  // what it had counted before it last started
  char label[STOPWATCH_LABEL_LEN];
  uint32_t laps[STOPWATCH_LAPS];  // the total at each lap
} Stopwatch;

void stopwatch_init(void);
int stopwatch_count(void);
int stopwatch_running_count(void);
const Stopwatch *stopwatch_get(int index);
// Milliseconds counted so far.
uint32_t stopwatch_elapsed(const Stopwatch *sw);
// Milliseconds since the last lap (or the start).
uint32_t stopwatch_lap_elapsed(const Stopwatch *sw);
// The length of lap n (0 is the first).
uint32_t stopwatch_lap_time(const Stopwatch *sw, int n);

// Which stopwatch a command means. With a label, the one with that name (any case);
// without, the newest running one (want_running) or the newest paused one. -1 if none.
int stopwatch_find(const char *label, bool want_running);
int stopwatch_find_named(const char *label);
// Starts a new one, named "Stopwatch", "Stopwatch 2"... when label is empty.
// Returns its index, or -1 when STOPWATCH_MAX are already kept.
int stopwatch_start(const char *label);
// False when it isn't running or has STOPWATCH_LAPS laps already.
bool stopwatch_lap(int index);
void stopwatch_pause(int index);
void stopwatch_resume(int index);
void stopwatch_delete(int index);

// "0:42.1" or "12:34.5" under an hour, "1:02:03" over it.
void stopwatch_format(uint32_t ms, bool tenths, char *buf, size_t size);
