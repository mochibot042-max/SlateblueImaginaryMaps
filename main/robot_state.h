#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ROBOT_STATE_CLOCK = 0,
    ROBOT_STATE_ANIM,
    ROBOT_STATE_YAWN,
    ROBOT_STATE_ASLEEP,
    ROBOT_STATE_TIME_SET,
} robot_state_t;

void robot_state_init(void);
void robot_state_activity(void);
void robot_state_gif_done(void);
void robot_state_btn_press(void);
void robot_state_btn_long_press(void);
robot_state_t robot_state_get(void);

#ifdef __cplusplus
}
#endif
