// matrix_clock.ino - 64x32 HUB75 LED matrix clock with live weather  (v2: giftable)
//
// No personal settings live in this file. Every clock runs the same firmware:
//   * Wi-Fi is set up from a phone through a captive portal (WiFiManager).
//   * Location is found automatically from the internet connection, or typed
//     in as a city / ZIP on the setup page.
//   * Time zone and daylight saving come from the weather service for that
//     location, refreshed every 10 minutes.
//   * Units, 12/24 h, brightness and night hours are set on the same page.
//   * Optional remote updates: checks a URL once a day for newer firmware.
//
// First power-up  -> screen shows SETUP / JOIN WIFI / CLOCK-xxxx. Join that
//                    network with a phone; the setup page opens by itself.
// Change settings -> browse to the IP shown for 5 s after it connects
//                    (or http://matrix-clock.local on most computers).
// Factory reset   -> unplug and replug 3 times in a row, each within 5 s.
//
// Libraries (Arduino IDE > Library Manager):
//   - "ESP32 HUB75 LED MATRIX PANEL DMA Display" by mrcodetastic (3.x)  [Install All]
//   - "ArduinoJson" by Benoit Blanchon (7.x)
//   - "WiFiManager" by tzapu (2.0.17 or newer)
// Board: "ESP32 Dev Module"   Tools > Partition Scheme: "Minimal SPIFFS (1.9MB APP with OTA)"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <ArduinoOTA.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WiFiManager.h>
#include <time.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include "ui.h"

// ===================== BUILD SETTINGS (same for every clock) =====================
#define FW_VERSION 204            // bump for each release (remote update compares integers)

// Remote updates: folder URL holding version.txt (a plain integer like 201) and
// firmware.bin. Empty string = remote updates off. GitHub example:
//   "https://github.com/YOURNAME/matrix-clock/releases/latest/download"
const char* UPDATE_BASE = "https://github.com/jimmykunie6050-bit/Matrix-Clock/releases/latest/download";

const char* HOSTNAME     = "matrix-clock";
// Arduino IDE network-upload password. Kept out of the public repo: copy
// secrets.example.h to secrets.h (git ignores it) and set your own.
#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Copy secrets.example.h to secrets.h and set OTA_PASSWORD_VALUE before building."
#endif
const char* OTA_PASSWORD = OTA_PASSWORD_VALUE;

// Adapter board revision (silkscreen V1.x / V2.x) and panel timing - proven on this build
#define ADAPTER_REV 2
const bool PANEL_CLKPHASE = false;          // Waveshare P3 needs false (true = 1-px shift + specks)
const bool PANEL_FM6126A  = false;
// =================================================================================

#if ADAPTER_REV == 1
//                                R1  G1  B1  R2  G2  B2   A   B   C   D   E  LAT  OE CLK
static HUB75_I2S_CFG::i2s_pins PINS{18, 25,  5, 17, 33, 16,  4,  3,  0, 21, 32, 19, 15,  2};
#else
static HUB75_I2S_CFG::i2s_pins PINS{18, 17, 19, 21, 23, 27, 26, 16, 25,  4, 22,  2, 32, 33};
#endif

// ----------------------------- stored settings -----------------------------
struct Settings {
  String  loc;            // "" = automatic (IP location), else city/ZIP typed by the user
  bool    useC;
  bool    h24;
  uint8_t brDay, brNight; // panel brightness 0-255
  uint8_t nStart, nEnd;   // night hours (local, 0-23); equal = never dim
  float   lat, lon;       // resolved location (cached so a reboot works offline)
  String  place;          // resolved place name, shown after locating
  int32_t tzOff;          // UTC offset in seconds incl. DST, from the weather service
  bool    tzKnown;
} cfg;

static Preferences prefs;

static void loadSettings() {
  prefs.begin("clock", true);
  cfg.loc     = prefs.getString("loc", "");
  cfg.useC    = prefs.getBool("c", false);
  cfg.h24     = prefs.getBool("h24", false);
  cfg.brDay   = prefs.getUChar("brd", 120);
  cfg.brNight = prefs.getUChar("brn", 12);
  cfg.nStart  = prefs.getUChar("ns", 22);
  cfg.nEnd    = prefs.getUChar("ne", 6);
  cfg.lat     = prefs.getFloat("lat", NAN);
  cfg.lon     = prefs.getFloat("lon", NAN);
  cfg.place   = prefs.getString("place", "");
  cfg.tzOff   = prefs.getInt("tz", 0);
  cfg.tzKnown = prefs.getBool("tzk", false);
  prefs.end();
}

