#include "Hls.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

// ── Little helpers ───────────────────────────────────────────────────────────

static bool copy(char *out, size_t size, const char *from, size_t n) {
    if (n >= size) return false;
    memcpy(out, from, n);
    out[n] = 0;
    return true;
}

static bool startsWith(const char *s, const char *with) { return !strncmp(s, with, strlen(with)); }

static bool startsWithNoCase(const char *s, const char *with) {
    for (; *with; s++, with++)
        if (tolower((uint8_t)*s) != tolower((uint8_t)*with)) return false;
    return true;
}

// Is "what" somewhere in the first n characters of s, in any case?
static bool hasNoCase(const char *s, size_t n, const char *what) {
    size_t w = strlen(what);
    for (size_t i = 0; i + w <= n; i++)
        if (startsWithNoCase(s + i, what)) return true;
    return false;
}

// An attribute of a tag: NAME=value or NAME="value", after ':' or ','
static bool attribute(const char *tag, const char *name, char *out, size_t size) {
    size_t n = strlen(name);
    for (const char *s = strchr(tag, ':'); s && *s; s++) {
        if ((*s == ':' || *s == ',') && !strncmp(s + 1, name, n) && s[1 + n] == '=') {
            const char *v = s + 2 + n;
            const char *end = *v == '"' ? strchr(++v, '"') : v + strcspn(v, ",");
            if (!end) end = v + strlen(v);
            return copy(out, size, v, end - v);
        }
        if (*s == '"') {                         // skip a quoted value: it may hold commas
            s = strchr(s + 1, '"');
            if (!s) return false;
        }
    }
    return false;
}

// "./" and "../" out of a path that starts with '/', before any ?query
static void removeDots(char *p) {
    char *end = p + strcspn(p, "?#"), *r = p, *w = p;
    while (r < end) {
        char *next = r + 1;
        while (next < end && *next != '/') next++;
        size_t len = next - r - 1;
        if (len == 1 && r[1] == '.') {
            if (next == end) *w++ = '/';
        } else if (len == 2 && r[1] == '.' && r[2] == '.') {
            while (w > p && *--w != '/') {}
            if (next == end) *w++ = '/';
        } else {
            memmove(w, r, next - r);
            w += next - r;
        }
        r = next;
    }
    if (w == p) *w++ = '/';
    memmove(w, end, strlen(end) + 1);
}

bool hlsResolve(const char *base, const char *ref, char *out, size_t size) {
    while (*ref == ' ') ref++;
    if (startsWithNoCase(ref, "http://") || startsWithNoCase(ref, "https://"))
        return copy(out, size, ref, strlen(ref));
    const char *scheme = strstr(base, "://");
    if (!scheme) return false;
    if (ref[0] == '/' && ref[1] == '/') {        // //host/path: the base's scheme
        size_t s = scheme - base + 1;
        return copy(out, size, base, s) && copy(out + s, size - s, ref, strlen(ref));
    }
    const char *host = scheme + 3;
    const char *path = host + strcspn(host, "/?#");          // the end of host[:port]
    size_t keep;
    if (ref[0] == '/') keep = path - base;                   // /path: from the host
    else if (ref[0] == '?') keep = path - base + strcspn(path, "?#");   // ?query: same path
    else {                                                   // name: same folder
        size_t pathLen = strcspn(path, "?#");
        const char *slash = nullptr;
        for (const char *s = path; s < path + pathLen; s++)
            if (*s == '/') slash = s;
        keep = slash ? (size_t)(slash + 1 - base) : (size_t)(path - base);
    }
    bool needSlash = ref[0] != '/' && ref[0] != '?' && (base[keep - 1] != '/');
    size_t refLen = strlen(ref);
    if (keep + needSlash + refLen >= size) return false;
    memcpy(out, base, keep);
    if (needSlash) out[keep++] = '/';
    memcpy(out + keep, ref, refLen + 1);
    char *p = out + (path - base);
    if (*p == '/') removeDots(p);
    return true;
}

bool hlsIsPlaylist(const char *url, const char *contentType) {
    if (contentType && hasNoCase(contentType, strlen(contentType), "mpegurl")) return true;
    return url && hasNoCase(url, strcspn(url, "?#"), ".m3u8");
}

