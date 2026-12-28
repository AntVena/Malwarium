// screen_host.h: what any screen may ask of the game, whichever screen it is.
//
// The records it reads, the two clocks it draws off and the moves every menu shares. A
// screen's own `*Host` extends this with what only that screen needs, so an interface lists
// what is particular to its screen. Inherited virtually: a host built from several others
// (CfgHost) still has one of these.
#pragma once

#include "core/audio/sound.h"

namespace mal {

class ContentRegistry;
class DeviceStatus;
class Inventory;
struct Operator;
struct Pet;
struct RigAccount;
struct Settings;
struct SpriteData;

class ScreenHost {
public:
    virtual const ContentRegistry& content() const = 0;
    virtual const Operator& operatorRecord() const = 0;
    const RigAccount& rig() const;   // the operator's Rig Shop account
    virtual const Pet& petRecord() const = 0;
    virtual const Settings& settingsRecord() const = 0;
    virtual const Inventory& inventory() const = 0;
    virtual const DeviceStatus& deviceStatus() const = 0;
    virtual const SpriteData* petSprite() const = 0;   // the active pet's sheet, or null

    virtual int screenBeat() const = 0;   // the shared heartbeat
    virtual int fxBeat() const = 0;       // the faster clock a dissolve runs on

    virtual void openDetail() = 0;        // a list -> the focused row's page
    virtual void closeDetail() = 0;       // the page -> its list
    virtual void leaveToCarousel() = 0;
    virtual void armHoldB() = 0;          // B pressed; the release or the hold decides
    virtual void playSound(Sound s) = 0;

protected:
    ~ScreenHost() = default;
};

}  // namespace mal
