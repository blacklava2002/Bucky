// The Stopwatch list, one stopwatch's screen and its laps.
// The list shows each stopwatch's time with its name under it; Select opens it.
// A stopwatch's screen shows the time big with the newest laps under it.
// Up shows every lap, Select marks a lap, Down pauses or carries on, holding Select deletes it.
#include "app.h"

// ------------------------------------------------------------ one stopwatch

static Window *s_sw_window;
static Layer *s_sw_layer;
static ActionBarLayer *s_sw_bar;
static GBitmap *s_icon_laps;
static GBitmap *s_icon_lap;
static GBitmap *s_icon_pause;
static GBitmap *s_icon_play;
static AppTimer *s_sw_timer;
static int s_sw_index = -1;
static bool s_sw_deleted;

#define SW_REFRESH_MS 100

static void prv_laps_push(int index);

static const Stopwatch *prv_sw(void) {
  return stopwatch_get(s_sw_index);
}

static void prv_sw_icons(void) {
  const Stopwatch *sw = prv_sw();
  if (!s_sw_bar || !sw) return;
  // Laps are only marked while it runs.
  if (sw->running) action_bar_layer_set_icon_animated(s_sw_bar, BUTTON_ID_SELECT, s_icon_lap, true);
  else action_bar_layer_clear_icon(s_sw_bar, BUTTON_ID_SELECT);
  action_bar_layer_set_icon_animated(s_sw_bar, BUTTON_ID_DOWN, sw->running ? s_icon_pause : s_icon_play, true);
}

static void prv_sw_tick(void *ctx) {
  s_sw_timer = NULL;
  const Stopwatch *sw = prv_sw();
  if (!s_sw_layer || !sw) return;
  layer_mark_dirty(s_sw_layer);
  if (sw->running) s_sw_timer = app_timer_register(SW_REFRESH_MS, prv_sw_tick, NULL);
}

static void prv_sw_refresh(void) {
  if (s_sw_timer) app_timer_cancel(s_sw_timer);
  s_sw_timer = NULL;
  prv_sw_icons();
  prv_sw_tick(NULL);
}

static void prv_text(GContext *ctx, const char *text, GFont font, GRect box, GTextAlignment align) {
  graphics_draw_text(ctx, text, font, box, GTextOverflowModeTrailingEllipsis, align, NULL);
}

static int prv_width(const char *text, GFont font) {
  return graphics_text_layout_get_content_size(text, font, GRect(0, 0, 400, 80),
                                               GTextOverflowModeWordWrap, GTextAlignmentLeft).w;
}

