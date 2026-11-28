#pragma once
#include <stdbool.h>
void wake_init(void);
void wake_teach(void);
void wake_cancel(void);
bool wake_enable(bool enabled);
bool wake_enabled(void);
bool wake_trained(void);
const char *wake_message(void);
/* Called on LVGL's task. A trigger is consumed only in its original admission window. */
bool wake_tick(bool ready,bool teaching_screen);
bool wake_releasing(void);
