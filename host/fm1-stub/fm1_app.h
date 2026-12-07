#ifndef HATE_HOST_FM1_APP_H
#define HATE_HOST_FM1_APP_H
#include <stdint.h>
void groove_screen_init(void);
void groove_screen_control(void);
int fm1_app_render(int32_t *output, unsigned frames);
#endif
