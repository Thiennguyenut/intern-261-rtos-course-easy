/* Week 4 / Ex3 -- CPU%/stack HWM measurement + worst-case load generator.
 * Native FreeRTOS API only.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"

#include "main.h"
#include "params.h"
#include "sampler_isr.h"
#include "proc_task.h"
#include "logger_task.h"
#include "measure_task.h"

#define STATS_WINDOW_MS   500U    /* lấy lại từ week3/ex4/app/params.h */
#define NOISE_BUSY_MS     30U     /* busy_loop CPU 30 ms ...                    */
#define NOISE_PERIOD_MS   60U     /* ... mỗi chu kỳ 60 ms (~50% CPU)      */

extern TaskHandle_t proc_task_handle;      /* app_main.c */
extern TaskHandle_t measure_task_handle;
extern TaskHandle_t noise_task_handle;

static char stats_buf[400];   /* bảng CPU% (static: không tốn stack measure) */
static char line_buf[160];    /* dòng HWM + bộ đếm */

void measure_timer_init(void)
{
    /* TODO 1: identical DWT enable sequence as week3/ex4
     *         runtime_stats_timer_init() -- if that task already exists in
     *         this project, call it directly instead of duplicating. */
    dwt_init();
}

uint32_t measure_timer_value(void)
{
    /* TODO 2: return DWT->CYCCNT, same as week3/ex4. */
    return dwt_cycles();
}

/* HWM tính bằng byte: uxTaskGetStackHighWaterMark trả về số word còn trống. */
static unsigned long hwm_bytes(TaskHandle_t task)
{
    if (task == NULL) {
        return 0UL;
    }
    return (unsigned long)uxTaskGetStackHighWaterMark(task) * sizeof(StackType_t);
}

void measure_task(void *argument)
{
    (void)argument;

    for (;;) {
        /* TODO 3: vTaskGetRunTimeStats(buf) -> print over UART.*/
        int n = snprintf(stats_buf, sizeof stats_buf, "\r\n#STATS t=%lu ms\r\n",
                         (unsigned long)xTaskGetTickCount());
        vTaskGetRunTimeStats(&stats_buf[n]);
        uart_send((const uint8_t *)stats_buf, (uint16_t)strlen(stats_buf));

        /* TODO 4: for every task handle you created in week4/ex2/app_main.c,
         *         print uxTaskGetStackHighWaterMark(handle) * sizeof(StackType_t)
         *         in bytes -- that is the margin left, not the stack used. */
        snprintf(line_buf, sizeof line_buf,
                 "#HWM proc=%lu logger=%lu measure=%lu noise=%lu idle=%lu B\r\n"
                 "#CNT drop_sample=%lu drop_block=%lu queue_peak=%lu\r\n",
                 hwm_bytes(proc_task_handle), hwm_bytes(logger_task_handle),
                 hwm_bytes(measure_task_handle), hwm_bytes(noise_task_handle),
                 hwm_bytes(xTaskGetIdleTaskHandle()),
                 (unsigned long)drop_sample_count, (unsigned long)block_drop_count,
                 (unsigned long)queue_peak);
        uart_send((const uint8_t *)line_buf, (uint16_t)strlen(line_buf));
        
        vTaskDelay(pdMS_TO_TICKS(STATS_WINDOW_MS));
    }
}

void noise_task(void *argument)
{
    (void)argument;

    const uint32_t busy_cycles = NOISE_BUSY_MS * (SystemCoreClock / 1000U);
    TickType_t last_wake = xTaskGetTickCount();
    for (;;) {
        /* TODO 5: tight busy-loop (no vTaskDelay) sized to steal enough CPU
         *         that logger_task gets measurably delayed -- this is what
         *         makes the latency measurement in README step 3 an actual
         *         worst-case instead of an idle-system number. Document the
         *         loop size/duration you picked in REPORT.md. */
        uint32_t start = dwt_cycles();
        while ((uint32_t)(dwt_cycles() - start) < busy_cycles) {
        
        }

        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(NOISE_PERIOD_MS));
    }
}
