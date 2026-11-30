"""Đọc log UART của data logger week4 (ex2 + ex3).

Log có thể chứa:
  - khối nhị phân 1032 B (magic 5A A5, seq, dropped, CRC + 64 mẫu)   -> ex2
  - dòng chữ #STATS / #HWM / #CNT do measure_task in ra              -> ex3
Có phần nào thì tách và in phần đó.

Cách chạy:  python parse_log.py <file.log>
"""
import re
import struct
import sys

sys.stdout.reconfigure(encoding="utf-8")   # in được tiếng Việt trên PowerShell

BLOCK = 8 + 64 * 16          # header 8 B + 64 mẫu x 16 B = 1032 B
SAMPLE = 16                  # sensor_sample_t: uint32 timestamp + 6 x int16
CPU_HZ = 72_000_000          # DWT CYCCNT đếm theo xung CPU 72 MHz


def crc16(data):
    """CRC-16/CCITT-FALSE, giống crc16_ccitt() trong logger_task.c."""
    crc = 0xFFFF
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def find_blocks(data):
    """Tìm khối thật: có 5A A5 và CRC khớp. Trả về danh sách (vị trí, seq, dropped, khối)."""
    found = []
    i = 0
    while True:
        j = data.find(b"\x5A\xA5", i)
        if j < 0 or j + BLOCK > len(data):
            break
        blk = data[j:j + BLOCK]
        _magic, seq, dropped, crc = struct.unpack_from("<4H", blk)
        if crc16(blk[8:]) == crc:
            found.append((j, seq, dropped, blk))
            i = j + BLOCK                 # nhảy qua cả khối
        else:
            i = j + 2                     # 5A A5 nằm trong dữ liệu, tìm tiếp
    return found


def report_blocks(blocks):
    print(f"== Khối nhị phân: {len(blocks)} khối hợp lệ (CRC đúng)")
    seqs = [b[1] for b in blocks]
    gaps = [(a, b) for a, b in zip(seqs, seqs[1:]) if b != (a + 1) & 0xFFFF]
    print(f"   seq {seqs[0]} -> {seqs[-1]}, mất khối: {gaps if gaps else 'không'}")
    print(f"   dropped: {sorted(set(b[2] for b in blocks))}")

    # khoảng cách 2 mẫu liên tiếp trong khối (từ timestamp DWT)
    dts = []
    for _, _, _, blk in blocks:
        ts = [struct.unpack_from("<I", blk, 8 + k * SAMPLE)[0] for k in range(64)]
        dts += [((b - a) & 0xFFFFFFFF) / CPU_HZ * 1e6 for a, b in zip(ts, ts[1:])]
    print(f"   khoảng cách mẫu: tb {sum(dts) / len(dts):.1f} us, "
          f"min {min(dts):.1f}, max {max(dts):.1f}")

    # khoảng cách 2 khối (timestamp mẫu đầu của mỗi khối)
    t0 = [struct.unpack_from("<I", blk, 8)[0] for _, _, _, blk in blocks]
    sp = [((b - a) & 0xFFFFFFFF) / CPU_HZ * 1e3 for a, b in zip(t0, t0[1:])]
    if sp:
        print(f"   khoảng cách khối: tb {sum(sp) / len(sp):.2f} ms, "
              f"min {min(sp):.2f}, max {max(sp):.2f} -> {1000 / (sum(sp) / len(sp)):.2f} khối/s")

    s0 = struct.unpack_from("<I6h", blocks[0][3], 8)
    print(f"   mẫu đầu khối đầu: t={s0[0] / CPU_HZ * 1e3:.2f} ms  "
          f"ax={s0[1]} ay={s0[2]} az={s0[3]} gx={s0[4]} gy={s0[5]} gz={s0[6]}")


def report_stats(text):
    tables = re.findall(r"#STATS t=(\d+) ms\s*\r?\n(.*?)(?=#HWM)", text, flags=re.S)
    hwm = re.findall(r"#HWM proc=(\d+) logger=(\d+) measure=(\d+) noise=(\d+) idle=(\d+) B", text)
    cnt = re.findall(r"#CNT drop_sample=(\d+) drop_block=(\d+) queue_peak=(\d+)", text)
    if not tables:
        return
    print(f"\n== Bảng stats: {len(tables)} bảng (t = {tables[0][0]} -> {tables[-1][0]} ms)")

    t_ms, body = tables[-1]
    rows = re.findall(r"(\S+)\s*\t(\d+)\t\t(\S+)", body)
    total = sum(int(c) for _, c, _ in rows)
    print(f"   Bảng cuối t = {t_ms} ms (tổng bộ đếm = {total / CPU_HZ:.3f} s)")
    print(f"   {'Task':10s} {'Bộ đếm':>12s} {'In ra':>6s} {'CPU% chính xác':>15s}")
    for name, c, shown in rows:
        print(f"   {name:10s} {int(c):12d} {shown:>6s} {int(c) / total * 100:14.2f}%")

    if hwm:
        print("   Stack HWM (byte còn trống), nhỏ nhất trong cả lần chạy:")
        for name, col in zip(["proc", "logger", "measure", "noise", "idle"], zip(*hwm)):
            print(f"     {name:8s} {min(int(x) for x in col):5d} B")
    if cnt:
        print(f"   Bộ đếm cuối: drop_sample={cnt[-1][0]} drop_block={cnt[-1][1]} "
              f"queue_peak={cnt[-1][2]} (queue_peak lớn nhất: {max(int(c[2]) for c in cnt)})")


data = open(sys.argv[1], "rb").read()
print(f"File: {sys.argv[1]} ({len(data)} byte)\n")

blocks = find_blocks(data)
if blocks:
    report_blocks(blocks)
else:
    print("== Không có khối nhị phân")

# Che vùng byte của khối, phần còn lại là chữ
is_block = bytearray(len(data))
for j, _, _, _ in blocks:
    is_block[j:j + BLOCK] = b"\x01" * BLOCK
text = bytes(32 if is_block[k] else c for k, c in enumerate(data)).decode("ascii", "replace")
if "#STATS" in text:
    report_stats(text)
else:
    print("\n== Không có bảng stats")