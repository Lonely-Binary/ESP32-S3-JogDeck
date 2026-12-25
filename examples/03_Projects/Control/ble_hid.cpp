// ble_hid.cpp - the same keys over Bluetooth: a keyboard, media keys and a
// mouse wheel in one Bluetooth LE HID device. "Just Works" pairing, no PIN.
#include <Arduino.h>
#include "ble_hid.h"
#if ESP_ARDUINO_VERSION_MAJOR >= 4      // core 4.x has a new BLE library
#include <BLE.h>
#else
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEHIDDevice.h>
#include <BLESecurity.h>
#include "host/ble_store.h"
#endif

// Report 1 keyboard, 2 media keys, 3 mouse (wheel only is used)
static const uint8_t REPORT_MAP[] = {
  0x05, 0x01, 0x09, 0x06, 0xA1, 0x01,             // Generic Desktop, Keyboard
  0x85, 0x01,                                     //   Report ID 1
  0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7,             //   modifiers
  0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
  0x95, 0x01, 0x75, 0x08, 0x81, 0x01,             //   reserved byte
  0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x25, 0x65, //   6 keys
  0x05, 0x07, 0x19, 0x00, 0x29, 0x65, 0x81, 0x00,
  0xC0,
  0x05, 0x0C, 0x09, 0x01, 0xA1, 0x01,             // Consumer Control
  0x85, 0x02,                                     //   Report ID 2
  0x15, 0x00, 0x26, 0xFF, 0x03, 0x19, 0x00, 0x2A, 0xFF, 0x03,
  0x75, 0x10, 0x95, 0x01, 0x81, 0x00,             //   one 16-bit usage
  0xC0,
  0x05, 0x01, 0x09, 0x02, 0xA1, 0x01,             // Mouse
  0x85, 0x03,                                     //   Report ID 3
  0x09, 0x01, 0xA1, 0x00,
  0x05, 0x09, 0x19, 0x01, 0x29, 0x03, 0x15, 0x00, 0x25, 0x01,
  0x95, 0x03, 0x75, 0x01, 0x81, 0x02,             //   3 buttons
  0x95, 0x01, 0x75, 0x05, 0x81, 0x01,
  0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x38, //   X, Y, wheel
  0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03, 0x81, 0x06,
  0xC0, 0xC0,
};

static volatile uint16_t subscribed[4];   // per report: did the computer ask for it
static volatile bool connected = false, secured = false;
static volatile uint32_t connectedAt = 0;
static bool started = false;             // all reports registered with the stack

#if ESP_ARDUINO_VERSION_MAJOR >= 4
// ── Core 4.x ─────────────────────────────────────────────────────────────────
static BLEHIDDevice *hid;
static BLECharacteristic keys, media, mouse;

static BLECharacteristic addReport(uint8_t id) {
  BLECharacteristic c = hid->inputReport(id);
  c.onSubscribe([id](BLECharacteristic &, const BLEConnInfo &, uint16_t value) { subscribed[id] = value; });
  return c;
}

void bleBegin(const char *name) {
  BTStatus ok = BLE.begin(name);
  if (!ok) { Serial.printf("Bluetooth did not start: %s\n", ok.toString()); return; }
  BLESecurity security = BLE.getSecurity();
  security.setIOCapability(BLEIOCapability::NoInputNoOutput);   // nothing to type: "Just Works"
  security.setAuthenticationMode(true, false, true);            // bond: it comes back by itself
  // Keys only count once the link is encrypted: before that the computer drops them
  security.onAuthenticationComplete([](const BLEConnInfo &conn, bool) { secured = conn.isEncrypted(); });

  BLEServer server = BLE.createServer();
  server.onConnect([](BLEServer &, const BLEConnInfo &conn) {
    connected = true;
    secured = false;
    connectedAt = millis();
    BLE.getSecurity().startSecurity(conn);   // core 3.x asks for encryption by itself, 4.x does not
  });
  server.onDisconnect([](BLEServer &, const BLEConnInfo &, uint8_t) {   // advertising starts again by itself
    connected = false;
    secured = false;
  });
  hid = new BLEHIDDevice(server);            // also puts the HID service in the advertising
  hid->manufacturer("Lonely Binary");
  hid->pnp(0x02, 0x303A, 0x4A44, 0x0100);
  hid->hidInfo(0x00, 0x01);
  hid->reportMap(REPORT_MAP, sizeof(REPORT_MAP));
  keys = addReport(1);
  media = addReport(2);
  mouse = addReport(3);
  hid->setBatteryLevel(100);
  ok = server.start();
  if (!ok) { Serial.printf("Bluetooth keyboard did not start: %s\n", ok.toString()); return; }
  started = true;

  BLEAdvertising adv = BLE.getAdvertising();
  adv.setAppearance(0x03C1);                 // a keyboard
  adv.setScanResponse(true);
  adv.setInterval(30, 60);                   // ms: found quickly, still light on the battery
  adv.start();
}

bool bleBonded() { return started && !BLE.getSecurity().getBondedDevices().empty(); }

void bleForget() { if (started) BLE.getSecurity().deleteAllBonds(); }

static void send(BLECharacteristic &c, uint8_t *data, size_t n) {
  if (!started || !connected) return;
  c.setValue(data, n);
  c.notify();
}

