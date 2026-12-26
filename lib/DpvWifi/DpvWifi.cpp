#ifdef ARDUINO
#include "DpvWifi.h"
#include <Arduino.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_ota_ops.h>
#include "DpvFirmwareMark.h"
#include "WebPage.h"
#if __has_include(<dpv_build.h>)
#include <dpv_build.h>  // Written by tools/build-info/build_info.py at each build
#else
#error "Add extra_scripts = pre:tools/build-info/build_info.py to platformio.ini"
#endif

static const char MARK[] = "DPVFW|" DPV_BOARD "|" DPV_BUILD "|" DPV_VERSION "|";

static const uint32_t JOIN_MS = 15000;
static const uint32_t UNUSED_MS = 10 * 60000;
static const uint32_t RESUMED_MS = 2 * 60000;
static const uint32_t CONFIRM_MS = 10000;
static const size_t SHORTEST_PASSWORD = 8;  // Needed by Wi-Fi's own security
static const size_t LONGEST_PASSWORD = sizeof(DpvWifiStatus::password) - 1;  // To fit the screens
static const char *const WRONG_PASSWORD = "Wrong page password";
static const uint32_t FASTER_MHZ = 160;

static WebServer server(80);
static DpvMarkFinder finder;
static bool confirmed = false;  // This firmware has run for long enough to stay
static volatile bool passwordRefused = false;  // Set by the Wi-Fi library's own task

static void onDisconnected(arduino_event_id_t, arduino_event_info_t info) {
  // How the ESP32 reports a wrong password. A very weak signal can look the same.
  uint8_t reason = info.wifi_sta_disconnected.reason;
  if (reason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || reason == WIFI_REASON_HANDSHAKE_TIMEOUT ||
      reason == WIFI_REASON_AUTH_FAIL) passwordRefused = true;
}

const char *dpvFirmwareBuild() { return DPV_BUILD; }
const char *dpvFirmwareVersion() { return DPV_VERSION; }

// Called by the Arduino core at each start. Without this it would confirm new firmware at once.
extern "C" bool verifyRollbackLater() { return true; }

void dpvFirmwareRunning(uint32_t now) {
  if (confirmed || now < CONFIRM_MS) return;
  confirmed = true;
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) != ESP_OK) return;  // Loaded over USB
  if (state != ESP_OTA_IMG_PENDING_VERIFY) return;
  Serial.println(esp_ota_mark_app_valid_cancel_rollback() == ESP_OK ? "New firmware confirmed"
                                                                    : "ERROR: new firmware not confirmed");
}

template <size_t N> static void copy(char (&to)[N], const char *from) { snprintf(to, N, "%s", from); }

void DpvWifi::note(const char *text) {
  copy(_status.message, text);
  Serial.printf("Wi-Fi: %s\n", text);
}

void DpvWifi::load() {
  char name[24];
  snprintf(name, sizeof(name), "DPV-%s-%04X", _kind, (unsigned)(ESP.getEfuseMac() >> 32) & 0xFFFF);
  _name = name;
  // What was built in is used until it is changed on the page
  _homeName = DPV_WIFI_SSID;
  _homePassword = DPV_WIFI_PASSWORD;
  _password = DPV_PAGE_PASSWORD;
  _useHome = true;
  Preferences p;
  if (p.begin("wifi", true)) {
    _homeName = p.getString("ssid", _homeName.c_str()).c_str();
    _homePassword = p.getString("pass", _homePassword.c_str()).c_str();
    _password = p.getString("page", _password.c_str()).c_str();
    _useHome = p.getBool("home", true);
    p.end();
  }
}

static bool passwordFits(const std::string &p) {
  if (p.size() < SHORTEST_PASSWORD || p.size() > LONGEST_PASSWORD) return false;
  for (char c : p) if (c <= ' ' || c > '~') return false;
  return true;
}

