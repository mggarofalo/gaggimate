#ifndef PAIRINGOVERLAY_H
#define PAIRINGOVERLAY_H

#include <lvgl.h>

class PairingControl;

// The touch screen's pairing panel (openspec/specs/client-pairing/spec.md): the paired clients with a revoke button
// each, the "require pairing" switch, the count of unsigned requests, and "Pair", which shows a one-time code as a QR
// code and as text. Built in code on LVGL's top layer, so no generated EEZ screen changes. Call from the UI task only.
namespace pairing_overlay {

// Makes a tap on `trigger` open the panel. May be called again for the same object: the handler is attached once.
void attach(lv_obj_t *trigger, PairingControl &control);

} // namespace pairing_overlay

#endif // PAIRINGOVERLAY_H
