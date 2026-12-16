# A stand-in for JogDeck Helper, to test MacDeck without the Mac app.
# It pairs (you press the wheel when the codes match), then sends made-up stats
# every second and prints what JogDeck asks for.
#
#   pip install cryptography
#   python3 tools/fake_mac.py <jogdeck ip> [--alert disk]
#
# The key is kept in ~/.macdeck-fake-mac.json (delete it to pair again).
import hashlib, hmac, json, os, random, socket, sys, time

from cryptography.hazmat.primitives.asymmetric.x25519 import X25519PrivateKey
from cryptography.hazmat.primitives import serialization

HOST = sys.argv[1]
ALERT = sys.argv[sys.argv.index("--alert") + 1] if "--alert" in sys.argv else None
STORE = os.path.expanduser("~/.macdeck-fake-mac.json")
H = lambda k, m: hmac.new(k, m.encode(), hashlib.sha256).digest()

store = json.load(open(STORE)) if os.path.exists(STORE) else {}
hid = store.get("hid") or os.urandom(8).hex()


def lines(sock):
    buf = b""
    while True:
        while b"\n" not in buf:
            d = sock.recv(4096)
            if not d:
                return
            buf += d
        line, buf = buf.split(b"\n", 1)
        yield line.decode()


def send(sock, obj):
    sock.sendall((json.dumps(obj, separators=(",", ":")) + "\n").encode())


def pair():
    s = socket.create_connection((HOST, 8091), timeout=130)
    rd = lines(s)
    hello = json.loads(next(rd))
    print("hello", hello)
    priv = X25519PrivateKey.generate()
    pub = priv.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw).hex()
    send(s, {"t": "pair", "hid": hid, "hname": "TEST MAC", "pub": pub})
    r = json.loads(next(rd))
    if r.get("t") != "pairkey":
        sys.exit(f"refused: {r}")
    z = priv.exchange(__import__("cryptography.hazmat.primitives.asymmetric.x25519", fromlist=["X"]).X25519PublicKey.from_public_bytes(bytes.fromhex(r["pub"])))
    k = H(z, f"macdeck-key|{r['pub']}|{pub}")
    code = int.from_bytes(H(z, f"macdeck-code|{r['pub']}|{pub}")[:4], "big") % 10000
    print(f"CODE {code:04d}: press the wheel on JogDeck if it shows the same")
    send(s, {"t": "pairok", "mac": H(k, "confirm-H|" + hello["nonce"]).hex()})
    for line in rd:
        m = json.loads(line)
        print("<", m)
        if m.get("t") == "pairok":
            if not hmac.compare_digest(bytes.fromhex(m["mac"]), H(k, "confirm-D|" + hello["nonce"])):
                sys.exit("JogDeck's confirmation is wrong")
        if m.get("t") == "paired":
            json.dump({"hid": hid, "k": k.hex(), "id": hello["id"]}, open(STORE, "w"))
            print("paired")
            return
    sys.exit("closed")


def session():
    k = bytes.fromhex(store["k"])
    s = socket.create_connection((HOST, 8091), timeout=20)
    rd = lines(s)
    hello = json.loads(next(rd))
    hn = os.urandom(16).hex()
    send(s, {"t": "auth", "hid": hid, "nonce": hn, "mac": H(k, f"auth|{hello['nonce']}|{hn}|{hid}").hex()})
    sk = H(k, f"session|{hello['nonce']}|{hn}")
    seq = {"in": 0, "out": 0}

    def ssend(obj):
        j = json.dumps(obj, separators=(",", ":"))
        seq["out"] += 1
        tag = H(sk, f"H|{seq['out']}|{j}")[:16].hex()
        s.sendall(f"{seq['out']} {tag} {j}\n".encode())

    def srecv(line):
        n, tag, j = line.split(" ", 2)
        if int(n) != seq["in"] + 1 or not hmac.compare_digest(H(sk, f"D|{n}|{j}")[:16].hex(), tag):
            sys.exit("bad signature from JogDeck: " + line)
        seq["in"] = int(n)
        return json.loads(j)

    s.settimeout(0.05)
    buf = b""
    state = {"aw": 0, "mic": 0, "foc": 0, "dark": 0}
    t0 = time.time()
    sent_alert = False
    while True:
        cpu = 30 + int(20 * random.random())
        ssend({"t": "stats", "name": "TEST MAC", "now": int(time.time()), "tz": -time.timezone,
               "cpu": cpu, "p": [random.randint(5, 95) for _ in range(10)], "e": [random.randint(0, 40) for _ in range(4)],
               "mp": 0, "mpct": 68, "mpp": 34, "mu": 21.4, "mt": 32, "sw": 0.8, "df": 312.4, "dt": 994.7, "dn": "MACINTOSH HD",
               "dr": 420 * random.random(), "dw": 86 * random.random(), "x": [["FIELD SSD", 640.2, 1000.2]],
               "nd": 12 * random.random(), "nu": 0.8 * random.random(), "rssi": -58, "nb": 38.2,
               "b": {"p": 84, "c": 1, "ac": 1, "m": 48, "h": 92, "cy": 318, "tc": 31},
               "tc": [["RENDERKIT", 61], ["CODEBENCH", 24], ["TUNEHALL", 9]], "tm": [["RENDERKIT", 8.2], ["WEBSPHERE", 4.6], ["CODEBENCH", 2.1]],
               "bk": 2, "bkd": "14 DEC", **state, "tr": 4.2, "nx": 1, "al": 511})
        if ALERT and not sent_alert and time.time() - t0 > 3:
            sent_alert = True
            ssend({"t": "alert", "k": ALERT, "big": "DISK NEARLY FULL", "sub": "MACINTOSH HD · 23 GB LEFT (7%)"})
        end = time.time() + 1
        while time.time() < end:
            try:
                d = s.recv(4096)
                if not d:
                    sys.exit("JogDeck closed the connection")
                buf += d
            except socket.timeout:
                continue
            while b"\n" in buf:
                line, buf = buf.split(b"\n", 1)
                m = srecv(line.decode())
                print("<", m)
                if m.get("t") == "do":
                    a, on = m["a"], m.get("on")
                    key = {"awake": "aw", "mic": "mic", "focus": "foc", "theme": "dark"}.get(a)
                    if key:
                        state[key] = on
                    ssend({"t": "done", "n": m["n"], "a": a, "ok": 1, "msg": ""})


if "k" not in store:
    pair()
    store = json.load(open(STORE))
    time.sleep(1)
session()