// Made once for each board, without letters that look alike. Wi-Fi must be on, for real random numbers.
static std::string makePassword() {
  static const char LETTERS[] = "abcdefghjkmnpqrstuvwxyz23456789";
  std::string made;
  while (made.size() < SHORTEST_PASSWORD) {
    uint32_t r = esp_random() & 31;
    if (r < sizeof(LETTERS) - 1) made += LETTERS[r];
  }
  Preferences p;
  if (!p.begin("wifi", false) || !p.putString("page", made.c_str())) Serial.println("ERROR: page password not saved");
  p.end();
  return made;
}

// Forgotten before Wi-Fi starts, so that a crash in it can't repeat
bool DpvWifi::resumeWanted() {
  if (_resumeChecked) return false;
  _resumeChecked = true;
  Preferences p;
  if (!p.begin("wifi", false)) return false;
  const bool wanted = p.getBool("resume", false);
  if (wanted) p.putBool("resume", false);
  p.end();
  return wanted;
}

void DpvWifi::start() {
  if (active()) return;
  _status = DpvWifiStatus();
  load();
  _cpuMhz = getCpuFrequencyMhz();
  if (_cpuMhz < FASTER_MHZ) setCpuFrequencyMhz(FASTER_MHZ);
  _startedAt = _usedAt = millis();
  WiFi.persistent(false);  // The library would save the password a second time
  bool home = _useHome && !_homeName.empty();
  if (home) joinHome();
  else makeOwn(_useHome ? "No home network set" : "");
}

void DpvWifi::joinHome() {
  static bool listening = false;
  if (!listening) WiFi.onEvent(onDisconnected, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  listening = true;
  passwordRefused = false;
  _status.phase = WifiJoining;
  copy(_status.network, _homeName.c_str());
  std::string host = std::string("dpv-") + _kind;
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(host.c_str());
  if (!passwordFits(_password)) _password = makePassword();
  copy(_status.password, _password.c_str());
  WiFi.begin(_homeName.c_str(), _homePassword.empty() ? nullptr : _homePassword.c_str());
#ifdef DPV_RADIO_LORA
  WiFi.setSleep(false);  // Faster. Not allowed together with Bluetooth.
#endif
  Serial.printf("Wi-Fi: joining %s\n", _homeName.c_str());
}

void DpvWifi::makeOwn(const char *why) {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP);
  if (!passwordFits(_password)) _password = makePassword();
  copy(_status.password, _password.c_str());
  copy(_status.network, _name.c_str());
  _status.own = true;
  if (!WiFi.softAP(_name.c_str(), _password.c_str())) {
    stop();
    Serial.println("ERROR: Wi-Fi did not start");
    return;
  }
  if (*why) note(why);
  serve();
}

void DpvWifi::serve() {
  if (!_pagesAdded) addPages();
  _pagesAdded = true;
  server.begin();
  std::string local = std::string("dpv-") + _kind;
  if (!strcmp(_kind, "sender")) local += "-" + _name.substr(_name.size() - 4);  // There can be more than one
  for (char &c : local) c = tolower(c);
  if (MDNS.begin(local.c_str())) MDNS.addService("http", "tcp", 80);
  IPAddress address = _status.own ? WiFi.softAPIP() : WiFi.localIP();
  copy(_status.address, ("http://" + address.toString()).c_str());
  _status.phase = WifiOn;
  _usedAt = millis() - (_resumed ? UNUSED_MS - RESUMED_MS : 0);
  _resumed = false;
  // The password is not printed: a USB log may be kept or shared
  Serial.printf("Wi-Fi: on %s, open %s or http://%s.local\n", _status.network, _status.address, local.c_str());
}

void DpvWifi::stop() {
  if (!active()) return;
  if (_loading) Update.abort();
  _loading = false;
  if (_status.phase != WifiJoining) {
    server.stop();
    MDNS.end();
  }
  WiFi.disconnect(true);
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
  _status = DpvWifiStatus();
  if (_cpuMhz < FASTER_MHZ) setCpuFrequencyMhz(_cpuMhz);
  Serial.println("Wi-Fi: off");
}

