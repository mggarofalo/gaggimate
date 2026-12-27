#ifndef CLIENTTABLE_H
#define CLIENTTABLE_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "ClientAuth.h"

// The paired clients and the "require pairing" switch, and how they are written to storage: one string of lower-case
// hex holding a version byte, the switch, and 8 records of {used, name[24], key[32]}. STL only; unit-tested on the
// host (test/test_client_table). ClientStore puts the string in NVS.
namespace client_table {

constexpr uint8_t VERSION = 1;
constexpr size_t NAME_BYTES = 24;
constexpr size_t RECORD_BYTES = 1 + NAME_BYTES + sizeof(client_auth::Key);
constexpr size_t TABLE_BYTES = 2 + client_auth::MAX_CLIENTS * RECORD_BYTES;

struct Client {
    bool used = false;
    std::string name; // 1 to 24 bytes
    client_auth::Key key{};
};

struct Table {
    bool requirePairing = false;
    std::array<Client, client_auth::MAX_CLIENTS> clients; // slot n is clients[n - 1]

    // The client in a slot, or nullptr when the number is out of range or the slot is empty.
    const Client *find(int cid) const {
        if (cid < 1 || cid > client_auth::MAX_CLIENTS || !clients[cid - 1].used)
            return nullptr;
        return &clients[cid - 1];
    }
    // The lowest empty slot, or 0 when all are used.
    int freeSlot() const {
        for (int cid = 1; cid <= client_auth::MAX_CLIENTS; cid++) {
            if (!clients[cid - 1].used)
                return cid;
        }
        return 0;
    }
    void put(int cid, const std::string &name, const client_auth::Key &key) {
        clients[cid - 1].used = true;
        clients[cid - 1].name = name.substr(0, NAME_BYTES);
        clients[cid - 1].key = key;
    }
    void remove(int cid) {
        if (cid >= 1 && cid <= client_auth::MAX_CLIENTS)
            clients[cid - 1] = Client{};
    }
};

inline std::string encode(const Table &table) {
    std::vector<uint8_t> bytes(TABLE_BYTES, 0);
    bytes[0] = VERSION;
    bytes[1] = table.requirePairing ? 1 : 0;
    for (size_t i = 0; i < table.clients.size(); i++) {
        const Client &client = table.clients[i];
        if (!client.used)
            continue;
        uint8_t *record = &bytes[2 + i * RECORD_BYTES];
        record[0] = 1;
        for (size_t k = 0; k < client.name.size() && k < NAME_BYTES; k++)
            record[1 + k] = static_cast<uint8_t>(client.name[k]);
        for (size_t k = 0; k < client.key.size(); k++)
            record[1 + NAME_BYTES + k] = client.key[k];
    }
    const std::string hex = client_auth::toHex(bytes.data(), bytes.size());
    client_auth::wipe(bytes.data(), bytes.size());
    return hex;
}

// False for anything encode() could not have written: wrong length, not hex, another version, a flag that is neither
// 0 nor 1, a used record without a name. The caller then starts with an empty table.
inline bool decode(const std::string &hex, Table &table) {
    std::vector<uint8_t> bytes(TABLE_BYTES);
    if (!client_auth::fromHex(hex, bytes.data(), bytes.size()) || bytes[0] != VERSION || bytes[1] > 1)
        return false;
    Table result;
    result.requirePairing = bytes[1] == 1;
    for (size_t i = 0; i < result.clients.size(); i++) {
        const uint8_t *record = &bytes[2 + i * RECORD_BYTES];
        if (record[0] > 1)
            return false;
        if (record[0] == 0)
            continue;
        Client &client = result.clients[i];
        client.used = true;
        for (size_t k = 0; k < NAME_BYTES && record[1 + k] != 0; k++)
            client.name += static_cast<char>(record[1 + k]);
        if (client.name.empty())
            return false;
        for (size_t k = 0; k < client.key.size(); k++)
            client.key[k] = record[1 + NAME_BYTES + k];
    }
    table = result;
    return true;
}

} // namespace client_table

#endif // CLIENTTABLE_H
