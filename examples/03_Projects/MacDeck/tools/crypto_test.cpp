// Check Crypto.cpp on a computer against known answers (FIPS 180, RFC 4231,
// RFC 7748), and print the pairing code for the RFC's two keys (the Helper's
// tests use the same pair, so both sides must show the same code).
//
//   c++ -std=c++17 -O2 -I.. tools/crypto_test.cpp Crypto.cpp -o /tmp/md_crypto && /tmp/md_crypto
#include <stdio.h>
#include <string.h>

#include "../Crypto.h"

static int bad = 0;
static void expect(const char *what, const uint8_t *got, size_t n, const char *hex) {
  char h[129];
  toHex(got, n, h);
  bool ok = !strcmp(h, hex);
  printf("%-28s %s\n", what, ok ? "ok" : "WRONG");
  if (!ok) { printf("  got  %s\n  want %s\n", h, hex); bad++; }
}

int main() {
  uint8_t out[32];
  sha256((const uint8_t *)"abc", 3, out);
  expect("sha256 abc", out, 32, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  // RFC 4231 test 2
  hmacSha256((const uint8_t *)"Jefe", 4, "what do ya want for nothing?", out);
  expect("hmac rfc4231 #2", out, 32, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
  // RFC 7748 section 6.1
  uint8_t a[32], b[32], pa[32], pb[32], s1[32], s2[32];
  fromHex("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a", a, 32);
  fromHex("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb", b, 32);
  x25519Public(pa, a);
  x25519Public(pb, b);
  expect("x25519 alice public", pa, 32, "8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a");
  expect("x25519 bob public", pb, 32, "de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f");
  x25519(s1, a, pb);
  x25519(s2, b, pa);
  expect("x25519 shared (a)", s1, 32, "4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742");
  expect("x25519 shared (b)", s2, 32, "4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742");
  // the pairing code as in PROTOCOL.md, for these two keys
  char ha[65], hb[65], msg[200];
  toHex(pa, 32, ha); toHex(pb, 32, hb);
  snprintf(msg, sizeof msg, "macdeck-code|%s|%s", ha, hb);
  hmacSha256(s1, 32, msg, out);
  uint32_t code = ((uint32_t)out[0] << 24 | out[1] << 16 | out[2] << 8 | out[3]) % 10000;
  printf("pairing code for the RFC keys: %04u\n", (unsigned)code);
  printf(bad ? "%d WRONG\n" : "all ok\n", bad);
  return bad != 0;
}
