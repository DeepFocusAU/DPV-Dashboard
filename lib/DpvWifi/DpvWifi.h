/*
  DpvWifi.h - The board's web page, to load firmware and change settings. Works like DecoPlayer's.

  Wi-Fi is off until start(). It then joins the saved home network, or after 15 seconds without it
  makes its own. Every change needs the page password, which is also the one for the board's own
  network. It turns off by itself after 10 minutes without use.

  New firmware goes to the half of the flash that is not running, and only takes over once all of
  it has arrived, is undamaged and is for this board. If it then doesn't run for 10 seconds, the
  next start goes back to the old one. After a load Wi-Fi comes back on once by itself, for 2
  minutes if it isn't used, so that the page can say which firmware is running.
*/
#ifndef DpvWifi_h
#define DpvWifi_h

#include <string>
#include "DpvForm.h"
#include "DpvWifiStatus.h"

// The build and version running, such as "cuda_12s 1a2b3c4"
const char *dpvFirmwareBuild();
const char *dpvFirmwareVersion();

// Call often from loop(). Confirms new firmware once it has run for 10 seconds.
void dpvFirmwareRunning(uint32_t now);

// What the page can do on this board
class DpvWifiHost {
  public:
    virtual ~DpvWifiHost() {}
    virtual std::string settings() = 0;                      // From DpvForm
    virtual std::string save(const DpvFormValues &values) = 0;  // Returns what is wrong, or nothing
    virtual std::string live() { return "{}"; }              // JSON, shown and refreshed on the page
    virtual std::string command(const std::string &) { return "This board has no commands"; }  // The same
    virtual const char *refusesFirmware() { return nullptr; }  // Why not now
    virtual void loading(const DpvWifiStatus &) {}           // Firmware is arriving. Nothing else runs until it is in.
};

class DpvWifi {
  public:
    // kind is "handset" or "sender"
    DpvWifi(DpvWifiHost &host, const char *kind) : _host(host), _kind(kind) {}
    void start();
    void stop();
    void loop();  // Call often
    bool active() const { return _status.phase != WifiOff; }
    const DpvWifiStatus &status();

  private:
    void load();
    bool resumeWanted();
    void joinHome();
    void makeOwn(const char *why);
    void serve();
    void addPages();
    bool allowed();
    void sendStatus();
    void saveSettings();
    void saveNetwork();
    void takeFirmware();
    void finishFirmware();
    void note(const char *text);

    DpvWifiHost &_host;
    const char *_kind;
    DpvWifiStatus _status;
    std::string _name;  // Of its own network
    std::string _homeName, _homePassword, _password;
    bool _useHome = true;
    bool _pagesAdded = false;
    uint32_t _startedAt = 0, _usedAt = 0;
    uint32_t _cpuMhz = 0;
    const char *_firmwareError = nullptr;
    bool _loading = false;
    bool _resumeChecked = false, _resumed = false;
};

#endif
