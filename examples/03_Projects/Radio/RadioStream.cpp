#include "RadioStream.h"
#include <WiFi.h>
#include <LonelyBinaryJogDeck.h>
#include <math.h>
#include <new>
#include "Chinese.h"
#include "mp3dec.h"            // the Helix MP3 decoder, part of the ESP32 board package
#include <ESP8266Audio.h>          // for its Helix AAC decoder (library ESP8266Audio)
#include "libhelix-aac/aacdec.h"

#define RING_SIZE    (1024 * 1024)    // ~64 s of a 128 kbit/s station, in PSRAM
#define START_S      4                // seconds of sound in hand before it starts
#define HLS_START_S  6                // ... for an HLS station, which comes in pieces
#define HLS_TRIES    4                // HLS: this many failures in a row and it is gone
#define SILENT_MS    8000             // no data for this long: the station is gone
#define FADE_MS      600              // static -> music

static uint8_t netChunk[4096];        // what the network task has just read

// ── What loop() calls ────────────────────────────────────────────────────────

bool RadioStream::begin() {
    _lock = xSemaphoreCreateMutex();
    _ring = (uint8_t *)ps_malloc(RING_SIZE);
    void *hls = ps_malloc(sizeof(HlsPlaylist));        // ~8 KB, kept for good
    if (!_lock || !_ring || !hls) return false;
    _hls = new (hls) HlsPlaylist();
    xTaskCreatePinnedToCore(netTask, "radio_net", 16384, this, 4, nullptr, 0);
    xTaskCreatePinnedToCore(soundTask, "radio_sound", 16384, this, 5, nullptr, 0);
    return true;
}

void RadioStream::play(const char *url) {
    xSemaphoreTake(_lock, portMAX_DELAY);
    strlcpy(_url, url, sizeof(_url));
    _title[0] = 0;
    _gen++;
    _state = CONNECTING;
    _paused = false;
    xSemaphoreGive(_lock);
}

void RadioStream::stop() {
    xSemaphoreTake(_lock, portMAX_DELAY);
    _url[0] = 0;
    _title[0] = 0;
    _gen++;
    _state = IDLE;
    xSemaphoreGive(_lock);
}

void RadioStream::pause(bool paused) { _paused = paused; }
void RadioStream::hiss(float level) { _hiss = level; }

int RadioStream::buffered() const {
    if (_state == PLAYING) return 100;
    if (_state != BUFFERING) return 0;
    uint32_t fill = _head - _tail;
    return fill >= _needed ? 100 : fill * 100 / _needed;
}

void RadioStream::title(char *out, size_t size) {
    xSemaphoreTake(_lock, portMAX_DELAY);
    strlcpy(out, _title, size);
    xSemaphoreGive(_lock);
}

void RadioStream::bands(float out[12]) {
    for (int i = 0; i < 12; i++) out[i] = _bands[i];
}

void RadioStream::fineBands(float out[24]) {
    for (int i = 0; i < 24; i++) out[i] = _fine[i];
}

// Change the state, unless another station has been asked for meanwhile
void RadioStream::setState(uint32_t gen, State s) {
    xSemaphoreTake(_lock, portMAX_DELAY);
    if (gen == _gen) _state = s;
    xSemaphoreGive(_lock);
}

// ── The network task ─────────────────────────────────────────────────────────

void RadioStream::netTask(void *self) { ((RadioStream *)self)->netLoop(); }

static bool readLine(WiFiClient &c, char *line, size_t size, uint32_t until) {
    size_t n = 0;
    while ((int32_t)(until - millis()) > 0) {
        int ch = c.read();
        if (ch < 0) {
            if (!c.connected()) return false;
            delay(2);
            continue;
        }
        if (ch == '\n') {
            if (n && line[n - 1] == '\r') n--;
            line[n] = 0;
            return true;
        }
        if (n < size - 1) line[n++] = ch;
    }
    return false;
}

