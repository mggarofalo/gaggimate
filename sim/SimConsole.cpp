#include "SimConsole.h"

#include "SdlDriver.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <SDL.h>
#include <WiFi.h>
#include <cstdio>
#include <deque>
#include <display/core/Controller.h>
#include <display/main.h>
#include <display/plugins/ClientAuthPlugin.h>
#include <display/ui/default/DefaultUI.h>
#include <display/ui/default/RadialShotView.h>
#include <lvgl.h>
#include <poll.h>
#include <sstream>
#include <string>
#include <unistd.h>

namespace {

constexpr unsigned long TAP_HOLD_MS = 120;   // long enough for LVGL to see the press, short of a long press
constexpr unsigned long TAP_SETTLE_MS = 400; // time for the click to be handled and drawn before the next command

bool enabled = false;
std::string pending; // bytes read, not yet a whole line
std::deque<std::string> commands;
unsigned long busyUntil = 0; // commands wait while a tap or a `wait` is in progress
unsigned long releaseAt = 0; // when to lift the simulated finger; 0 when it is up
int tapX = 0;
int tapY = 0;

void reply(const std::string &text) {
    printf("sim> %s\n", text.c_str());
    fflush(stdout);
}

void pushMouse(Uint32 type, int x, int y) {
    SDL_Event event{};
    event.type = type;
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = x;
    event.button.y = y;
    SDL_PushEvent(&event);
}

std::string pairingState() {
    const PairingState state = ClientAuth.pairingState();
    JsonDocument doc;
    doc["required"] = state.required;
    doc["unsigned"] = state.unsignedRequests;
    doc["canPair"] = state.canPair;
    JsonArray clients = doc["clients"].to<JsonArray>();
    for (const auto &client : state.clients) {
        JsonObject item = clients.add<JsonObject>();
        item["cid"] = client.cid;
        item["name"] = client.name.c_str();
    }
    doc["pairing"] = state.pairing;
    if (state.pairing) {
        doc["cid"] = state.pairingCid;
        doc["typed"] = pairing_code::typed(state.pairingCid, state.code).c_str();
        doc["secondsLeft"] = state.secondsLeft;
    }
    String out;
    serializeJson(doc, out);
    return out.c_str();
}

// What the display shows: the screen, how many tap handlers the info screen's QR code has (-1 when that screen does
// not exist), and whether anything sits on LVGL's top layer (the pairing panel).
std::string uiState() {
    int handlers = -1;
    if (objects.qrcode != nullptr)
        handlers = objects.qrcode->spec_attr == nullptr ? 0 : objects.qrcode->spec_attr->event_dsc_cnt;
    return "{\"screen\":" + std::to_string(static_cast<int>(controller.getUI()->getCurrentScreen())) +
           ",\"qrHandlers\":" + std::to_string(handlers) +
           ",\"topLayer\":" + std::to_string(lv_obj_get_child_cnt(lv_layer_top())) +
           ",\"flushPrompt\":" + (controller.getUI()->isFlushPromptVisible() ? "1" : "0") + "}";
}

// The radial shot view (openspec/specs/shot-view/spec.md): whether it is on the display, what it hid, and its shot.
std::string shotViewState() {
    const radial_shot_view::State state = radial_shot_view::state();
    const auto flag = [](bool value) { return value ? "true" : "false"; };
    return std::string("{\"built\":") + flag(state.built) + ",\"shown\":" + flag(state.shown) +
           ",\"dialsHidden\":" + flag(state.dialsHidden) + ",\"contentsHidden\":" + flag(state.contentsHidden) +
           ",\"running\":" + flag(state.running) + ",\"stopIsPause\":" + flag(state.stopIsPause) +
           ",\"samples\":" + std::to_string(state.samples) + ",\"periodMs\":" + std::to_string(state.periodMs) +
           ",\"controlX\":" + std::to_string(state.controlX) + ",\"controlY\":" + std::to_string(state.controlY) + "}";
}

void run(const std::string &line) {
    std::istringstream words(line);
    std::string command, first, second;
    words >> command >> first >> second;
    if (command == "tap" && !second.empty()) {
        tapX = atoi(first.c_str());
        tapY = atoi(second.c_str());
        pushMouse(SDL_MOUSEBUTTONDOWN, tapX, tapY);
        releaseAt = millis() + TAP_HOLD_MS;
        busyUntil = releaseAt + TAP_SETTLE_MS;
        reply("ok");
    } else if (command == "wait") {
        busyUntil = millis() + strtoul(first.c_str(), nullptr, 10);
        reply("ok");
    } else if (command == "shot" && !first.empty()) {
        SdlDriver::getInstance()->screenshot(first.c_str());
        reply("ok");
    } else if (command == "screen" && (first == "info" || first == "standby")) {
        controller.getUI()->changeScreen(first == "info" ? SCREEN_ID_INFO_SCREEN : SCREEN_ID_STANDBY_SCREEN);
        busyUntil = millis() + TAP_SETTLE_MS;
        reply("ok");
    } else if (command == "flush" && first == "ask") {
        controller.getUI()->askFlush();
        busyUntil = millis() + TAP_SETTLE_MS;
        reply("ok");
    } else if (command == "ui") {
        reply(uiState());
    } else if (command == "shotview") {
        reply(shotViewState());
    } else if (command == "pairing" && first == "state") {
        reply(pairingState());
    } else if (command == "pairing" && first == "open") {
        reply(ClientAuth.openPairing() ? pairingState() : "error: no free slot");
    } else if (command == "pairing" && first == "cancel") {
        ClientAuth.cancelPairing();
        reply("ok");
    } else if (command == "pairing" && first == "revoke" && !second.empty()) {
        reply(ClientAuth.revokeClient(atoi(second.c_str())) ? "ok" : "error: not saved");
    } else if (command == "pairing" && first == "require" && (second == "on" || second == "off")) {
        reply(ClientAuth.setRequirePairing(second == "on") ? "ok" : "error: not saved");
    } else if (command == "nvs" && first == "fail" && (second == "on" || second == "off")) {
        g_simNvsFail = second == "on";
        reply("ok");
    } else if (command == "controller" && first == "diagnostics" && (second == "on" || second == "off")) {
        controller.getClientController()->simulateDiagnostics(second == "on");
        reply("ok");
    } else if (command == "controller" && first == "trip") {
        controller.getClientController()->simulateSilentTrip();
        reply("ok");
    } else if (command == "controller" && first == "error" && !second.empty()) {
        controller.getClientController()->simulateError(atoi(second.c_str()));
        reply("ok");
    } else if (command == "wifi" && first == "state") {
        reply("{\"mode\":" + std::to_string(static_cast<int>(WiFi.getMode())) +
              ",\"connected\":" + (WiFi.status() == WL_CONNECTED ? "true" : "false") +
              ",\"begins\":" + std::to_string(WiFi.simBegins) + "}");
    } else if (command == "wifi" && first == "misses" && !second.empty()) {
        WiFi.simMisses = atoi(second.c_str());
        reply("ok");
    } else if (command == "wifi" && first == "clients" && !second.empty()) {
        WiFi.simApClients = atoi(second.c_str());
        reply("ok");
    } else if (command == "quit") {
        reply("ok");
        SDL_Event event{};
        event.type = SDL_QUIT;
        SDL_PushEvent(&event);
    } else if (!command.empty()) {
        reply("error: unknown command: " + line);
    }
}

void readInput() {
    pollfd in{STDIN_FILENO, POLLIN, 0};
    while (enabled && poll(&in, 1, 0) > 0) {
        char buffer[512];
        const ssize_t count = read(STDIN_FILENO, buffer, sizeof(buffer));
        if (count <= 0) { // end of input: stop reading, keep running
            enabled = false;
            break;
        }
        pending.append(buffer, static_cast<size_t>(count));
    }
    size_t newline;
    while ((newline = pending.find('\n')) != std::string::npos) {
        commands.push_back(pending.substr(0, newline));
        pending.erase(0, newline + 1);
    }
}

} // namespace

void simConsoleEnable() { enabled = true; }

void simConsolePoll() {
    if (!enabled && commands.empty() && releaseAt == 0)
        return;
    readInput();
    const unsigned long now = millis();
    if (releaseAt != 0 && now >= releaseAt) {
        pushMouse(SDL_MOUSEBUTTONUP, tapX, tapY);
        releaseAt = 0;
    }
    if (now < busyUntil || commands.empty())
        return;
    const std::string line = commands.front();
    commands.pop_front();
    run(line);
}