// ── The playlist ─────────────────────────────────────────────────────────────

void HlsPlaylist::begin(const char *url) {
    copy(_base, sizeof(_base), url, strnlen(url, sizeof(_base) - 1));
    _variant[0] = _audio[0] = _title[0] = 0;
    _start = _count = _lines = 0;
    _total = 0;
    _first = 0;
    _target = _duration = 0;
    _bandwidth = _nextBandwidth = 0;
    _m3u = _endList = _unsupported = _discontinuity = false;
    _streamInf = _nextVideo = _variantVideo = false;
}

void HlsPlaylist::line(const char *text) {
    char s[512];
    while (*text == ' ' || *text == '\t') text++;
    size_t n = strnlen(text, sizeof(s) - 1);
    while (n && (text[n - 1] == ' ' || text[n - 1] == '\t' || text[n - 1] == '\r')) n--;
    memcpy(s, text, n);
    s[n] = 0;
    if (!_lines++) {
        const char *t = startsWith(s, "\xEF\xBB\xBF") ? s + 3 : s;   // a UTF-8 BOM
        _m3u = startsWith(t, "#EXTM3U");
        return;
    }
    if (!n) return;
    if (s[0] == '#') {
        char v[HLS_URL_BYTES];
        if (startsWith(s, "#EXT-X-TARGETDURATION:")) _target = atof(s + 22);
        else if (startsWith(s, "#EXT-X-MEDIA-SEQUENCE:")) { if (!_total) _first = strtoull(s + 22, nullptr, 10); }
        else if (startsWith(s, "#EXTINF:")) {
            _duration = atof(s + 8);
            const char *comma = strchr(s, ',');
            _title[0] = 0;
            if (comma) copy(_title, sizeof(_title), comma + 1, strnlen(comma + 1, sizeof(_title) - 1));
        } else if (!strcmp(s, "#EXT-X-DISCONTINUITY")) _discontinuity = true;
        else if (startsWith(s, "#EXT-X-ENDLIST")) _endList = true;
        else if (startsWith(s, "#EXT-X-MAP")) _unsupported = true;          // fMP4 segments
        else if (startsWith(s, "#EXT-X-KEY:")) {                             // encrypted
            if (attribute(s, "METHOD", v, sizeof(v)) && strcmp(v, "NONE")) _unsupported = true;
        } else if (startsWith(s, "#EXT-X-STREAM-INF:")) {
            _streamInf = true;
            _nextBandwidth = attribute(s, "BANDWIDTH", v, sizeof(v)) ? strtoul(v, nullptr, 10) : 0;
            _nextVideo = attribute(s, "CODECS", v, sizeof(v)) &&
                         (hasNoCase(v, strlen(v), "avc") || hasNoCase(v, strlen(v), "hvc") ||
                          hasNoCase(v, strlen(v), "hev") || hasNoCase(v, strlen(v), "vp09") ||
                          hasNoCase(v, strlen(v), "av01"));
            if (attribute(s, "RESOLUTION", v, sizeof(v))) _nextVideo = true;
        } else if (startsWith(s, "#EXT-X-MEDIA:") && !_audio[0]) {           // a sound-only stream
            char uri[HLS_URL_BYTES];
            if (attribute(s, "TYPE", v, sizeof(v)) && !strcmp(v, "AUDIO") &&
                attribute(s, "URI", uri, sizeof(uri)))
                hlsResolve(_base, uri, _audio, sizeof(_audio));
        }
        return;
    }
    if (_streamInf) {                     // a stream of a master playlist: keep the smallest
        _streamInf = false;
        bool better = !_variant[0] || (_variantVideo && !_nextVideo) ||
                      (_variantVideo == _nextVideo && _nextBandwidth < _bandwidth);
        if (better && hlsResolve(_base, s, _variant, sizeof(_variant))) {
            _bandwidth = _nextBandwidth;
            _variantVideo = _nextVideo;
        }
        return;
    }
    int slot;
    if (_count < HLS_MAX_SEGMENTS) slot = (_start + _count++) % HLS_MAX_SEGMENTS;
    else {                                // full: the oldest makes way
        slot = _start;
        _start = (_start + 1) % HLS_MAX_SEGMENTS;
    }
    HlsSegment &g = _seg[slot];
    g.seq = _first + _total++;
    g.duration = _duration;
    g.discontinuity = _discontinuity;
    if (!hlsResolve(_base, s, g.url, sizeof(g.url))) g.url[0] = 0;    // too long: it fails
    strcpy(g.title, _title);
    _duration = 0;
    _discontinuity = false;
    _title[0] = 0;
}