// Open the stream, following redirects. Leaves the client at the first byte of
// sound (or of the HLS playlist). Returns false if it cannot be played.
// station: the station's own address (ask for song titles, check what it sends);
// else an HLS playlist or segment.
bool RadioStream::connect(const char *start, WiFiClient &client, Reply &r, bool station) {
    char line[300];
    strlcpy(r.url, start, sizeof(r.url));
    for (int hop = 0; hop < 5; hop++) {
        const char *url = r.url;
        if (strncmp(url, "http://", 7) != 0) {
            Serial.printf("Radio: only http:// streams work here: %s\n", url);
            return false;
        }
        char host[128];
        const char *h = url + 7, *slash = strchr(h, '/');
        const char *path = slash ? slash : "/";
        size_t hl = slash ? (size_t)(slash - h) : strlen(h);
        if (hl >= sizeof(host)) return false;
        memcpy(host, h, hl);
        host[hl] = 0;
        int port = 80;
        char *colon = strchr(host, ':');
        if (colon) { *colon = 0; port = atoi(colon + 1); }

        client.stop();
        if (!client.connect(host, port, 5000)) {
            Serial.printf("Radio: no answer from %s\n", host);
            return false;
        }
        // HTTP/1.0: no chunked replies, and the shoutcast servers like it best
        client.printf("GET %s HTTP/1.0\r\nHost: %s\r\n%s"
                      "User-Agent: JogDeck-Radio/1.0\r\nAccept: */*\r\n\r\n",
                      path, host, station ? "Icy-MetaData: 1\r\n" : "");

        uint32_t until = millis() + 6000;
        if (!readLine(client, line, sizeof(line), until)) return false;
        const char *sp = strchr(line, ' ');
        int status = sp ? atoi(sp + 1) : 0;
        char location[HLS_URL_BYTES] = "";
        bool mp3 = true, audio = false;
        r.aac = r.hls = false;
        r.metaint = r.bitrate = 0;
        r.length = -1;
        while (readLine(client, line, sizeof(line), until) && line[0]) {
            char *colon2 = strchr(line, ':');
            if (!colon2) continue;
            *colon2 = 0;
            char *value = colon2 + 1;
            while (*value == ' ') value++;
            if (!strcasecmp(line, "location")) strlcpy(location, value, sizeof(location));
            if (!strcasecmp(line, "icy-metaint")) r.metaint = atoi(value);
            if (!strcasecmp(line, "icy-br")) r.bitrate = atoi(value);
            if (!strcasecmp(line, "content-length")) r.length = atol(value);
            if (!strcasecmp(line, "content-type")) {
                for (char *c = value; *c; c++) *c = tolower(*c);
                r.hls = strstr(value, "mpegurl") != nullptr;     // application/vnd.apple.mpegurl ...
                r.aac = strstr(value, "aac") != nullptr;           // audio/aac, audio/aacp, audio/x-aac
                mp3 = !r.hls && (r.aac || strstr(value, "mpeg") || strstr(value, "mp3"));
                audio = mp3;
            }
        }
        if (status >= 300 && status < 400 && location[0]) {
            char next[HLS_URL_BYTES];                          // the new address may be relative
            if (!hlsResolve(r.url, location, next, sizeof(next))) return false;
            strlcpy(r.url, next, sizeof(r.url));
            continue;
        }
        if (status != 200) {
            Serial.printf("Radio: %s said %d\n", host, status);
            return false;
        }
        if (!station) return true;
        // HLS: said by the type, or the address (.m3u8), or the first line (#EXTM3U)
        if (!r.hls && !audio) r.hls = hlsIsPlaylist(r.url, nullptr);
        if (!r.hls) {
            uint32_t wait = millis() + 5000;
            while (!client.available() && client.connected() && (int32_t)(wait - millis()) > 0) delay(5);
            r.hls = client.peek() == '#';
        }
        if (!r.hls && !mp3) {
            Serial.println("Radio: this station sends neither MP3 nor AAC");
            return false;
        }
        return true;
    }
    return false;
}

