// SEQTRAK display for the ESP32-2432S028R ("Cheap Yellow Display"). Connects over Bluetooth LE MIDI.
#include <Arduino.h>
#define LGFX_USE_V1
#define LGFX_ESP32_2432S028
#include <LovyanGFX.hpp>
#include <LGFX_AUTODETECT.hpp>
#include <NimBLEDevice.h>
#include <Preferences.h>
#include <freertos/message_buffer.h>
#include "seqtrak.h"
#include "ui.h"

static const NimBLEUUID MIDI_SERVICE("03B80E5A-EDE8-4B33-A751-6CE34EC4C700");
static const NimBLEUUID MIDI_IO("7772E5DB-3868-4112-A1A9-F2669D106BF3");

static LGFX autoLcd;                              // tells the two versions of this board apart (ILI9341 or ST7789)
static lgfx::LGFX_Device* lcd = &autoLcd;
static LGFX_Sprite band;
static Seqtrak seq;
static Ui ui;
static Preferences prefs;
static BleMidiDecoder decoder;

static MessageBufferHandle_t inbox;                     // filled by the Bluetooth task, emptied by loop()
static volatile bool overrun = false, lost = false, found = false;
static NimBLEAddress target;
static NimBLEClient* client = nullptr;
static NimBLERemoteCharacteristic* io = nullptr;
static Link link_ = L_SEARCH;

class ScanEvents : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice* d) override {
    if (found) return;
    std::string n = d->getName();
    if (strncasecmp(n.c_str(), "SEQTRAK", 7)) return;
    target = d->getAddress();
    found = true;
    NimBLEDevice::getScan()->stop();
  }
} scanEvents;

class ClientEvents : public NimBLEClientCallbacks {
  void onDisconnect(NimBLEClient*, int reason) override { Serial.printf("disconnected, reason %d\n", reason); lost = true; }
} clientEvents;

static void onNotify(NimBLERemoteCharacteristic*, uint8_t* data, size_t n, bool) {
  if (n && xMessageBufferSend(inbox, data, n, 0) != n) overrun = true;
}

static bool sendSysex(const uint8_t* d, size_t n, void*) {
  uint8_t f[20];
  size_t len = bleMidiEncodeSysex(d, n, millis(), f, sizeof f);
  return io && len && io->writeValue(f, len, false);
}

static void search() {
  found = false; link_ = L_SEARCH;
  NimBLEDevice::getScan()->start(0, false, true);
}

static bool openMidi() {
  auto* s = client->getService(MIDI_SERVICE);
  io = s ? s->getCharacteristic(MIDI_IO) : nullptr;
  if (!io || !io->canNotify()) { Serial.println("no MIDI service"); return false; }
  if (io->subscribe(true, onNotify)) return true;
  Serial.println("subscribe refused, trying to pair");
  return client->secureConnection() && io->subscribe(true, onNotify);
}

static void connectNow() {
  Serial.printf("connecting to %s\n", target.toString().c_str());
  if (!client) {
    client = NimBLEDevice::createClient();
    client->setClientCallbacks(&clientEvents, false);
    client->setConnectionParams(6, 12, 0, 400);   // 7.5 to 15 ms between exchanges
    client->setConnectTimeout(8000);
  }
  decoder.reset(); xMessageBufferReset(inbox); lost = false; overrun = false;
  if (client->connect(target) && openMidi()) {
    Serial.printf("connected, packets of up to %d bytes\n", client->getMTU() - 3);
    link_ = L_WAIT;
    seq.connected(millis());
    return;
  }
  Serial.println("connection failed");
  io = nullptr;
  if (client->isConnected()) client->disconnect();
  delay(300);
  lost = false;
  search();
}

