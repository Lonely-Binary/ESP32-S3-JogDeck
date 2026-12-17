// Test Radio's HLS code (Hls.cpp) on a computer, without the board: the same
// playlist reader, link resolver, segment picker and MPEG-TS demuxer the radio
// runs, against the real stations, fetched with curl.
//
//   c++ -std=c++17 -O2 tools/hls_test.cpp Hls.cpp -o /tmp/hls_test
//   /tmp/hls_test unit                        checks with made-up playlists and data
//   /tmp/hls_test file out.es seg.ts ...      demux saved segments into one file
//   /tmp/hls_test live 120 out http://...m3u8 [http://... ...]
//
// "live" plays each station in turn for the seconds given, like the radio
// (start 3 segments from the newest, reload every half target duration, each
// segment once and in order), writes the sound to out-1.aac / out-1.mp3 ...,
// and at the end checks it: the segment numbers have no gap and no repeat,
// and the sound decodes frame by frame. With -DHELIX (and the Helix sources
// of ESP8266Audio) it decodes with the same Helix decoders as the radio and
// counts the seconds of sound and the bad frames. Then check the files with
// ffprobe / ffmpeg too:  ffmpeg -v error -i out-1.aac -f null -
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>
#include <algorithm>
#include <string>
#include <vector>
#include "../Hls.h"
#ifdef HELIX
extern "C" {
#include "aacdec.h"
#include "mp3dec.h"
}
#endif