// The metadata block: one byte of length / 16, then StreamTitle='...';
void RadioStream::readMeta(WiFiClient &client) {
    uint32_t until = millis() + 3000;
    int len = -1;
    while (len < 0 && (int32_t)(until - millis()) > 0) {
        len = client.read();
        if (len < 0) delay(2);
    }
    if (len <= 0) return;
    len *= 16;
    char meta[16 * 255 + 1];
    int got = 0;
    while (got < len && (int32_t)(until - millis()) > 0) {
        int n = client.read((uint8_t *)meta + got, len - got);
        if (n > 0) got += n;
        else delay(2);
    }
    meta[got] = 0;
    const char *t = strstr(meta, "StreamTitle='");
    if (!t) return;
    t += 13;
    const char *end = strstr(t, "';");
    if (!end) end = t + strlen(t);
    char title[sizeof(_title)];
    toUtf8(t, end - t, title, sizeof(title));     // Chinese stations may send GBK
    xSemaphoreTake(_lock, portMAX_DELAY);
    strlcpy(_title, title, sizeof(_title));
    xSemaphoreGive(_lock);
}

// A new stream in the buffer: empty it, and say how much to gather before playing
void RadioStream::newStream(uint32_t gen, bool aac, uint32_t kbit, uint32_t seconds) {
    xSemaphoreTake(_lock, portMAX_DELAY);
    if (gen == _gen) {
        _head = _tail = 0;
        _ringGen = gen;
        _stream = _stream + 1;
        _aac = aac;
        _needed = (kbit ? kbit : 128) * 1000 / 8 * seconds;
        if (_needed > 256 * 1024) _needed = 256 * 1024;
        if (_state != PLAYING) _state = BUFFERING;
    }
    xSemaphoreGive(_lock);
}

// Sound into the buffer; waits while it is full. False if another station was asked for.
bool RadioStream::push(uint32_t gen, const uint8_t *data, size_t n) {
    while (RING_SIZE - (_head - _tail) < n) {
        if (gen != _gen) return false;
        delay(5);
    }
    xSemaphoreTake(_lock, portMAX_DELAY);
    if (gen == _gen) {
        uint32_t at = _head % RING_SIZE, first = min((uint32_t)n, (uint32_t)(RING_SIZE - at));
        memcpy(_ring + at, data, first);
        memcpy(_ring, data + first, n - first);
        _head += n;
    }
    xSemaphoreGive(_lock);
    return gen == _gen;
}

void RadioStream::netLoop() {
    WiFiClient client;
    for (;;) {
        // What to play
        xSemaphoreTake(_lock, portMAX_DELAY);
        uint32_t gen = _gen;
        char url[256];
        strlcpy(url, _url, sizeof(url));
        xSemaphoreGive(_lock);
        if (!url[0] || _state == FAILED || WiFi.status() != WL_CONNECTED) {
            client.stop();
            while (gen == _gen && (!_url[0] || _state == FAILED || WiFi.status() != WL_CONNECTED)) delay(20);
            continue;
        }

        int tries = 0;
        bool heard = false;
        while (gen == _gen && tries < 3) {
            Reply r;
            if (!connect(url, client, r, true)) {
                tries++;
                if (gen == _gen && !heard && tries >= 2) break;
                delay(300);
                continue;
            }
            if (r.hls) {                   // HLS: it tries again by itself
                playHls(gen, client, r, url);
                client.stop();
                break;
            }
            newStream(gen, r.aac, r.bitrate, START_S);
            uint32_t metaint = r.metaint, toMeta = metaint, lastData = millis();
            while (gen == _gen) {
                uint32_t space = RING_SIZE - (_head - _tail);
                int avail = client.available();
                if (avail <= 0) {
                    if (!client.connected() || millis() - lastData > SILENT_MS) break;
                    delay(5);
                    continue;
                }
                if (space < sizeof(netChunk)) {   // full: the sound task is behind
                    delay(5);
                    continue;
                }
                size_t want = min((size_t)avail, sizeof(netChunk));
                if (metaint && want > toMeta) want = toMeta;
                int n = client.read(netChunk, want);
                if (n <= 0) continue;
                lastData = millis();
                _received += n;
                heard = true;
                tries = 0;
                push(gen, netChunk, n);
                if (metaint) {
                    toMeta -= n;
                    if (toMeta == 0) {
                        readMeta(client);
                        toMeta = metaint;
                    }
                }
            }
            client.stop();
            if (gen != _gen) break;
            Serial.println("Radio: the stream stopped, trying again");
            tries++;
        }
        if (gen == _gen) setState(gen, FAILED);
    }
}

