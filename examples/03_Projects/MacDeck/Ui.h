// MacDeck's screens (design B, "Phosphor VFD"): plain C++ drawing into the
// 284 x 76 RGB565 frame buffer, so tools/preview.cpp can draw the very same
// screens on a computer and compare them with the design.
//
// Bright parts (the phosphor colours) glow: each frame they are also drawn into
// a small glow layer that is blurred and laid under them.
#pragma once
#include <stdint.h>

#define UI_W 284
#define UI_H 76

enum UiScreen {
  UI_OVERVIEW, UI_CPU, UI_MEMORY, UI_DISK, UI_NETWORK, UI_BATTERY, UI_CONTROLS,   // the pages, in order
  UI_CPU_TOP, UI_MEM_TOP, UI_CONFIRM, UI_ALERT, UI_FIRST, UI_PAIR, UI_ASLEEP, UI_MENU, UI_MESSAGE
};

enum UiAction { A_AWAKE, A_MIC, A_FOCUS, A_LOCK, A_SCREEN, A_SNAP, A_THEME, A_EJECT, A_TRASH, A_COUNT };
enum UiAlert { AL_DISK, AL_MEM, AL_BAT, AL_CPU, AL_BACKUP };

#define UI_HIST 60          // seconds of history kept for the curves

struct UiRow { char name[24]; char value[10]; int bar; };   // bar: 0..100 of the first row

struct UiView {
  int screen = UI_OVERVIEW;
  int page = 0, pageCount = 7;      // the ticks on the right
  bool awake = false, muted = false;   // the status icons, top right
  char mac[24] = "MAC";

  // overview
  int cpu = 0, memPct = 0, memLevel = 0;    // memLevel 0 normal, 1 elevated, 2 critical
  int diskFree = 0;                          // GB
  char netValue[8] = "0", netUnit[4] = "K";  // download, short: "12" "M"
  int battery = -1;                          // -1: no battery (and no battery page)
  uint8_t hCpu[16], hMem[16], hDisk[16], hNet[16], hBat[16];   // the 16 bars, 0..100

  // CPU
  int cores = 0;
  int pCount = 0, eCount = 0;
  uint8_t pLoad[16], eLoad[8];
  uint8_t curve[UI_HIST];          // the last 60 s, oldest first, 0..100
  int curveLen = 0;
  int rollFrom = -1; float roll = 1;   // the big number's roll: old value, progress 0..1

  // memory
  int memPressure = 0;               // 0..100 for the bar
  char memUsed[8] = "0.0", memTotal[8] = "/0G", swap[16] = "SWAP 0.0G";

  // the top-3 lists
  UiRow rows[3];
  int rowCount = 0;

  // disk
  char diskName[24] = "MACINTOSH HD", readSpeed[12] = "0MB/s", writeSpeed[12] = "0MB/s";
  int diskUsedPct = 0;
  char extName[24] = "", extFree[8] = "";
  int extUsedPct = 0;
  bool hasExt = false;

  // network
  char down[8] = "0.0", downUnit[6] = "MB/s", up[16] = "0.0MB/s";
  float downCurve[UI_HIST], upCurve[UI_HIST];
  int netLen = 0;
  int rssi = 0;                      // dBm, 0: not on Wi-Fi
  char total[12] = "0.0GB";

  // battery
  bool charging = false, onPower = false;
  char batTime[20] = "", health[12] = "", cycles[12] = "", temp[16] = "";

  // controls
  int action = 0;
  bool actOn[A_COUNT];               // awake, muted, focus, dark: the switch states
  bool allowed[A_COUNT];
  bool focusReady = true;
  char trashSize[12] = "", drives[12] = "";
  char note[20] = "";                // after an action that failed: why (amber)
  int done = -1;                     // the done animation's frame, -1: none

  // alert
  int alertKind = AL_DISK;
  char alertBig[24] = "", alertSub[40] = "";

  // pairing
  char code[5] = "";                 // "" while waiting for a Mac
  bool pairPressed = false;          // pressed on JogDeck, waiting for the Mac
  bool repair = false;               // from the menu: HOLD = CANCEL

  // MAC ASLEEP
  bool haveTime = false;
  int hh = 0, mm = 0;
  char weekday[4] = "", date[8] = "";

  // menu
  const char *const *items = nullptr;
  const char *values[8] = {};
  int itemCount = 0, sel = 0;
  int brightness = 70;              // the bar on the BRIGHTNESS row

  // a message screen (joining Wi-Fi, ...)
  char msgTitle[24] = "", msgLine1[40] = "", msgLine2[40] = "";
};

bool uiBegin();                                   // false: no memory for the glow layer
void uiDraw(uint16_t *fb, const UiView &v);
extern uint32_t uiTimes[5];   // the last frame in microseconds: clear, glow pass, base pass, blur, top pass
// The QR code for the Helper download page lives in the assets; this draws it
// 76 x 76 at the left, as on the first-use screen.