static int failures = 0;
#define CHECK(c)                                                     \
    do {                                                             \
        if (!(c)) {                                                  \
            printf("  FAIL line %d: %s\n", __LINE__, #c);            \
            failures++;                                              \
        }                                                            \
    } while (0)

static double now() {
    timeval t;
    gettimeofday(&t, nullptr);
    return t.tv_sec + t.tv_usec / 1e6;
}

static void parse(HlsPlaylist &p, const char *url, const std::string &text) {
    p.begin(url);
    size_t at = 0;
    while (at < text.size()) {
        size_t nl = text.find_first_of("\r\n", at);
        if (nl == std::string::npos) nl = text.size();
        p.line(text.substr(at, nl - at).c_str());
        at = nl + 1;
    }
}

// ── Checks with made-up data ─────────────────────────────────────────────────

static std::string out;
static HlsFormat outFormat;
static void collect(void *, HlsFormat f, const uint8_t *d, size_t n) {
    outFormat = f;
    out.append((const char *)d, n);
}

static std::string resolve(const char *base, const char *ref) {
    char buf[HLS_URL_BYTES];
    return hlsResolve(base, ref, buf, sizeof(buf)) ? buf : "(too long)";
}

// One TS packet; payload put after a 4-byte header (and stuffing to 188)
static std::string tsPacket(int pid, bool start, int cc, const std::string &payload) {
    std::string p(188, '\xff');
    p[0] = 0x47;
    p[1] = (start ? 0x40 : 0) | (pid >> 8);
    p[2] = pid & 0xFF;
    int stuff = 184 - (int)payload.size();
    if (stuff > 0) {                      // adaptation field for the padding
        p[3] = 0x30 | (cc & 15);
        p[4] = stuff - 1;
        if (stuff > 1) p[5] = 0;
        memcpy(&p[4 + stuff], payload.data(), payload.size());
    } else {
        p[3] = 0x10 | (cc & 15);
        memcpy(&p[4], payload.data(), 184);
    }
    return p;
}

static void unit() {
    printf("resolve\n");
    CHECK(resolve("http://ngcdn001.cnr.cn/live/yyzs/index.m3u8", "371581.ts") ==
          "http://ngcdn001.cnr.cn/live/yyzs/371581.ts");
    CHECK(resolve("http://sk.cri.cn/hyhq.m3u8", "hyhq-1796732514.ts?txspiseq=1018") ==
          "http://sk.cri.cn/hyhq-1796732514.ts?txspiseq=1018");
    CHECK(resolve("http://a.b/x/y/list.m3u8?token=9", "seg.ts") == "http://a.b/x/y/seg.ts");
    CHECK(resolve("http://a.b/x/y/list.m3u8?token=9/z", "seg.ts") == "http://a.b/x/y/seg.ts");
    CHECK(resolve("http://a.b/x/y/list.m3u8", "/abs/seg.ts?k=1") == "http://a.b/abs/seg.ts?k=1");
    CHECK(resolve("http://a.b:8080/x/list.m3u8", "../seg.ts") == "http://a.b:8080/seg.ts");
    CHECK(resolve("http://a.b/x/y/list.m3u8", "./z/../seg.ts") == "http://a.b/x/y/seg.ts");
    CHECK(resolve("http://a.b/x/list.m3u8", "../../../seg.ts") == "http://a.b/seg.ts");
    CHECK(resolve("http://a.b/x/list.m3u8", "//c.d/seg.ts") == "http://c.d/seg.ts");
    CHECK(resolve("http://a.b/x/list.m3u8", "HTTP://e.f/s.ts") == "HTTP://e.f/s.ts");
    CHECK(resolve("http://a.b", "s.ts") == "http://a.b/s.ts");
    CHECK(resolve("http://a.b?q=1", "s.ts") == "http://a.b/s.ts");
    CHECK(resolve("http://a.b/x/list.m3u8", "?v=2") == "http://a.b/x/list.m3u8?v=2");
    CHECK(resolve("http://a.b/x/list.m3u8", std::string(300, 'a').c_str()) == "(too long)");
    CHECK(hlsIsPlaylist("http://x/y/index.M3U8?t=1", nullptr));
    CHECK(hlsIsPlaylist("http://x/y", "application/vnd.apple.mpegurl"));
    CHECK(hlsIsPlaylist("http://x/y", "audio/x-mpegURL"));
    CHECK(hlsIsPlaylist("http://x/y", "application/x-mpegURL"));
    CHECK(hlsIsPlaylist("http://x/y", "audio/mpegurl"));
    CHECK(!hlsIsPlaylist("http://x/y.mp3?a=.m3u8x", "audio/mpeg"));   // ".m3u8" in the query: no
    CHECK(!hlsIsPlaylist("http://x/stream", "audio/mpeg"));

    printf("playlist\n");
    HlsPlaylist p;
    parse(p, "http://h/live/a.m3u8",
          "\xEF\xBB\xBF#EXTM3U\r\n#EXT-X-VERSION:3\r\n#EXT-X-TARGETDURATION:10\r\n"
          "#EXT-X-MEDIA-SEQUENCE:100\r\n#EXTINF:10.0,\r\n100.ts\r\n#EXTINF:9.5,Song - Name\r\n101.ts\r\n"
          "#EXT-X-DISCONTINUITY\r\n#EXTINF:10,\r\n  /b/102.ts  \r\n");
    CHECK(p.ok() && !p.master() && p.count() == 3 && p.target() == 10);
    CHECK(p.at(0).seq == 100 && p.lastSeq() == 102);
    CHECK(!strcmp(p.at(1).title, "Song - Name") && p.at(1).duration == 9.5f);
    CHECK(p.at(2).discontinuity && !p.at(1).discontinuity);
    CHECK(!strcmp(p.at(2).url, "http://h/b/102.ts"));
    std::string many = "#EXTM3U\n#EXT-X-TARGETDURATION:5\n#EXT-X-MEDIA-SEQUENCE:7\n";
    for (int i = 0; i < 50; i++) many += "#EXTINF:5,\nseg" + std::to_string(7 + i) + ".ts\n";
    parse(p, "http://h/x.m3u8", many);
    CHECK(p.count() == HLS_MAX_SEGMENTS && p.lastSeq() == 56 && p.at(0).seq == 57 - HLS_MAX_SEGMENTS);
    CHECK(!strcmp(p.at(p.count() - 1).url, "http://h/seg56.ts"));
    parse(p, "http://h/master.m3u8",
          "#EXTM3U\n#EXT-X-STREAM-INF:BANDWIDTH=128000,CODECS=\"mp4a.40.2\"\nhi/a.m3u8\n"
          "#EXT-X-STREAM-INF:AVERAGE-BANDWIDTH=1,BANDWIDTH=800000,CODECS=\"avc1.4d401f,mp4a.40.2\",RESOLUTION=640x360\nvid.m3u8\n"
          "#EXT-X-STREAM-INF:BANDWIDTH=48000,CODECS=\"mp4a.40.5\"\nlo/a.m3u8\n");
    CHECK(p.ok() && p.master() && !strcmp(p.variant(), "http://h/lo/a.m3u8"));
    parse(p, "http://h/master.m3u8",
          "#EXTM3U\n#EXT-X-MEDIA:TYPE=AUDIO,GROUP-ID=\"a\",NAME=\"x, y\",URI=\"aud/list.m3u8\"\n"
          "#EXT-X-STREAM-INF:BANDWIDTH=800000,RESOLUTION=640x360\nvid.m3u8\n");
    CHECK(p.master() && !strcmp(p.variant(), "http://h/aud/list.m3u8"));
    parse(p, "http://h/a.m3u8", "#EXTM3U\n#EXT-X-TARGETDURATION:4\n#EXT-X-MAP:URI=\"init.mp4\"\n#EXTINF:4,\na.m4s\n");
    CHECK(p.unsupported());
    parse(p, "http://h/a.m3u8", "#EXTM3U\n#EXT-X-TARGETDURATION:4\n#EXT-X-KEY:METHOD=AES-128,URI=\"k\"\n#EXTINF:4,\na.ts\n");
    CHECK(p.unsupported());
    parse(p, "http://h/a.m3u", "#EXTM3U\n#EXTINF:-1,Some Radio\nhttp://h/stream.mp3\n");
    CHECK(!p.ok());                       // a plain .m3u, not HLS
    parse(p, "http://h/a.m3u8", "<html>404</html>\n");
    CHECK(!p.ok());

    printf("tracker\n");
    auto media = [](uint64_t first, int n) {
        std::string s = "#EXTM3U\n#EXT-X-TARGETDURATION:10\n#EXT-X-MEDIA-SEQUENCE:" + std::to_string(first) + "\n";
        for (int i = 0; i < n; i++) s += "#EXTINF:10,\n" + std::to_string(first + i) + ".ts\n";
        return s;
    };
    HlsTracker t;
    bool jumped = false;
    parse(p, "http://h/a.m3u8", media(100, 6));
    int i = t.next(p, jumped);
    CHECK(i == 3 && p.at(i).seq == 103 && !jumped);   // 3 from the newest
    std::vector<uint64_t> got;
    while ((i = t.next(p, jumped)) >= 0) { got.push_back(p.at(i).seq); t.done(p.at(i).seq); }
    CHECK(got == std::vector<uint64_t>({103, 104, 105}));
    parse(p, "http://h/a.m3u8", media(100, 6));        // same again: nothing new
    CHECK(t.next(p, jumped) == -1 && !jumped);
    parse(p, "http://h/a.m3u8", media(102, 6));        // two new ones
    got.clear();
    while ((i = t.next(p, jumped)) >= 0) { got.push_back(p.at(i).seq); t.done(p.at(i).seq); }
    CHECK(got == std::vector<uint64_t>({106, 107}) && !jumped);
    parse(p, "http://h/a.m3u8", media(101, 6));        // an older copy from a cache
    CHECK(t.next(p, jumped) == -1 && !jumped);
    parse(p, "http://h/a.m3u8", media(110, 6));        // fell behind: 108, 109 gone
    i = t.next(p, jumped);
    CHECK(jumped && p.at(i).seq == 110);
    t.done(110);
    jumped = false;
    parse(p, "http://h/a.m3u8", media(5, 6));          // restarted from 5
    i = t.next(p, jumped);
    CHECK(jumped && i >= 0 && p.at(i).seq == 8);
    t.done(8);
    jumped = false;
    parse(p, "http://h/a.m3u8", media(9000, 6));       // jumped far ahead
    i = t.next(p, jumped);
    CHECK(jumped && p.at(i).seq == 9003);
    t.reset();
    jumped = false;
    parse(p, "http://h/a.m3u8", media(50, 2));         // fewer than 3
    i = t.next(p, jumped);
    CHECK(i == 0 && p.at(i).seq == 50);

    printf("demux\n");
    HlsDemux d;
    // A raw MP3 segment with an ID3 tag (and a footer) in front
    std::string id3 = std::string("ID3\x04\x00\x10\x00\x00\x00\x05", 10) + "abcde" + std::string(10, 'F');
    std::string mp3 = std::string("\xFF\xFB\x90\x64", 4) + std::string(400, '\x11');
    out.clear();
    d.begin(collect, nullptr);
    std::string seg = id3 + mp3;
    for (size_t k = 0; k < seg.size(); k += 7) CHECK(d.feed((const uint8_t *)seg.data() + k, std::min<size_t>(7, seg.size() - k)));
    CHECK(out == mp3 && outFormat == HLS_MP3);
    // Raw ADTS with no tag, after a few bytes of rubbish
    std::string adts = std::string("\xFF\xF1\x50\x80\x02\x1F\xFC", 7) + std::string(300, '\x22');
    out.clear();
    d.segment(false);
    std::string junk = std::string("\x00\x01\xFF\x02", 4) + adts;
    CHECK(d.feed((const uint8_t *)junk.data(), junk.size()));
    CHECK(out == adts && outFormat == HLS_AAC);
    // MPEG-TS: PAT, PMT (a video stream first, then ADTS AAC on PID 0x101),
    // then a PES split over packets, a duplicate packet, and a lost one
    std::string pat = std::string("\x00\x00\xB0\x0D\x00\x01\xC1\x00\x00\x00\x01\xF0\x00", 13) + "CRC!";
    std::string pmt = std::string("\x00\x02\xB0\x17\x00\x01\xC1\x00\x00\xE1\x00\xF0\x00"
                                  "\x1B\xE1\x00\xF0\x00"
                                  "\x0F\xE1\x01\xF0\x00", 23) + "CRC!";
    std::string pes = std::string("\x00\x00\x01\xC0\x00\x00\x80\x80\x05\x21\x00\x01\x00\x01", 14);
    std::string es(500, 0);
    for (size_t k = 0; k < es.size(); k++) es[k] = (char)(k * 7 + 3);
    std::string ts = tsPacket(0, true, 0, pat) + tsPacket(0x1000, true, 0, pmt);
    std::string first = pes + es.substr(0, 170);
    ts += tsPacket(0x101, true, 0, first);
    ts += tsPacket(0x100, true, 0, "video!");                     // not ours
    ts += tsPacket(0x101, false, 1, es.substr(170, 184));
    ts += tsPacket(0x101, false, 1, es.substr(170, 184));          // the same, sent twice
    ts += tsPacket(0x101, false, 2, es.substr(354, 146));
    out.clear();
    d.segment(true);
    for (size_t k = 0; k < ts.size(); k += 61) CHECK(d.feed((const uint8_t *)ts.data() + k, std::min<size_t>(61, ts.size() - k)));
    CHECK(out == es && outFormat == HLS_AAC && d.lost() == 0);
    // Next segment: no PAT / PMT again, continues; a packet lost (cc 3 -> 5)
    std::string ts2 = tsPacket(0x101, true, 3, pes + es.substr(0, 100)) + std::string("\x12\x34", 2) +  // out of step
                      tsPacket(0x101, false, 5, es.substr(100, 50));
    out.clear();
    d.segment(false);
    CHECK(d.feed((const uint8_t *)ts2.data(), ts2.size()));
    CHECK(out == es.substr(0, 150) && d.lost() == 1);
    // LATM AAC: not supported, said so
    std::string pmtLatm = pmt;
    pmtLatm[18] = 0x11;
    std::string bad = tsPacket(0, true, 0, pat) + tsPacket(0x1000, true, 0, pmtLatm);
    d.segment(true);
    CHECK(!d.feed((const uint8_t *)bad.data(), bad.size()) && strstr(d.error(), "LATM"));
    // Nothing playable at all
    std::string html(70000, 'x');
    d.segment(true);
    CHECK(!d.feed((const uint8_t *)html.data(), html.size()));

    printf(failures ? "unit: %d FAILED\n" : "unit: all passed\n", failures);
}

// ── Playing real stations ────────────────────────────────────────────────────

struct Fetched {
    std::string body, url, type;
    int status = 0;
};

// curl, HTTP/1.0 and redirects like the radio; false if it did not work
static bool fetch(const std::string &url, Fetched &f) {
    if (url.find('\'') != std::string::npos || url.compare(0, 7, "http://")) return false;
    char tmp[] = "/tmp/hls_test_XXXXXX";
    int fd = mkstemp(tmp);
    if (fd < 0) return false;
    close(fd);
    std::string cmd = "curl -sS -0 -L --max-redirs 5 -m 25 -A JogDeck-Radio/1.0 -o " + std::string(tmp) +
                      " -w '%{url_effective}\\n%{content_type}\\n%{http_code}\\n' '" + url + "'";
    FILE *pipe = popen(cmd.c_str(), "r");
    char line[1024];
    std::vector<std::string> w;
    while (pipe && fgets(line, sizeof(line), pipe)) {
        line[strcspn(line, "\n")] = 0;
        w.push_back(line);
    }
    int exit = pipe ? pclose(pipe) : -1;      // not 0: it broke off (a timeout, say)
    FILE *in = fopen(tmp, "rb");
    f.body.clear();
    if (in) {
        char buf[65536];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), in)) > 0) f.body.append(buf, n);
        fclose(in);
    }
    unlink(tmp);
    if (w.size() < 3) return false;
    f.url = w[0];
    f.type = w[1];
    f.status = atoi(w[2].c_str());
    return exit == 0 && f.status == 200;
}

