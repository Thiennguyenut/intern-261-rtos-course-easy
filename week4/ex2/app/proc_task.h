#ifndef PROC_TASK_H
#define PROC_TASK_H

#include <stdint.h>
#include "FreeRTOS.h"
#include "task.h"

extern TaskHandle_t logger_task_handle;        /* app_main.c */
extern volatile uint32_t block_drop_count;     /* cả 2 block đều bận, bỏ block vừa đầy */

/* Nhận mẫu từ sample_queue, lọc trung bình 4 mẫu, ghi thẳng vào block A/B,
 * đủ LOG_BLOCK_SAMPLES mẫu thì báo index block cho logger_task.
 * Đường deadline: t2 - t0 <= ISR_TO_PROC_DEADLINE_US. */
void proc_task(void *argument);

#endif /* PROC_TASK_H */