// Used only if the screen does not identify itself: the usual ILI9341 version, set up by hand.
static lgfx::LGFX_Device* plainLcd() {
  auto* bus = new lgfx::Bus_SPI();
  { auto c = bus->config(); c.spi_host = HSPI_HOST; c.spi_mode = 0; c.freq_write = 40000000; c.freq_read = 16000000; c.spi_3wire = false;
    c.use_lock = true; c.dma_channel = 0; c.pin_sclk = 14; c.pin_mosi = 13; c.pin_miso = 12; c.pin_dc = 2; bus->config(c); }
  auto* light = new lgfx::Light_PWM();
  { auto c = light->config(); c.pin_bl = 21; c.freq = 12000; c.pwm_channel = 7; light->config(c); }
  auto* touch = new lgfx::Touch_XPT2046();
  { auto c = touch->config(); c.x_min = 300; c.x_max = 3900; c.y_min = 3700; c.y_max = 200; c.pin_int = -1; c.bus_shared = false;
    c.spi_host = -1; c.pin_sclk = 25; c.pin_mosi = 32; c.pin_miso = 39; c.pin_cs = 33; touch->config(c); }
  auto* panel = new lgfx::Panel_ILI9341();
  { auto c = panel->config(); c.pin_cs = 15; c.pin_rst = -1; c.pin_busy = -1; c.offset_rotation = 2; c.bus_shared = false; panel->config(c); }
  panel->setBus(bus); panel->setLight(light); panel->setTouch(touch);
  auto* d = new lgfx::LGFX_Device();
  d->setPanel(panel);
  d->init();
  return d;
}

static void redraw(bool force = false) {
  ui.draw(seq, link_, millis(), force, band, [](int, int y, int h) {
    lcd->setClipRect(0, y, Ui::W, h);
    band.pushSprite(lcd, 0, y);
    lcd->clearClipRect();
  });
}

void setup() {
  Serial.begin(115200);
  if (!lcd->init() || !lcd->width()) { Serial.println("screen not recognised, assuming ILI9341"); lcd = plainLcd(); }
  lcd->setRotation(lcd->width() < lcd->height() ? 1 : 0);
  lcd->setBrightness(200);
  lcd->fillScreen(TFT_BLACK);
  band.setColorDepth(16);
  if (!band.createSprite(Ui::W, Ui::BAND_H)) Serial.println("no memory for the screen buffer");
  inbox = xMessageBufferCreate(8192);
  seq.begin(sendSysex, nullptr);
  prefs.begin("seqtrak");
  seq.setMapMode(prefs.getInt("keymap", -1));
  redraw(true);
#ifndef NO_RADIO   // the emulator has no Bluetooth
  NimBLEDevice::init("SEQTRAK display");
  NimBLEDevice::setSecurityAuth(true, false, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  auto* scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(&scanEvents, false);
  scan->setActiveScan(true);
  scan->setInterval(100); scan->setWindow(80);
  search();
#endif
  Serial.printf("ready, screen %dx%d, free memory %u\n", (int)lcd->width(), (int)lcd->height(), (unsigned)ESP.getFreeHeap());
}

static void touch(uint32_t now) {
  static uint32_t next = 0;
  if ((int32_t)(now - next) < 0) return;
  next = now + 25;
  int32_t x = 0, y = 0;
  bool t = lcd->getTouch(&x, &y);
  if (link_ == L_READY) ui.touch(seq, t, x, y, now);
}

void loop() {
  uint32_t now = millis();
  if (lost) {
    lost = false; io = nullptr;
    seq.disconnected();
    search();
  } else if (link_ == L_SEARCH && found) {
    link_ = L_CONNECT;
    redraw();
    connectNow();
  }
  if (link_ == L_WAIT && seq.answers()) link_ = L_READY;
  if (overrun) { overrun = false; decoder.reset(); Serial.println("incoming data lost"); }
  static uint8_t packet[512];
  size_t got;
  seq.run(now);
  while ((got = xMessageBufferReceive(inbox, packet, sizeof packet, 0)) > 0) decoder.packet(packet, got, seq);
  touch(now);
  static int pads = 0, keymap = seq.mapMode();
  if (seq.padMode() != pads) { pads = seq.padMode(); Serial.printf("drum keys: mode %d\n", pads); }
  if (seq.mapMode() != keymap) { keymap = seq.mapMode(); prefs.putInt("keymap", keymap); Serial.printf("category keys are mode %d\n", keymap); }
  static SaveState sv = SV_NONE;
  if (seq.saving() != sv) { sv = seq.saving(); Serial.printf("save: state %d %s\n", sv, seq.saveNote()); }
  static uint32_t frame = 0, report = 0;
  if (now - frame >= 33) { frame = now; redraw(); }
  if (now - report >= 5000) {
    report = now;
    Serial.printf("link %d, track %s, page %d, asked %u, answered %u, free %u\n", link_, Seqtrak::partName(seq.part()), seq.page() + 1,
                  (unsigned)seq.requests(), (unsigned)seq.replies(), (unsigned)ESP.getFreeHeap());
  }
  delay(1);
}
