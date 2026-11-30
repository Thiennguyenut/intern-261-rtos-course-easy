/* Week 4 / Ex2 -- processing task: queue -> moving average -> block A/B. */
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

#include "main.h"
#include "params.h"
#include "datalogger_types.h"
#include "sampler_isr.h"
#include "logger_task.h"
#include "proc_task.h"

#define FILTER_LEN  4U

volatile uint32_t block_drop_count;

static sensor_sample_t filter_hist[FILTER_LEN];   /* 4 mẫu thô gần nhất */
static uint32_t filter_count;                     /* số mẫu đã có, tối đa FILTER_LEN */
static uint32_t filter_pos;                       /* vị trí ghi tiếp theo trong vòng */

/* Trung bình 4 mẫu gần nhất. Mấy mẫu đầu thì chia cho số mẫu đang có. */
static void filter_apply(const sensor_sample_t *in, sensor_sample_t *out)
{
    int32_t ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0;

    filter_hist[filter_pos] = *in;
    filter_pos = (filter_pos + 1U) % FILTER_LEN;
    if (filter_count < FILTER_LEN) {
        filter_count++;
    }

    for (uint32_t i = 0; i < filter_count; i++) {
        ax += filter_hist[i].accel_x;
        ay += filter_hist[i].accel_y;
        az += filter_hist[i].accel_z;
        gx += filter_hist[i].gyro_x;
        gy += filter_hist[i].gyro_y;
        gz += filter_hist[i].gyro_z;
    }

    out->timestamp = in->timestamp;               /* giữ t0 của mẫu mới nhất */
    out->accel_x = (int16_t)(ax / (int32_t)filter_count);
    out->accel_y = (int16_t)(ay / (int32_t)filter_count);
    out->accel_z = (int16_t)(az / (int32_t)filter_count);
    out->gyro_x  = (int16_t)(gx / (int32_t)filter_count);
    out->gyro_y  = (int16_t)(gy / (int32_t)filter_count);
    out->gyro_z  = (int16_t)(gz / (int32_t)filter_count);
}

void proc_task(void *argument)
{
    (void)argument;
    sensor_sample_t raw;
    uint32_t w = 0;    /* block đang ghi: 0 = A, 1 = B */
    uint32_t n = 0;    /* số mẫu đã ghi vào block w (0...63) */

    /* Scheduler đã chạy, ngắt đã mở: cho TIM2 chạy */
    sampler_start();

    for (;;) {
        /* t1: nhận mẫu từ queue. */
        xQueueReceive(sample_queue, &raw, portMAX_DELAY);

        filter_apply(&raw, &log_blocks[w].s[n]);
        n++;

        if (n == LOG_BLOCK_SAMPLES) {
            if (log_block_busy[w ^ 1U] != 0U) {
                /* Block kia còn đang gửi: bỏ block vừa đầy, ghi đè lại từ đầu. */
                block_drop_count++;
            } else {
                log_block_busy[w] = 1U;
                xTaskNotify(logger_task_handle, w, eSetValueWithOverwrite);
                w ^= 1U;
            }
            n = 0;
        }
        /* t2: xử lý xong mẫu. */
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_8, GPIO_PIN_RESET);
    }
}