#ifndef SOFT_TIMER_H
#define SOFT_TIMER_H

#include "main.h"
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    uint32_t last_tick;
    uint32_t period_ms;
} SoftTimer_t;

static inline void SoftTimer_Init(SoftTimer_t *t, uint32_t period_ms)
{
    t->last_tick = HAL_GetTick();
    t->period_ms = period_ms;
}

static inline void SoftTimer_Reset(SoftTimer_t *t)
{
    t->last_tick = HAL_GetTick();
}

/* 无符号减法保证 49.7 天 HAL_GetTick() 溢出翻转时依然精确 */
static inline bool SoftTimer_IsExpired(SoftTimer_t *t)
{
    uint32_t now = HAL_GetTick();
    if ((uint32_t)(now - t->last_tick) >= t->period_ms) {
        t->last_tick += t->period_ms;
        /* 若主循环某次被 Flash 擦除阻塞超过多个周期，对齐当前时刻避免连续补触发 */
        if ((uint32_t)(now - t->last_tick) >= t->period_ms) {
            t->last_tick = now;
        }
        return true;
    }
    return false;
}

#endif /* SOFT_TIMER_H */
