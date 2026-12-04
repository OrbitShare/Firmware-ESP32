// Journey partner beacon: an Apple iBeacon advertising the app's one UUID with
// a major/minor per unit. The app (not this board) decides whether to notify.
//
// Serial (115200): show | set major N | set minor N | set power DBM | set kind shop|car
//                  | set code CODE (shop visit code / car code, shown as a QR) | reset
//                  | set measured DBM|auto (the signal a phone gets at 1 m)
//                  | name begin|data HEX|end|clear (the screen's name; tools/set_name.py)
// BOOT button: next TX power level; the LED then blinks the level number (1-5).
#ifndef SCREEN_TEST
#define SCREEN_TEST 0
#endif
#if !SCREEN_TEST
#include <Arduino.h>
#include <NimBLEDevice.h>
#include <Preferences.h>

#ifndef HAS_DISPLAY
#define HAS_DISPLAY 0
#endif
#include "screen.h"

// The Journey app listens for this UUID only. Never change it on a deployed unit.
static const uint8_t kUuid[16] = {0xBF, 0xCE, 0xF9, 0x34, 0x17, 0xAC, 0x43, 0x6D,
                                  0xAA, 0x93, 0x85, 0x3E, 0x92, 0x6C, 0x39, 0x84};
static const char *kUuidText = "BFCEF934-17AC-436D-AA93-853E926C3984";

// TX power levels the button cycles through (dBm).
static const int8_t kLevels[] = {-20, -12, -6, 0, 9};
static const int kLevelCount = sizeof(kLevels) / sizeof(kLevels[0]);

#ifndef BUTTON_PIN
#define BUTTON_PIN 9
#endif
#ifndef LED_PIN
#define LED_PIN -1
#endif
#ifndef LED_ACTIVE_LOW
#define LED_ACTIVE_LOW 0
#endif

struct Settings {
  uint16_t major = 1;
  uint16_t minor = 1;
  int8_t power = -6;   // dBm
  int8_t measured = 0;  // RSSI at 1 m sent to phones; 0 = guess from power
  bool car = false;    // car units default to a short range
  char code[17] = "";  // visit code of the shop (or the car's code): the QR on screen
};

static Settings cfg;
static Preferences prefs;

static void load() {
  prefs.begin("beacon", true);
  cfg.major = prefs.getUShort("major", 1);
  cfg.minor = prefs.getUShort("minor", 1);
  cfg.car = prefs.getBool("car", false);
  cfg.power = prefs.getChar("power", cfg.car ? -20 : -6);
  cfg.measured = prefs.getChar("measured", 0);
  prefs.getString("code", cfg.code, sizeof cfg.code);
  prefs.end();
}

static void save() {
  prefs.begin("beacon", false);
  prefs.putUShort("major", cfg.major);
  prefs.putUShort("minor", cfg.minor);
  prefs.putBool("car", cfg.car);
  prefs.putChar("power", cfg.power);
  prefs.putChar("measured", cfg.measured);
  prefs.putString("code", cfg.code);
  prefs.end();
}

static void led(bool on) {
  if (LED_PIN < 0) return;
  digitalWrite(LED_PIN, (on ^ (LED_ACTIVE_LOW != 0)) ? HIGH : LOW);
}

static void blink(int times) {
  for (int i = 0; i < times; i++) {
    led(true);
    delay(180);
    led(false);
    delay(220);
  }
}

// RSSI a phone sees at 1 m; phones use it to guess distance, and car units only
// notify when the guess is "near". Too strong a value makes a phone beside the
// board look far away. The default is 68 dB under the TX power (-59 at 9 dBm);
// `set measured` overrides it with a value read on site.
static int8_t measuredPower() { return cfg.measured ? cfg.measured : (int8_t)(cfg.power - 68); }

// Manufacturer data of an iBeacon: Apple id (0x004C, little endian), type 0x02,
// length 0x15, UUID, major and minor (big endian), measured power.
static std::string iBeaconData() {
  std::string d;
  d += (char)0x4C;
  d += (char)0x00;
  d += (char)0x02;
  d += (char)0x15;
  d.append((const char *)kUuid, sizeof(kUuid));
  d += (char)(cfg.major >> 8);
  d += (char)(cfg.major & 0xFF);
  d += (char)(cfg.minor >> 8);
  d += (char)(cfg.minor & 0xFF);
  d += (char)measuredPower();
  return d;
}

static void advertise() {
  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  adv->stop();
  NimBLEDevice::setPower(cfg.power);
  NimBLEAdvertisementData data;
  data.setFlags(0x04);  // BR/EDR not supported (BLE only)
  data.setManufacturerData(iBeaconData());
  adv->setAdvertisementData(data);
  adv->setMinInterval(160);  // 100 ms (units of 0.625 ms)
  adv->setMaxInterval(160);
  adv->start();
}

static int levelIndex();

// The partner's name for the screen, one per kind. It is kept with the code it
// was set for, so a board moved to another partner does not show the old name.
static uint8_t nameMask[kNameBytes];
static uint8_t nameIncoming[kNameBytes];
static int nameGot = 0;
static uint32_t nameVersion = 0;

static const char *nameKey() { return cfg.car ? "nameC" : "nameS"; }
static const char *nameCodeKey() { return cfg.car ? "codeC" : "codeS"; }

static bool loadName() {
  prefs.begin("beacon", true);
  char forCode[sizeof cfg.code] = "";
  prefs.getString(nameCodeKey(), forCode, sizeof forCode);
  bool ok = prefs.getBytesLength(nameKey()) == kNameBytes && !strcmp(forCode, cfg.code) &&
            prefs.getBytes(nameKey(), nameMask, kNameBytes) == kNameBytes;
  prefs.end();
  return ok;
}

