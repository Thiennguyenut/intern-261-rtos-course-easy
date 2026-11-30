# Dự đoán — Week 4 / Ex3

> **Commit TRƯỚC khi đo tải cao nhất.**

`student_id`: 2413284

1. Dự đoán CPU% của `logger_task` khi hệ thống ở tải cao nhất — ước lượng
   dựa trên `SAMPLE_RATE_HZ` và thời gian xử lý 1 mẫu bạn đã ước lượng ở
   `week4/ex1`.
   **Trả lời:**
   - Trong thiết kế, logger_task không xử lý từng mẫu mà xử lý từng khối:
     400 / 64 = 6,25 khối/s. Mỗi khối logger tính CRC 1024 B (khoảng 1 ms ở -O0)
     rồi gọi DMA, khi DMA gửi thì logger ngủ trên `uart_done`.
   - CPU% logger ≈ 6,25 x 1 ms = 6,25 ms/s ≈ **0,6%**, kể cả khi có nhiễu: noise_task
     chỉ làm logger chạy trễ, không làm logger tốn thêm CPU.
   - Tải cao nhất: noise_task (prio 3) busy-loop 30 ms mỗi chu kỳ 60 ms. Logger bị
     chặn tối đa 30 ms lúc bắt đầu gửi và 30 ms lúc nhận `uart_done`:
     2 x 30 + 89,58 = 149,58 ms < 160 ms nên không rớt khối (`block_drop_count` = 0).

2. Dự đoán stack HWM (bytes còn trống) của từng task — task nào bạn nghĩ
   sẽ có margin thấp nhất? Vì sao?
   **Trả lời:**
   - Số liệu gốc từ week1/ex4:
     - Task đơn giản `stat_task` (128 words): HWM 103 words, tức dùng 25 words = 100 B.
     - Task in UART bằng `snprintf` `ram_report` (256 words): HWM 86 words, tức dùng 170 words = 680 B.
     - Idle (128 words): HWM 109 words, tức dùng 19 words = 76 B.
   - Mỗi lần task bị ngắt hoặc bị đổi task, stack phải chứa thêm 64 B
     (8 thanh ghi phần cứng tự lưu + 8 thanh ghi PendSV lưu).

   | Task | Stack cấp | Dự đoán đã dùng | Căn cứ | HWM dự đoán |
   |---|---|---|---|---|
   | proc_task | 1024 B | ≈ 250 B | Giống task đơn giản (100 B), cộng `xQueueReceive`, `filter_apply` (6 biến int32), `xTaskNotify` và 64 B lưu ngữ cảnh | ≈ 770 B |
   | logger_task | 1024 B | ≈ 300 B | Chuỗi gọi HAL DMA (`HAL_UART_Transmit_DMA` → `HAL_DMA_Start_IT`), `crc16`, mutex, semaphore | ≈ 720 B |
   | measure_task | 2048 B | ≈ 850 B | Task in UART bằng `snprintf` (680 B), cộng `vTaskGetRunTimeStats` và `uxTaskGetSystemState` | ≈ 1200 B |
   | noise_task | 512 B | ≈ 120 B | Vòng lặp đọc DWT, `xTaskDelayUntil`, 64 B lưu ngữ cảnh | ≈ 390 B |
   | IDLE | 512 B | 76 B | Đo ở week1/ex4 | 436 B |

   - **Margin thấp nhất: noise_task (≈ 390 B)**, vì nó được cấp stack nhỏ nhất (128 words). Tuy vậy nó vẫn dư hơn nhiều so với mức tối thiểu 32 words (128 B) đã chọn ở week1, vì vòng lặp busy không gọi hàm sâu và không có biến lớn, nên lượng stack dùng gần như cố định.

3. Dự đoán latency ISR→xử lý ở worst-case có còn nằm trong
   `ISR_TO_PROC_DEADLINE_US` không khi có task nhiễu priority cao hơn
   chạy cùng? Nếu không đạt, bạn dự đoán lệch bao nhiêu %?
   **Trả lời:**
   - Task nhiễu (noise_task, prio 3) chỉ cao hơn logger_task (prio 2), vẫn thấp hơn proc_task (prio 5). Khi ISR đưa mẫu vào queue, `portYIELD_FROM_ISR` chuyển ngay sang proc_task, noise_task bị đẩy ra và chỉ chạy tiếp khi proc_task quay lại chờ queue. Vì vậy nhiễu không làm tăng latency ISR→xử lý.
   - Latency worst-case vẫn như ước lượng ở ex1: T_total = 16,32 + 20 + 45 + 55 + 20 = 156,32 us < 300 us.
   - Dự đoán **đạt**, dư ≈ 143,68 us, không lệch so với deadline.
   - Ngoài nhiễu, measure_task gọi `vTaskGetRunTimeStats` sẽ khóa scheduler (≈ 500 us) lúc quét stack. Nếu TIM2 nổ đúng lúc đó, proc_task phải chờ, có thể vượt deadline. Nguyên nhân lúc đó là measure_task, không phải task nhiễu.