void DpvWifi::loop() {
  if (resumeWanted() && !active()) {
    _resumed = true;
    start();
  }
  if (!active()) return;
  if (_status.phase == WifiJoining) {
    if (WiFi.status() == WL_CONNECTED) serve();
    else if (millis() - _startedAt > JOIN_MS) {
      char why[sizeof(_status.message)];
      const char *text = passwordRefused                     ? "Wrong password? %.20s"
                         : WiFi.status() == WL_NO_SSID_AVAIL ? "%.20s not found"
                                                             : "Could not join %.20s";
      snprintf(why, sizeof(why), text, _homeName.c_str());
      makeOwn(why);
    }
    return;
  }
  server.handleClient();
  if (millis() - _usedAt > UNUSED_MS) stop();
}

const DpvWifiStatus &DpvWifi::status() {
  if (_status.phase == WifiOn && !_status.own) _status.rssi = WiFi.RSSI();
  return _status;
}

// The page

static void reply(int code, const std::string &text, const char *type = "text/plain") {
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, type, text.c_str());
}

bool DpvWifi::allowed() {
  // In a header, which a page from another site can't send here
  return server.header("X-DPV-Password") == _password.c_str();
}

void DpvWifi::addPages() {
  static const char *HEADERS[] = {"X-DPV-Password", "Content-Type"};
  server.collectHeaders(HEADERS, 2);
  // Anything that changes something. Tells the page if the password is wrong.
  auto change = [this](const char *path, std::function<void()> action) {
    server.on(path, HTTP_POST, [this, action] {
      _usedAt = millis();
      if (allowed()) return action();
      delay(500);  // Slows down guessing
      reply(403, WRONG_PASSWORD);
    });
  };
  server.on("/", HTTP_GET, [this] {
    _usedAt = millis();
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "text/html", WEB_PAGE);
  });
  server.on("/api/status", HTTP_GET, [this] { sendStatus(); });
  server.on("/api/settings", HTTP_GET, [this] { reply(200, _host.settings(), "application/json"); });
  change("/api/check", [] { reply(200, "OK"); });
  change("/api/settings", [this] { saveSettings(); });
  change("/api/network", [this] { saveNetwork(); });
  change("/api/command", [this] { reply(200, _host.command(server.arg("command").c_str())); });
  server.on("/api/firmware", HTTP_POST, [this] { finishFirmware(); }, [this] { takeFirmware(); });
  server.onNotFound([] { reply(404, "Not found"); });
}

void DpvWifi::sendStatus() {
  std::string j = "{\"kind\":" + dpvJsonText(_kind) + ",\"name\":" + dpvJsonText(_name) + ",\"board\":\"" DPV_BOARD
                  "\",\"build\":\"" DPV_BUILD "\",\"version\":\"" DPV_VERSION "\"";
  static const uint32_t boot = esp_random();  // Tells the page that it has restarted
  j += ",\"boot\":" + std::to_string(boot) + ",\"confirmed\":" + (confirmed ? "true" : "false");
  j += ",\"own\":" + std::string(_status.own ? "true" : "false") + ",\"network\":" + dpvJsonText(_status.network);
  j += ",\"rssi\":" + std::to_string(status().rssi);
  j += ",\"useHome\":" + std::string(_useHome ? "true" : "false") + ",\"home\":" + dpvJsonText(_homeName);
  j += ",\"live\":" + _host.live() + "}";
  reply(200, j, "application/json");
}

void DpvWifi::saveSettings() {
  DpvFormValues values;
  for (int i = 0; i < server.args(); i++) {
    if (server.argName(i) != "plain") values.push_back({server.argName(i).c_str(), server.arg(i).c_str()});
  }
  if (values.empty()) return reply(400, "Nothing to save");
  std::string wrong = _host.save(values);
  if (!wrong.empty()) return reply(400, wrong);
  note("Settings saved");
  reply(200, "Saved");
}

