#include "ClientAuthPlugin.h"

#include <Arduino.h>
#include <display/core/Event.h>
#include <display/core/PluginManager.h>
#include <esp_log.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <mbedtls/md.h>

ClientAuthPlugin ClientAuth;

using client_auth::Verdict;

static constexpr char LOG_TAG[] = "ClientAuth";
static constexpr int API_VERSION = 1; // "api" in /api/auth
// Request attribute that carries the verdict from the first check of a request to any later one.
static constexpr char VERDICT_ATTRIBUTE[] = "gm.auth";

static void fillRandom(uint8_t *out, size_t len) {
    uint32_t word = 0;
    for (size_t i = 0; i < len; i++) {
        if (i % 4 == 0)
            word = esp_random(); // hardware random numbers while Wi-Fi or Bluetooth is on, which it is by now
        out[i] = static_cast<uint8_t>(word >> (8 * (i % 4)));
    }
}

static client_auth::Digest hmacSha256(const uint8_t *key, size_t keyLen, const std::string &message) {
    client_auth::Digest digest{};
    if (mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), key, keyLen,
                        reinterpret_cast<const unsigned char *>(message.data()), message.size(), digest.data()) != 0) {
        ESP_LOGE(LOG_TAG, "HMAC failed");
        fillRandom(digest.data(), digest.size()); // a digest nobody can have guessed, so nothing matches it
    }
    return digest;
}

// Milliseconds since boot; 64 bits, so it does not wrap while a pairing window is open.
static uint64_t nowMs() { return static_cast<uint64_t>(esp_timer_get_time() / 1000); }

void ClientAuthPlugin::setup(Controller *, PluginManager *pluginManager) {
    {
        std::lock_guard<std::mutex> lock(mutex);
        table = store.load();
        uint8_t bytes[8];
        fillRandom(bytes, sizeof(bytes));
        boot = client_auth::toHex(bytes, sizeof(bytes));
    }
    pluginManager->on("controller:wifi:connect", [this](Event const &event) { accessPoint = event.getInt("AP") != 0; });
    pluginManager->on("webui:server:register",
                      [this](Event const &event) { registerRoutes(event.getPointer<AsyncWebServer>("server")); });
}

void ClientAuthPlugin::registerRoutes(AsyncWebServer *server) {
    if (server == nullptr)
        return;
    server->on("/api/auth", HTTP_GET, [this](AsyncWebServerRequest *request) { handleAuth(request); });
    server->on("/api/pair", HTTP_ANY, [this](AsyncWebServerRequest *request) { handlePair(request); });
    // Added after WebUIPlugin's Origin check, so a request from another site's page is refused before its token is
    // looked at. Runs before every route, static file and the WebSocket upgrade; not calling next() ends the request.
    server->addMiddleware([this](AsyncWebServerRequest *request, ArMiddlewareNext next) {
        const Verdict verdict = verdictFor(request);
        if (!client_auth::isAllowed(verdict)) {
            ESP_LOGW(LOG_TAG, "Refused %s %s: %s", request->methodToString(), request->url().c_str(),
                     client_auth::reason(verdict));
            request->send(401, "text/plain", client_auth::reason(verdict));
            return;
        }
        next();
    });
}

bool ClientAuthPlugin::authorize(AsyncWebServerRequest *request) { return client_auth::isAllowed(verdictFor(request)); }

Verdict ClientAuthPlugin::verdictFor(AsyncWebServerRequest *request) {
    if (request->hasAttribute(VERDICT_ATTRIBUTE))
        return static_cast<Verdict>(request->getAttribute(VERDICT_ATTRIBUTE, 0L));

    client_auth::Request facts;
    facts.method = request->methodToString();
    facts.path = request->url().c_str();
    facts.hasHeader = request->hasHeader(client_auth::TOKEN_HEADER);
    if (facts.hasHeader)
        facts.header = request->header(client_auth::TOKEN_HEADER).c_str();
    facts.hasParam = request->hasArg(client_auth::TOKEN_PARAM);
    if (facts.hasParam)
        facts.param = request->arg(client_auth::TOKEN_PARAM).c_str();

    Verdict verdict;
    {
        std::lock_guard<std::mutex> lock(mutex);
        const client_auth::Mode mode{table.requirePairing, accessPoint};
        verdict = client_auth::check(
            facts, mode, boot,
            [this](int cid) -> const client_auth::Key * {
                const client_table::Client *client = table.find(cid);
                return client == nullptr ? nullptr : &client->key;
            },
            windows, hmacSha256);
        if (verdict == Verdict::Unsigned)
            unsignedRequests++;
    }
    request->setAttribute(VERDICT_ATTRIBUTE, static_cast<long>(verdict));
    return verdict;
}

