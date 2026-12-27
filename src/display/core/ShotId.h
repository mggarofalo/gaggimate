#ifndef SHOTID_H
#define SHOTID_H

#include <cstddef>
#include <cstdint>

// A shot id names the shot's log and notes on storage and its entry in the shot index. Requests carry it as text;
// this turns the text into the number, so paths are built from the number and never from what the client sent.
// No Arduino types, so it is unit-tested on the host (test/test_shot_id).
namespace shot_id {

// Nine digits always fit in a uint32_t; a counter that adds one per shot never gets there.
constexpr size_t MAX_DIGITS = 9;

// True when text is 1 to MAX_DIGITS decimal digits; id then holds the number. Leading zeros are allowed, since the
// files are named by the padded number (000042).
inline bool parse(const char *text, uint32_t &id) {
    if (text == nullptr || *text == '\0')
        return false;
    uint32_t value = 0;
    size_t length = 0;
    for (const char *c = text; *c != '\0'; c++) {
        if (++length > MAX_DIGITS || *c < '0' || *c > '9')
            return false;
        value = value * 10 + static_cast<uint32_t>(*c - '0');
    }
    id = value;
    return true;
}

} // namespace shot_id

#endif // SHOTID_H