static void prv_sw_draw(Layer *layer, GContext *ctx) {
  const Stopwatch *sw = prv_sw();
  if (!sw) return;
  GRect bounds = layer_get_bounds(layer);
  bool wide = bounds.size.w + ACTION_BAR_WIDTH >= 200;
  int inset = PBL_IF_ROUND_ELSE(18, 6);
  int w = bounds.size.w - 2 * inset;
  GTextAlignment align = PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft);
  graphics_context_set_text_color(ctx, theme_text());

  int y = PBL_IF_ROUND_ELSE(26, 2);
  GFont label_font = fonts_get_system_font(wide ? FONT_KEY_GOTHIC_24_BOLD : FONT_KEY_GOTHIC_18_BOLD);
  int label_h = wide ? 28 : 22;
  prv_text(ctx, sw->label, label_font, GRect(inset, y, w, label_h), align);
  y += label_h;

  // The time: minutes and seconds in the clock's digits, tenths smaller beside them.
  uint32_t ms = stopwatch_elapsed(sw);
  char big[12];
  char small[4] = "";
  uint32_t s = ms / 1000;
  if (s >= 3600) {
    snprintf(big, sizeof(big), "%d:%02d:%02d", (int)(s / 3600), (int)((s / 60) % 60), (int)(s % 60));
  } else {
    snprintf(big, sizeof(big), "%d:%02d", (int)(s / 60), (int)(s % 60));
    snprintf(small, sizeof(small), ".%d", (int)((ms / 100) % 10));
  }
  GFont big_font = fonts_get_system_font(wide ? FONT_KEY_LECO_36_BOLD_NUMBERS : FONT_KEY_LECO_32_BOLD_NUMBERS);
  GFont small_font = fonts_get_system_font(wide ? FONT_KEY_GOTHIC_28_BOLD : FONT_KEY_GOTHIC_24_BOLD);
  int big_h = wide ? 42 : 38;
  int big_w = prv_width(big, big_font);
  int small_w = small[0] ? prv_width(small, small_font) + 1 : 0;
  if (big_w + small_w > w) {
    big_font = fonts_get_system_font(FONT_KEY_LECO_26_BOLD_NUMBERS_AM_PM);
    big_w = prv_width(big, big_font);
    big_h = 32;
  }
  int x = PBL_IF_ROUND_ELSE(inset + (w - big_w - small_w) / 2, inset);
  graphics_context_set_text_color(ctx, theme_clock());
  prv_text(ctx, big, big_font, GRect(x, y, big_w + 4, big_h), GTextAlignmentLeft);
  if (small[0]) {
    // Sits on the digits' baseline.
    int small_y = y + big_h - (wide ? 36 : 32);
    prv_text(ctx, small, small_font, GRect(x + big_w + 1, small_y, small_w + 4, 34), GTextAlignmentLeft);
  }
  y += big_h;

  graphics_context_set_text_color(ctx, sw->running ? theme_text() : theme_accent());
  GFont state_font = fonts_get_system_font(wide ? FONT_KEY_GOTHIC_24_BOLD : FONT_KEY_GOTHIC_18_BOLD);
  char state[24];
  if (sw->running) snprintf(state, sizeof(state), sw->lap_count ? "Running, %d lap%s" : "Running", sw->lap_count, sw->lap_count == 1 ? "" : "s");
  else snprintf(state, sizeof(state), "Paused");
  prv_text(ctx, state, state_font, GRect(inset, y, w, label_h), align);
  y += label_h + 4;

  if (!sw->lap_count) return;
  // The lap under way, then the laps before it, newest first, as many as fit.
  graphics_context_set_stroke_color(ctx, theme_text());
  graphics_draw_line(ctx, GPoint(inset, y - 2), GPoint(inset + w, y - 2));
  GFont row_font = fonts_get_system_font(wide ? FONT_KEY_GOTHIC_24_BOLD : FONT_KEY_GOTHIC_18_BOLD);
  int row_h = wide ? 26 : 20;
  int bottom = bounds.size.h - PBL_IF_ROUND_ELSE(24, 0);
  for (int n = sw->lap_count; n >= 0 && y + row_h <= bottom; n--) {
    bool current = n == sw->lap_count;
    if (current && !sw->running) continue;
    char name[12], value[12];
    snprintf(name, sizeof(name), "Lap %d", n + 1);
    stopwatch_format(current ? stopwatch_lap_elapsed(sw) : stopwatch_lap_time(sw, n), true, value, sizeof(value));
    graphics_context_set_text_color(ctx, current ? theme_accent() : theme_text());
#if defined(PBL_ROUND)
    char row[28];
    snprintf(row, sizeof(row), "%s   %s", name, value);
    prv_text(ctx, row, row_font, GRect(inset, y, w, row_h + 4), GTextAlignmentCenter);
#else
    prv_text(ctx, name, row_font, GRect(inset, y, w, row_h + 4), GTextAlignmentLeft);
    prv_text(ctx, value, row_font, GRect(inset, y, w, row_h + 4), GTextAlignmentRight);
#endif
    y += row_h;
  }
}

static void prv_sw_up(ClickRecognizerRef recognizer, void *ctx) {
  if (prv_sw()) prv_laps_push(s_sw_index);
}

static void prv_sw_select(ClickRecognizerRef recognizer, void *ctx) {
  if (stopwatch_lap(s_sw_index)) vibes_short_pulse();
  prv_sw_refresh();
}

static void prv_sw_down(ClickRecognizerRef recognizer, void *ctx) {
  const Stopwatch *sw = prv_sw();
  if (!sw) return;
  if (sw->running) stopwatch_pause(s_sw_index);
  else stopwatch_resume(s_sw_index);
  prv_sw_refresh();
}

static void prv_sw_delete(ActionMenu *menu, const ActionMenuItem *item, void *ctx) {
  stopwatch_delete(s_sw_index);
  s_sw_index = -1;
  s_sw_deleted = true;
  vibes_short_pulse();
}

