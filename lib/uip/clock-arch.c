#include "clock.h"
#include "stm32f1xx_hal.h"

clock_time_t clock_time(void) {
    return HAL_GetTick();
}