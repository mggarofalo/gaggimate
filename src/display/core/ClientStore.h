#ifndef CLIENTSTORE_H
#define CLIENTSTORE_H

#include "ClientTable.h"

// Keeps the paired clients and the "require pairing" switch in their own NVS namespace, apart from Settings, so the
// settings API can neither read nor change them. Written only when a client is paired or revoked or the switch
// changes. Not thread-safe: the caller (ClientAuthPlugin) holds its lock.
class ClientStore {
  public:
    // An empty table when nothing is stored yet, and also (with a log line) when what is stored cannot be read.
    client_table::Table load();
    // False when the table could not be written; what was stored before is then still there.
    bool save(const client_table::Table &table);
};

#endif // CLIENTSTORE_H