static void prv_sw_menu_closed(ActionMenu *menu, const ActionMenuItem *performed, void *ctx) {
  action_menu_hierarchy_destroy(action_menu_get_root_level(menu), NULL, NULL);
  if (s_sw_deleted && s_sw_window) window_stack_remove(s_sw_window, true);
}

static void prv_sw_long_select(ClickRecognizerRef recognizer, void *ctx) {
  if (!prv_sw()) return;
  ActionMenuLevel *level = action_menu_level_create(1);
  action_menu_level_add_action(level, "Delete", prv_sw_delete, NULL);
  ActionMenuConfig config = (ActionMenuConfig){
    .root_level = level,
    .colors = {
      .background = PBL_IF_COLOR_ELSE(theme_bg(), GColorBlack),
      .foreground = PBL_IF_COLOR_ELSE(theme_text(), GColorWhite),
    },
    .align = ActionMenuAlignCenter,
    .did_close = prv_sw_menu_closed,
  };
  action_menu_open(&config);
}

static void prv_sw_clicks(void *ctx) {
  window_single_click_subscribe(BUTTON_ID_UP, prv_sw_up);
  window_single_click_subscribe(BUTTON_ID_SELECT, prv_sw_select);
  window_long_click_subscribe(BUTTON_ID_SELECT, 600, prv_sw_long_select, NULL);
  window_single_click_subscribe(BUTTON_ID_DOWN, prv_sw_down);
}

static void prv_sw_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);
  window_set_background_color(window, theme_bg());
  s_icon_laps = gbitmap_create_with_resource(RESOURCE_ID_ACTION_LAPS);
  s_icon_lap = gbitmap_create_with_resource(RESOURCE_ID_ACTION_LAP);
  s_icon_pause = gbitmap_create_with_resource(RESOURCE_ID_ACTION_PAUSE);
  s_icon_play = gbitmap_create_with_resource(RESOURCE_ID_ACTION_PLAY);

  s_sw_layer = layer_create(GRect(0, 0, bounds.size.w - ACTION_BAR_WIDTH, bounds.size.h));
  layer_set_update_proc(s_sw_layer, prv_sw_draw);
  layer_add_child(root, s_sw_layer);

  s_sw_bar = action_bar_layer_create();
  action_bar_layer_set_background_color(s_sw_bar, GColorBlack);
  action_bar_layer_set_icon(s_sw_bar, BUTTON_ID_UP, s_icon_laps);
  action_bar_layer_set_click_config_provider(s_sw_bar, prv_sw_clicks);
  action_bar_layer_add_to_window(s_sw_bar, window);
  prv_sw_icons();
}

static void prv_sw_appear(Window *window) {
  if (!prv_sw()) {
    window_stack_remove(window, false);
    return;
  }
  prv_sw_refresh();
}

static void prv_sw_disappear(Window *window) {
  if (s_sw_timer) app_timer_cancel(s_sw_timer);
  s_sw_timer = NULL;
}

static void prv_sw_unload(Window *window) {
  if (s_sw_timer) app_timer_cancel(s_sw_timer);
  s_sw_timer = NULL;
  action_bar_layer_destroy(s_sw_bar);
  layer_destroy(s_sw_layer);
  gbitmap_destroy(s_icon_laps);
  gbitmap_destroy(s_icon_lap);
  gbitmap_destroy(s_icon_pause);
  gbitmap_destroy(s_icon_play);
  s_sw_bar = NULL;
  s_sw_layer = NULL;
  window_destroy(s_sw_window);
  s_sw_window = NULL;
}

void stopwatch_window_push(int index) {
  if (!stopwatch_get(index)) return;
  if (s_sw_window) window_stack_remove(s_sw_window, false);
  s_sw_index = index;
  s_sw_deleted = false;
  s_sw_window = window_create();
  window_set_window_handlers(s_sw_window, (WindowHandlers){
    .load = prv_sw_load,
    .appear = prv_sw_appear,
    .disappear = prv_sw_disappear,
    .unload = prv_sw_unload,
  });
  window_stack_push(s_sw_window, true);
}

// ------------------------------------------------------------ every lap

static Window *s_laps_window;
static StatusBarLayer *s_laps_status;
static MenuLayer *s_laps_menu;
static int s_laps_index;
static char s_laps_title[32];
static char s_laps_sub[32];

static uint16_t prv_laps_rows(MenuLayer *menu, uint16_t section, void *ctx) {
  const Stopwatch *sw = stopwatch_get(s_laps_index);
  return sw && sw->lap_count ? sw->lap_count : 1;
}