struct Run {
    FILE *es = nullptr;
    HlsFormat format = HLS_UNKNOWN;
    int formats = 0;                      // format changes
    uint64_t bytes = 0;
};
static void toFile(void *ctx, HlsFormat f, const uint8_t *d, size_t n) {
    Run &r = *(Run *)ctx;
    if (f != r.format) { r.format = f; r.formats++; }
    fwrite(d, 1, n, r.es);
    r.bytes += n;
}

#ifdef HELIX
// Decode like the radio's sound task: find a frame, decode, skip a byte on a bad one
static void decode(const std::string &path, HlsFormat f, double &seconds, int &frames, int &bad, int &rate, int &chans) {
    FILE *in = fopen(path.c_str(), "rb");
    std::string data;
    char buf[65536];
    size_t n;
    while (in && (n = fread(buf, 1, sizeof(buf), in)) > 0) data.append(buf, n);
    if (in) fclose(in);
    HAACDecoder aac = f == HLS_AAC ? AACInitDecoder() : nullptr;
    HMP3Decoder mp3 = f == HLS_MP3 ? MP3InitDecoder() : nullptr;
    static short pcm[2048 * 2];
    seconds = 0;
    frames = bad = rate = chans = 0;
    size_t at = 0;
    while (at < data.size()) {
        int left = (int)std::min<size_t>(4096, data.size() - at);
        uint8_t *p = (uint8_t *)&data[at];
        int sync = aac ? AACFindSyncWord(p, left) : MP3FindSyncWord(p, left);
        if (sync < 0) { at += left; continue; }
        at += sync;
        p += sync;
        left -= sync;
        uint8_t *q = p;
        int err = aac ? AACDecode(aac, &q, &left, pcm) : MP3Decode(mp3, &q, &left, pcm, 0);
        if (err == ERR_MP3_MAINDATA_UNDERFLOW && !aac) { at += q - p; continue; }   // the first frame
        if (err) {
            if (at + 4096 >= data.size()) break;   // the cut-off last frame
            bad++;
            at++;
            continue;
        }
        at += q - p;
        int samps, r;
        if (aac) {
            AACFrameInfo i;
            AACGetLastFrameInfo(aac, &i);
            samps = i.outputSamps / (i.nChans ? i.nChans : 1); r = i.sampRateOut; chans = i.nChans;
        } else {
            MP3FrameInfo i;
            MP3GetLastFrameInfo(mp3, &i);
            samps = i.outputSamps / (i.nChans ? i.nChans : 1); r = i.samprate; chans = i.nChans;
        }
        if (r) { seconds += (double)samps / r; rate = r; }
        frames++;
    }
    if (aac) AACFreeDecoder(aac);
    if (mp3) MP3FreeDecoder(mp3);
}
#endif

