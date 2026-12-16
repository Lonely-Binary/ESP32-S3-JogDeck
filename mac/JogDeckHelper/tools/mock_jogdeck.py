#!/usr/bin/env python3
"""A pretend JogDeck for testing JogDeck Helper without the board.

It plays JogDeck's side of examples/03_Projects/MacDeck/PROTOCOL.md on this Mac:
advertises _macdeck._tcp (with dns-sd), listens on port 8091, pairs (prints
the code and confirms by itself, or waits for `ok` with --ask), checks every
signed line, prints the stats and alerts it gets, and sends actions typed on
stdin:

    do mic 1      do awake 0      do theme 1      (any action from PROTOCOL.md)
    pair          accept a new Mac (like PAIR WITH MAC in the menu)
    ok / no       confirm or cancel a pairing (with --ask)
    stats         print the next stats line in full
    quit

Needs Python 3 and the `cryptography` package (pip install cryptography).
The pairing key is kept in --state (default: mock_jogdeck_state.json next to
this script's working folder) so a restarted mock stays paired.
"""
import argparse, hashlib, hmac, json, os, secrets, select, signal, socket, subprocess, sys, time
from cryptography.hazmat.primitives.asymmetric.x25519 import X25519PrivateKey, X25519PublicKey
from cryptography.hazmat.primitives import serialization

ap = argparse.ArgumentParser()
ap.add_argument("--port", type=int, default=8091)
ap.add_argument("--id", default="0badc0ffee01")
ap.add_argument("--name", default="MOCK JOGDECK")
ap.add_argument("--state", default="mock_jogdeck_state.json")
ap.add_argument("--ask", action="store_true", help="wait for `ok` before confirming a pairing")
args = ap.parse_args()

def H(key, msg): return hmac.new(key, msg.encode(), hashlib.sha256).digest()
def log(*a): print(time.strftime("%H:%M:%S"), *a, flush=True)

state = {"key": None, "hid": None, "hname": None}
if os.path.exists(args.state):
    state.update(json.load(open(args.state)))
accepting = state["key"] is None

def save():
    json.dump(state, open(args.state, "w"))
    os.chmod(args.state, 0o600)

dnssd = None
def advertise():
    global dnssd
    if dnssd: dnssd.terminate(); dnssd.wait()
    txt = [f"id={args.id}", f"name={args.name}", "ver=1.0.0",
           f"paired={1 if state['key'] else 0}", f"pairing={1 if accepting else 0}"]
    dnssd = subprocess.Popen(["dns-sd", "-R", "JogDeck-MOCK", "_macdeck._tcp", "local", str(args.port)] + txt,
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    log("advertising", " ".join(txt))

class Conn:
    def __init__(self, sock):
        self.s, self.buf = sock, b""
        self.dnonce = secrets.token_hex(16)
        self.sk = None; self.tx = 0; self.rx = 0
        self.priv = None; self.pk = None; self.code = None
        self.mine = False; self.theirs = False
        self.n = 0; self.full_stats = False; self.stats_count = 0
        self.opened = time.time()
        self.plain({"t": "hello", "v": 1, "id": args.id, "name": args.name, "nonce": self.dnonce,
                    "paired": 1 if state["key"] else 0, "pairing": 1 if accepting else 0})

    def plain(self, obj):
        self.s.sendall((json.dumps(obj, separators=(",", ":")) + "\n").encode())

    def signed(self, obj):
        self.tx += 1
        j = json.dumps(obj, separators=(",", ":"))
        tag = H(self.sk, f"D|{self.tx}|{j}")[:16].hex()
        self.s.sendall(f"{self.tx} {tag} {j}\n".encode())

    def line(self, text):
        global accepting
        if text.startswith("{"):
            m = json.loads(text)
            t = m.get("t")
            if t == "auth":
                key = bytes.fromhex(state["key"]) if state["key"] else None
                if not key: self.plain({"t": "error", "e": "unpaired"}); return False
                want = H(key, f"auth|{self.dnonce}|{m['nonce']}|{m['hid']}").hex()
                if m["hid"] != state["hid"] or not hmac.compare_digest(want, m["mac"]):
                    log("auth REFUSED"); self.plain({"t": "error", "e": "auth"}); return False
                self.sk = H(key, f"session|{self.dnonce}|{m['nonce']}")
                log("auth OK from", state["hname"])
                self.signed({"t": "welcome", "name": args.name, "ver": "1.0.0"})
            elif t == "pair":
                if not accepting: self.plain({"t": "error", "e": "locked"}); return False
                self.priv = X25519PrivateKey.generate()
                dpub = self.priv.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw).hex()
                z = self.priv.exchange(X25519PublicKey.from_public_bytes(bytes.fromhex(m["pub"])))
                self.pk = H(z, f"macdeck-key|{dpub}|{m['pub']}")
                c = H(z, f"macdeck-code|{dpub}|{m['pub']}")
                self.code = "%04d" % (int.from_bytes(c[:4], "big") % 10000)
                self.hid, self.hname = m["hid"], m.get("hname", "")
                self.plain({"t": "pairkey", "pub": dpub})
                log(f"PAIR request from {self.hname}: code {self.code}", "(type ok / no)" if args.ask else "(confirming in 2 s)")
                if not args.ask: self.confirm_at = time.time() + 2
            elif t == "pairok":
                want = H(self.pk, f"confirm-H|{self.dnonce}").hex()
                if not hmac.compare_digest(want, m["mac"]): log("pairok from Mac: BAD"); return False
                log("Mac confirmed the code"); self.theirs = True
                return self.finish()
            elif t == "paircancel":
                log("pairing cancelled on the Mac"); return False
            else:
                log("plain line?", text[:200])
            return True
        parts = text.split(" ", 2)
        if self.sk is None or len(parts) != 3: log("unexpected line"); return False
        seq, tag, j = int(parts[0]), parts[1], parts[2]
        if seq != self.rx + 1 or not hmac.compare_digest(H(self.sk, f"H|{seq}|{j}")[:16].hex(), tag):
            log("BAD signed line, closing"); return False
        self.rx = seq
        m = json.loads(j)
        if m["t"] == "stats":
            self.stats_count += 1
            if self.full_stats: log("stats", j); self.full_stats = False
            elif self.stats_count % 5 == 1:
                b = m.get("b") or {}
                log(f"stats #{self.stats_count} {len(j)}B cpu {m['cpu']}% p{m['p']} e{m['e']} mem {m['mu']}/{m['mt']}G p{m['mp']} mpp {m['mpp']} "
                    f"disk {m['df']}G r{m['dr']} w{m['dw']} net {m['nd']}/{m['nu']} rssi {m['rssi']} bat {b.get('p')}% "
                    f"aw {m['aw']} mic {m['mic']} foc {m['foc']} dark {m['dark']} al {m['al']} top {m['tc'][:1]}")
        elif m["t"] == "alert": log("ALERT", j)
        elif m["t"] == "done": log("DONE", j)
        else: log("got", j)
        return True

    def confirm(self):
        self.confirm_at = None
        self.plain({"t": "pairok", "mac": H(self.pk, f"confirm-D|{self.dnonce}").hex()})
        self.mine = True; log("confirmed on the mock")
        return self.finish()

    def finish(self):
        global accepting
        if self.mine and self.theirs:
            state.update(key=self.pk.hex(), hid=self.hid, hname=self.hname); save()
            accepting = False
            self.plain({"t": "paired"}); log("PAIRED with", self.hname)
            advertise()
            return False
        return True