// ── HLS: a playlist of short pieces ──────────────────────────────────────────

// The sound out of a segment, into the buffer
void RadioStream::hlsSound(void *self, HlsFormat format, const uint8_t *data, size_t n) {
    RadioStream &radio = *(RadioStream *)self;
    if (format != radio._hlsFormat) {      // the first sound, or another kind after a break
        radio._hlsFormat = format;
        radio.newStream(radio._hlsGen, format == HLS_AAC, radio._hlsBytesPerS * 8 / 1000, HLS_START_S);
    }
    radio.push(radio._hlsGen, data, n);
}

// The playlist, line by line, after connect()
bool RadioStream::readPlaylist(WiFiClient &client, const Reply &r, HlsPlaylist &list) {
    char line[512];
    size_t n = 0;
    int32_t left = r.length;
    uint32_t until = millis() + 8000;
    list.begin(r.url);
    while (left != 0 && (int32_t)(until - millis()) > 0) {
        int ch = client.read();
        if (ch < 0) {
            if (!client.connected() && !client.available()) break;
            delay(2);
            continue;
        }
        if (left > 0) left--;
        if (ch == '\n' || ch == '\r') {
            if (n) {
                line[n] = 0;
                list.line(line);
                n = 0;
            }
            continue;
        }
        if (n < sizeof(line) - 1) line[n++] = ch;
    }
    if (n) {
        line[n] = 0;
        list.line(line);
    }
    client.stop();
    return list.ok();
}

// One segment, through the demuxer into the buffer. 1: all of it; 0: it did
// not come (try again); -1: it broke off halfway; -2: nothing we can play.
int RadioStream::hlsSegment(uint32_t gen, WiFiClient &client, const HlsSegment &s, HlsDemux &demux, bool gap) {
    Reply r;
    if (!s.url[0] || !connect(s.url, client, r, false)) return 0;
    if (r.length > 0 && s.duration > 0.5f) _hlsBytesPerS = r.length / s.duration;
    demux.segment(gap);
    int32_t got = 0;
    int result = 1;
    uint32_t lastData = millis();
    while (gen == _gen && (r.length < 0 || got < r.length)) {
        int avail = client.available();
        if (avail <= 0) {
            bool gone = !client.connected();
            if (gone && r.length < 0) break;                   // the end, when it gave no length
            if (gone || millis() - lastData > SILENT_MS) {
                result = got ? -1 : 0;
                break;
            }
            delay(5);
            continue;
        }
        int n = client.read(netChunk, min(avail, (int)sizeof(netChunk)));
        if (n <= 0) continue;
        got += n;
        _received += n;
        lastData = millis();
        if (!demux.feed(netChunk, n)) {
            result = -2;
            break;
        }
    }
    client.stop();
    if (result == 1 && !got) result = 0;
    return result;
}

