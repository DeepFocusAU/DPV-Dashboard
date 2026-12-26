/*
  DpvForm.h - Describes settings to the web page, as JSON. The page builds its form from this,
  so a setting only has to be added here to appear there. Has no Arduino dependency.
*/
#ifndef DpvForm_h
#define DpvForm_h

#include <stdio.h>
#include <string>
#include <utility>
#include <vector>

typedef std::vector<std::pair<std::string, std::string>> DpvFormValues;  // Key and value, as sent by the page

inline std::string dpvJsonText(const std::string &text) {
  std::string out = "\"";
  for (char c : text) {
    if (c == '"' || c == '\\') (out += '\\') += c;
    else if (c == '\n') out += "\\n";
    else if ((unsigned char)c >= 0x20) out += c;
  }
  return out + '"';
}

// True if text is a whole number from 0 to most, with nothing else
inline bool dpvWholeNumber(const std::string &text, int most, int &value) {
  if (text.empty() || text.size() > 5) return false;
  int n = 0;
  for (char c : text) {
    if (c < '0' || c > '9') return false;
    n = n * 10 + (c - '0');
  }
  if (n > most) return false;
  value = n;
  return true;
}

struct DpvOption {
  int value;
  std::string name;
};

class DpvForm {
  public:
    // With decimals of 1, value and most are in tenths
    void number(const char *group, const char *key, const char *name, const char *unit, int value, int most, int decimals = 0) {
      start(group, key, name, value);
      _json += ",\"unit\":" + dpvJsonText(unit) + ",\"most\":" + std::to_string(most) + ",\"decimals\":" +
               std::to_string(decimals) + "}";
    }
    void choice(const char *group, const char *key, const char *name, int value, const std::vector<DpvOption> &options) {
      start(group, key, name, value);
      _json += ",\"options\":[";
      for (size_t i = 0; i < options.size(); i++) {
        _json += (i ? ",[" : "[") + std::to_string(options[i].value) + "," + dpvJsonText(options[i].name) + "]";
      }
      _json += "]}";
    }
    void text(const char *group, const char *key, const char *name, const std::string &value, int longest) {
      start(group, key, name, 0);
      _json += ",\"text\":" + dpvJsonText(value) + ",\"longest\":" + std::to_string(longest) + "}";
    }
    std::string json() const { return "[" + _json + "]"; }

  private:
    void start(const char *group, const char *key, const char *name, int value) {
      if (!_json.empty()) _json += ",";
      _json += "{\"group\":" + dpvJsonText(group) + ",\"key\":" + dpvJsonText(key) + ",\"name\":" + dpvJsonText(name) +
               ",\"value\":" + std::to_string(value);
    }
    std::string _json;
};

#endif
