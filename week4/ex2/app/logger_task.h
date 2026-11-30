#ifndef LOGGER_TASK_H
#define LOGGER_TASK_H

#include <stdint.h>
#include "params.h"
#include "datalogger_types.h"

#define LOG_MAGIC  0xA55AU

/* Một khối gửi UART: header 8 B + 64 mẫu x 16 B = 1032 B (ex1 mục 1). */
typedef struct {
    uint16_t magic;     /* 0xA55A: tìm đầu khối trong luồng byte */
    uint16_t seq;       /* tăng 1 mỗi khối gửi đi */
    uint16_t dropped;   /* drop_sample_count lúc gửi (16 bit thấp) */
    uint16_t crc;       /* CRC-16/CCITT-FALSE của 64 mẫu */
    sensor_sample_t s[LOG_BLOCK_SAMPLES];
} log_block_t;

/* Block A/B: proc_task ghi, logger_task gửi bằng DMA. */
extern log_block_t log_blocks[2];
extern volatile uint8_t log_block_busy[2];   /* 1 = đang chờ gửi / đang gửi */

/* Consumes sample_queue, batches LOG_BLOCK_SAMPLES samples, writes one
 * UART block (UART_BAUD) at a time. Must finish processing each sample
 * well inside ISR_TO_PROC_DEADLINE_US on average -- the worst case is
 * measured for real in week4/ex3. */
void logger_task(void *argument);

void logger_task_init(void);

/* Gửi buf qua USART1 bằng DMA, chờ gửi xong. Dùng chung cho logger_task
 * (khối nhị phân) và measure_task (dòng stats), có mutex nên không chồng nhau. */
void uart_send(const uint8_t *buf, uint16_t len);
#endif /* LOGGER_TASK_H */
