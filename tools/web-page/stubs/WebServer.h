#pragma once
#include <Arduino.h>
enum { HTTP_GET, HTTP_POST };
enum HTTPRawStatus { RAW_START, RAW_WRITE, RAW_END, RAW_ABORTED };
struct HTTPRaw { HTTPRawStatus status; size_t totalSize, currentSize; uint8_t buf[1436]; };
// Answers one request at a time, in the same order of calls as the real one
struct FakeClient { void stop() {} };
class WebServer {
  public:
    FakeClient client() { return {}; }
    typedef std::function<void()> Handler;
    explicit WebServer(int) {}
    void begin();
    void stop();
    void handleClient();
    void on(const char *path, int method, Handler handler, Handler upload = nullptr) { _routes.push_back({path, method, handler, upload}); }
    void onNotFound(Handler handler) { _missing = handler; }
    void collectHeaders(const char **, size_t) {}
    String header(const char *name) { return _headers[name]; }
    int clientContentLength() { return _length; }
    int args() { return _args.size(); }
    String argName(int i) { return _args[i].first; }
    String arg(int i) { return _args[i].second; }
    String arg(const char *name) { for (auto &a : _args) if (a.first == name) return a.second; return ""; }
    HTTPRaw &raw() { return _raw; }
    void sendHeader(const char *name, const char *value) { _extra += std::string(name) + ": " + value + "\r\n"; }
    void send(int code, const char *type, const char *text);
    void send_P(int code, const char *type, const char *text) { send(code, type, text); }

  private:
    struct Route { std::string path; int method; Handler handler, upload; };
    std::vector<Route> _routes;
    Handler _missing;
    std::map<std::string, String> _headers;
    std::vector<std::pair<String, String>> _args;
    HTTPRaw _raw;
    std::string _extra;
    int _length = 0, _listener = -1, _client = -1;
};
