/*
  DpvUi.h - The pages and the settings menu, driven by two buttons.

  NEXT    changes page; in settings moves down, or steps the value being edited
  SELECT  opens settings; in settings opens a menu, or starts editing, then saves. Long numbers
          are set a digit at a time, and SELECT goes to the next digit first. A DPV is chosen by its
          maker first.
          On the compass page, locks or clears a heading instead
*/
#ifndef DpvUi_h
#define DpvUi_h

#include <DpvApp.h>
#include <DpvWifiStatus.h>
#include "Canvas.h"

enum UiEvent { UiNext, UiNextHeld, UiSelect };

// Requests from the menu, for the main program to carry out
struct UiActions {
  bool saveSettings = false;
  bool setSimulator = false;
  SimulatorMode simulator = SimulatorOff;
  bool pair = false;
  bool resetCharge = false;
  bool calibrateCompass = false;
  ZeroAction zero = ZeroNothing;
  bool wifi = false;        // Turn the handset's on
  bool senderWifi = false;  // Change the sender's
};

class DpvUi {
  public:
    enum Page { PageMain, PageCompass, PageAttitude, PagePower, PageRadio, PageSettings, PageCount };

    enum Item {
      ItemDpvMenu, ItemHandsetMenu,
      ItemDiveMode, ItemSimulator, ItemPair, ItemResetCharge, ItemDefault, ItemCapacity, ItemCells, ItemSingleMenu, ItemDoublesMenu, ItemRange, ItemSenderWifi,
      ItemSingle, ItemCruiseSingle, ItemMaxSingle, ItemDoubles, ItemCruiseDoubles, ItemMaxDoubles,
      ItemWater, ItemEndDive, ItemUnits, ItemCompass, ItemBrightness, ItemTimeout, ItemSleep, ItemFlip, ItemSensor, ItemZero, ItemWifi, ItemBack, ItemCount
    };

    // The settings are split up so everything is a few presses away
    enum Menu { MenuTop, MenuDpv, MenuSingle, MenuDoubles, MenuHandset };

    UiActions handle(UiEvent event, DpvSettings &settings, const DpvModel &model, uint32_t now);
    // Before each render. Leaves the menu if it has been left alone.
    void tick(uint32_t now, const DpvModel &model);
    void render(Canvas &c, const DpvModel &model, const DpvSettings &settings) const;

    // In place of the pages while the handset's Wi-Fi is on
    static void renderWifi(Canvas &c, const DpvWifiStatus &wifi, const char *version);

    Page page() const { return _page; }
    bool inMenu() const { return _inMenu; }
    bool editing() const { return _editing; }
    Item item() const { return _item; }
    int lockedHeading() const { return _lockedHeading; }  // -1 when not locked

  private:
    void step(const DpvSettings &settings);
    void steer(const DpvModel &model);
    void renderMain(Canvas &c, const DpvModel &m, const DpvSettings &s) const;
    void renderCompass(Canvas &c, const DpvModel &m, const DpvSettings &s) const;
    void renderAttitude(Canvas &c, const DpvModel &m, const DpvSettings &s) const;
    void renderPower(Canvas &c, const DpvModel &m, const DpvSettings &s) const;
    void renderRadio(Canvas &c, const DpvModel &m, const DpvSettings &s) const;
    void renderSettings(Canvas &c, const DpvModel &m, const DpvSettings &s) const;
    void valueText(Item item, const DpvModel &m, const DpvSettings &s, char *out, size_t size) const;

    Page _page = PageMain;
    bool _inMenu = false;
    bool _editing = false;
    uint8_t _digit = 0;  // Being edited, for values set a digit at a time
    bool _confirming = false;
    bool _showResult = false;  // Of pairing or a charge reset, until moving on
    int _lockedHeading = -1;
    bool _onCourse = false;
    bool _turnRight = false;
    int _lean = 0;  // On the main page: -1 rolled left, 1 right, 0 near level
    Menu _menu = MenuTop;
    Item _item = ItemDiveMode;
    DpvSettings _draft;  // Value being edited, applied on save
    int _draftDefault = -1;  // Place in the DPV list, -1 = no change
    SimulatorMode _draftSimulator = SimulatorOff;
    ZeroAction _draftZero = ZeroNothing;
    bool _canRemoveZero = false;
    uint32_t _lastEventAt = 0;
};

#endif
