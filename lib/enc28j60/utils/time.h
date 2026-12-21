#ifndef UTILS_TIME_H
#define UTILS_TIME_H
#include "stm32f1xx_hal.h"

static inline void sleep_ms(uint32_t ms) {
    HAL_Delay(ms);
}
#endif