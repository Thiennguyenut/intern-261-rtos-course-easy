/* Week 4 / Ex2 -- timer ISR that samples MPU6050 at SAMPLE_RATE_HZ and
 * feeds sample_queue.
 * Native FreeRTOS API only.
 */
#include "FreeRTOS.h"
#include "queue.h"

#include "main.h"
#include "params.h"
#include "datalogger_types.h"
#include "mpu6050.h"
#include "sampler_isr.h"

#define SAMPLE_QUEUE_LEN  16U

QueueHandle_t sample_queue;

extern TIM_HandleTypeDef htim2;   /* CubeMX: PSC 71, ARR 2499 -> 400 Hz, NVIC 7 */

volatile uint32_t drop_sample_count;   /* queue đầy, bỏ mẫu mới */
volatile uint32_t queue_peak;          /* số mẫu nhiều nhất từng nằm trong queue */

void sampler_isr_init(void)
{
    /* TODO 1: create sample_queue = xQueueCreate(N, sizeof(sensor_sample_t))
     *         before the scheduler starts -- pick N from your ex1 RAM
     *         budget, not an arbitrary number.*/
    sample_queue = xQueueCreate(SAMPLE_QUEUE_LEN, sizeof(sensor_sample_t));
    configASSERT(sample_queue != NULL);

    /* TODO 2: configure a free-running timer (NOT TIM4) to interrupt at
     *         SAMPLE_RATE_HZ and call sampler_timer_callback() from its
     *         IRQ handler. Set its NVIC priority numerically AT OR BELOW
     *         configMAX_SYSCALL_INTERRUPT_PRIORITY (i.e. a priority value
     *         that is numerically >= the threshold) so FromISR calls are
     *         legal -- see week3/ex1 if you need a refresher on why. */
}

void sampler_start(void)
{
    __HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_UPDATE);
    if (HAL_TIM_Base_Start_IT(&htim2) != HAL_OK) {
        Error_Handler();
    }
}

void sampler_timer_callback(void)
{
    sensor_sample_t s;
    BaseType_t woken = pdFALSE;
    UBaseType_t waiting;

    mpu6050_read_sample(&s);
    

    if (s.timestamp == 0U) {
        return;
    }

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_SET);     /* t0: mẫu đã vào RAM */

    /* BUG (seeded, you must find and fix this): xQueueSend() is the
     * task-context API. Calling it from an ISR is undefined behavior --
     * it can call the scheduler directly instead of deferring via
     * xHigherPriorityTaskWoken, which configASSERT will catch (or, if
     * asserts are compiled out, it can corrupt the scheduler's internal
     * state silently). Replace with xQueueSendFromISR() and the
     * xHigherPriorityTaskWoken + portYIELD_FROM_ISR() pattern from
     * week3/ex1's ack_task wake-up. */
    if (xQueueSendFromISR(sample_queue, &s, &woken) != pdPASS) {
        drop_sample_count++; /* queue đầy: bỏ mẫu mới (REPORT ex1 mục 5) */
    }

    waiting = uxQueueMessagesWaitingFromISR(sample_queue);
    if (waiting > queue_peak) {
        queue_peak = waiting;
    }

    portYIELD_FROM_ISR(woken); /* proc_task (prio 5) chạy ngay sau ISR */
}