// Play an HLS station until another is asked for, or it fails HLS_TRIES times
// in a row. Starts 3 segments from the newest, plays each one once, in order,
// and loads the playlist again every half target duration.
void RadioStream::playHls(uint32_t gen, WiFiClient &client, const Reply &first, const char *station) {
    HlsPlaylist &list = *_hls;
    HlsTracker track;
    HlsDemux demux;
    char url[HLS_URL_BYTES];
    strlcpy(url, first.url, sizeof(url));
    _hlsGen = gen;
    _hlsFormat = HLS_UNKNOWN;
    _hlsBytesPerS = 16000;
    demux.begin(hlsSound, this);
    if (!readPlaylist(client, first, list)) {
        Serial.println("Radio: this playlist is not HLS");
        return;
    }
    int errors = 0, hops = 0;
    uint32_t lastNew = millis();
    bool have = true;
    while (gen == _gen) {
        if (have && list.unsupported()) {
            Serial.println("Radio: this HLS station is encrypted, or sends fMP4: not supported");
            return;
        }
        if (have && list.master()) {           // a list of streams: take the smallest
            if (++hops > 3) return;
            strlcpy(url, list.variant(), sizeof(url));
        } else if (have) {
            hops = 0;
            uint32_t reloadAt = millis() + max(1000, (int)(list.target() * 500));
            bool jumped = false;
            int i;
            while (gen == _gen && (i = track.next(list, jumped)) >= 0) {
                const HlsSegment &s = list.at(i);
                // Room in the buffer for all of it first, so the download runs straight through
                uint32_t size = _hlsBytesPerS * s.duration + 16384;
                if (size > RING_SIZE * 3 / 4) size = RING_SIZE * 3 / 4;
                while (gen == _gen && RING_SIZE - (_head - _tail) < size) delay(20);
                int got = 0;
                for (int t = 0; t < 2 && got == 0 && gen == _gen; t++)
                    got = hlsSegment(gen, client, s, demux, jumped || s.discontinuity);
                if (gen != _gen) return;
                if (got == -2) {
                    Serial.printf("Radio: %s\n", demux.error());
                    return;
                }
                track.done(s.seq);              // played, or given up on: never twice
                jumped = got != 1;              // after a missing piece the sound jumps
                if (got == 1) {
                    errors = 0;
                    lastNew = millis();
                    if (s.title[0] && strcmp(s.title, "no desc")) {
                        char title[sizeof(_title)];
                        toUtf8(s.title, strlen(s.title), title, sizeof(title));
                        xSemaphoreTake(_lock, portMAX_DELAY);
                        if (gen == _gen) strlcpy(_title, title, sizeof(_title));
                        xSemaphoreGive(_lock);
                    }
                } else {
                    Serial.printf("Radio: HLS segment %llu did not come\n", (unsigned long long)s.seq);
                    if (++errors >= HLS_TRIES) return;
                }
            }
            if (list.endList() || gen != _gen) return;
            if (millis() - lastNew > max(15000UL, (unsigned long)(list.target() * 3000))) {
                Serial.println("Radio: nothing new from the HLS station");
                if (++errors >= HLS_TRIES) return;
                lastNew = millis();
            }
            while (gen == _gen && (int32_t)(reloadAt - millis()) > 0) delay(20);
        }
        if (gen != _gen) return;
        Reply r;
        have = connect(url, client, r, false) && readPlaylist(client, r, list);
        client.stop();
        if (!have) {
            Serial.println("Radio: the HLS playlist did not come");
            if (++errors >= HLS_TRIES) return;
            strlcpy(url, station, sizeof(url));   // from the top: a new token, a new stream
            hops = 0;
            for (int w = 0; w < 50 && gen == _gen; w++) delay(20);
        }
    }
}

// ── The sound task ───────────────────────────────────────────────────────────

void RadioStream::soundTask(void *self) { ((RadioStream *)self)->soundLoop(); }

// Radio static: noise, softened, with now and then a crackle
static int16_t noise() {
    static uint32_t seed = 12345;
    static float low = 0, lower = 0;
    seed = seed * 1664525 + 1013904223;
    float white = (int32_t)seed / 2147483648.0f;
    low += (white - low) * 0.35f;
    lower += (low - lower) * 0.02f;
    float s = (low - lower) * 0.9f;
    if ((seed >> 8 & 0x3FFF) == 0) s += white * 2;     // crackle
    return (int16_t)(s * 9000);
}

void RadioStream::playHiss(float level, uint32_t gen) {
    static int16_t buf[256];
    for (int i = 0; i < 256; i++) buf[i] = noise() * level;
    JogDeck.speaker.write(buf, 256, 44100);
}

