/* Week 4 / Ex2 -- sends full blocks of LOG_BLOCK_SAMPLES samples over
 * USART1 with DMA.
 * Native FreeRTOS API only.
 */
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

#include "main.h"
#include "params.h"
#include "datalogger_types.h"
#include "sampler_isr.h"
#include "logger_task.h"

#define UART_DONE_TIMEOUT_MS 200U    /* gửi 1 khối mất 89,58 ms */

extern UART_HandleTypeDef huart1;   

log_block_t log_blocks[2];
volatile uint8_t log_block_busy[2];

static SemaphoreHandle_t uart_done;
static SemaphoreHandle_t uart_mutex;   /* logger và measure dùng chung USART1 */

void logger_task_init(void)
{
    uart_done = xSemaphoreCreateBinary();
    configASSERT(uart_done != NULL);

    uart_mutex = xSemaphoreCreateMutex();
    configASSERT(uart_mutex != NULL);
}

/* HAL gọi trong USART1_IRQHandler (NVIC 8) khi byte cuối đã ra khỏi chân TX. */
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    BaseType_t woken = pdFALSE;

    if (huart->Instance == USART1) {
        xSemaphoreGiveFromISR(uart_done, &woken);
        portYIELD_FROM_ISR(woken);
    }
}

/* CRC-16/CCITT-FALSE: poly 0x1021, init 0xFFFF. */
static uint16_t crc16_ccitt(const uint8_t *data, uint32_t len)
{
    uint16_t crc = 0xFFFFU;

    for (uint32_t i = 0; i < len; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (uint32_t bit = 0; bit < 8U; bit++) {
            crc = (crc & 0x8000U) ? (uint16_t)((crc << 1) ^ 0x1021U) : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

void uart_send(const uint8_t *buf, uint16_t len)
{
    xSemaphoreTake(uart_mutex, portMAX_DELAY);
    if (HAL_UART_Transmit_DMA(&huart1, (uint8_t *)buf, len) == HAL_OK) {
        (void)xSemaphoreTake(uart_done, pdMS_TO_TICKS(UART_DONE_TIMEOUT_MS));
    }
    xSemaphoreGive(uart_mutex);
}

void logger_task(void *argument)
{
    (void)argument;
    uint32_t idx;
    uint16_t seq = 0;

    for (;;) {
        /* Ngủ tới khi proc_task báo index block (0 hoặc 1) vừa đầy. */
        xTaskNotifyWait(0U, 0xFFFFFFFFU, &idx, portMAX_DELAY);

        log_block_t *b = &log_blocks[idx];
        b->magic   = LOG_MAGIC;
        b->seq     = seq++;
        b->dropped = (uint16_t)drop_sample_count;
        b->crc     = crc16_ccitt((const uint8_t *)b->s, sizeof b->s);

        /* DMA tự đẩy 1032 B ra UART, CPU rảnh trong 89,58 ms. */
        uart_send((const uint8_t *)b, sizeof *b);

        /* Gửi xong mới trả block cho proc_task ghi lại. */
        log_block_busy[idx] = 0U;
    }
}