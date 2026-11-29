#ifndef SAMPLER_ISR_H
#define SAMPLER_ISR_H

#include <stdint.h>
#include "FreeRTOS.h"
#include "queue.h"

extern QueueHandle_t sample_queue;

extern volatile uint32_t drop_sample_count;   /* queue đầy, bỏ mẫu mới */
extern volatile uint32_t queue_peak;          /* số mẫu nhiều nhất từng nằm trong queue */

/* Starts a hardware timer (TIMx, not TIM4 -- that one is the HAL timebase)
 * that interrupts at SAMPLE_RATE_HZ and calls sampler_timer_callback() from
 * its ISR. */
void sampler_isr_init(void);

/* Cho TIM2 chạy. Gọi từ proc_task, sau khi scheduler đã chạy. */
void sampler_start(void);

/* Called from the timer ISR. Reads one sample and pushes it to
 * sample_queue. Runs in interrupt context -- every FreeRTOS call made here
 * MUST be the ...FromISR variant. */
void sampler_timer_callback(void);

#endif /* SAMPLER_ISR_H */