static void saveSettings() {
  prefs.begin("clock", false);
  prefs.putString("loc", cfg.loc);
  prefs.putBool("c", cfg.useC);
  prefs.putBool("h24", cfg.h24);
  prefs.putUChar("brd", cfg.brDay);
  prefs.putUChar("brn", cfg.brNight);
  prefs.putUChar("ns", cfg.nStart);
  prefs.putUChar("ne", cfg.nEnd);
  prefs.putFloat("lat", cfg.lat);
  prefs.putFloat("lon", cfg.lon);
  prefs.putString("place", cfg.place);
  prefs.putInt("tz", cfg.tzOff);
  prefs.putBool("tzk", cfg.tzKnown);
  prefs.end();
}

// ----------------------------- globals -----------------------------
static MatrixPanel_I2S_DMA* panel = nullptr;
static UiState ui = {};
static WiFiManager wm;
static char apName[20];

static WiFiManagerParameter* pLoc;
static WiFiManagerParameter* pUnits;
static WiFiManagerParameter* pClock;
static WiFiManagerParameter* pBrDay;
static WiFiManagerParameter* pBrNight;
static WiFiManagerParameter* pNStart;
static WiFiManagerParameter* pNEnd;

static bool     wasOnline = false;
static bool     needLocate = false;
static bool     otaStarted = false;
static bool     bootCountCleared = false;
static bool     portalWasUsed = false;          // setup hotspot was shown this boot
static int      lastBright = -1;

static const uint32_t WEATHER_OK_MS    = 10UL * 60UL * 1000UL;
static const uint32_t WEATHER_RETRY_MS = 60UL * 1000UL;
static const uint32_t LOCATE_RETRY_MS  = 2UL * 60UL * 1000UL;
static const uint32_t UPDATE_CHECK_MS  = 24UL * 60UL * 60UL * 1000UL;
static uint32_t nextWeatherAt = 0, lastWeatherOk = 0, nextLocateAt = 0;
static uint32_t nextUpdateCheckAt = 2UL * 60UL * 1000UL;   // first check 2 min after boot

// transient status overlay (shown instead of the clock until statusUntil)
static char statusL1[20], statusL2[20], statusL3[24];
static RGB  statusC1 = C_CYAN;
static uint32_t statusUntil = 0;

// ----------------------------- helpers -----------------------------
void ui_px(int x, int y, uint8_t r, uint8_t g, uint8_t b) { panel->drawPixelRGB888(x, y, r, g, b); }

static void setStatus(const char* l1, RGB c1, const char* l2, const char* l3, uint32_t ms) {
  strlcpy(statusL1, l1 ? l1 : "", sizeof statusL1);
  strlcpy(statusL2, l2 ? l2 : "", sizeof statusL2);
  strlcpy(statusL3, l3 ? l3 : "", sizeof statusL3);
  statusC1 = c1;
  statusUntil = millis() + ms;
}

// draw a status screen immediately (used before blocking work)
static void showNow(const char* l1, RGB c1, const char* l2, const char* l3) {
  panel->clearScreen();
  drawStatus(l1, c1, l2, l3);
  panel->flipDMABuffer();
}

// POSIX TZ string from a UTC offset. POSIX signs are inverted: UTC-5 -> "UTC5".
static void applyTz() {
  char tz[24];
  int32_t west = -cfg.tzOff;
  int32_t a = west < 0 ? -west : west;
  snprintf(tz, sizeof tz, "UTC%s%ld:%02ld", west < 0 ? "-" : "", (long)(a / 3600), (long)((a % 3600) / 60));
  setenv("TZ", tz, 1);
  tzset();
}

static void setTzOffset(int32_t off) {
  if (cfg.tzKnown && off == cfg.tzOff) return;
  cfg.tzOff = off;
  cfg.tzKnown = true;
  applyTz();
  saveSettings();
  Serial.printf("UTC offset now %ld s\n", (long)off);
}

static String urlEncode(const String& s) {
  String out;
  const char* hex = "0123456789ABCDEF";
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.') out += c;
    else if (c == ' ') out += "%20";
    else { out += '%'; out += hex[(c >> 4) & 0xF]; out += hex[c & 0xF]; }
  }
  return out;
}

