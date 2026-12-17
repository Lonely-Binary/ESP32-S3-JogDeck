#include "RadioStream.h"
#include <WiFi.h>
#include <LonelyBinaryJogDeck.h>
#include <math.h>
#include "Chinese.h"
#include "mp3dec.h"            // the Helix MP3 decoder, part of the ESP32 board package
#include <ESP8266Audio.h>          // for its Helix AAC decoder (library ESP8266Audio)
#include "libhelix-aac/aacdec.h"

#define RING_SIZE    (512 * 1024)     // ~32 s of a 128 kbit/s station, in PSRAM
#define START_S      4                // seconds of sound in hand before it starts
#define SILENT_MS    8000             // no data for this long: the station is gone
#define FADE_MS      600              // static -> music

// ── What loop() calls ────────────────────────────────────────────────────────

bool RadioStream::begin() {
    _lock = xSemaphoreCreateMutex();
    _ring = (uint8_t *)ps_malloc(RING_SIZE);
    if (!_lock || !_ring) return false;
    xTaskCreatePinnedToCore(netTask, "radio_net", 12288, this, 4, nullptr, 0);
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
// sound. Returns false if it cannot be played.
bool RadioStream::connect(const char *start, WiFiClient &client, uint32_t &metaint, uint32_t &bitrate, bool &aac) {
    char url[256], line[300];
    strlcpy(url, start, sizeof(url));
    for (int hop = 0; hop < 5; hop++) {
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
        client.printf("GET %s HTTP/1.0\r\nHost: %s\r\nIcy-MetaData: 1\r\n"
                      "User-Agent: JogDeck-Radio/1.0\r\nAccept: */*\r\n\r\n", path, host);

        uint32_t until = millis() + 6000;
        if (!readLine(client, line, sizeof(line), until)) return false;
        const char *sp = strchr(line, ' ');
        int status = sp ? atoi(sp + 1) : 0;
        char location[256] = "";
        bool mp3 = true;
        aac = false;
        metaint = 0;
        bitrate = 0;
        while (readLine(client, line, sizeof(line), until) && line[0]) {
            char *colon2 = strchr(line, ':');
            if (!colon2) continue;
            *colon2 = 0;
            const char *value = colon2 + 1;
            while (*value == ' ') value++;
            if (!strcasecmp(line, "location")) strlcpy(location, value, sizeof(location));
            if (!strcasecmp(line, "icy-metaint")) metaint = atoi(value);
            if (!strcasecmp(line, "icy-br")) bitrate = atoi(value);
            if (!strcasecmp(line, "content-type")) {
                aac = strstr(value, "aac") != nullptr;           // audio/aac, audio/aacp, audio/x-aac
                mp3 = aac || strstr(value, "mpeg") || strstr(value, "mp3");
            }
        }
        if (status >= 300 && status < 400 && location[0]) {
            strlcpy(url, location, sizeof(url));
            continue;
        }
        if (status != 200) {
            Serial.printf("Radio: %s said %d\n", host, status);
            return false;
        }
        if (!mp3) {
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

void RadioStream::netLoop() {
    WiFiClient client;
    static uint8_t chunk[4096];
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
            uint32_t metaint, bitrate;
            bool aac;
            if (!connect(url, client, metaint, bitrate, aac)) {
                tries++;
                if (gen == _gen && !heard && tries >= 2) break;
                delay(300);
                continue;
            }
            // A new stream: an empty buffer
            xSemaphoreTake(_lock, portMAX_DELAY);
            if (gen == _gen) {
                _head = _tail = 0;
                _ringGen = gen;
                _aac = aac;
                _needed = (bitrate ? bitrate : 128) * 1000 / 8 * START_S;
                if (_needed > RING_SIZE / 2) _needed = RING_SIZE / 2;
                if (_state != PLAYING) _state = BUFFERING;
            }
            xSemaphoreGive(_lock);

            uint32_t toMeta = metaint, lastData = millis();
            while (gen == _gen) {
                uint32_t space = RING_SIZE - (_head - _tail);
                int avail = client.available();
                if (avail <= 0) {
                    if (!client.connected() || millis() - lastData > SILENT_MS) break;
                    delay(5);
                    continue;
                }
                if (space < sizeof(chunk)) {      // full: the sound task is behind
                    delay(5);
                    continue;
                }
                size_t want = min((size_t)avail, sizeof(chunk));
                if (metaint && want > toMeta) want = toMeta;
                int n = client.read(chunk, want);
                if (n <= 0) continue;
                lastData = millis();
                _received += n;
                heard = true;
                tries = 0;
                xSemaphoreTake(_lock, portMAX_DELAY);
                if (gen == _gen) {
                    uint32_t at = _head % RING_SIZE, first = min((uint32_t)n, (uint32_t)(RING_SIZE - at));
                    memcpy(_ring + at, chunk, first);
                    memcpy(_ring, chunk + first, n - first);
                    _head += n;
                }
                xSemaphoreGive(_lock);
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
    uint32_t decoderGen = UINT32_MAX, fadeAt = 0, rate = 44100;

    for (;;) {
        uint32_t gen = _gen;
        State st = _state;

        if (_ringGen != decoderGen) {               // a new stream
            if (decoder) MP3FreeDecoder(decoder);
            if (aacDecoder) AACFreeDecoder(aacDecoder);
            decoder = nullptr;
            aacDecoder = nullptr;
            aac = _aac;
            if (aac) aacDecoder = AACInitDecoder();
            else decoder = MP3InitDecoder();
            inputLen = 0;
            decoderGen = _ringGen;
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