static int hexValue(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

static void show();

// Answers "ok" or "error: ..." so the sender can go line by line.
static void nameCommand(const String &arg) {
  if (arg == "begin") {
    nameGot = 0;
  } else if (arg.startsWith("data ")) {
    for (size_t i = 5; i + 1 < arg.length(); i += 2) {
      const int hi = hexValue(arg[i]), lo = hexValue(arg[i + 1]);
      if (hi < 0 || lo < 0 || nameGot >= kNameBytes) {
        nameGot = 0;
        Serial.println("error: bad name data");
        return;
      }
      nameIncoming[nameGot++] = (uint8_t)(hi << 4 | lo);
    }
  } else if (arg == "end") {
    if (nameGot != kNameBytes) {
      Serial.println("error: name data incomplete");
      return;
    }
    prefs.begin("beacon", false);
    prefs.putBytes(nameKey(), nameIncoming, kNameBytes);
    prefs.putString(nameCodeKey(), cfg.code);
    prefs.end();
    nameGot = 0;
    nameVersion++;
    show();
  } else if (arg == "clear") {
    prefs.begin("beacon", false);
    prefs.remove(nameKey());
    prefs.end();
    nameVersion++;
    show();
  } else {
    Serial.println("error: name begin|data HEX|end|clear");
    return;
  }
  Serial.println("ok");
}

static void show() {
  ScreenState st;
  st.name = loadName() ? nameMask : nullptr;
  st.nameVersion = nameVersion;
  st.car = cfg.car;
  st.major = cfg.major;
  st.minor = cfg.minor;
  st.level = levelIndex() < 0 ? 0 : levelIndex();
  st.levels = kLevelCount;
  st.dbm = cfg.power;
  strlcpy(st.code, cfg.code, sizeof st.code);
  screenShow(st);
  Serial.printf("uuid=%s major=%u minor=%u kind=%s power=%ddBm measured=%d code=%s\n", kUuidText,
                cfg.major, cfg.minor, cfg.car ? "car" : "shop", cfg.power, measuredPower(),
                cfg.code[0] ? cfg.code : "-");
}

static int levelIndex() {
  for (int i = 0; i < kLevelCount; i++)
    if (kLevels[i] == cfg.power) return i;
  return -1;
}

static void command(String line) {
  line.trim();
  if (line == "show") {
    show();
    return;
  }
  if (line.startsWith("name ")) {
    nameCommand(line.substring(5));
    return;
  }
  if (line == "reset") {
    prefs.begin("beacon", false);
    prefs.clear();
    prefs.end();
    nameVersion++;
    cfg = Settings();
    save();
    advertise();
    show();
    return;
  }
  int sp = line.indexOf(' ', 4);
  if (!line.startsWith("set ") || sp < 0) {
    Serial.println("commands: show | set major N | set minor N | set power -20|-12|-6|0|9 | set measured DBM|auto | set kind shop|car | set code CODE | reset");
    return;
  }
  String key = line.substring(4, sp), val = line.substring(sp + 1);
  val.trim();
  if (key == "major" || key == "minor") {
    long n = val.toInt();
    if (n < 0 || n > 65535 || (n == 0 && val != "0")) {
      Serial.println("error: 0-65535");
      return;
    }
    (key == "major" ? cfg.major : cfg.minor) = (uint16_t)n;
  } else if (key == "power") {
    long n = val.toInt();
    bool ok = false;
    for (int i = 0; i < kLevelCount; i++) ok |= (kLevels[i] == n);
    if (!ok) {
      Serial.println("error: power is one of -20 -12 -6 0 9");
      return;
    }
    cfg.power = (int8_t)n;
  } else if (key == "measured") {
    long n = val == "auto" ? 0 : val.toInt();
    if (val != "auto" && (n < -100 || n > -20)) {
      Serial.println("error: measured is -100 to -20, or auto");
      return;
    }
    cfg.measured = (int8_t)n;
  } else if (key == "kind") {
    if (val != "shop" && val != "car") {
      Serial.println("error: kind is shop or car");
      return;
    }
    cfg.car = val == "car";
  } else if (key == "code") {
    // Letters and digits only (the app's links); "-" clears it.
    val.toUpperCase();
    if (val == "-") val = "";
    bool ok = val.length() < sizeof cfg.code;
    for (size_t i = 0; ok && i < val.length(); i++) ok = isalnum((unsigned char)val[i]);
    if (!ok) {
      Serial.println("error: code is 1-16 letters/digits, or - to clear");
      return;
    }
    strlcpy(cfg.code, val.c_str(), sizeof cfg.code);
  } else {
    Serial.println("error: unknown setting");
    return;
  }
  save();
  advertise();
  show();
}

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  if (LED_PIN >= 0) pinMode(LED_PIN, OUTPUT);
  led(false);
  screenBegin();
  load();
  NimBLEDevice::init("Journey");
  advertise();
  delay(300);
  show();
  blink(levelIndex() + 1);
}

void loop() {
  static String buf;
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (buf.length()) command(buf);
      buf = "";
    } else if (buf.length() < 160) {
      buf += c;
    }
  }
  // BOOT button: next power level (debounced, on release).
  static bool wasDown = false;
  static uint32_t downAt = 0;
  bool down = digitalRead(BUTTON_PIN) == LOW;
  if (down && !wasDown) downAt = millis();
  if (!down && wasDown && millis() - downAt > 40) {
    int i = (levelIndex() + 1) % kLevelCount;
    cfg.power = kLevels[i];
    save();
    advertise();
    show();
    blink(i + 1);
  }
  wasDown = down;
  screenTick();
  delay(10);
}
#endif  // !SCREEN_TEST
