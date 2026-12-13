#!/usr/bin/env python3
"""Talk to FlipClock over the serial debug interface (needs pyserial and Pillow).

    python3 deck.py /dev/cu.wchusbserial10 "flip" "fz 150" "shot mid.png" "fz" "s"

Each argument is one step:
  any FlipClock command (u d c h U D C s fz time flip ...)  sent as a line
  wait <seconds>                                                   pause
  shot <file.png>                                                  save the screen
Everything FlipClock prints is shown. The port is opened without resetting the board.
"""
import sys
import time

import serial
from PIL import Image

W, H = 284, 76


def drain(port, secs=0.15):
    end = time.time() + secs
    out = b''
    while time.time() < end:
        n = port.in_waiting
        if n:
            out += port.read(n)
            end = time.time() + 0.05
        else:
            time.sleep(0.01)
    if out:
        sys.stdout.write(out.decode('utf-8', 'replace'))
        sys.stdout.flush()


def shot(port, path):
    port.write(b'shot\n')
    head = b''
    t0 = time.time()
    while not head.startswith(b'SHOT '):
        head = port.readline()
        if time.time() - t0 > 5:
            raise SystemExit('no SHOT header')
    _, w, h, n = head.split()
    data = port.read(int(n))
    px = []
    for i in range(0, len(data), 3):
        px += [data[i + 1] | (data[i + 2] << 8)] * data[i]
    assert len(px) == W * H, len(px)
    im = Image.new('RGB', (W, H))
    im.putdata([(((c >> 11) << 3) | (c >> 13), (((c >> 5) & 63) << 2) | ((c >> 9) & 3),
                 ((c & 31) << 3) | ((c >> 2) & 7)) for c in px])
    im.save(path)
    port.readline()
    port.readline()
    print('saved', path)


def main():
    port = serial.Serial()
    port.port = sys.argv[1]
    port.baudrate = 115200
    port.timeout = 3
    port.dtr = False            # do not reset the board
    port.rts = False
    port.open()
    drain(port, 0.3)
    for step in sys.argv[2:]:
        if step.startswith('wait '):
            time.sleep(float(step.split()[1]))
            drain(port, 0.05)
        elif step.startswith('shot '):
            shot(port, step.split(None, 1)[1])
        else:
            port.write((step + '\n').encode())
            drain(port)
    drain(port, 0.3)


if __name__ == '__main__':
    main()