static void prv_laps_draw_row(GContext *ctx, const Layer *cell, MenuIndex *index, void *data) {
  const Stopwatch *sw = stopwatch_get(s_laps_index);
  if (!sw || !sw->lap_count) {
    menu_cell_basic_draw(ctx, cell, "No laps yet", "Select marks one", NULL);
    return;
  }
  int n = sw->lap_count - 1 - index->row;
  char lap[12], total[12];
  stopwatch_format(stopwatch_lap_time(sw, n), true, lap, sizeof(lap));
  stopwatch_format(sw->laps[n], true, total, sizeof(total));
  snprintf(s_laps_title, sizeof(s_laps_title), "Lap %d  %s", n + 1, lap);
  snprintf(s_laps_sub, sizeof(s_laps_sub), "Total %s", total);
  menu_cell_basic_draw(ctx, cell, s_laps_title, s_laps_sub, NULL);
}

static void prv_laps_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);
  window_set_background_color(window, LIST_BG);
  s_laps_status = status_bar_layer_create();
  status_bar_layer_set_colors(s_laps_status, LIST_BG, LIST_FG);
  status_bar_layer_set_separator_mode(s_laps_status, StatusBarLayerSeparatorModeDotted);
  layer_add_child(root, status_bar_layer_get_layer(s_laps_status));
  s_laps_menu = menu_layer_create(GRect(0, STATUS_BAR_LAYER_HEIGHT, bounds.size.w, bounds.size.h - STATUS_BAR_LAYER_HEIGHT));
  menu_layer_set_callbacks(s_laps_menu, NULL, (MenuLayerCallbacks){
    .get_num_rows = prv_laps_rows,
    .draw_row = prv_laps_draw_row,
  });
  menu_layer_set_normal_colors(s_laps_menu, LIST_BG, LIST_FG);
  menu_layer_set_highlight_colors(s_laps_menu, LIST_HIGHLIGHT, LIST_HIGHLIGHT_FG);
  menu_layer_set_click_config_onto_window(s_laps_menu, window);
  layer_add_child(root, menu_layer_get_layer(s_laps_menu));
}

static void prv_laps_unload(Window *window) {
  menu_layer_destroy(s_laps_menu);
  status_bar_layer_destroy(s_laps_status);
  s_laps_menu = NULL;
  s_laps_status = NULL;
  window_destroy(s_laps_window);
  s_laps_window = NULL;
}

static void prv_laps_push(int index) {
  if (s_laps_window) return;
  s_laps_index = index;
  s_laps_window = window_create();
  window_set_window_handlers(s_laps_window, (WindowHandlers){
    .load = prv_laps_load,
    .unload = prv_laps_unload,
  });
  window_stack_push(s_laps_window, true);
}

// ------------------------------------------------------------ the list

static Window *s_list_window;
static StatusBarLayer *s_list_status;
static MenuLayer *s_list_menu;
static TextLayer *s_list_empty;
static BitmapLayer *s_list_sprite;
static AppTimer *s_list_timer;
static char s_list_title[16];
static char s_list_sub[32];

static uint16_t prv_list_rows(MenuLayer *menu, uint16_t section, void *ctx) {
  return stopwatch_count();
}

static void prv_list_draw_row(GContext *ctx, const Layer *cell, MenuIndex *index, void *data) {
  const Stopwatch *sw = stopwatch_get(index->row);
  if (!sw) return;
  stopwatch_format(stopwatch_elapsed(sw), false, s_list_title, sizeof(s_list_title));
  snprintf(s_list_sub, sizeof(s_list_sub), sw->running ? "%s" : "%s, paused", sw->label);
  menu_cell_basic_draw(ctx, cell, s_list_title, s_list_sub, NULL);
}

static void prv_list_select(MenuLayer *menu, MenuIndex *index, void *ctx) {
  stopwatch_window_push(index->row);
}

