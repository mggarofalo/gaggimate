// The ACK the endpoint writes by hand (AckFrame.h) against nanopb's own encoding of the same Frame, and through
// nanopb's decoder. The bytes must match: the peer may run firmware that still encodes its ACKs from a Frame.
// Host-side — pio test -e native -f test_ack_frame.

#include <unity.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

#include <pb_decode.h>
#include <pb_encode.h>

#include "AckFrame.h"
#include "gaggimate.pb.h"

namespace {

// Static: a Frame is hundreds of bytes, which is the reason AckFrame.h exists.
gaggimate_Frame frame;

const uint32_t IDS[] = {1, 127, 128, 300, 0x0FFFFFFF, 0x10000000, 0xFFFFFFFF};

} // namespace

void setUp() {}
void tearDown() {}

void test_matches_nanopb_encoding_of_the_frame() {
    for (uint32_t id : IDS) {
        memset(&frame, 0, sizeof(frame));
        frame.ack = id;
        uint8_t expected[16];
        pb_ostream_t os = pb_ostream_from_buffer(expected, sizeof(expected));
        TEST_ASSERT_TRUE_MESSAGE(pb_encode(&os, &gaggimate_Frame_msg, &frame), PB_GET_ERROR(&os));

        uint8_t actual[gm_proto::ACK_FRAME_MAX_BYTES];
        const size_t length = gm_proto::encodeAckFrame(id, actual, sizeof(actual));
        TEST_ASSERT_EQUAL_UINT(os.bytes_written, length);
        TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, actual, length);
    }
}

void test_decodes_as_a_pure_ack() {
    for (uint32_t id : IDS) {
        uint8_t buf[gm_proto::ACK_FRAME_MAX_BYTES];
        const size_t length = gm_proto::encodeAckFrame(id, buf, sizeof(buf));
        TEST_ASSERT_GREATER_THAN_UINT(0, length);

        memset(&frame, 0xFF, sizeof(frame));
        pb_istream_t is = pb_istream_from_buffer(buf, length);
        TEST_ASSERT_TRUE_MESSAGE(pb_decode(&is, &gaggimate_Frame_msg, &frame), PB_GET_ERROR(&is));
        TEST_ASSERT_EQUAL_UINT32(0, frame.id);
        TEST_ASSERT_EQUAL_UINT32(id, frame.ack);
        TEST_ASSERT_EQUAL_UINT(0, frame.payloads_count);
    }
}

void test_largest_id_fills_the_stated_maximum() {
    uint8_t buf[gm_proto::ACK_FRAME_MAX_BYTES];
    TEST_ASSERT_EQUAL_UINT(gm_proto::ACK_FRAME_MAX_BYTES, gm_proto::encodeAckFrame(0xFFFFFFFF, buf, sizeof(buf)));
}

void test_a_buffer_too_small_yields_nothing() {
    uint8_t buf[gm_proto::ACK_FRAME_MAX_BYTES];
    TEST_ASSERT_EQUAL_UINT(0, gm_proto::encodeAckFrame(0xFFFFFFFF, buf, gm_proto::ACK_FRAME_MAX_BYTES - 1));
    TEST_ASSERT_EQUAL_UINT(0, gm_proto::encodeAckFrame(1, buf, 1));
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_matches_nanopb_encoding_of_the_frame);
    RUN_TEST(test_decodes_as_a_pure_ack);
    RUN_TEST(test_largest_id_fills_the_stated_maximum);
    RUN_TEST(test_a_buffer_too_small_yields_nothing);
    return UNITY_END();
}
