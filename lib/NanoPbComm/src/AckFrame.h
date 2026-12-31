#ifndef NANOPBCOMM_ACK_FRAME_H
#define NANOPBCOMM_ACK_FRAME_H

#include "gaggimate.pb.h"
#include <cstddef>
#include <cstdint>
#include <pb_encode.h>

namespace gm_proto {

// A pure ACK is Frame{id = 0, ack = <peer's frame id>, no payloads}: on the wire, the ack field alone.
// One tag byte and a varint of at most five bytes.
static constexpr size_t ACK_FRAME_MAX_BYTES = 6;

// Writes the ACK for frame `ack` (never 0) into buf and returns its length, 0 if it does not fit.
// It writes the one field itself, with nanopb's own primitives, so the caller needs no gaggimate_Frame. ACKs are sent
// from the transport's callback thread (the BLE host task), and a Frame is too large for that stack.
inline size_t encodeAckFrame(uint32_t ack, uint8_t *buf, size_t size) {
    pb_ostream_t os = pb_ostream_from_buffer(buf, size);
    if (!pb_encode_tag(&os, PB_WT_VARINT, gaggimate_Frame_ack_tag) || !pb_encode_varint(&os, ack))
        return 0;
    return os.bytes_written;
}

} // namespace gm_proto

#endif // NANOPBCOMM_ACK_FRAME_H
