// The stations on the dial.
//
// These are the ones it starts with. Change them on the settings page
// (http://jogdeck.local), one card per station, or paste many at once in the
// "Add many stations at once" box, one a line:
//
//     NAME | GENRE | http://stream...
//     NAME | http://stream...                  (no genre)
//
// The names on the screen are our own; each one plays a real, free station
// with an open stream over plain http:// (https is not supported): MP3, or
// AAC / HE-AAC. Prefer 64 kbit/s AAC: it sounds about as good as 128 kbit/s
// MP3 and arrives without breaks even from a server far away, where an ESP32
// receives not much more than 100 kbit/s.
//
// HLS links work too: an http:// address of a .m3u8 playlist, the way the
// stations of mainland China send (CNR, CRI and the provinces), e.g.
//
//     音乐之声 | MUSIC | http://ngcdn001.cnr.cn/live/yyzs/index.m3u8
//
// Its pieces may be MPEG-TS (with AAC or MP3 inside), or plain MP3 or AAC.
// Many of these send 200 - 320 kbit/s, so they need good Wi-Fi and a server
// not too far away.
//
// Names (and song titles) may be in Chinese: the screen has a font with every
// GB2312 character and the common Traditional ones. A name is up to 48 bytes:
// 48 letters, or 16 Chinese characters (3 bytes each in UTF-8).
//
// The genre picks the colour: JAZZ, ELECTRONIC, LOFI, AMBIENT, SOUL,
// CLASSICAL, DISCO, COUNTRY or NEWS (song titles are not shown for NEWS).
// Any other genre gets one of these colours, always the same for one name.
#pragma once
#include <stdint.h>
#include <string.h>

#define MAX_STATIONS 30
#define NAME_BYTES   48      // a name: 48 bytes, e.g. 48 letters or 16 Chinese characters

static const char DEFAULT_STATIONS[] =
    "ORBIT LOUNGE | ELECTRONIC | http://ice1.somafm.com/beatblender-64-aac\n"
    "PAPER MOON RADIO | LOFI | http://stream.laut.fm/lofi\n"
    "CITY DESK NEWS | NEWS | http://stream.live.vc.bbcmedia.co.uk/bbc_world_service\n"
    "HARBOR LIGHTS | AMBIENT | http://ice1.somafm.com/groovesalad-64-aac\n"
    "KITCHEN SOUL | SOUL | http://ice1.somafm.com/7soul-64-aac\n"
    "NIGHT OWL JAZZ | JAZZ | http://ice1.somafm.com/sonicuniverse-64-aac\n"
    "NORTH WIND CLASSICAL | CLASSICAL | http://stream.laut.fm/klassik\n"
    "VELVET DISCO | DISCO | http://stream.laut.fm/discofox\n"
    "STATIC GARDEN | LOFI | http://ice1.somafm.com/fluid-64-aac\n"
    "DEEP CURRENT | ELECTRONIC | http://ice1.somafm.com/deepspaceone-64-aac\n"
    "RAINY STEPS | AMBIENT | http://ice1.somafm.com/dronezone-64-aac\n"
    "THE LONG ROAD | COUNTRY | http://ice1.somafm.com/bootliquor-64-aac";

struct Station {
    char     name[NAME_BYTES + 1];   // on the screen, in capitals; UTF-8
    char     genre[16];
    uint32_t color;          // the colour of the genre
    char     url[200];
    bool     titles;         // show the song titles the station sends
};

// The colours of the genres, from the design
static uint32_t genreColor(const char *genre) {
    static const struct { const char *name; uint32_t color; } known[] = {
        {"JAZZ", 0x7CF5D0},    {"ELECTRONIC", 0xA99BFF}, {"LOFI", 0xF5C77C},
        {"AMBIENT", 0x7CC8F5}, {"SOUL", 0xFF9A7A},       {"CLASSICAL", 0xF2E6C8},
        {"DISCO", 0xFF8AD8},   {"COUNTRY", 0xFFD27A},    {"NEWS", 0xDDE8EC},
    };
    for (auto &k : known)
        if (!strcmp(genre, k.name)) return k.color;
    uint32_t h = 0;
    for (const char *s = genre; *s; s++) h = h * 31 + (uint8_t)*s;
    return known[h % 8].color;
}
