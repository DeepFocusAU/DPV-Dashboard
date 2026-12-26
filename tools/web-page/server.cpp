/*
  Runs the boards' web page on a PC, with the same code as on the board and a pretend network, flash
  and DPV. See run.sh. Usage: server <port> handset|sender [away|refused]
  away: the home network is out of range. refused: it refuses the password. Both take 15 seconds to start.
*/
#include <DpvDefaults.h>
#include <DpvWifi.h>
#include <SettingsForm.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <arpa/inet.h>
#include <chrono>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

FakeSerial Serial;
FakeEsp ESP;
FakeWiFi WiFi;
FakeMdns MDNS;
FakeUpdate Update;
std::map<std::string, std::string> saved;
bool homeInRange = true, homeRefuses = false;
static int port;
static bool restarting = false;

uint32_t millis() {
  static const auto start = std::chrono::steady_clock::now();
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
}
void delay(uint32_t ms) { usleep(ms * 1000); }
uint32_t esp_random() { return rand(); }
void FakeEsp::restart() { restarting = true; }

void WebServer::begin() {
  _listener = socket(AF_INET, SOCK_STREAM, 0);
  int yes = 1;
  setsockopt(_listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
  sockaddr_in a = {};
  a.sin_family = AF_INET;
  a.sin_port = htons(port);
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (bind(_listener, (sockaddr *)&a, sizeof(a)) || listen(_listener, 8)) { perror("listen"); exit(1); }
}
void WebServer::stop() { close(_listener); }

static String decoded(const std::string &s) {
  std::string out;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '%' && i + 2 < s.size()) { out += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16); i += 2; }
    else out += s[i] == '+' ? ' ' : s[i];
  }
  return out;
}

void WebServer::handleClient() {
  _client = accept(_listener, nullptr, nullptr);
  if (_client < 0) return;
  timeval wait = {2, 0};
  setsockopt(_client, SOL_SOCKET, SO_RCVTIMEO, &wait, sizeof(wait));
  std::string head;
  char c;
  while (head.find("\r\n\r\n") == std::string::npos && recv(_client, &c, 1, 0) == 1) head += c;
  _headers.clear();
  _args.clear();
  _extra.clear();
  _length = 0;
  size_t end = head.find("\r\n");
  if (end == std::string::npos) { close(_client); return; }
  std::string first = head.substr(0, end), path = first.substr(first.find(' ') + 1);
  path = path.substr(0, path.find(' '));
  int method = first.rfind("POST", 0) == 0 ? HTTP_POST : HTTP_GET;
  while (true) {
    size_t from = end + 2;
    end = head.find("\r\n", from);
    if (end == std::string::npos || end == from) break;
    std::string line = head.substr(from, end - from);
    size_t colon = line.find(": ");
    std::string name = line.substr(0, colon);
    for (const char *known : {"X-DPV-Password", "Content-Type", "Content-Length"}) if (!strcasecmp(name.c_str(), known)) name = known;
    _headers[name] = line.substr(colon + 2);
  }
  _length = atoi(_headers["Content-Length"].c_str());
  Route *route = nullptr;
  for (Route &r : _routes) if (r.path == path && r.method == method) route = &r;
  bool whole = true;
  if (route && route->upload) {
    _raw = {RAW_START, 0, 0, {}};
    route->upload();
    _raw.status = RAW_WRITE;
    while (whole && _raw.totalSize < (size_t)_length) {
      ssize_t n = recv(_client, _raw.buf, sizeof(_raw.buf), 0);
      whole = n > 0;
      if (whole) _raw.totalSize += _raw.currentSize = n;
      else _raw.status = RAW_ABORTED;
      route->upload();
    }
    if (whole) { _raw.status = RAW_END; route->upload(); }
  } else {
    std::string body(_length, 0);
    if (_length) recv(_client, &body[0], _length, MSG_WAITALL);
    for (size_t i = 0; i < body.size();) {
      size_t next = std::min(body.find('&', i), body.size());
      std::string pair = body.substr(i, next - i);
      size_t equals = std::min(pair.find('='), pair.size());
      _args.push_back({decoded(pair.substr(0, equals)), decoded(equals < pair.size() ? pair.substr(equals + 1) : "")});
      i = next + 1;
    }
  }
  if (whole) (route ? route->handler : _missing)();
  close(_client);
}

void WebServer::send(int code, const char *type, const char *text) {
  std::string out = "HTTP/1.1 " + std::to_string(code) + " X\r\nConnection: close\r\nContent-Type: " + type + "\r\n" + _extra +
                    "Content-Length: " + std::to_string(strlen(text)) + "\r\n\r\n" + text;
  for (size_t at = 0; at < out.size();) {
    ssize_t n = ::send(_client, out.data() + at, out.size() - at, MSG_NOSIGNAL);
    if (n <= 0) return;
    at += n;
  }
}

struct Handset : DpvWifiHost {
  DpvSettings s;
  SimulatorMode simulator = SimulatorOff;
  bool zeroed = false;
  std::string settings() override { return settingsForm(s, simulator, true, zeroed, zeroed); }
  std::string save(const DpvFormValues &values) override {
    if (values.size() == 1 && values[0].first == "sender") {
      if (values[0].second.size() != 4) return "The id is the 4 characters on the sender's screen";
      s.pairedSender = strtoul(values[0].second.c_str(), nullptr, 16);
      return "";
    }
    ZeroAction zero = ZeroNothing;
    std::string wrong = settingsFormSave(values, s, simulator, zero);
    if (zero != ZeroNothing) zeroed = zero == ZeroNow;
    return wrong;
  }
  std::string live() override {
    char id[8];
    snprintf(id, sizeof(id), "%04X", s.pairedSender);
    return "{\"sender\":" + dpvJsonText(s.pairedSender ? id : "") + "}";
  }
};

struct Sender : DpvWifiHost {
  std::string log = "Battery sensor: zero 1250 mV, volts x 1.000, amps x 1.000, battery on IP-\n";
  std::string settings() override {
    DpvForm f;
    f.choice("Sender", "simulator", "Simulator", 0, {{0, "Off"}, {1, "On"}});
    return f.json();
  }
  std::string save(const DpvFormValues &) override { return ""; }
  std::string command(const std::string &c) override { log += "> " + c + "\n"; return "Done"; }
  std::string live() override {
    return "{\"reading\":\"40.52 V   16.2 A   12.3 Wh used\",\"log\":" + dpvJsonText(log) +
           ",\"tools\":[[\"zero\",\"Zero the amps, motor off\",\"\"],[\"volts\",\"Set volts\",\"V on a multimeter\"],[\"cal\",\"Show calibration\",\"\"]]}";
  }
};

int main(int argc, char **argv) {
  if (argc < 3) return 1;
  port = atoi(argv[1]);
  srand(time(nullptr) ^ getpid());
  homeInRange = argc < 4 || strcmp(argv[3], "away");
  homeRefuses = argc > 3 && !strcmp(argv[3], "refused");
  Handset handset;
  Sender sender;
  bool isSender = !strcmp(argv[2], "sender");
  DpvWifi wifi(isSender ? (DpvWifiHost &)sender : handset, argv[2]);
  wifi.start();
  while (wifi.active() && !restarting) {
    wifi.loop();
    dpvFirmwareRunning(millis());
    if (wifi.status().phase == WifiJoining) delay(10);
    static bool told = false;
    if (!told && wifi.status().phase == WifiOn) {
      told = true;
      printf("password %s\nmessage %s\n", wifi.status().password, wifi.status().message);
      fflush(stdout);
    }
  }
}
