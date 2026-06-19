#include <string.h>
#include <stdio.h>
#include "esp_log.h"
#include "clock_face.h"
#include "time_mgr.h"

static const char *TAG = "clock_face";

#define LCD_SIZE 412

static clock_face_type_t s_face_type = CLOCK_FACE_DIGITAL;
static lv_obj_t *s_container = NULL;

static bool s_timeset_active = false;
static int  s_timeset_field  = 0;
static bool s_timeset_blink  = false;

/* ─── Face 0: Digital ─── */
static lv_obj_t *s_dig_time;
static lv_obj_t *s_dig_secs;
static lv_obj_t *s_dig_date;
static lv_obj_t *s_dig_label_set;

/* ─── Face 1: Arc / Analog ─── */
static lv_obj_t *s_arc_cont;
static lv_obj_t *s_arc_hour;
static lv_obj_t *s_arc_min;
static lv_obj_t *s_arc_sec;
static lv_obj_t *s_arc_time_label;

/* ─── Face 2: Minimal ─── */
static lv_obj_t *s_min_time;

/* ─── Blink timer for timeset mode ─── */
static lv_timer_t *s_blink_timer = NULL;

/* ─────────────────────────────────────────── */
/*  Helper: set bg fully black, no border      */
/* ─────────────────────────────────────────── */
static void make_transparent(lv_obj_t *obj)
{
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
}