// A 256-point FFT of the newest samples, into 12 bands of 0 - 8 segments
void RadioStream::analyse(const int16_t *pcm, int n) {
    const int N = 256;
    if (n < N) return;
    static float re[N], im[N], win[N];
    static bool ready = false;
    static float peak = 60, shown[12];
    if (!ready) {
        for (int i = 0; i < N; i++) win[i] = 0.5f - 0.5f * cosf(2 * (float)M_PI * i / (N - 1));
        ready = true;
    }
    for (int i = 0; i < N; i++) { re[i] = pcm[i] * win[i] / 32768.0f; im[i] = 0; }
    for (int i = 1, j = 0; i < N; i++) {                 // bit reversal
        int bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (int len = 2; len <= N; len <<= 1) {
        float a = -2 * (float)M_PI / len, wr = cosf(a), wi = sinf(a);
        for (int i = 0; i < N; i += len) {
            float cr = 1, ci = 0;
            for (int k = 0; k < len / 2; k++) {
                int p = i + k, q = p + len / 2;
                float tr = re[q] * cr - im[q] * ci, ti = re[q] * ci + im[q] * cr;
                re[q] = re[p] - tr; im[q] = im[p] - ti;
                re[p] += tr; im[p] += ti;
                float t = cr * wr - ci * wi;
                ci = cr * wi + ci * wr;
                cr = t;
            }
        }
    }
    // Bands, from ~170 Hz to ~11 kHz, spaced like the ear hears them
    static const int edges[13] = {1, 2, 3, 4, 5, 7, 9, 12, 16, 22, 30, 42, 64};
    float db[12], top = 0;
    for (int b = 0; b < 12; b++) {
        float sum = 0;
        for (int k = edges[b]; k < edges[b + 1]; k++) sum += re[k] * re[k] + im[k] * im[k];
        sum /= edges[b + 1] - edges[b];
        db[b] = 10 * log10f(sum + 1e-9f) + 100 + b * 1.2f;    // lift the highs a little
        if (db[b] > top) top = db[b];
    }
    // Follow the loudness, so quiet and loud stations both fill the columns
    peak = top > peak ? top : peak - 0.05f;
    if (peak < 40) peak = 40;
    for (int b = 0; b < 12; b++) {
        float v = (db[b] - (peak - 36)) / 36 * 8;
        v = v < 0 ? 0 : v > 8 ? 8 : v;
        shown[b] = v > shown[b] ? v : shown[b] - 0.35f;       // fall slowly
        if (shown[b] < 0) shown[b] = 0;
        _bands[b] = shown[b];
    }
    // The night screen's 24 bands, 0 - 1, from the same FFT and loudness; it
    // smooths them itself. The lowest are single bins, ~170 Hz apart.
    static const int fine[25] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14, 16, 18, 20, 23, 26, 30, 34, 39, 45, 51, 57, 64};
    for (int b = 0; b < 24; b++) {
        float sum = 0;
        for (int k = fine[b]; k < fine[b + 1]; k++) sum += re[k] * re[k] + im[k] * im[k];
        sum /= fine[b + 1] - fine[b];
        float v = (10 * log10f(sum + 1e-9f) + 100 + b * 0.6f - (peak - 36)) / 36;
        _fine[b] = v < 0 ? 0 : v > 1 ? 1 : v;
    }
}

