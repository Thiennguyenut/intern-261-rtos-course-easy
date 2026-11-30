# Report — Week 4 / Ex3

`student_id`: 2413284    Commit của PREDICTION.md: fafc5b097c380025e980c5c285dbecee67aff4f6

## 1. CPU% / stack HWM từng task
| Task | CPU% | Stack HWM (bytes còn trống) |
|---|---|---|
| sampler ISR / task xử lý (proc_task) | 1,94% (in `1%`) | 816 / 1024 B |
| logger_task | 2,73% (in `2%`) | 812 / 1024 B |
| measure_task | 0,58% (in `<1%`) | 1472 / 2048 B |
| noise_task | 48,82% (in `48%`) | 316 / 512 B |
| IDLE | 45,93% (in `45%`) | 436 / 512 B |

Ảnh log UART đính kèm.
![UART stats](Capture/log_uart.png)

## 2. Cách tạo tải cao nhất
Mô tả task nhiễu / cơ chế ép worst-case đã dùng.
**Trả lời:**
- **noise_task có priority 3** (cao hơn logger_task 2, thấp hơn proc_task 5): mỗi chu kỳ
  60 ms busy-loop 30 ms bằng DWT, không dùng `vTaskDelay` bên trong, rồi `xTaskDelayUntil` tới chu kỳ kế → chiếm ≈ 49% CPU.
  Bật/tắt bằng `NOISE_ENABLE` trong `measure_task.h`.
- Chọn 30 ms vì logger bị chặn tối đa 30 ms lúc bắt đầu gửi và 30 ms lúc nhận
  `uart_done`: 2 x 30 + 89,58 = 149,58 ms < 160 ms → logger bị trễ đo được nhưng
  không rớt khối. Busy 100% thì logger không bao giờ được chạy.
- **Logger bị trễ đo được:** trên PA9 các khối cách nhau 130 / 171 / 179 ms thay vì
  đều 160 ms như ex2, trong khi timestamp trong khối vẫn đều 160,00 ms.
- Cùng lúc đó hệ thống còn: measure_task (prio 4) in stats mỗi ≈ 500 ms qua mutex
  UART dùng chung, DMA + ngắt USART1 gửi khối, TIM4 tick (NVIC 6). Đây là trạng thái
  tải nặng nhất của hệ thống: mọi task và mọi ngắt cùng hoạt động.

## 3. Latency worst-case vs deadline
| | Dự đoán | Đo được | Đạt `ISR_TO_PROC_DEADLINE_US`? |
|---|---|---|---|
| Latency ISR→xử lý (worst-case) | 156,32 us | 196,5 us | Đạt |

Ảnh logic analyzer đính kèm.
![Worst-case](Capture/latency_noise_enable_worst_case.png)

## 4. Phân tích (nếu không đạt)
Nguyên nhân cụ thể + đề xuất sửa (không bắt buộc phải sửa, chỉ cần phân
tích đúng).
**Trả lời:**
- **Hệ thống đạt deadline**: worst-case đo được 196,5 us < `ISR_TO_PROC_DEADLINE_US` = 300 us (dư 103,5 us), không xung nào
vượt 300 us ở điều kiện tải cao nhất.
- Trong worst-case: Xung có độ rộng ≈ 195 us trùng lúc measure_task gọi `vTaskGetRunTimeStats` bắt đầu gửi bảng `#STATS`. 
Hàm này gọi `uxTaskGetSystemState`, khóa scheduler (`vTaskSuspendAll`) trong lúc
quét stack của 5 task. ISR vẫn chạy và đưa mẫu vào queue, nhưng proc_task phải chờ
tới `xTaskResumeAll` nên thêm 196,5 − 35,8 ≈ 160 us.

## 5. Lệch so với dự đoán
Mỗi mục lệch + nguyên nhân.
**Trả lời:**
- **CPU% logger_task:**
  - Dự đoán 0,6%: mỗi khối tốn ≈ 1 ms (chủ yếu tính CRC)
  - Đo được: 2,73%
  - Nguyên nhân: CRC tính từng bit (8192 vòng lặp mỗi khối). Firmware build ở
    chế độ Debug (-O0, không tối ưu) nên mỗi vòng chậm hơn ước lượng ≈ 4 lần,
    cộng thêm thời gian gọi HAL DMA và lấy/trả mutex.

- **Stack HWM:**

    | Task (stack cấp) | HWM dự đoán | HWM đo được |
    |---|---|---|
    | proc_task (1024 B) | 770 B | 816 B |
    | logger_task (1024 B) | 720 B | 812 B |
    | measure_task (2048 B) | 1200 B | 1472 B |
    | noise_task (512 B) | 390 B | 316 B |
    | IDLE (512 B) | 436 B | 436 B |

    - Đúng dự đoán: task có margin thấp nhất là noise_task.
    - proc, logger, measure còn trống nhiều hơn dự đoán. Riêng measure dùng 2048 − 1472
    = 576 B, ít hơn nhiều so với dự đoán 850 B, vì bộ đệm chữ `stats_buf`, `line_buf`
    là biến static, không nằm trên stack.
    - noise còn trống ít hơn dự đoán: dùng 512 − 316 = 196 B so với dự đoán 120 B. noise
    luôn ở trạng thái chạy nên hầu như mọi ngắt (TIM2, TIM4, USART1) và mọi lần
    proc_task chen vào đều xảy ra khi noise đang chạy. Mỗi lần như vậy phần cứng đẩy
    32 B và PendSV đẩy thêm 32 B lên stack của noise.

- **Latency t0 → t2:**
  - Dự đoán 156,32 us là ngân sách worst-case ở ex1: 16,32 (latency đo ở week3) + 20
    (queue) + 45 (xử lý) + 55 (ngắt khác chen vào) + 20 (kernel khóa ngắt), tức cộng
    mọi trường hợp xấu cùng lúc.
  - Đo được: worst-case 196,5 us.
  - Worst-case cao hơn dự đoán vì ngân sách ex1 chưa có trường hợp scheduler bị khóa:
    xung dài nhất trùng lúc measure_task gọi `vTaskGetRunTimeStats` (khóa scheduler
    để quét stack), proc_task phải chờ thêm ≈ 160 us. Vẫn < 300 us nên đạt.
