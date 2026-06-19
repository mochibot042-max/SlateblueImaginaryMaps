#pragma once

#include "lvgl.h"
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CLOCK_FACE_DIGITAL = 0,
    CLOCK_FACE_ARC,
    CLOCK_FACE_MINIMAL,
    CLOCK_FACE_COUNT,
} clock_face_type_t;

void clock_face_init(lv_obj_t *parent);
void clock_face_show(void);
void clock_face_hide(void);
void clock_face_update(struct tm *t);
void clock_face_next(void);
clock_face_type_t clock_face_get_type(void);

void clock_face_set_timeset(bool active, int field);

#ifdef __cplusplus
}
#endif
