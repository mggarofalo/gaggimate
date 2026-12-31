#ifndef NANOPBCOMM_BLE_CONSTANTS_H
#define NANOPBCOMM_BLE_CONSTANTS_H

#include <cstddef>
#include <cstdint>

// 247 + 4 byte L2CAP header fills exactly one 251 byte DLE link-layer PDU.
constexpr uint16_t BLE_MTU = 247;
constexpr uint16_t BLE_DLE_OCTETS = 251;
// Air time of a 251 byte PDU on the 1M PHY: (251 + 14) * 8 us.
constexpr uint16_t BLE_DLE_TIME_US = 2120;
// Largest single notify / write-without-response value (MTU minus the 3 byte ATT header).
constexpr size_t BLE_MAX_DATAGRAM = BLE_MTU - 3;

// Fork: least stack the BLE host task ("nimble_host") must have, in bytes. Each transport checks it against
// CONFIG_BT_NIMBLE_HOST_TASK_STACK_SIZE, which platformio.ini sets.
// The Endpoint decodes every frame, ACKs it and, on the controller, runs the send pump on that task. With
// NimBLE-Arduino's default of 4096 the controller overflowed as soon as a display connected, once SensorData had grown
// the Frame the ACK was built from by 120 bytes: stock firmware had less than that to spare. The ACK no longer needs a
// Frame (AckFrame.h); this doubles the stack as well, because what the rest of the host task needs is not known to be
// far under 4096. FORK.md has the figures.
constexpr size_t BLE_HOST_STACK_MIN = 8192;

#endif // NANOPBCOMM_BLE_CONSTANTS_H
