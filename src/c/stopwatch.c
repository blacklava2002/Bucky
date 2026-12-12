// Stopwatches (see stopwatch.h). Kept in the order they were started, newest last.
#include "stopwatch.h"

#define PERSIST_KEY_SW_COUNT 200
#define PERSIST_KEY_SW_BASE 201

static Stopwatch s_items[STOPWATCH_MAX];
static int s_count;

static void prv_save(void) {
  for (int i = 0; i < STOPWATCH_MAX; i++) {
    if (i < s_count) persist_write_data(PERSIST_KEY_SW_BASE + i, &s_items[i], sizeof(Stopwatch));
    else if (persist_exists(PERSIST_KEY_SW_BASE + i)) persist_delete(PERSIST_KEY_SW_BASE + i);
  }
  persist_write_int(PERSIST_KEY_SW_COUNT, s_count);
}

void stopwatch_init(void) {
  s_count = 0;
  int stored = persist_exists(PERSIST_KEY_SW_COUNT) ? persist_read_int(PERSIST_KEY_SW_COUNT) : 0;
  if (stored < 0) stored = 0;
  if (stored > STOPWATCH_MAX) stored = STOPWATCH_MAX;
  for (int i = 0; i < stored; i++) {
    Stopwatch sw;
    if (persist_read_data(PERSIST_KEY_SW_BASE + i, &sw, sizeof(sw)) != (int)sizeof(sw)) continue;
    sw.label[STOPWATCH_LABEL_LEN - 1] = '\0';
    if (sw.lap_count > STOPWATCH_LAPS) sw.lap_count = STOPWATCH_LAPS;
    s_items[s_count++] = sw;
  }
}

int stopwatch_count(void) {
  return s_count;
}

int stopwatch_running_count(void) {
  int n = 0;
  for (int i = 0; i < s_count; i++) {
    if (s_items[i].running) n++;
  }
  return n;
}

const Stopwatch *stopwatch_get(int index) {
  return index >= 0 && index < s_count ? &s_items[index] : NULL;
}

uint32_t stopwatch_elapsed(const Stopwatch *sw) {
  if (!sw) return 0;
  if (!sw->running) return sw->paused_ms;
  time_t now_s;
  uint16_t now_ms;
  time_ms(&now_s, &now_ms);
  int32_t since = (int32_t)(now_s - sw->start_s) * 1000 + ((int32_t)now_ms - sw->start_ms);
  // The clock can move backwards (a time zone or a sync); never count down.
  if (since < 0) since = 0;
  return sw->paused_ms + (uint32_t)since;
}

uint32_t stopwatch_lap_elapsed(const Stopwatch *sw) {
  if (!sw) return 0;
  uint32_t total = stopwatch_elapsed(sw);
  uint32_t last = sw->lap_count ? sw->laps[sw->lap_count - 1] : 0;
  return total > last ? total - last : 0;
}

uint32_t stopwatch_lap_time(const Stopwatch *sw, int n) {
  if (!sw || n < 0 || n >= sw->lap_count) return 0;
  uint32_t before = n ? sw->laps[n - 1] : 0;
  return sw->laps[n] > before ? sw->laps[n] - before : 0;
}

static char prv_lower(char c) {
  return c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c;
}

static bool prv_same(const char *a, const char *b) {
  while (*a && *b) {
    if (prv_lower(*a++) != prv_lower(*b++)) return false;
  }
  return *a == *b;
}

int stopwatch_find_named(const char *label) {
  if (!label || !label[0]) return -1;
  for (int i = s_count - 1; i >= 0; i--) {
    if (prv_same(s_items[i].label, label)) return i;
  }
  return -1;
}

int stopwatch_find(const char *label, bool want_running) {
  if (label && label[0]) return stopwatch_find_named(label);
  for (int i = s_count - 1; i >= 0; i--) {
    if ((bool)s_items[i].running == want_running) return i;
  }
  return -1;
}

static void prv_now(Stopwatch *sw) {
  time_t now_s;
  uint16_t now_ms;
  time_ms(&now_s, &now_ms);
  sw->start_s = (int32_t)now_s;
  sw->start_ms = now_ms;
}

int stopwatch_start(const char *label) {
  if (s_count >= STOPWATCH_MAX) return -1;
  Stopwatch *sw = &s_items[s_count];
  memset(sw, 0, sizeof(*sw));
  if (label && label[0]) {
    snprintf(sw->label, sizeof(sw->label), "%s", label);
  } else {
    // The first free of "Stopwatch", "Stopwatch 2", "Stopwatch 3"...
    for (int n = 1; n <= STOPWATCH_MAX + 1; n++) {
      if (n == 1) snprintf(sw->label, sizeof(sw->label), "Stopwatch");
      else snprintf(sw->label, sizeof(sw->label), "Stopwatch %d", n);
      if (stopwatch_find_named(sw->label) < 0) break;
    }
  }
  sw->running = 1;
  prv_now(sw);
  s_count++;
  prv_save();
  return s_count - 1;
}

bool stopwatch_lap(int index) {
  if (index < 0 || index >= s_count) return false;
  Stopwatch *sw = &s_items[index];
  if (!sw->running || sw->lap_count >= STOPWATCH_LAPS) return false;
  sw->laps[sw->lap_count++] = stopwatch_elapsed(sw);
  prv_save();
  return true;
}

void stopwatch_pause(int index) {
  if (index < 0 || index >= s_count || !s_items[index].running) return;
  Stopwatch *sw = &s_items[index];
  sw->paused_ms = stopwatch_elapsed(sw);
  sw->running = 0;
  prv_save();
}

void stopwatch_resume(int index) {
  if (index < 0 || index >= s_count || s_items[index].running) return;
  Stopwatch *sw = &s_items[index];
  sw->running = 1;
  prv_now(sw);
  prv_save();
}

void stopwatch_delete(int index) {
  if (index < 0 || index >= s_count) return;
  for (int i = index; i < s_count - 1; i++) s_items[i] = s_items[i + 1];
  s_count--;
  prv_save();
}

void stopwatch_format(uint32_t ms, bool tenths, char *buf, size_t size) {
  uint32_t s = ms / 1000;
  if (s >= 3600) {
    snprintf(buf, size, "%d:%02d:%02d", (int)(s / 3600), (int)((s / 60) % 60), (int)(s % 60));
  } else if (tenths) {
    snprintf(buf, size, "%d:%02d.%d", (int)(s / 60), (int)(s % 60), (int)((ms / 100) % 10));
  } else {
    snprintf(buf, size, "%d:%02d", (int)(s / 60), (int)(s % 60));
  }
}