static int live(double seconds, const std::string &base, const std::vector<std::string> &urls) {
    static HlsPlaylist list;              // one of each, used again for every station, like the radio
    HlsTracker track;
    HlsDemux demux;
    int bad = 0, station = 0;
    uint32_t rnd = 1;
    for (auto &start : urls) {
        station++;
        Run run;
        std::string path = base + "-" + std::to_string(station) + ".es";
        run.es = fopen(path.c_str(), "wb");
        demux.begin(toFile, &run);
        track.reset();
        printf("== %d %s\n", station, start.c_str());
        Fetched f;
        bool okList = fetch(start, f);
        bool hls = okList && (hlsIsPlaylist(f.url.c_str(), f.type.c_str()) || (!f.body.empty() && f.body[0] == '#'));
        if (!hls) {
            printf("   FAIL: not an HLS playlist (%d %s)\n", f.status, f.type.c_str());
            fclose(run.es);
            bad++;
            continue;
        }
        std::string playlist = start;
        parse(list, f.url.c_str(), f.body);
        for (int hop = 0; list.ok() && list.master() && hop < 3; hop++) {
            playlist = list.variant();
            printf("   master playlist: playing %s\n", playlist.c_str());
            if (!fetch(playlist, f)) break;
            parse(list, f.url.c_str(), f.body);
        }
        if (!list.ok() || list.unsupported()) {
            printf("   FAIL: %s\n", list.unsupported() ? "fMP4 or encrypted" : "not a playlist we can use");
            fclose(run.es);
            bad++;
            continue;
        }
        double t0 = now(), extinf = 0, playAt = 0, minAhead = 1e9, lastNew = t0;
        int segments = 0, errors = 0, worst = 0, reloads = 1, jumps = 0, repeats = 0, gaps = 0;
        uint64_t prevSeq = 0, tsBytes = 0;
        std::string titles;
        bool failed = false;
        while (now() - t0 < seconds && !failed) {
            double reloadAt = now() + std::max(1.0, list.target() / 2.0);
            bool jumped = false;
            int i;
            while ((i = track.next(list, jumped)) >= 0 && now() - t0 < seconds) {
                HlsSegment s = list.at(i);
                // Seconds of sound in hand when this download starts, if it
                // had started playing with 6 s in hand (the radio's HLS_START_S)
                if (playAt) minAhead = std::min(minAhead, extinf - (now() - playAt));
                bool ok = false;
                for (int t = 0; t < 2 && !ok; t++) {
                    ok = fetch(s.url, f);
                    if (!ok) printf("   segment %llu: %d, %s\n", (unsigned long long)s.seq, f.status, t ? "skipped" : "again");
                }
                if (ok) {
                    demux.segment(jumped || s.discontinuity);
                    size_t at = 0;
                    while (at < f.body.size() && ok) {        // in pieces, as from Wi-Fi
                        rnd = rnd * 1664525 + 1013904223;
                        size_t k = rnd >> 20 & 1 ? 1 + (rnd >> 8) % 4096 : 1 + (rnd >> 8) % 300;
                        k = std::min(k, f.body.size() - at);
                        ok = demux.feed((const uint8_t *)f.body.data() + at, k);
                        at += k;
                    }
                    if (!ok) { printf("   FAIL: %s\n", demux.error()); failed = true; }
                }
                if (prevSeq && s.seq == prevSeq) repeats++;
                if (prevSeq && s.seq > prevSeq + 1) gaps += (int)(s.seq - prevSeq - 1);
                if (jumped) jumps++;
                prevSeq = s.seq;
                track.done(s.seq);
                jumped = !ok;
                if (ok) {
                    segments++;
                    errors = 0;
                    extinf += s.duration;
                    tsBytes += f.body.size();
                    lastNew = now();
                    if (s.title[0] && titles.find(s.title) == std::string::npos) titles += std::string(s.title) + "; ";
                    if (!playAt && extinf >= 6) playAt = now();
                } else if (++errors >= 4) { printf("   FAIL: 4 errors in a row\n"); failed = true; }
                worst = std::max(worst, errors);
            }
            if (list.endList()) break;
            if (now() - lastNew > std::max(15.0, 3.0 * list.target())) {
                printf("   no new segment for %.0f s\n", now() - lastNew);
                lastNew = now();
                if (++errors >= 4) { printf("   FAIL: stalled\n"); failed = true; }
            }
            while (now() < reloadAt && now() - t0 < seconds) usleep(50000);
            if (now() - t0 >= seconds) break;
            reloads++;
            bool okReload = fetch(playlist, f);
            if (okReload) parse(list, f.url.c_str(), f.body);
            if (!okReload || !list.ok()) {
                printf("   playlist reload failed (%d)\n", f.status);
                if (++errors >= 4) { printf("   FAIL: playlist gone\n"); failed = true; }
                usleep(1000000);
            }
        }
        fclose(run.es);
        std::string named = base + "-" + std::to_string(station) + (run.format == HLS_MP3 ? ".mp3" : ".aac");
        rename(path.c_str(), named.c_str());
        double wall = now() - t0;
        printf("   %s, %d segments (%.1f s of sound in %.1f s), %d playlist loads, %.0f kbit/s as sent, "
               "%llu bytes of sound, TS packets lost %u\n",
               run.format == HLS_MP3 ? "MP3" : run.format == HLS_AAC ? "AAC" : "no sound", segments, extinf, wall,
               reloads, extinf > 0 ? tsBytes * 8 / extinf / 1000 : 0.0, (unsigned long long)run.bytes, demux.lost());
        printf("   order: %d repeated, %d skipped, %d jumps; worst errors in a row %d; least sound in hand %.1f s%s\n",
               repeats, gaps, jumps, worst, playAt ? minAhead : 0.0, playAt ? "" : " (never started)");
        if (!titles.empty()) printf("   titles: %s\n", titles.c_str());
        bool pass = !failed && segments > 0 && repeats == 0 && gaps == 0 && run.formats == 1;
#ifdef HELIX
        double secs;
        int frames, badFrames, rate, chans;
        decode(named, run.format, secs, frames, badFrames, rate, chans);
        printf("   Helix: %d frames, %.1f s of sound at %d Hz, %d channels, %d bad frames\n", frames, secs, rate, chans,
               badFrames);
        // The sound must be all there: within one segment's length of what the playlist said
        pass = pass && badFrames == 0 && secs > extinf - list.target() - 1 && secs < extinf + 1;
#endif
        printf("   %s -> %s\n", pass ? "PASS" : "FAIL", named.c_str());
        if (!pass) bad++;
    }
    return bad;
}

