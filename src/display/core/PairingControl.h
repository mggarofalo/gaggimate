#ifndef PAIRINGCONTROL_H
#define PAIRINGCONTROL_H

#include <cstdint>
#include <string>
#include <vector>

#include "PairingCode.h"

// What the touch screen's pairing panel sees and does. The panel is the only caller: nothing here is reachable from
// the network. No Arduino or UI types, so the plugin behind it builds without a screen and the panel without the plugin.
struct PairingState {
    struct Client {
        int cid;
        std::string name;
    };
    bool required = false;         // the "require pairing" switch
    uint32_t unsignedRequests = 0; // protected requests without a token since boot
    std::vector<Client> clients;   // by slot
    bool canPair = false;          // a slot is free
    bool pairing = false;          // a pairing window is open; the fields below describe it
    uint32_t pairingSerial = 0;    // changes with every window, so the panel can tell a new code without keeping the old
    int pairingCid = 0;
    pairing_code::Code code{};
    uint32_t secondsLeft = 0;

    // Wherever a copy of the state lived (a task's stack, usually), the code does not stay behind.
    ~PairingState() { client_auth::wipe(code.data(), code.size()); }
};

class PairingControl {
  public:
    virtual ~PairingControl() = default;

    virtual PairingState pairingState() = 0;
    // Opens a pairing window with a new code for the lowest free slot, replacing an open one. False when no slot is free.
    virtual bool openPairing() = 0;
    virtual void cancelPairing() = 0;
    // Both return false, and change nothing, when the change could not be stored.
    virtual bool revokeClient(int cid) = 0;
    virtual bool setRequirePairing(bool required) = 0;
};

#endif // PAIRINGCONTROL_H
