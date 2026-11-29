# Report — Week 4 / Ex2

`student_id`: 2413284    Commit của PREDICTION.md: a2362eaeafc18a5ac9285b2ce38d2dd3253f007f

## 1. Mô tả lỗi non-FromISR đã sửa
Vị trí trong code, thông điệp/hành vi quan sát được trước khi sửa, và giải
thích chính xác vì sao đó là lỗi (tên macro assert nếu có, cơ chế kernel).
**Trả lời:**
- Vị trí: `app/sampler_isr.c`, hàm `sampler_timer_callback()`, dòng `xQueueSend(sample_queue, &s, 0);`. Hàm này chạy trong ngắt TIM2 (NVIC 7): `TIM2_IRQHandler` → `HAL_TIM_IRQHandler` → `HAL_TIM_PeriodElapsedCallback` → `sampler_timer_callback`.
- **Quan sát trước khi sửa:**
  - UART không ra byte nào, board treo, không tự reset (vì không bật IWDG).
  - Attach debugger: dừng ở `port.c:438`, `configASSERT((portNVIC_INT_CTRL_REG & portVECTACTIVE_MASK) == 0)` trong `vPortEnterCritical`.
  - Call stack: `TIM2_IRQHandler` → `HAL_TIM_IRQHandler` → `HAL_TIM_PeriodElapsedCallback` → `sampler_timer_callback` →
    `xQueueGenericSend` → `vPortEnterCritical`.
  - Watch `*(uint32_t*)0xE000ED04 & 0xFF` (VECTACTIVE trong ICSR) = **44** =
    16 + IRQ 28, tức CPU đang ở trong ISR của TIM2.

  ![configASSERT](Capture/config%20assert.png)
- **Đây là lỗi vì:**
  - `xQueueSend` là API cho task. Bước đầu nó gọi `taskENTER_CRITICAL` → `vPortEnterCritical`, hàm này tăng `uxCriticalNesting` (biến của task) và kiểm tra VECTACTIVE. Trong ISR thì VECTACTIVE ≠ 0 nên `configASSERT` kích hoạt: `portDISABLE_INTERRUPTS()` rồi lặp `for(;;)`.
  - Kernel phải chặn vì ISR chạy trên MSP và không có TCB, trong ISR `pxCurrentTCB` vẫn là task bị ngắt. Nếu queue đầy và có timeout, `xQueueSend` sẽ gọi `vTaskSuspendAll` và `vTaskPlaceOnEventList`, đưa nhầm task bị ngắt vào danh sách chờ. PendSV (15) và SysTick (15) thấp hơn TIM2 (7) nên không đổi task được, timeout cũng không bao giờ hết.
- **Sửa:** dùng API `xQueueSendFromISR(sample_queue, &s, &woken)`. Hàm này khóa ngắt bằng `portSET_INTERRUPT_MASK_FROM_ISR`, không chờ (queue đầy thì trả `errQUEUE_FULL`, tăng `drop_sample_count`), chỉ báo `woken`. Cuối ISR gọi `portYIELD_FROM_ISR(woken)` để proc_task chạy ngay sau khi ISR thoát.

## 2. Kiến trúc hiện thực
So với design doc `week4/ex1/REPORT.md`: có điểm nào phải đổi so với thiết
kế ban đầu không? Vì sao?
**Trả lời:**
- **Giữ nguyên thiết kế ex1:** TIM2 400 Hz (NVIC 7) đọc I2C trong ISR →
  `sample_queue` 16 mẫu → `proc_task` (prio 5) lọc trung bình 4 mẫu, ghi thẳng
  vào block A/B → `logger_task` (prio 2) gửi DMA 1032 B, chờ `uart_done`.
  TIM4 = 6, DMA1_Channel4 và USART1 = 8. Stack 256 words mỗi task.
- **Thêm so với thiết kế:**
  - `mpu6050_read_sample` nếu lỗi I2C thì đặt `timestamp = 0`, ISR thấy 0 thì bỏ mẫu, không đẩy vào queue.
  - TIM2 được start trong `proc_task` (`sampler_start`) sau khi scheduler chạy, và xóa cờ UIF trước khi start.
- **Định dạng UART (nhị phân, little-endian):** khối 1032 B = header 8 B (`magic` 0xA55A, `seq`, `dropped`, CRC-16/CCITT-FALSE của 64 mẫu) + 64 × `sensor_sample_t` 16 B. Giải mã bằng `Capture/parse_log.py`.

## 3. Thông lượng UART
| Đại lượng | Dự đoán | Đo được |
|---|---|---|
| Khối/giây | 400 / 64 = 6,25 | 6,25  |
| Thời gian truyền 1 khối (us) | 1032 × 10 / 115200 = 89 583 us | 89 589 us |

## 4. Lệch so với dự đoán
Mỗi mục lệch + nguyên nhân.
**Trả lời:**
- **Call stack:** dự đoán `TIM2_IRQHandler → sampler_timer_callback`, thực tế có
  thêm 2 tầng `HAL_TIM_IRQHandler` và `HAL_TIM_PeriodElapsedCallback`, vì TIM2_IRQHandler do CubeMX sinh ra và đi qua HAL.
- Khối/giây, khoảng cách mẫu 2500,0 us (±0,1 us) và `dropped` = 0 khớp dự đoán.
- **Thời gian truyền 1 khối:** đo 89 589 us so với dự đoán 89 583 us (+6 us, 0,007%);
  khoảng cách khối 160,011 ms so với 160 ms. Nguyên nhân: độ phân giải 0,5 us ở 2 MHz và sai số thạch anh của logic
  analyzer so với board.
- **Thời điểm treo:** dự đoán treo khoảng 2,89 ms sau khi start TIM2. Thực tế ngắt TIM2 đầu tiên nổ ngay trong `HAL_TIM_Base_Start_IT` (`stm32f1xx_hal_tim.c:479`, ngay sau khi bật ngắt update, trước khi bật counter), nên treo khoảng 0,39 ms sau khi start. Nguyên nhân: cờ UIF đã bật sẵn. Sửa bằng `__HAL_TIM_CLEAR_FLAG(&htim2, TIM_FLAG_UPDATE)` trong `sampler_start`; sau khi sửa mẫu đầu tiên có timestamp 2,92 ms, khớp dự đoán 2,89 ms.

## 5. AI_LOG.md
Xác nhận file tồn tại và đầy đủ: [AI_LOG.md](AI_LOG.md)