static void upperAscii(char* s) {
  for (; *s; s++) {
    if (*s >= 'a' && *s <= 'z') *s -= 32;
    else if ((unsigned char)*s > 126) *s = ' ';
  }
}

// ----------------------------- location -----------------------------
// Automatic: approximate location of the internet connection (free, HTTP only).
static bool locateByIP() {
  WiFiClient c;
  HTTPClient http;
  http.setConnectTimeout(5000);
  http.setTimeout(8000);
  if (!http.begin(c, "http://ip-api.com/json/?fields=status,lat,lon,city,offset")) return false;
  int code = http.GET();
  String body = (code == HTTP_CODE_OK) ? http.getString() : "";
  http.end();
  if (code != HTTP_CODE_OK) { Serial.printf("IP locate HTTP %d\n", code); return false; }

  JsonDocument d;
  if (deserializeJson(d, body)) return false;
  if (strcmp(d["status"] | "", "success") != 0) return false;
  cfg.lat = d["lat"].as<float>();
  cfg.lon = d["lon"].as<float>();
  cfg.place = String(d["city"] | "");
  setTzOffset(d["offset"].as<int32_t>());     // good guess until the weather call confirms it
  return true;
}

// Typed: city ("Sandown, NH") or US ZIP ("03873") via Open-Meteo geocoding.
static bool locateByName(const String& q) {
  bool zip = q.length() == 5;
  for (size_t i = 0; zip && i < q.length(); i++) if (!isdigit((unsigned char)q[i])) zip = false;

  String url = "https://geocoding-api.open-meteo.com/v1/search?count=1&language=en&format=json&name="
               + urlEncode(q);
  if (zip) url += "&countryCode=US";

  WiFiClientSecure tls;
  tls.setInsecure();
  tls.setHandshakeTimeout(8);                    // seconds; never hang on a half-up network
  HTTPClient http;
  http.setConnectTimeout(5000);
  http.setTimeout(8000);
  if (!http.begin(tls, url)) return false;
  int code = http.GET();
  String body = (code == HTTP_CODE_OK) ? http.getString() : "";
  http.end();
  if (code != HTTP_CODE_OK) { Serial.printf("Geocode HTTP %d\n", code); return false; }

  JsonDocument d;
  if (deserializeJson(d, body)) return false;
  JsonVariant r = d["results"][0];
  if (r.isNull()) { Serial.println("Geocode: no match"); return false; }
  cfg.lat = r["latitude"].as<float>();
  cfg.lon = r["longitude"].as<float>();
  cfg.place = String(r["name"] | "");
  return true;
}

static void locate() {
  bool ok;
  if (cfg.loc.length()) {
    ok = locateByName(cfg.loc);
    if (!ok) {                                   // typo or no match: fall back to automatic
      setStatus("LOCATION", C_ORANGE, "NOT FOUND", "USING AUTO", 4000);
      ok = locateByIP();
    }
  } else {
    ok = locateByIP();
  }
  if (ok) {
    saveSettings();
    char p[17];
    strlcpy(p, cfg.place.c_str(), sizeof p);
    upperAscii(p);
    if (statusUntil < millis()) setStatus("LOCATION", C_CYAN, p, nullptr, 3000);
    Serial.printf("Location: %s (%.3f, %.3f)\n", cfg.place.c_str(), cfg.lat, cfg.lon);
    needLocate = false;
    nextWeatherAt = millis();                    // fetch weather for the new spot right away
  } else {
    nextLocateAt = millis() + LOCATE_RETRY_MS;   // keep cached location, retry later
    Serial.println("Locate failed; will retry");
  }
}

