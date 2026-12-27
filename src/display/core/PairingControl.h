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
    bool pairing = false;          // a pairing window is open; the three fields below describe it
    int pairingCid = 0;
    pairing_code::Code code{};
    uint32_t secondsLeft = 0;
};

class PairingControl {
  public:
    virtual ~PairingControl() = default;

    virtual PairingState pairingState() = 0;
    // Opens a pairing window with a new code for the lowest free slot, replacing an open one. False when no slot is free.
    virtual bool openPairing() = 0;
    virtual void cancelPairing() = 0;
    virtual void revokeClient(int cid) = 0;
    virtual void setRequirePairing(bool required) = 0;
};

#endif // PAIRINGCONTROL_H