static void prv_list_state(void) {
  bool empty = stopwatch_count() == 0;
  layer_set_hidden(menu_layer_get_layer(s_list_menu), empty);
  layer_set_hidden(text_layer_get_layer(s_list_empty), !empty);
  layer_set_hidden(bitmap_layer_get_layer(s_list_sprite), !empty);
  window_set_background_color(s_list_window, empty ? theme_bg() : LIST_BG);
  status_bar_layer_set_colors(s_list_status, empty ? theme_bg() : LIST_BG, empty ? theme_text() : LIST_FG);
  status_bar_layer_set_separator_mode(s_list_status, empty ? StatusBarLayerSeparatorModeNone : StatusBarLayerSeparatorModeDotted);
  if (empty) {
    window_set_click_config_provider(s_list_window, NULL);
  } else {
    menu_layer_set_click_config_onto_window(s_list_menu, s_list_window);
    menu_layer_reload_data(s_list_menu);
  }
}

static void prv_list_tick(void *ctx) {
  s_list_timer = app_timer_register(1000, prv_list_tick, NULL);
  if (s_list_menu && stopwatch_running_count()) menu_layer_reload_data(s_list_menu);
}

static void prv_list_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

  s_list_menu = menu_layer_create(GRect(0, STATUS_BAR_LAYER_HEIGHT, bounds.size.w, bounds.size.h - STATUS_BAR_LAYER_HEIGHT));
  menu_layer_set_callbacks(s_list_menu, NULL, (MenuLayerCallbacks){
    .get_num_rows = prv_list_rows,
    .draw_row = prv_list_draw_row,
    .select_click = prv_list_select,
  });
  menu_layer_set_normal_colors(s_list_menu, LIST_BG, LIST_FG);
  menu_layer_set_highlight_colors(s_list_menu, LIST_HIGHLIGHT, LIST_HIGHLIGHT_FG);
  layer_add_child(root, menu_layer_get_layer(s_list_menu));

  GBitmap *idle = sprite_frame(SpriteIdle);
  GSize size = gbitmap_get_bounds(idle).size;
  int sprite_top = bounds.size.h - size.h + PBL_IF_ROUND_ELSE(-8, 0);
  s_list_sprite = bitmap_layer_create(GRect((bounds.size.w - size.w) / 2, sprite_top, size.w, size.h));
  bitmap_layer_set_compositing_mode(s_list_sprite, GCompOpSet);
  bitmap_layer_set_bitmap(s_list_sprite, idle);
  layer_add_child(root, bitmap_layer_get_layer(s_list_sprite));

  int inset = PBL_IF_ROUND_ELSE(22, 8);
  int text_top = STATUS_BAR_LAYER_HEIGHT + PBL_IF_ROUND_ELSE(6, 0);
  s_list_empty = text_layer_create(GRect(inset, text_top, bounds.size.w - 2 * inset, sprite_top - text_top));
  text_layer_set_font(s_list_empty, fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD));
  text_layer_set_text_alignment(s_list_empty, GTextAlignmentCenter);
  text_layer_set_background_color(s_list_empty, GColorClear);
  text_layer_set_text_color(s_list_empty, theme_text());
  text_layer_set_text(s_list_empty, "No stopwatches. Say \"Start a timer\".");
  layer_add_child(root, text_layer_get_layer(s_list_empty));
  text_flow(s_list_empty);

  s_list_status = status_bar_layer_create();
  layer_add_child(root, status_bar_layer_get_layer(s_list_status));
  prv_list_state();
}

static void prv_list_appear(Window *window) {
  if (s_list_menu) prv_list_state();
  if (!s_list_timer) s_list_timer = app_timer_register(1000, prv_list_tick, NULL);
}

static void prv_list_disappear(Window *window) {
  if (s_list_timer) app_timer_cancel(s_list_timer);
  s_list_timer = NULL;
}

static void prv_list_unload(Window *window) {
  if (s_list_timer) app_timer_cancel(s_list_timer);
  s_list_timer = NULL;
  menu_layer_destroy(s_list_menu);
  text_layer_destroy(s_list_empty);
  bitmap_layer_destroy(s_list_sprite);
  status_bar_layer_destroy(s_list_status);
  s_list_menu = NULL;
  s_list_empty = NULL;
  s_list_sprite = NULL;
  s_list_status = NULL;
  window_destroy(s_list_window);
  s_list_window = NULL;
}

void stopwatch_list_push(void) {
  if (s_list_window) return;
  s_list_window = window_create();
  window_set_window_handlers(s_list_window, (WindowHandlers){
    .load = prv_list_load,
    .appear = prv_list_appear,
    .disappear = prv_list_disappear,
    .unload = prv_list_unload,
  });
  window_stack_push(s_list_window, true);
}
