# AI_LOG.md — Week 4 / Ex2

> Bắt buộc: ghi lại MỌI prompt đã dùng với AI khi làm bài này. Thiếu file
> này hoặc không tự giải thích được code mình nộp khi vấn đáp = phần vấn
> đáp của bài = 0 (xem SYLLABUS.md "Điểm liệt").

| # | Prompt (tóm tắt) | AI dùng | Mình giữ lại gì / sửa gì |
|---|---|---|---|
| 1 | PSP mà MSP trong freeRTOS là gì, giảng kiến thức liên quan | Gemini |  |
| 2 | Giảng lại lý thuyết câu 1: vì sao gọi API non-FromISR trong ISR là lỗi | Claude | Dùng để hiểu task/ISR, `taskENTER_CRITICAL`, assert `port.c:438` |
| 3 | "Giải thích rõ hơn đi": ví dụ dòng thời gian, `portYIELD_FROM_ISR` | Claude | Hiểu vì sao thiếu yield thì proc_task phải chờ tới tick kế tiếp (1 ms) |
| 4 | Đề yêu cầu giải thích theo ngăn xếp ISR và `vTaskSuspendAll`/scheduler | Claude | Giữ ý MSP/không có TCB, `pxCurrentTCB` là task bị ngắt, PendSV/SysTick không chạy được |
| 5 | Thêm nhánh CMake `week4/ex2`, tạo `FreeRTOSConfig.h` | Claude | Giữ; thêm `INCLUDE_uxTaskPriorityGet` |
| 6 | Sửa lỗi CMake cache sai đường dẫn | Claude | Build vào thư mục mới `template/build/w4-ex2` |
| 7 | Sơ đồ nối dây, lệnh nạp `STM32_Programmer_CLI`, cấu hình debug attach | Claude | Nối dây và nạp theo hướng dẫn; thêm cấu hình `W4-EX2 - Attach` |
| 8 | Phân tích ảnh lúc treo (call stack, VECTACTIVE = 44) | Claude | thêm xóa cờ UIF trong `sampler_start` sau khi thấy ngắt nổ sớm |
| 9 | Xem UART bằng Hercules (HEX), phân tích file log | Claude | Biết phần đầu log là rác do Hercules; dữ liệu thật bắt đầu từ byte 124552 |
| 10 | Giải thích script `parse_log.py` và output; vì sao gửi nhị phân thay vì chữ | Claude | Lưu script vào `Capture/`, hiểu cách đọc theo layout struct C |
| 11 | Cách setup đo UART thời gian truyền 1 khối bằng logic analyzer | Claude | Tự đo bằng PulseView; số đo 89 589 us và 160,011 ms đưa vào REPORT |
| 12 | So sánh gửi UART bằng Queue + polling và block A/B + DMA | Claude | Dùng bảng so sánh để giải thích lựa chọn DMA |