srv = socket.socket(); srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind(("0.0.0.0", args.port)); srv.listen(4)
advertise()
signal.signal(signal.SIGTERM, lambda *_: sys.exit(0))
conns = {}
try:
    while True:
        rl = [srv, sys.stdin] + list(conns)
        r, _, _ = select.select(rl, [], [], 0.5)
        now = time.time()
        for c in list(conns.values()):
            if getattr(c, "confirm_at", None) and now >= c.confirm_at and not c.confirm():
                c.s.close(); conns.pop(c.s, None)
            elif c.sk is None and c.pk is None and now - c.opened > 10:
                log("closing unauthenticated connection"); c.s.close(); conns.pop(c.s, None)
        for s in r:
            if s is srv:
                sock, addr = srv.accept(); log("connection from", addr[0]); conns[sock] = Conn(sock)
            elif s is sys.stdin:
                cmd = sys.stdin.readline().split()
                if not cmd: continue
                live = [c for c in conns.values() if c.sk]
                if cmd[0] == "quit": raise SystemExit
                elif cmd[0] == "pair": accepting = True; advertise()
                elif cmd[0] == "stats":
                    for c in live: c.full_stats = True
                elif cmd[0] in ("ok", "no"):
                    for c in list(conns.values()):
                        if c.pk is not None and not c.mine:
                            if cmd[0] == "ok":
                                if not c.confirm(): c.s.close(); conns.pop(c.s, None)
                            else: c.plain({"t": "paircancel"}); c.s.close(); conns.pop(c.s, None)
                elif cmd[0] == "do" and len(cmd) >= 2:
                    for c in live:
                        c.n += 1
                        msg = {"t": "do", "n": c.n, "a": cmd[1]}
                        if len(cmd) > 2: msg["on"] = int(cmd[2])
                        c.signed(msg); log("sent", msg)
            else:
                c = conns[s]
                data = s.recv(4096)
                if not data: log("connection closed"); s.close(); conns.pop(s, None); continue
                c.buf += data
                while b"\n" in c.buf:
                    ln, c.buf = c.buf.split(b"\n", 1)
                    if not c.line(ln.decode().strip()):
                        s.close(); conns.pop(s, None); break
finally:
    if dnssd: dnssd.terminate()
