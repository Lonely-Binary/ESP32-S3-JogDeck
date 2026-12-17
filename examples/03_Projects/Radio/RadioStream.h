// RadioStream - plays an internet radio station through JogDeck.speaker.
//
// Two background tasks do the work, so loop() only has to draw:
//   - the network task reads the http:// stream into a buffer in PSRAM and
//     picks the song titles out of it (the "ICY" metadata, in UTF-8 or GBK);
//   - the sound task decodes the MP3 (with the Helix decoder that comes with
//     the ESP32 board package) and hands the samples to JogDeck.speaker.write().
// Between stations it plays radio static, which fades into the music.
#pragma once
#include <Arduino.h>
#include <WiFi.h>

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
    bool  connect(const char *url, WiFiClient &client, uint32_t &metaint, uint32_t &bitrate, bool &aac);
    void  readMeta(WiFiClient &client);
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
    volatile bool     _aac = false;     // the stream is AAC (else MP3)
    uint32_t          _needed = 24000;
    volatile uint32_t _received = 0, _dry = 0;   // bytes in the buffer before playing
};