/* ─────────────────────────────────────────── */
/*  Face 0: Digital Clock                      */
/* ─────────────────────────────────────────── */
static void digital_create(lv_obj_t *parent)
{
    lv_obj_t *cont = lv_obj_create(parent);
    lv_obj_set_size(cont, LCD_SIZE, LCD_SIZE);
    lv_obj_center(cont);
    lv_obj_set_style_bg_color(cont, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(cont, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(cont, 0, 0);
    lv_obj_set_style_pad_all(cont, 0, 0);
    lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);

    /* "SET" indicator */
    s_dig_label_set = lv_label_create(cont);
    lv_label_set_text(s_dig_label_set, "SET TIME");
    lv_obj_set_style_text_color(s_dig_label_set, lv_color_make(255,200,0), 0);
    lv_obj_set_style_text_font(s_dig_label_set, &lv_font_montserrat_24, 0);
    lv_obj_align(s_dig_label_set, LV_ALIGN_TOP_MID, 0, 40);
    lv_obj_add_flag(s_dig_label_set, LV_OBJ_FLAG_HIDDEN);

    /* HH:MM */
    s_dig_time = lv_label_create(cont);
    lv_label_set_text(s_dig_time, "00:00");
    lv_obj_set_style_text_font(s_dig_time, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(s_dig_time, lv_color_white(), 0);
    lv_obj_align(s_dig_time, LV_ALIGN_CENTER, 0, -20);

    /* :SS */
    s_dig_secs = lv_label_create(cont);
    lv_label_set_text(s_dig_secs, ":00");
    lv_obj_set_style_text_font(s_dig_secs, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(s_dig_secs, lv_color_make(150, 150, 150), 0);
    lv_obj_align_to(s_dig_secs, s_dig_time, LV_ALIGN_OUT_BOTTOM_MID, 0, 8);

    /* Date */
    s_dig_date = lv_label_create(cont);
    lv_label_set_text(s_dig_date, "Mon  1 Jan");
    lv_obj_set_style_text_font(s_dig_date, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(s_dig_date, lv_color_make(100, 180, 255), 0);
    lv_obj_align_to(s_dig_date, s_dig_secs, LV_ALIGN_OUT_BOTTOM_MID, 0, 12);

    if (s_face_type != CLOCK_FACE_DIGITAL)
        lv_obj_add_flag(cont, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_clear_flag(cont, LV_OBJ_FLAG_HIDDEN);
}

static void digital_update(struct tm *t)
{
    if (!s_dig_time) return;
    char buf[32];

    if (s_timeset_active && s_timeset_blink) {
        if (s_timeset_field == 0)
            lv_label_set_text(s_dig_time, "--:--");
        else
            snprintf(buf, sizeof(buf), "%02d:--", t->tm_hour);
    } else {
        snprintf(buf, sizeof(buf), "%02d:%02d", t->tm_hour, t->tm_min);
    }
    lv_label_set_text(s_dig_time, buf);

    snprintf(buf, sizeof(buf), ":%02d", t->tm_sec);
    lv_label_set_text(s_dig_secs, buf);

    time_mgr_fmt_date(buf, sizeof(buf));
    lv_label_set_text(s_dig_date, buf);

    if (s_timeset_active)
        lv_obj_clear_flag(s_dig_label_set, LV_OBJ_FLAG_HIDDEN);
    else
        lv_obj_add_flag(s_dig_label_set, LV_OBJ_FLAG_HIDDEN);
}

/* ─────────────────────────────────────────── */
/*  Face 1: Arc Analog Clock                   */
/* ─────────────────────────────────────────── */
static lv_obj_t *make_ring_arc(lv_obj_t *parent, int size, lv_color_t col, int thickness)
{
    lv_obj_t *arc = lv_arc_create(parent);
    lv_arc_set_rotation(arc, 270);
    lv_arc_set_bg_angles(arc, 0, 360);
    lv_arc_set_angles(arc, 0, 0);
    lv_obj_set_size(arc, size, size);
    lv_obj_center(arc);

    lv_obj_set_style_arc_color(arc, lv_color_make(30,30,30), LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, thickness, LV_PART_MAIN);

    lv_obj_set_style_arc_color(arc, col, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(arc, thickness, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);

    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, LV_PART_KNOB);
    lv_obj_set_style_border_width(arc, 0, LV_PART_KNOB);
    lv_obj_set_style_pad_all(arc, 0, LV_PART_KNOB);
    lv_obj_set_style_bg_opa(arc, LV_OPA_TRANSP, 0);
    lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    return arc;
}

static void arc_create(lv_obj_t *parent)
{
    s_arc_cont = lv_obj_create(parent);
    lv_obj_set_size(s_arc_cont, LCD_SIZE, LCD_SIZE);
    lv_obj_center(s_arc_cont);
    lv_obj_set_style_bg_color(s_arc_cont, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_arc_cont, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_arc_cont, 0, 0);
    lv_obj_set_style_pad_all(s_arc_cont, 0, 0);
    lv_obj_clear_flag(s_arc_cont, LV_OBJ_FLAG_SCROLLABLE);

    /* Hour ring – blue, thick, innermost */
    s_arc_hour = make_ring_arc(s_arc_cont, 360, lv_color_make(50, 120, 255), 22);
    /* Minute ring – green, medium */
    s_arc_min  = make_ring_arc(s_arc_cont, 310, lv_color_make(0, 210, 120), 16);
    /* Second ring – orange, thin, outermost */
    s_arc_sec  = make_ring_arc(s_arc_cont, 395, lv_color_make(255, 140, 0), 8);

    /* Digital overlay label */
    s_arc_time_label = lv_label_create(s_arc_cont);
    lv_label_set_text(s_arc_time_label, "00:00");
    lv_obj_set_style_text_font(s_arc_time_label, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(s_arc_time_label, lv_color_white(), 0);
    lv_obj_center(s_arc_time_label);

    if (s_face_type != CLOCK_FACE_ARC)
        lv_obj_add_flag(s_arc_cont, LV_OBJ_FLAG_HIDDEN);
}

static void arc_update(struct tm *t)
{
    if (!s_arc_cont) return;

    int32_t hour_deg = (int32_t)(((t->tm_hour % 12) * 60 + t->tm_min) * 360) / 720;
    int32_t min_deg  = (int32_t)(t->tm_min * 360) / 60;
    int32_t sec_deg  = (int32_t)(t->tm_sec * 360) / 60;

    lv_arc_set_angles(s_arc_hour, 0, (uint16_t)hour_deg);
    lv_arc_set_angles(s_arc_min,  0, (uint16_t)min_deg);
    lv_arc_set_angles(s_arc_sec,  0, (uint16_t)sec_deg);

    char buf[16];
    snprintf(buf, sizeof(buf), "%02d:%02d", t->tm_hour, t->tm_min);
    lv_label_set_text(s_arc_time_label, buf);
}

/* ─────────────────────────────────────────── */
/*  Face 2: Minimal Clock                      */
/* ─────────────────────────────────────────── */
static void minimal_create(lv_obj_t *parent)
{
    lv_obj_t *cont = lv_obj_create(parent);
    lv_obj_set_size(cont, LCD_SIZE, LCD_SIZE);
    lv_obj_center(cont);
    lv_obj_set_style_bg_color(cont, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(cont, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(cont, 0, 0);
    lv_obj_set_style_pad_all(cont, 0, 0);
    lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);

    s_min_time = lv_label_create(cont);
    lv_label_set_text(s_min_time, "00:00");
    lv_obj_set_style_text_font(s_min_time, &lv_font_montserrat_48, 0);
    lv_obj_set_style_text_color(s_min_time, lv_color_make(0, 230, 200), 0);
    lv_obj_center(s_min_time);

    if (s_face_type != CLOCK_FACE_MINIMAL)
        lv_obj_add_flag(cont, LV_OBJ_FLAG_HIDDEN);
}

static void minimal_update(struct tm *t)
{
    if (!s_min_time) return;
    char buf[16];
    snprintf(buf, sizeof(buf), "%02d:%02d", t->tm_hour, t->tm_min);
    lv_label_set_text(s_min_time, buf);
}

/* ─────────────────────────────────────────── */
/*  Blink timer callback                       */
/* ─────────────────────────────────────────── */
static void blink_timer_cb(lv_timer_t *tmr)
{
    (void)tmr;
    s_timeset_blink = !s_timeset_blink;
}

/* ─────────────────────────────────────────── */
/*  Visibility helpers per face                */
/* ─────────────────────────────────────────── */
static lv_obj_t *face_obj_for(clock_face_type_t f)
{
    switch (f) {
        case CLOCK_FACE_DIGITAL:  return s_dig_time ? lv_obj_get_parent(s_dig_time) : NULL;
        case CLOCK_FACE_ARC:      return s_arc_cont;
        case CLOCK_FACE_MINIMAL:  return s_min_time ? lv_obj_get_parent(s_min_time) : NULL;
        default: return NULL;
    }
}

/* ─────────────────────────────────────────── */
/*  Public API                                 */
/* ─────────────────────────────────────────── */
void clock_face_init(lv_obj_t *parent)
{
    s_container = parent;
    digital_create(parent);
    arc_create(parent);
    minimal_create(parent);
    ESP_LOGI(TAG, "Clock faces created (face=%d)", s_face_type);
}

void clock_face_show(void)
{
    lv_obj_t *obj = face_obj_for(s_face_type);
    if (obj) lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

void clock_face_hide(void)
{
    for (int i = 0; i < CLOCK_FACE_COUNT; i++) {
        lv_obj_t *obj = face_obj_for((clock_face_type_t)i);
        if (obj) lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    }
}

void clock_face_update(struct tm *t)
{
    switch (s_face_type) {
        case CLOCK_FACE_DIGITAL: digital_update(t); break;
        case CLOCK_FACE_ARC:     arc_update(t);     break;
        case CLOCK_FACE_MINIMAL: minimal_update(t); break;
        default: break;
    }
}

void clock_face_next(void)
{
    lv_obj_t *old = face_obj_for(s_face_type);
    if (old) lv_obj_add_flag(old, LV_OBJ_FLAG_HIDDEN);

    s_face_type = (clock_face_type_t)((s_face_type + 1) % CLOCK_FACE_COUNT);

    lv_obj_t *neo = face_obj_for(s_face_type);
    if (neo) lv_obj_clear_flag(neo, LV_OBJ_FLAG_HIDDEN);

    ESP_LOGI(TAG, "Clock face -> %d", s_face_type);
}

clock_face_type_t clock_face_get_type(void)
{
    return s_face_type;
}

void clock_face_set_timeset(bool active, int field)
{
    s_timeset_active = active;
    s_timeset_field  = field;
    s_timeset_blink  = false;

    if (active && !s_blink_timer) {
        s_blink_timer = lv_timer_create(blink_timer_cb, 500, NULL);
    } else if (!active && s_blink_timer) {
        lv_timer_del(s_blink_timer);
        s_blink_timer = NULL;
    }

    if (!active) {
        if (s_dig_label_set) lv_obj_add_flag(s_dig_label_set, LV_OBJ_FLAG_HIDDEN);
    }
}
