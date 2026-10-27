#ifndef DQV_INPUT_H
#define DQV_INPUT_H
#include <stdint.h>
extern volatile uint32_t dqv_pad_press, dqv_pad_toggle;
extern volatile int dqv_gameupdate_calls;
uint32_t dqv_input_poll(void);
void dqv_autotap_start(void);   /* debug: periodic centre taps (CMake -DDQV_AUTOTAP=ON) */
#endif