void DpvWifi::saveNetwork() {
  std::string name = server.arg("ssid").c_str(), home = server.arg("pass").c_str(), page = server.arg("page").c_str();
  const bool useHome = server.arg("home") == "1";
  if (name.size() > 32 || (useHome && name.empty())) return reply(400, "The home network's name must be 1 to 32 characters");
  if (home.size() > 63 || (!home.empty() && home.size() < 8)) return reply(400, "The home network's password must be 8 to 63 characters");
  if (!page.empty() && !passwordFits(page)) return reply(400, "The page password must be 8 to 16 characters, without spaces");
  Preferences p;
  bool ok = p.begin("wifi", false);
  ok = ok && p.putBool("home", useHome) > 0;
  // Another network never keeps the last one's password
  const bool other = name != _homeName || server.arg("open") == "1";
  if (!other && home.empty()) home = _homePassword;
  // Both, even if unchanged: they may be the built in ones, which other firmware doesn't have.
  // Returns the length, so 0 for none.
  p.putString("ssid", name.c_str());
  p.putString("pass", home.c_str());
  ok = ok && p.getString("ssid", "") == name.c_str() && p.getString("pass", "") == home.c_str();
  if (!page.empty()) ok = p.putString("page", page.c_str()) > 0 && ok;
  p.end();
  if (!ok) return reply(500, "Not saved");
  const std::string current = _password;
  load();
  _password = current;
  note("Wi-Fi settings saved");
  reply(200, "Saved. Used the next time Wi-Fi is turned on.");
}

// Called for each piece of the file
void DpvWifi::takeFirmware() {
  if (server.header("Content-Type").startsWith("multipart/")) return;  // Then there is no raw()
  HTTPRaw &raw = server.raw();
  _usedAt = millis();
  if (raw.status == RAW_START) {
    _firmwareError = nullptr;
    _loading = false;
    const size_t size = server.clientContentLength();
    if (!allowed()) _firmwareError = WRONG_PASSWORD;
    else if ((_firmwareError = _host.refusesFirmware())) {}
    else if (!Update.begin(size)) _firmwareError = Update.getError() == UPDATE_ERROR_SIZE ? "The file is empty or too large" : Update.errorString();
    if (_firmwareError) return;
    _loading = true;
    finder.begin(MARK);
    _status.phase = WifiLoading;
    _status.percent = 0;
    note("Loading new firmware");
    _host.loading(_status);
  } else if (raw.status == RAW_WRITE) {
    if (!_loading) return;  // Read to the end all the same, or the browser wouldn't see the reply
    finder.add(raw.buf, raw.currentSize);
    if (Update.write(raw.buf, raw.currentSize) != raw.currentSize) {
      _firmwareError = Update.errorString();
      _loading = false;
      return;
    }
    int percent = (int)(raw.totalSize * 100ULL / server.clientContentLength());
    if (percent == _status.percent) return;
    _status.percent = percent;
    _host.loading(_status);
  } else if (raw.status == RAW_END) {
    if (!_loading) return;
    _loading = false;
    if (!finder.found()) {
      Update.abort();
      _firmwareError = "This firmware is for another board";
    } else if (!Update.end()) {  // Checks all of it, then makes it the one to start
      _firmwareError = "The file is damaged";
    }
  } else {
    if (_loading) Update.abort();
    _loading = false;
    _status.phase = WifiOn;
    note("Loading was interrupted");
  }
}

void DpvWifi::finishFirmware() {
  if (server.header("Content-Type").startsWith("multipart/")) return reply(400, "Send the file by itself, not as a form");
  if (_status.phase != WifiLoading && !_firmwareError) return reply(400, "No file");
  if (_firmwareError) {
    _status.phase = WifiOn;
    note(_firmwareError);
    const bool denied = !strcmp(_firmwareError, WRONG_PASSWORD);
    if (denied) delay(500);
    reply(denied ? 403 : 400, std::string(_firmwareError) + ". The old firmware is still running.");
    _firmwareError = nullptr;
    return;
  }
  note("New firmware loaded, restarting");
  _host.loading(_status);
  Preferences p;
  if (p.begin("wifi", false)) p.putBool("resume", true);
  p.end();
  reply(200, "Loaded. Restarting.");
  server.client().stop();
  delay(1000);  // For the reply to go out
  ESP.restart();
}
#endif