String ClientAuthPlugin::deviceId() {
    const uint64_t mac = ESP.getEfuseMac(); // the first octet of the address is the lowest byte
    char id[13];
    snprintf(id, sizeof(id), "%02x%02x%02x%02x%02x%02x", static_cast<unsigned>(mac & 0xff),
             static_cast<unsigned>(mac >> 8 & 0xff), static_cast<unsigned>(mac >> 16 & 0xff),
             static_cast<unsigned>(mac >> 24 & 0xff), static_cast<unsigned>(mac >> 32 & 0xff),
             static_cast<unsigned>(mac >> 40 & 0xff));
    return String(id);
}

// What a client needs before it can sign: who this is, whether signing is required, and the per-boot value.
void ClientAuthPlugin::handleAuth(AsyncWebServerRequest *request) {
    bool required;
    {
        std::lock_guard<std::mutex> lock(mutex);
        required = table.requirePairing;
    }
    AsyncResponseStream *response = request->beginResponseStream("application/json");
    response->addHeader("Cache-Control", "no-store");
    response->printf("{\"id\":\"%s\",\"api\":%d,\"auth\":%d,\"required\":%s,\"boot\":\"%s\"}", deviceId().c_str(), API_VERSION,
                     client_auth::SCHEME_VERSION, required ? "true" : "false", boot.c_str());
    request->send(response);
}

// A client redeems the code shown on the touch screen. Every failure gets the same answer and leaves the window open.
void ClientAuthPlugin::handlePair(AsyncWebServerRequest *request) {
    if (request->method() != HTTP_POST) {
        request->send(405, "text/plain", "Method not allowed");
        return;
    }
    const std::string cid = request->arg("cid").c_str();
    const std::string name = request->arg("name").c_str();
    int slot = 0;
    {
        std::lock_guard<std::mutex> lock(mutex);
        client_auth::Key key{};
        if (pairing.redeem(cid, request->arg("cn").c_str(), name, request->arg("proof").c_str(), nowMs(), hmacSha256, key)) {
            slot = atoi(cid.c_str());
            table.put(slot, name, key);
            windows[slot - 1].clear();
            store.save(table);
        }
    }
    if (slot == 0) {
        ESP_LOGW(LOG_TAG, "Refused a pairing request");
        request->send(403, "text/plain", "Pairing refused");
        return;
    }
    ESP_LOGI(LOG_TAG, "Paired client %d", slot);
    request->send(200, "application/json", String("{\"cid\":") + slot + "}");
}

PairingState ClientAuthPlugin::pairingState() {
    std::lock_guard<std::mutex> lock(mutex);
    const uint64_t now = nowMs();
    if (pairing.open && !pairing.isOpen(now))
        pairing.close(); // past its deadline: forget the code
    PairingState state;
    state.required = table.requirePairing;
    state.unsignedRequests = unsignedRequests;
    for (int cid = 1; cid <= client_auth::MAX_CLIENTS; cid++) {
        if (const client_table::Client *client = table.find(cid))
            state.clients.push_back({cid, client->name});
    }
    state.canPair = table.freeSlot() != 0;
    state.pairing = pairing.open;
    if (pairing.open) {
        state.pairingCid = pairing.cid;
        state.code = pairing.code;
        state.secondsLeft = pairing.secondsLeft(now);
    }
    return state;
}

bool ClientAuthPlugin::openPairing() {
    std::lock_guard<std::mutex> lock(mutex);
    const int slot = table.freeSlot();
    if (slot == 0)
        return false;
    pairing_code::Code code;
    fillRandom(code.data(), code.size());
    pairing.start(slot, code, nowMs());
    return true;
}

void ClientAuthPlugin::cancelPairing() {
    std::lock_guard<std::mutex> lock(mutex);
    pairing.close();
}

void ClientAuthPlugin::revokeClient(int cid) {
    std::lock_guard<std::mutex> lock(mutex);
    if (table.find(cid) == nullptr)
        return;
    table.remove(cid);
    windows[cid - 1].clear();
    store.save(table);
    ESP_LOGI(LOG_TAG, "Revoked client %d", cid);
}

void ClientAuthPlugin::setRequirePairing(bool required) {
    std::lock_guard<std::mutex> lock(mutex);
    if (table.requirePairing == required)
        return;
    table.requirePairing = required;
    store.save(table);
    ESP_LOGI(LOG_TAG, "Pairing is %s", required ? "required" : "not required");
}