// ----------------------------- weather -----------------------------
static bool fetchWeather() {
  if (isnan(cfg.lat) || isnan(cfg.lon)) return false;
  char url[320];
  snprintf(url, sizeof url,
    "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
    "&current=temperature_2m,weather_code,is_day"
    "&daily=temperature_2m_max,temperature_2m_min"
    "&temperature_unit=fahrenheit&timezone=auto&forecast_days=1",
    cfg.lat, cfg.lon);

  WiFiClientSecure tls;
  tls.setInsecure();                             // public read-only data
  tls.setHandshakeTimeout(8);
  HTTPClient http;
  http.setConnectTimeout(5000);
  http.setTimeout(8000);
  if (!http.begin(tls, url)) return false;
  int code = http.GET();
  String body = (code == HTTP_CODE_OK) ? http.getString() : "";
  http.end();
  if (code != HTTP_CODE_OK) { Serial.printf("Weather HTTP %d\n", code); return false; }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, body);
  if (err) { Serial.printf("JSON error: %s\n", err.c_str()); return false; }

  ui.tempF   = (int)lroundf(doc["current"]["temperature_2m"].as<float>());
  ui.wmoCode = doc["current"]["weather_code"].as<int>();
  ui.isDay   = doc["current"]["is_day"].as<int>() == 1;
  ui.hiF     = (int)lroundf(doc["daily"]["temperature_2m_max"][0].as<float>());
  ui.loF     = (int)lroundf(doc["daily"]["temperature_2m_min"][0].as<float>());
  ui.weatherValid = true;
  if (!doc["utc_offset_seconds"].isNull())       // DST-correct offset for this location, right now
    setTzOffset(doc["utc_offset_seconds"].as<int32_t>());
  Serial.printf("Weather: %dF code %d hi %d lo %d day %d\n",
                ui.tempF, ui.wmoCode, ui.hiF, ui.loF, ui.isDay);
  return true;
}

// ----------------------------- remote update -----------------------------
static void checkRemoteUpdate() {
  if (!strlen(UPDATE_BASE)) return;
  String base = UPDATE_BASE;

  // 1) Version check, in its own block so its secure connection is fully freed before the download
  long remote = 0;
  {
    WiFiClientSecure tls;
    tls.setInsecure();
    tls.setHandshakeTimeout(8);
    HTTPClient http;
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);   // GitHub release links redirect
    http.setConnectTimeout(5000);
    http.setTimeout(8000);
    if (!http.begin(tls, base + "/version.txt")) return;
    int code = http.GET();
    String body = (code == HTTP_CODE_OK) ? http.getString() : "";
    http.end();
    tls.stop();
    remote = body.toInt();
  }
  Serial.printf("Update check: remote %ld, running %d, largest free block %u\n",
                remote, FW_VERSION, ESP.getMaxAllocHeap());
  if (remote <= FW_VERSION) return;

  // 2) Download and flash
  showNow("UPDATE", C_CYAN, "DOWNLOADING", "DO NOT UNPLUG");
  WiFiClientSecure tls2;
  tls2.setInsecure();
  tls2.setHandshakeTimeout(8);
  httpUpdate.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  httpUpdate.rebootOnUpdate(true);
  HTTPUpdateResult r = httpUpdate.update(tls2, base + "/firmware.bin");
  if (r == HTTP_UPDATE_FAILED) {
    static char errLine[16];
    snprintf(errLine, sizeof(errLine), "E%d M%uK", httpUpdate.getLastError(),
             (unsigned)(ESP.getMaxAllocHeap() / 1024));
    Serial.printf("Update failed: %s (largest free block %u)\n",
                  httpUpdate.getLastErrorString().c_str(), ESP.getMaxAllocHeap());
    setStatus("UPDATE", C_ORANGE, "FAILED", errLine, 20000);
  }
}

// ----------------------------- setup page -----------------------------
static void onSaveParams() {
  String loc = pLoc->getValue();
  loc.trim();
  bool locChanged = (loc != cfg.loc);
  cfg.loc = loc;
  cfg.useC    = (toupper(pUnits->getValue()[0]) == 'C');
  cfg.h24     = (atoi(pClock->getValue()) == 24);
  cfg.brDay   = constrain(atoi(pBrDay->getValue()), 10, 200);
  cfg.brNight = constrain(atoi(pBrNight->getValue()), 1, 100);
  cfg.nStart  = constrain(atoi(pNStart->getValue()), 0, 23);
  cfg.nEnd    = constrain(atoi(pNEnd->getValue()), 0, 23);
  saveSettings();
  ui.use12h = !cfg.h24;
  ui.useC = cfg.useC;
  lastBright = -1;                               // re-apply brightness
  if (locChanged) { needLocate = true; nextLocateAt = 0; }
  Serial.println("Settings saved");
}