bool HlsPlaylist::ok() const {
    if (!_m3u) return false;
    if (master()) return true;
    return _count > 0 && _target > 0;
}

const char *HlsPlaylist::variant() const {
    return (_variantVideo || !_variant[0]) && _audio[0] ? _audio : _variant;
}

// ── What comes next ──────────────────────────────────────────────────────────

int HlsTracker::next(const HlsPlaylist &list, bool &jumped) {
    int n = list.count();
    if (!n) return -1;
    uint64_t oldest = list.at(0).seq, last = list.lastSeq();
    uint64_t edge = last + 1 >= oldest + HLS_START_BACK ? last + 1 - HLS_START_BACK : oldest;
    if (!_started) {
        _started = true;
        _next = edge;
    } else if (_next < oldest) {
        // Fell behind (or the station jumped ahead): the next one still there,
        // or near the newest after a big jump
        jumped = true;
        _next = oldest - _next > (uint64_t)n + HLS_START_BACK ? edge : oldest;
    } else if (_next > last + 1) {
        // The numbers went back: the station restarted. A little back is only
        // an old copy of the playlist from a cache; wait for a newer one.
        if (_next - (last + 1) <= (uint64_t)n + HLS_START_BACK) return -1;
        jumped = true;
        _next = edge;
    }
    if (_next > last) return -1;
    return (int)(_next - oldest);
}

// ── Taking the sound out of a segment ────────────────────────────────────────

void HlsDemux::begin(HlsSink sink, void *ctx) {
    _sink = sink;
    _ctx = ctx;
    _packets = _lost = 0;
    segment(true);
}

void HlsDemux::segment(bool discontinuity) {
    _kind = START;
    _have = 0;
    _skip = _scanned = 0;
    _prev = 0;
    _pesSkip = 0;
    _cc = -1;
    _error = "";
    if (discontinuity) {                  // anything may change: find it all again
        _pmtPid = _audioPid = -1;
        _tsFormat = _rawFormat = HLS_UNKNOWN;
        _inPes = false;
    }
}

// The second byte of a frame, after 0xFF: ADTS AAC, or MPEG audio layer 1-3
static HlsFormat syncFormat(uint8_t b) {
    if ((b & 0xF6) == 0xF0) return HLS_AAC;
    if ((b & 0xE0) == 0xE0 && (b & 0x06) && (b & 0x18) != 0x08) return HLS_MP3;
    return HLS_UNKNOWN;
}

bool HlsDemux::feed(const uint8_t *d, size_t n) {
    size_t i = 0;
    while (i < n) {
        switch (_kind) {
            case BAD:
                return false;
            case START:                   // what kind of segment is it?
                _have = 0;
                _kind = d[i] == 0x47 ? TS : d[i] == 'I' ? ID3 : SCAN;
                break;
            case ID3:                     // an ID3 tag: 10 bytes say how long it is
                _pkt[_have++] = d[i++];
                if (_have == 3 && memcmp(_pkt, "ID3", 3)) _kind = SCAN;
                else if (_have == 10) {
                    _skip = (uint32_t)(_pkt[6] & 0x7F) << 21 | (_pkt[7] & 0x7F) << 14 |
                            (_pkt[8] & 0x7F) << 7 | (_pkt[9] & 0x7F);
                    if (_pkt[5] & 0x10) _skip += 10;   // a footer too
                    _kind = _skip ? SKIP : START;
                }
                break;
            case SKIP: {
                size_t k = n - i < _skip ? n - i : _skip;
                i += k;
                _skip -= k;
                if (!_skip) _kind = START;     // maybe another tag
                break;
            }
            case SCAN: {                  // MP3 or AAC: find the first frame
                HlsFormat f = _prev == 0xFF ? syncFormat(d[i]) : HLS_UNKNOWN;
                if (f) {
                    _rawFormat = f;
                    _kind = RAW;
                    out(f, &_prev, 1);    // the 0xFF; this byte goes out as RAW
                    break;
                }
                _prev = d[i++];
                if (++_scanned > 65536) return fail("no MP3 or AAC sound in the segment");
                break;
            }
            case RAW:
                out(_rawFormat, d + i, n - i);
                i = n;
                break;
            case TS:
                if (_have == 0) {
                    if (d[i] != 0x47) {   // out of step: find the next packet
                        i++;
                        break;
                    }
                    if (n - i >= 188) {   // a whole packet in place
                        packet(d + i);
                        i += 188;
                        break;
                    }
                }
                {
                    size_t k = (size_t)(188 - _have) < n - i ? (size_t)(188 - _have) : n - i;
                    memcpy(_pkt + _have, d + i, k);
                    _have += k;
                    i += k;
                    if (_have == 188) {
                        _have = 0;
                        packet(_pkt);
                    }
                }
                break;
        }
    }
    return _kind != BAD;
}

