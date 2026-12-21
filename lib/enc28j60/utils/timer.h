#ifndef UTILS_TIMER_H
#define UTILS_TIMER_H

#include <stdint.h>
#include "stm32f1xx_hal.h"

typedef struct {
    uint32_t start;
    uint32_t interval;
} PeriodicTimer;

static inline void periodicTimer_setup(PeriodicTimer* timer, uint32_t intervalMs) {
    timer->start = HAL_GetTick();
    timer->interval = intervalMs;
}

static inline int periodicTimer_hasElapsed(PeriodicTimer* timer) {
    if ((HAL_GetTick() - timer->start) >= timer->interval) {
        timer->start = HAL_GetTick();
        return 1;
    }
    return 0;
}

#endif