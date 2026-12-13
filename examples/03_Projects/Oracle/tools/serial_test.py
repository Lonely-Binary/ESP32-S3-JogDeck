#!/usr/bin/env python3
"""Talk to the Oracle sketch over serial.
   jd.py PORT script...   each arg: a command to send, 'w<sec>' to wait, 'shot:NAME' to save a PNG,
                          'log<sec>' to print serial for that long."""
import sys, time, serial
from PIL import Image

OUT = 'shots/'

def read_shot(s, name):
    s.reset_input_buffer()
    s.write(b'shot\n')
    buf = b''
    t0 = time.time()
    while b'SHOT 284 76\n' not in buf and time.time() - t0 < 5:
        buf += s.read(s.in_waiting or 1)
    i = buf.index(b'SHOT 284 76\n') + 12
    data = buf[i:]
    need = 284 * 76 * 2
    while len(data) < need and time.time() - t0 < 15:
        data += s.read(need - len(data))
    data = data[:need]
    im = Image.new('RGB', (284, 76))
    px = []
    for k in range(0, need, 2):
        v = data[k] | data[k + 1] << 8
        r, g, b = (v >> 11) << 3, ((v >> 5) & 63) << 2, (v & 31) << 3
        px.append((r | r >> 5, g | g >> 6, b | b >> 5))
    im.putdata(px)
    im.save(OUT + name + '.png')
    print('saved', name)

def main():
    import os
    os.makedirs(OUT, exist_ok=True)
    s = serial.Serial()
    s.port = sys.argv[1]; s.baudrate = 115200; s.timeout = 0.2
    s.dtr = False; s.rts = False
    s.open()
    for a in sys.argv[2:]:
        if a.startswith('shot:'): read_shot(s, a[5:])
        elif a.startswith('w') and a[1:].replace('.', '').isdigit(): time.sleep(float(a[1:]))
        elif a.startswith('log'):
            t0 = time.time()
            while time.time() - t0 < float(a[3:]):
                l = s.readline()
                if l: print(l.decode(errors='replace').rstrip())
        else:
            s.write((a + '\n').encode()); time.sleep(0.05)
    t0 = time.time()
    while time.time() - t0 < 0.3:
        l = s.readline()
        if l: print(l.decode(errors='replace').rstrip())
    s.close()

main()