void HlsDemux::packet(const uint8_t *p) {
    _packets++;
    if (p[1] & 0x80) return;              // marked as damaged
    bool start = p[1] & 0x40;
    int pid = (p[1] & 0x1F) << 8 | p[2];
    int control = p[3] >> 4 & 3, at = 4;
    if (control & 2) at += 1 + p[4];      // an adaptation field
    if (!(control & 1) || at >= 188) return;
    if (pid == 0) {
        if (start) table(p, at, true);
        return;
    }
    if (pid == _pmtPid) {
        if (start) table(p, at, false);
        return;
    }
    if (_audioPid < 0) {
        if (_packets > 3000) fail("no MP3 or AAC sound in the stream");
        return;
    }
    if (pid != _audioPid) return;
    int cc = p[3] & 15;
    if (_cc >= 0 && cc != ((_cc + 1) & 15)) {
        if (cc == _cc) return;            // sent twice
        _lost++;
    }
    _cc = cc;
    if (start) {                          // a PES header: skip it
        if (at + 9 > 188 || p[at] || p[at + 1] || p[at + 2] != 1) {
            _inPes = false;
            return;
        }
        int header = 9 + p[at + 8];
        _inPes = true;
        _pesSkip = 0;
        if (at + header > 188) {
            _pesSkip = at + header - 188;
            return;
        }
        at += header;
    } else if (!_inPes) return;
    else if (_pesSkip) {
        int k = 188 - at < _pesSkip ? 188 - at : _pesSkip;
        at += k;
        _pesSkip -= k;
    }
    out(_tsFormat, p + at, 188 - at);
}

// The PAT (where the PMT is) or the PMT (which stream is the sound)
void HlsDemux::table(const uint8_t *p, int at, bool pat) {
    at += 1 + p[at];                      // the pointer field
    if (at + 12 > 188) return;
    const uint8_t *s = p + at;
    int end = 3 + ((s[1] & 0x0F) << 8 | s[2]) - 4;      // before the CRC
    if (at + end > 188) end = 188 - at;   // longer than a packet: what is here
    if (pat) {
        if (s[0] != 0x00) return;
        for (int k = 8; k + 4 <= end; k += 4) {
            int program = s[k] << 8 | s[k + 1], pid = (s[k + 2] & 0x1F) << 8 | s[k + 3];
            if (program) {
                _pmtPid = pid;
                return;
            }
        }
        return;
    }
    if (s[0] != 0x02) return;
    int other = 0;
    for (int k = 12 + ((s[10] & 0x0F) << 8 | s[11]); k + 5 <= end;) {
        int type = s[k], pid = (s[k + 1] & 0x1F) << 8 | s[k + 2], info = (s[k + 3] & 0x0F) << 8 | s[k + 4];
        HlsFormat f = type == 0x0F ? HLS_AAC : type == 0x03 || type == 0x04 ? HLS_MP3 : HLS_UNKNOWN;
        if (f) {
            if (pid != _audioPid || f != _tsFormat) {
                _audioPid = pid;
                _cc = -1;
                _inPes = false;
            }
            _tsFormat = f;
            return;
        }
        if (type == 0x11 || type == 0x81 || type == 0x87) other = type;
        k += 5 + info;
    }
    if (other == 0x11) fail("AAC in LATM, not ADTS: not supported");
    else if (other) fail("AC-3 sound: not supported");
}