static void setupPortal() {
  static char vUnits[2], vClock[3], vBrD[4], vBrN[4], vNS[3], vNE[3];
  snprintf(vUnits, sizeof vUnits, "%s", cfg.useC ? "C" : "F");
  snprintf(vClock, sizeof vClock, "%d", cfg.h24 ? 24 : 12);
  snprintf(vBrD, sizeof vBrD, "%u", cfg.brDay);
  snprintf(vBrN, sizeof vBrN, "%u", cfg.brNight);
  snprintf(vNS, sizeof vNS, "%u", cfg.nStart);
  snprintf(vNE, sizeof vNE, "%u", cfg.nEnd);

  pLoc     = new WiFiManagerParameter("loc", "Location: city, state or ZIP (leave blank = automatic)",
                                      cfg.loc.c_str(), 48, " placeholder='e.g. Sandown, NH or 03873'");
  pUnits   = new WiFiManagerParameter("units", "Temperature units (F or C)", vUnits, 1);
  pClock   = new WiFiManagerParameter("clock", "Clock format (12 or 24)", vClock, 2);
  pBrDay   = new WiFiManagerParameter("brd", "Day brightness (10-200)", vBrD, 3);
  pBrNight = new WiFiManagerParameter("brn", "Night brightness (1-100)", vBrN, 3);
  pNStart  = new WiFiManagerParameter("ns", "Night starts at hour (0-23, e.g. 22 = 10 PM)", vNS, 2);
  pNEnd    = new WiFiManagerParameter("ne", "Night ends at hour (0-23, e.g. 6 = 6 AM)", vNE, 2);
  wm.addParameter(pLoc);
  wm.addParameter(pUnits);
  wm.addParameter(pClock);
  wm.addParameter(pBrDay);
  wm.addParameter(pBrNight);
  wm.addParameter(pNStart);
  wm.addParameter(pNEnd);

  const char* menu[] = {"wifi", "param", "info", "restart"};
  wm.setMenu(menu, 4);
  wm.setTitle("Matrix Clock");
  wm.setHostname(HOSTNAME);
  wm.setSaveParamsCallback(onSaveParams);
  wm.setConfigPortalBlocking(false);             // keep the display running while in setup
  wm.setConnectTimeout(20);
  wm.setWiFiAutoReconnect(true);
  wm.setDarkMode(true);
  wm.setShowInfoUpdate(false);                   // no firmware upload button on the Info page
  wm.setPreOtaUpdateCallback([]() { ESP.restart(); });   // and block /u if typed in: reboot before writing

  // Already set up before (router reboot / outage): don't sit in setup mode forever,
  // reboot after 5 min and try the saved network again. Brand-new clock: wait indefinitely.
  if (wm.getWiFiIsSaved()) {
    wm.setConfigPortalTimeout(300);
    wm.setConfigPortalTimeoutCallback([]() { ESP.restart(); });
  }

  uint64_t mac = ESP.getEfuseMac();
  snprintf(apName, sizeof apName, "CLOCK-%04X", (unsigned)((mac >> 32) & 0xFFFF));
}

// Factory reset: 3 power-ups in a row, each within 5 s of the last.
static void checkBootCount() {
  prefs.begin("boot", false);
  uint8_t n = prefs.getUChar("n", 0) + 1;
  prefs.putUChar("n", n);
  prefs.end();
  if (n >= 3) {
    showNow("RESET", C_ORANGE, "CLEARING", "SETTINGS");
    WiFi.mode(WIFI_STA);
    wm.resetSettings();                          // forget Wi-Fi
    prefs.begin("clock", false); prefs.clear(); prefs.end();
    prefs.begin("boot", false);  prefs.putUChar("n", 0); prefs.end();
    delay(2000);
    ESP.restart();
  }
  showNow("HOLD ON", C_GREY, nullptr, nullptr);
}

static void onConnected() {
  Serial.printf("WiFi up  IP %s\n", WiFi.localIP().toString().c_str());
  if (!wm.getWebPortalActive()) wm.startWebPortal();   // settings page stays reachable on the LAN
  if (!otaStarted) {
    ArduinoOTA.setHostname(HOSTNAME);
    if (strlen(OTA_PASSWORD)) ArduinoOTA.setPassword(OTA_PASSWORD);
    ArduinoOTA.onStart([]() { showNow("UPDATE", C_CYAN, "RECEIVING", nullptr); });
    ArduinoOTA.begin();
    otaStarted = true;
  }
  char ip[20];
  strlcpy(ip, WiFi.localIP().toString().c_str(), sizeof ip);
  setStatus("WIFI OK", C_CYAN, "SETTINGS AT", ip, 5000);
  if (needLocate || isnan(cfg.lat)) { needLocate = true; nextLocateAt = millis() + 5000; }
}

