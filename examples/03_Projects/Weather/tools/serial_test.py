# Drive Weather over USB serial and save screenshots, without touching the board.
#
#   python3 tools/serial_test.py /dev/cu.usbmodem101 out/ "wait 8" "shot now" d "shot hourly" ...
#
# Steps:  u d c h U D i r      sent as they are (the wheel, info, update)
#         shot NAME            save the framebuffer as out/NAME.png
#         wait S               read the log for S seconds
#         say TEXT             send a line, e.g. say "cond 6" or say fail
# Everything the board prints is shown.
import sys, time
import serial
from PIL import Image

port, out, steps = sys.argv[1], sys.argv[2].rstrip("/") + "/", sys.argv[3:]
s = serial.Serial(port, 115200, timeout=0.1)
s.dtr = False; s.rts = False          # don't reset the board


def pump(seconds):
    end = time.time() + seconds
    while time.time() < end:
        line = s.readline()
        if line:
            print(line.decode(errors="replace").rstrip())


def shot(name):
    s.reset_input_buffer()
    s.write(b"shot\n")
    end = time.time() + 5
    while time.time() < end:
        line = s.readline()
        if line.startswith(b"SHOT"):
            w, h = map(int, line.split()[1:3])
            data = b""
            while len(data) < w * h * 2 and time.time() < end + 5:
                data += s.read(w * h * 2 - len(data))
            im = Image.new("RGB", (w, h))
            px = []
            for i in range(0, w * h * 2, 2):
                c = data[i] | data[i + 1] << 8
                r, g, b = (c >> 11) & 31, (c >> 5) & 63, c & 31
                px.append((r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2))
            im.putdata(px)
            im.save(out + name + ".png")
            print("saved", out + name + ".png")
            return
        elif line:
            print(line.decode(errors="replace").rstrip())
    print("no shot")


i = 0
while i < len(steps):
    st = steps[i]
    if st.startswith("shot "):
        shot(st[5:])
    elif st.startswith("wait "):
        pump(float(st[5:]))
    elif st.startswith("say "):
        s.write((st[4:] + "\n").encode()); pump(0.3)
    else:
        s.write(st.encode()); pump(0.4)
    i += 1
s.close()
