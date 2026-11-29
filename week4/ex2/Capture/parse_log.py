import struct, sys

data = open(sys.argv[1], "rb").read()
BLOCK = 1032


def crc16(d):
    crc = 0xFFFF
    for b in d:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


print("bytes:", len(data))
pos = [i for i in range(len(data) - 1) if data[i] == 0x5A and data[i + 1] == 0xA5]
print("magic count:", len(pos), "first:", pos[:10])
print("diffs:", [b - a for a, b in zip(pos, pos[1:])][:20])

good = []
i = 0
while True:
    j = data.find(b"\x5A\xA5", i)
    if j < 0 or j + BLOCK > len(data):
        break
    blk = data[j:j + BLOCK]
    magic, seq, dropped, crc = struct.unpack_from("<4H", blk)
    if crc16(blk[8:]) == crc:
        good.append((j, seq, dropped, blk))
        i = j + BLOCK
    else:
        i = j + 2
print("valid blocks:", len(good))
for j, seq, dropped, blk in good[:8]:
    ts = [struct.unpack_from("<I", blk, 8 + k * 16)[0] for k in range(64)]
    d = [((b - a) & 0xFFFFFFFF) / 72 for a, b in zip(ts, ts[1:])]
    s0 = struct.unpack_from("<I6h", blk, 8)
    print(f"off={j} seq={seq} dropped={dropped} dt_avg={sum(d)/len(d):.1f}us "
          f"dt_min={min(d):.1f} dt_max={max(d):.1f} s0={s0}")
seqs = [g[1] for g in good]
print("seq list:", seqs[:40])
gaps = [(a, b) for a, b in zip(seqs, seqs[1:]) if b != (a + 1) & 0xFFFF]
print("seq gaps:", gaps[:20])
print("dropped values:", sorted(set(g[2] for g in good)))
# between-block time
if len(good) > 1:
    t = [struct.unpack_from("<I", g[3], 8)[0] for g in good]
    bd = [((b - a) & 0xFFFFFFFF) / 72000 for a, b in zip(t, t[1:])]
    print("block spacing ms:", [round(x, 2) for x in bd[:15]])
print("tail hex:", data[-64:].hex(" "))
print("head 64 hex:", data[:64].hex(" "))