#else
// ── Core 3.x ─────────────────────────────────────────────────────────────────
// ── A fix for the ESP32 BLE library (core 3.3, NimBLE) ───────────────────────
// BLEService::addCharacteristic() keeps only ONE characteristic per UUID, but a
// HID device needs one Report characteristic (UUID 2A4D) per report. Without
// this, the media and mouse reports never reach the Bluetooth stack and the
// first notify() on them asserts and reboots the board. The lines below put
// the extra reports into the service's list themselves. (Reaching a private
// member through an explicit template instantiation is allowed C++.)
template <typename Tag, typename Tag::type M> struct Expose {
  friend typename Tag::type member(Tag) { return M; }
};
struct ServiceChars { typedef BLECharacteristicMap BLEService::*type; friend type member(ServiceChars); };
template struct Expose<ServiceChars, &BLEService::m_characteristicMap>;

static BLECharacteristic *addReport(BLEHIDDevice *hid, uint8_t id) {
  BLECharacteristic *c = hid->inputReport(id);
  BLEService *svc = hid->hidService();
  (svc->*member(ServiceChars())).setByUUID(c, c->getUUID());   // only for the 2nd report on
  return c;
}

static BLEHIDDevice *hid;

class Subscribe : public BLECharacteristicCallbacks {
 public:
  explicit Subscribe(uint8_t id) : _id(id) {}
  void onSubscribe(BLECharacteristic *, ble_gap_conn_desc *, uint16_t value) override { subscribed[_id] = value; }
 private:
  uint8_t _id;
};
static BLECharacteristic *keys, *media, *mouse;

// Keys only count once the link is encrypted: before that the computer drops them
class Security : public BLESecurityCallbacks {
  bool onSecurityRequest() override { return true; }
  void onAuthenticationComplete(ble_gap_conn_desc *desc) override { secured = desc->sec_state.encrypted; }
  void onAuthenticationComplete(ble_gap_conn_desc *desc, int) override { secured = desc->sec_state.encrypted; }
  uint32_t onPassKeyRequest() override { return 0; }
  void onPassKeyNotify(uint32_t) override {}
  bool onConfirmPIN(uint32_t) override { return true; }
};

class Callbacks : public BLEServerCallbacks {
  void onConnect(BLEServer *) override { connected = true; secured = false; connectedAt = millis(); }
  void onDisconnect(BLEServer *) override {
    connected = false;
    secured = false;
    BLEDevice::startAdvertising();          // ready for the next one
  }
};

void bleBegin(const char *name) {
  BLEDevice::init(name);
  BLESecurity *security = new BLESecurity();
  security->setCapability(ESP_IO_CAP_NONE);       // nothing to type: "Just Works"
  security->setAuthenticationMode(true, false, true);   // bond: it comes back by itself
  BLEDevice::setSecurityCallbacks(new Security());

  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(new Callbacks());
  hid = new BLEHIDDevice(server);
  hid->manufacturer()->setValue("Lonely Binary");
  hid->pnp(0x02, 0x303A, 0x4A44, 0x0100);
  hid->hidInfo(0x00, 0x01);
  hid->reportMap((uint8_t *)REPORT_MAP, sizeof(REPORT_MAP));
  keys = hid->inputReport(1);
  media = addReport(hid, 2);
  mouse = addReport(hid, 3);
  keys->setCallbacks(new Subscribe(1));
  media->setCallbacks(new Subscribe(2));
  mouse->setCallbacks(new Subscribe(3));
  hid->setBatteryLevel(100);
  hid->startServices();
  started = true;

  BLEAdvertising *adv = BLEDevice::getAdvertising();
  adv->setAppearance(0x03C1);                     // a keyboard
  adv->addServiceUUID(hid->hidService()->getUUID());
  adv->setScanResponse(true);
  adv->setMinInterval(0x30);                      // 30 - 60 ms: found quickly, still light on the battery
  adv->setMaxInterval(0x60);
  BLEDevice::startAdvertising();
}

bool bleBonded() {
  int n = 0;
  ble_store_util_count(BLE_STORE_OBJ_TYPE_OUR_SEC, &n);
  return n > 0;
}

void bleForget() { ble_store_clear(); }

static void send(BLECharacteristic *c, uint8_t *data, size_t n) {
  // never notify on a report the stack does not know, or with nobody listening
  if (!c || !started || !connected) return;
  c->setValue(data, n);
  c->notify();
}
#endif

// encrypted, or (should the callback not come) connected for 3 s
bool bleConnected() { return connected && (secured || millis() - connectedAt > 3000); }

void bleStatus(char *out, size_t n) {
  snprintf(out, n, "ble conn %d enc %d subs %u/%u/%u", connected, secured, subscribed[1], subscribed[2], subscribed[3]);
}

void bleKey(uint8_t usage) {
  uint8_t down[8] = {0, 0, usage, 0, 0, 0, 0, 0}, up[8] = {0};
  send(keys, down, 8);
  delay(8);
  send(keys, up, 8);
}

void bleMedia(uint16_t usage) {
  uint8_t down[2] = {(uint8_t)usage, (uint8_t)(usage >> 8)}, up[2] = {0, 0};
  send(media, down, 2);
  delay(8);
  send(media, up, 2);
}

void bleWheel(int8_t notches) {
  uint8_t r[4] = {0, 0, 0, (uint8_t)notches};
  send(mouse, r, 4);
}

void bleBattery(uint8_t percent) {
  if (hid) hid->setBatteryLevel(percent);
}
