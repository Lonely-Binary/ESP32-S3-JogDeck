// The small amount of cryptography MacDeck needs, in plain C++ so it can be
// checked on a computer (tools/crypto_test.cpp):
//   SHA-256 and HMAC-SHA256 (FIPS 180-4, RFC 2104)
//   X25519 key agreement (RFC 7748), after TweetNaCl (public domain)
#pragma once
#include <stddef.h>
#include <stdint.h>

void sha256(const uint8_t *data, size_t len, uint8_t out[32]);

struct HmacSha256 {
  uint8_t okey[64];
  uint32_t h[8];
  uint8_t buf[64];
  uint64_t total;
  size_t used;
  void begin(const uint8_t *key, size_t keyLen);
  void add(const void *data, size_t len);
  void add(const char *s);
  void end(uint8_t out[32]);
};
void hmacSha256(const uint8_t *key, size_t keyLen, const char *msg, uint8_t out[32]);

void x25519(uint8_t out[32], const uint8_t scalar[32], const uint8_t point[32]);
void x25519Public(uint8_t pub[32], const uint8_t secret[32]);

void toHex(const uint8_t *b, size_t n, char *out);            // out: 2n + 1 chars
bool fromHex(const char *s, uint8_t *b, size_t n);             // exactly 2n hex digits
bool sameBytes(const uint8_t *a, const uint8_t *b, size_t n);  // in constant time