int main(int argc, char **argv) {
    if (argc >= 2 && !strcmp(argv[1], "unit")) {
        unit();
        return failures ? 1 : 0;
    }
    if (argc >= 4 && !strcmp(argv[1], "file")) {
        Run run;
        run.es = fopen(argv[2], "wb");
        HlsDemux d;
        d.begin(toFile, &run);
        for (int i = 3; i < argc; i++) {
            FILE *in = fopen(argv[i], "rb");
            if (!in) continue;
            d.segment(false);
            uint8_t buf[4096];
            size_t n;
            while ((n = fread(buf, 1, sizeof(buf), in)) > 0)
                if (!d.feed(buf, n)) { printf("%s: %s\n", argv[i], d.error()); break; }
            fclose(in);
        }
        fclose(run.es);
        printf("%s, %llu bytes, TS packets %u, lost %u\n", run.format == HLS_MP3 ? "MP3" : run.format == HLS_AAC ? "AAC" : "?",
               (unsigned long long)run.bytes, d.packets(), d.lost());
        return 0;
    }
    if (argc >= 5 && !strcmp(argv[1], "live")) {
        std::vector<std::string> urls(argv + 4, argv + argc);
        return live(atof(argv[2]), argv[3], urls);
    }
    printf("hls_test unit | file out.es seg... | live seconds out url...\n");
    return 2;
}
