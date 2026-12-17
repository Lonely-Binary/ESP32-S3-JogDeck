// RadioStream - plays an internet radio station through JogDeck.speaker.
//
// Two background tasks do the work, so loop() only has to draw:
//   - the network task reads the http:// stream into a buffer in PSRAM and
//     picks the song titles out of it (the "ICY" metadata, in UTF-8 or GBK).
//     An HLS station (a .m3u8 playlist of short pieces, see Hls.h) is read
//     piece by piece, and the sound taken out of each piece goes in the same
//     buffer;
//   - the sound task decodes the MP3 (with the Helix decoder that comes with
//     the ESP32 board package) and hands the samples to JogDeck.speaker.write().
// Between stations it plays radio static, which fades into the music.
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include "Hls.h"

class RadioStream {
 public:
    enum State {
        IDLE,          // nothing asked for
        CONNECTING,    // finding the station
        BUFFERING,     // it answered; filling the buffer before playing
        PLAYING,
        FAILED,        // it did not answer, or sent something we cannot play
    };

    bool  begin();
    void  play(const char *url);         // the old station stops at once
    void  stop();
    void  pause(bool paused);            // the station keeps coming in, unheard
    void  hiss(float level);             // static between stations, 0 - 1

    State state() const { return _state; }
    int   buffered() const;              // 0 - 100 of what is needed to start
    void  title(char *out, size_t size); // the song in UTF-8 (sent as UTF-8 or GBK), or ""
    void  bands(float out[12]);          // the spectrum now, 0 - 8 each
    void  fineBands(float out[24]);      // a finer one, 0 - 1 each, for the night screen
    // For the Serial Monitor: bytes in the buffer, bytes received, times it ran dry
    uint32_t fill() const { return _head - _tail; }
    uint32_t received() const { return _received; }
    uint32_t dry() const { return _dry; }

 private:
    static void netTask(void *self);
    static void soundTask(void *self);
    void  netLoop();
    void  soundLoop();
    struct Reply {                       // what the server said about the stream
        uint32_t metaint, bitrate;
        int32_t  length;                 // bytes, or -1 if it did not say
        bool     aac, hls;
        char     url[HLS_URL_BYTES];     // where the redirects ended
    };
    bool  connect(const char *url, WiFiClient &client, Reply &r, bool station);
    void  readMeta(WiFiClient &client);
    void  newStream(uint32_t gen, bool aac, uint32_t kbit, uint32_t seconds);
    bool  push(uint32_t gen, const uint8_t *data, size_t n);
    void  playHls(uint32_t gen, WiFiClient &client, const Reply &first, const char *station);
    bool  readPlaylist(WiFiClient &client, const Reply &r, HlsPlaylist &list);
    int   hlsSegment(uint32_t gen, WiFiClient &client, const HlsSegment &s, HlsDemux &demux, bool gap);
    static void hlsSound(void *self, HlsFormat format, const uint8_t *data, size_t n);
    void  setState(uint32_t gen, State s);
    void  playHiss(float level, uint32_t gen);
    void  analyse(const int16_t *pcm, int n);

    volatile State    _state = IDLE;
    volatile uint32_t _gen = 0;          // goes up with every play() and stop()
    volatile bool     _paused = false;
    volatile float    _hiss = 0;
    char              _url[256] = "";
    char              _title[192] = "";
    float             _bands[12] = {0};
    float             _fine[24] = {0};

    SemaphoreHandle_t _lock = nullptr;   // for the buffer, the url and the title
    uint8_t          *_ring = nullptr;
    uint32_t          _head = 0, _tail = 0, _ringGen = 0;
    volatile uint32_t _stream = 0;      // goes up with every new stream in the buffer
    volatile bool     _aac = false;     // the stream is AAC (else MP3)
    HlsPlaylist      *_hls = nullptr;   // in PSRAM; only the network task uses it
    uint32_t          _hlsGen = 0, _hlsBytesPerS = 0;
    HlsFormat         _hlsFormat = HLS_UNKNOWN;
    uint32_t          _needed = 24000;
    volatile uint32_t _received = 0, _dry = 0;   // bytes in the buffer before playing
};