// ----------------------------- setup / loop -----------------------------
void setup() {
  Serial.begin(115200);
  Serial.printf("\nMatrix clock fw %d\n", FW_VERSION);

  HUB75_I2S_CFG mx(64, 32, 1, PINS);
  mx.double_buff = true;
  mx.clkphase = PANEL_CLKPHASE;
  if (PANEL_FM6126A) mx.driver = HUB75_I2S_CFG::FM6126A;
  panel = new MatrixPanel_I2S_DMA(mx);
  if (!panel->begin()) { Serial.println("Panel init failed"); while (true) delay(1000); }
  panel->setBrightness8(80);

  checkBootCount();
  loadSettings();
  ui.use12h = !cfg.h24;
  ui.useC = cfg.useC;
  if (cfg.tzKnown) applyTz();
  needLocate = true;                             // re-check location each boot (cheap, catches moves)

  configTzTime("UTC0", "pool.ntp.org", "time.nist.gov");
  if (cfg.tzKnown) applyTz();                    // configTzTime overwrote TZ; restore cached offset

  WiFi.mode(WIFI_STA);
  setupPortal();
  wm.autoConnect(apName);                        // non-blocking: connects, or opens the setup AP
}

void loop() {
  wm.process();
  if (otaStarted) ArduinoOTA.handle();

  uint32_t now = millis();
  if (!bootCountCleared && now > 5000) {         // survived 5 s: not a reset sequence
    prefs.begin("boot", false); prefs.putUChar("n", 0); prefs.end();
    bootCountCleared = true;
  }

  bool online = WiFi.status() == WL_CONNECTED;

  // First-time setup just finished through the hotspot: reboot so the radio comes up
  // clean in home-network-only mode (avoids stalls during the hotspot -> STA handover).
  if (online && portalWasUsed && !wm.getConfigPortalActive()) {
    showNow("WIFI OK", C_CYAN, "RESTARTING", nullptr);
    delay(2000);
    ESP.restart();
  }

  if (online && !wasOnline) onConnected();
  wasOnline = online;

  // ---- setup mode: show how to connect ----
  if (wm.getConfigPortalActive() && !online) {
    portalWasUsed = true;
    panel->setBrightness8(80);
    lastBright = -1;
    panel->clearScreen();
    drawStatus("SETUP", C_CYAN, "JOIN WIFI", apName);
    panel->flipDMABuffer();
    delay(50);
    return;
  }

  // ---- location, weather, updates ----
  if (online && needLocate && (int32_t)(now - nextLocateAt) >= 0) locate();

  if (online && (int32_t)(now - nextWeatherAt) >= 0) {
    bool ok = fetchWeather();
    if (ok) lastWeatherOk = now;
    nextWeatherAt = millis() + (ok ? WEATHER_OK_MS : WEATHER_RETRY_MS);
  }
  if (ui.weatherValid && now - lastWeatherOk > 60UL * 60UL * 1000UL) ui.weatherValid = false;

  if (online && (int32_t)(now - nextUpdateCheckAt) >= 0) {
    nextUpdateCheckAt = now + UPDATE_CHECK_MS;
    checkRemoteUpdate();
  }

  // ---- time + night dimming ----
  struct tm t;
  if (cfg.tzKnown && getLocalTime(&t, 0) && t.tm_year > (2024 - 1900)) {
    ui.timeValid = true;
    ui.hour = t.tm_hour; ui.minute = t.tm_min; ui.second = t.tm_sec;
    ui.wday = t.tm_wday; ui.month = t.tm_mon + 1; ui.mday = t.tm_mday;
    bool night;
    if (cfg.nStart == cfg.nEnd)     night = false;
    else if (cfg.nStart > cfg.nEnd) night = (t.tm_hour >= cfg.nStart || t.tm_hour < cfg.nEnd);
    else                            night = (t.tm_hour >= cfg.nStart && t.tm_hour < cfg.nEnd);
    int want = night ? cfg.brNight : cfg.brDay;
    if (want != lastBright) { panel->setBrightness8(want); lastBright = want; }
  } else {
    ui.timeValid = false;
    ui.status = online ? "SYNC" : "NO WIFI";
  }

  // ---- draw (~20 fps) ----
  panel->clearScreen();
  if ((int32_t)(statusUntil - now) > 0) drawStatus(statusL1, statusC1, statusL2, statusL3);
  else drawScreen(ui);
  panel->flipDMABuffer();
  ui.frame++;
  delay(50);
}