void RadioStream::soundLoop() {
    HMP3Decoder decoder = MP3InitDecoder();
    HAACDecoder aacDecoder = nullptr;
    static uint8_t input[4096];
    static int16_t pcm[2048 * 2], mono[2048];   // AAC with SBR: 2048 a channel
    int inputLen = 0;
    bool aac = false;
    uint32_t decoderStream = UINT32_MAX, fadeAt = 0, rate = 44100;

    for (;;) {
        uint32_t gen = _gen;
        State st = _state;

        if (_stream != decoderStream) {             // a new stream
            if (decoder) MP3FreeDecoder(decoder);
            if (aacDecoder) AACFreeDecoder(aacDecoder);
            decoder = nullptr;
            aacDecoder = nullptr;
            aac = _aac;
            if (aac) aacDecoder = AACInitDecoder();
            else decoder = MP3InitDecoder();
            inputLen = 0;
            decoderStream = _stream;
            fadeAt = 0;
        }

        if (_paused) {
            // Keep only the newest 1.5 s, so the music is there at once on resume
            xSemaphoreTake(_lock, portMAX_DELAY);
            if (_head - _tail > _needed) _tail = _head - _needed;
            xSemaphoreGive(_lock);
            inputLen = 0;
            fadeAt = 0;
            for (int b = 0; b < 12; b++) _bands[b] = 0;
            for (int b = 0; b < 24; b++) _fine[b] = 0;
            delay(20);
            continue;
        }

        if (st == BUFFERING && _ringGen == gen && _head - _tail >= _needed) {
            setState(gen, PLAYING);
            st = PLAYING;
        }
        if (st != PLAYING || _ringGen != gen) {
            for (int b = 0; b < 12; b++) _bands[b] = 0;
            for (int b = 0; b < 24; b++) _fine[b] = 0;
            if (_hiss > 0.01f) playHiss(_hiss, gen);
            else delay(10);
            continue;
        }

        // Top up the input from the ring
        xSemaphoreTake(_lock, portMAX_DELAY);
        uint32_t fill = _head - _tail, room = sizeof(input) - inputLen;
        uint32_t take = fill < room ? fill : room;
        for (uint32_t i = 0; i < take; i++) input[inputLen + i] = _ring[(_tail + i) % RING_SIZE];
        _tail += take;
        xSemaphoreGive(_lock);
        inputLen += take;

        int sync = aac ? AACFindSyncWord(input, inputLen) : MP3FindSyncWord(input, inputLen);
        if (sync < 0) {
            inputLen = 0;
            if (fill == 0) setState(gen, BUFFERING);
            continue;
        }
        if (sync > 0) {
            memmove(input, input + sync, inputLen - sync);
            inputLen -= sync;
        }
        uint8_t *in = input;
        int left = inputLen;
        int err = aac ? AACDecode(aacDecoder, &in, &left, pcm) : MP3Decode(decoder, &in, &left, pcm, 0);
        bool under = aac ? err == ERR_AAC_INDATA_UNDERFLOW
                         : err == ERR_MP3_INDATA_UNDERFLOW || err == ERR_MP3_MAINDATA_UNDERFLOW;
        if (under) {
            if (fill == 0 && take == 0) {
                setState(gen, BUFFERING);          // ran dry: wait for more, and longer
                _dry++;
                if (_needed < RING_SIZE / 4) _needed = _needed * 3 / 2;
            }
            delay(1);                              // let the network task in
            if (!aac && err == ERR_MP3_MAINDATA_UNDERFLOW) {
                memmove(input, in, left);
                inputLen = left;
            }
            continue;
        }
        if (err) {                                  // a bad frame: skip a byte
            memmove(input, input + 1, inputLen - 1);
            inputLen--;
            continue;
        }
        memmove(input, in, left);
        inputLen = left;

        int chans, samps;
        if (aac) {
            AACFrameInfo info;
            AACGetLastFrameInfo(aacDecoder, &info);
            chans = info.nChans;
            samps = info.outputSamps;
            rate = info.sampRateOut;
        } else {
            MP3FrameInfo info;
            MP3GetLastFrameInfo(decoder, &info);
            chans = info.nChans;
            samps = info.outputSamps;
            rate = info.samprate;
        }
        int n = samps / (chans ? chans : 1);
        if (n <= 0 || !rate) continue;
        if (chans == 2)
            for (int i = 0; i < n; i++) mono[i] = (pcm[2 * i] + pcm[2 * i + 1]) / 2;
        else
            memcpy(mono, pcm, n * 2);

        // The first moments: static giving way to the music
        if (!fadeAt) fadeAt = millis();
        uint32_t since = millis() - fadeAt;
        if (since < FADE_MS) {
            float f = (float)since / FADE_MS;
            for (int i = 0; i < n; i++) mono[i] = mono[i] * f + noise() * (1 - f) * 0.8f;
        }
        analyse(mono, n);
        JogDeck.speaker.write(mono, n, rate);
    }
}
