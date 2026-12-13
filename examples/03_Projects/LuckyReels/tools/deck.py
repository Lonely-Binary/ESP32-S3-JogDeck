#!/usr/bin/env python3
"""Drive Lucky Reels over serial (hold the board first: test/board.sh take ...).

    python3 -I tools/deck.py PORT OUTDIR cmd cmd ...

Each cmd: a serial command (u d c h U D stat force.. win N stars N free daily ...),
'w<sec>' to wait, 'shot:NAME' to save OUTDIR/NAME.png, 'log<sec>' to print serial output.
Opens the port with DTR/RTS low, so the board does not reset.
"""
import os, sys, time
import serial
from PIL import Image


def read_shot(s, path):
    s.reset_input_buffer()
    s.write(b'shot\n')
    buf, t0 = b'', time.time()
    while b'SHOT 284 76\n' not in buf and time.time() - t0 < 5:
        buf += s.read(s.in_waiting or 1)
    if b'SHOT 284 76\n' not in buf:
        print('no shot'); return
    data = buf[buf.index(b'SHOT 284 76\n') + 12:]
    need = 284 * 76 * 2
    while len(data) < need and time.time() - t0 < 15:
        data += s.read(need - len(data))
    px = []
    for k in range(0, need, 2):
        v = data[k] | data[k + 1] << 8
        r, g, b = (v >> 11) << 3, ((v >> 5) & 63) << 2, (v & 31) << 3
        px.append((r | r >> 5, g | g >> 6, b | b >> 5))
    im = Image.new('RGB', (284, 76)); im.putdata(px); im.save(path)
    print('saved', path)


def main():
    port, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    s = serial.Serial()
    s.port = port; s.baudrate = 115200; s.timeout = 0.2
    s.dtr = False; s.rts = False
    s.open()
    for a in sys.argv[3:]:
        if a.startswith('shot:'):
            read_shot(s, os.path.join(out, a[5:] + '.png'))
        elif a.startswith('w') and a[1:].replace('.', '').isdigit():
            time.sleep(float(a[1:]))
        elif a.startswith('log'):
            t0 = time.time()
            while time.time() - t0 < float(a[3:]):
                l = s.readline()
                if l: print(l.decode(errors='replace').rstrip())
        else:
            s.write((a + '\n').encode()); time.sleep(0.05)
    t0 = time.time()
    while time.time() - t0 < 0.4:
        l = s.readline()
        if l: print(l.decode(errors='replace').rstrip())
    s.close()


main()
