#ifndef CLIENTAUTHPLUGIN_H
#define CLIENTAUTHPLUGIN_H

#include <ESPAsyncWebServer.h>
#include <array>
#include <atomic>
#include <display/core/ClientAuth.h>
#include <display/core/ClientStore.h>
#include <display/core/PairingCode.h>
#include <display/core/PairingControl.h>
#include <display/core/Plugin.h>
#include <map>
#include <mutex>
#include <string>

class WebSocketHandler;

// Client pairing and signed requests (openspec/specs/client-pairing/spec.md): serves GET /api/auth and
// POST /api/pair, and checks the token of every other /api/ request and of the WebSocket upgrade before a handler
// runs. The rules are in display/core/ClientAuth.h, PairingCode.h and ClientTable.h; this class holds the state
// (clients, replay windows, the pairing window) and ties them to the web server, NVS and mbedTLS.
// The touch screen's pairing panel reaches it through PairingControl; there is no other way to change that state.
class ClientAuthPlugin : public Plugin, public PairingControl {
  public:
    void setup(Controller *controller, PluginManager *pluginManager) override;
    void loop() override {}

    // False when the request must not be handled. The verdict is worked out once per request and kept on it, so a
    // handler that sees body data before the server's middleware runs (an upload) can ask as well, and the token's
    // counter is still spent only once.
    bool authorize(AsyncWebServerRequest *request);

    // Open WebSockets. A token is checked once, at the upgrade, so the plugin keeps the list of sockets it admitted:
    // turning the requirement on or revoking a client takes sockets off it and asks them to close, and a message from
    // a socket that is not on it must not be acted on. Called by WebSocketHandler from its event handler.
    bool socketOpened(uint32_t id, AsyncWebServerRequest *upgrade); // false: close it
    void socketClosed(uint32_t id);
    bool socketAllowed(uint32_t id);

    // The factory MAC address as 12 lower-case hex characters: "id" in /api/auth and in the mDNS TXT record.
    static String deviceId();

    // PairingControl: called from the UI task.
    PairingState pairingState() override;
    bool openPairing() override;
    void cancelPairing() override;
    bool revokeClient(int cid) override;
    bool setRequirePairing(bool required) override;

  private:
    void registerRoutes(AsyncWebServer *server);
    void handleAuth(AsyncWebServerRequest *request);
    void handlePair(AsyncWebServerRequest *request);
    client_auth::Verdict verdictFor(AsyncWebServerRequest *request);
    client_auth::Mode mode() const { return {table.requirePairing, accessPoint}; }
    void closeSocketsThatMayNotStay();

    // The web server task checks requests while the UI task pairs, revokes and switches: one lock for all of it.
    std::mutex mutex;
    ClientStore store;
    client_table::Table table;
    std::array<client_auth::ReplayWindow, client_auth::MAX_CLIENTS> windows{};
    pairing_code::Window pairing;
    uint32_t pairingSerial = 0;
    std::map<uint32_t, int> sockets; // admitted WebSocket id -> the slot its upgrade was signed with, 0 for none
    WebSocketHandler *wsHandler = nullptr;
    uint32_t unsignedRequests = 0;
    std::string boot; // 16 hex characters, new at every boot
    std::atomic<bool> accessPoint{false};
};

extern ClientAuthPlugin ClientAuth;

#endif // CLIENTAUTHPLUGIN_H
