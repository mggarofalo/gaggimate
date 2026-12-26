#ifndef PROFILEID_H
#define PROFILEID_H

#include <cctype>
#include <cstddef>

// A profile id names the profile's files on storage, so it may only hold characters that cannot leave their directory.
// Generated ids are short alphanumeric strings or UUIDs. No Arduino types, so it is unit-tested on the host
// (test/test_profile_id).
namespace profile_id {

constexpr size_t MAX_LENGTH = 64;

inline bool isValid(const char *id) {
    if (id == nullptr || *id == '\0')
        return false;
    size_t length = 0;
    for (const char *c = id; *c != '\0'; c++) {
        if (++length > MAX_LENGTH)
            return false;
        if (!isalnum(static_cast<unsigned char>(*c)) && *c != '-' && *c != '_')
            return false;
    }
    return true;
}

} // namespace profile_id

#endif // PROFILEID_H
