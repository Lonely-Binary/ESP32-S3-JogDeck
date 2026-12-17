// Hls - what Radio needs for HLS stations (a .m3u8 playlist of short pieces of
// sound, the way most stations in mainland China send their programmes):
//   - HlsPlaylist reads a playlist, line by line, and keeps its newest pieces
//     ("segments"), each with its full address and its number;
//   - HlsTracker says which segment comes next: it starts 3 from the newest,
//     plays each one once, in order, and notices when the station jumped;
//   - HlsDemux takes a segment as it arrives (MPEG-TS, or plain MP3 / AAC with
//     an ID3 tag in front) and hands out the sound alone, as ADTS AAC or MP3,
//     for the decoder.
// Plain C++, no Arduino and no memory taken while it runs, so tools/hls_test.cpp
// runs the same code on a computer against the real stations.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define HLS_URL_BYTES    256    // the longest segment address
#define HLS_MAX_SEGMENTS 24     // the newest ones of a playlist are kept
#define HLS_START_BACK   3      // start this many segments before the newest

// A link in a playlist, made whole against the playlist's own address (which
// is where any redirect ended). Keeps the link's ?query. False if too long.
bool hlsResolve(const char *base, const char *ref, char *out, size_t size);

// An address or a content type that says "HLS playlist"
bool hlsIsPlaylist(const char *url, const char *contentType);

struct HlsSegment {
    uint64_t seq;              // its number (EXT-X-MEDIA-SEQUENCE counts them)
    float    duration;         // seconds
    bool     discontinuity;    // the sound may change format or timing here
    char     url[HLS_URL_BYTES];
    char     title[64];        // after the comma of #EXTINF, often empty
};

class HlsPlaylist {
 public:
    void begin(const char *url);    // the playlist's address, for relative links
    void line(const char *text);    // then every line, in order
    bool ok() const;                // an HLS playlist we can use
    bool master() const { return !_count && _variant[0]; }
    const char *variant() const;    // master: the smallest audio stream
    bool unsupported() const { return _unsupported; }   // fMP4 or encrypted
    bool endList() const { return _endList; }
    float target() const { return _target; }            // longest segment, s
    int count() const { return _count; }                // kept, oldest first
    const HlsSegment &at(int i) const { return _seg[(_start + i) % HLS_MAX_SEGMENTS]; }
    uint64_t lastSeq() const { return _first + _total - 1; }

 private:
    char       _base[HLS_URL_BYTES];
    char       _variant[HLS_URL_BYTES], _audio[HLS_URL_BYTES];
    HlsSegment _seg[HLS_MAX_SEGMENTS];
    int        _start, _count, _lines;
    uint32_t   _total;
    uint64_t   _first;
    float      _target, _duration;
    uint32_t   _bandwidth, _nextBandwidth;
    bool       _m3u, _endList, _unsupported, _discontinuity;
    bool       _streamInf, _nextVideo, _variantVideo;
    char       _title[64];
};

class HlsTracker {
 public:
    void reset() { _started = false; }
    // Which segment of the playlist to fetch next (an index for at()), or -1
    // to wait for a newer playlist. jumped: a gap before it (skipped segments,
    // or the station restarted its numbers).
    int next(const HlsPlaylist &list, bool &jumped);
    void done(uint64_t seq) { _next = seq + 1; }   // fetched, or given up on
    uint64_t want() const { return _next; }

 private:
    bool     _started = false;
    uint64_t _next = 0;
};

enum HlsFormat { HLS_UNKNOWN, HLS_AAC, HLS_MP3 };
typedef void (*HlsSink)(void *ctx, HlsFormat format, const uint8_t *data, size_t n);

class HlsDemux {
 public:
    void begin(HlsSink sink, void *ctx);
    void segment(bool discontinuity);              // a new segment starts
    bool feed(const uint8_t *data, size_t n);      // false: nothing here we can play
    const char *error() const { return _error; }
    uint32_t packets() const { return _packets; }  // TS packets read
    uint32_t lost() const { return _lost; }        // TS packets missing (counter jumps)

 private:
    enum Kind { START, ID3, SKIP, SCAN, RAW, TS, BAD };
    void packet(const uint8_t *p);
    void table(const uint8_t *p, int at, bool pat);
    void out(HlsFormat f, const uint8_t *d, size_t n) { if (n) _sink(_ctx, f, d, n); }
    bool fail(const char *why) { _kind = BAD; _error = why; return false; }

    HlsSink     _sink = nullptr;
    void       *_ctx = nullptr;
    Kind        _kind = START;
    uint8_t     _pkt[188];
    int         _have = 0;
    uint32_t    _skip = 0, _scanned = 0;
    uint8_t     _prev = 0;
    HlsFormat   _rawFormat = HLS_UNKNOWN, _tsFormat = HLS_UNKNOWN;
    int         _pmtPid = -1, _audioPid = -1, _cc = -1, _pesSkip = 0;
    bool        _inPes = false;
    uint32_t    _packets = 0, _lost = 0;
    const char *_error = "";
};
