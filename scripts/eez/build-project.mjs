#!/usr/bin/env node
// Builds an EEZ Studio project without a person at the GUI:
//
//     node scripts/eez/build-project.mjs <project.eez-project>
//
// It runs Studio's own `--build-project` switch (packages/main/main.ts in
// github.com/eez-open/studio), which opens a hidden window, builds and quits. That
// switch alone drops the font sources and checks nothing (see studio-renderer-hook.js),
// so Studio is started paused under its debugger (`--inspect-brk`) and
// studio-main-hook.js is loaded into it before its first line runs. Nothing in the
// installed app is changed.
//
// Exit status: 0 only if the hook ran, the project's check found no error and Studio
// said the build finished.

import { spawn } from "node:child_process";
import { existsSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { createInterface } from "node:readline";
import { fileURLToPath } from "node:url";

const here = dirname(fileURLToPath(import.meta.url));
const HOOK_MARKERS = ["eez-hook: fonts cache added", "eez-hook: project checked"];
const CHECK_ERROR = "eez-check: error:";
const DONE_MARKER = "Build successfully finished";
const TIMEOUT_MS = Number(process.env.EEZ_TIMEOUT_S ?? 300) * 1000;

function studioBinary() {
    const candidates = [
        process.env.EEZ_STUDIO,
        "/Applications/EEZ Studio.app/Contents/MacOS/EEZ Studio",
        "/opt/eezstudio/eezstudio",
        "/usr/bin/eezstudio",
    ].filter(Boolean);
    const found = candidates.find((candidate) => existsSync(candidate));
    if (!found) {
        throw new Error(`EEZ Studio not found (set EEZ_STUDIO to its executable). Looked in:\n  ${candidates.join("\n  ")}`);
    }
    return found;
}

// Loads the hook into the paused main process, then lets it run.
async function loadHook(debuggerUrl) {
    const socket = new WebSocket(debuggerUrl);
    await new Promise((resolve, reject) => {
        socket.onopen = resolve;
        socket.onerror = () => reject(new Error(`cannot reach Studio's debugger at ${debuggerUrl}`));
    });
    let nextId = 0;
    const pending = new Map();
    let onPaused;
    const paused = new Promise((resolve) => (onPaused = resolve));
    socket.onmessage = ({ data }) => {
        const message = JSON.parse(data);
        if (message.method === "Debugger.paused") onPaused(message.params);
        pending.get(message.id)?.(message);
        pending.delete(message.id);
    };
    const call = (method, params = {}) =>
        new Promise((resolve) => {
            const id = ++nextId;
            pending.set(id, resolve);
            socket.send(JSON.stringify({ id, method, params }));
        });

    // --inspect-brk stops on the first line of Studio's main script, where `require` is in scope.
    await call("Debugger.enable");
    await call("Runtime.runIfWaitingForDebugger");
    const { callFrames } = await paused;
    const hook = join(here, "studio-main-hook.js");
    const loaded = await call("Debugger.evaluateOnCallFrame", {
        callFrameId: callFrames[0].callFrameId,
        expression: `require(${JSON.stringify(hook)}); "loaded"`,
    });
    if (loaded.result?.result?.value !== "loaded") {
        throw new Error(`the hook did not load in Studio: ${JSON.stringify(loaded)}`);
    }
    await call("Debugger.resume");
    socket.close();
}

async function main() {
    const [project] = process.argv.slice(2);
    if (!project || !existsSync(project)) {
        console.error("usage: build-project.mjs <project.eez-project>");
        return 2;
    }

    const studio = spawn(studioBinary(), [...(process.env.EEZ_VERBOSE ? ["--enable-logging=stderr"] : []), "--inspect-brk=127.0.0.1:0", "--build-project", resolve(project)], {
        stdio: ["ignore", "pipe", "pipe"],
    });
    const timer = setTimeout(() => {
        console.error(`eez: Studio did not finish in ${TIMEOUT_MS / 1000} s; killing it`);
        studio.kill("SIGKILL");
    }, TIMEOUT_MS);

    const seen = { hooks: new Set(), done: false, errors: [] };
    let hookFailure;
    createInterface({ input: studio.stdout }).on("line", (line) => {
        console.log(line);
        for (const marker of HOOK_MARKERS) if (line.includes(marker)) seen.hooks.add(marker);
        seen.done ||= line.includes(DONE_MARKER);
        if (line.startsWith(CHECK_ERROR) || /^\s*(Unhandled error|Error\b)/.test(line)) {
            seen.errors.push(line.trim());
        }
    });
    createInterface({ input: studio.stderr }).on("line", (line) => {
        const url = line.match(/Debugger listening on (ws:\/\/\S+)/)?.[1];
        if (url) {
            loadHook(url).catch((error) => {
                hookFailure = error;
                studio.kill("SIGKILL");
            });
        } else if (process.env.EEZ_VERBOSE) {
            console.error(line);
        }
    });

    const code = await new Promise((done) => studio.on("close", done));
    clearTimeout(timer);

    const problems = [];
    if (hookFailure) problems.push(hookFailure.message);
    if (code !== 0) problems.push(`Studio exited with ${code}`);
    for (const marker of HOOK_MARKERS) {
        if (!seen.hooks.has(marker)) problems.push(`the hook never said "${marker}" (has Studio changed?)`);
    }
    if (!seen.done) problems.push(`Studio never printed "${DONE_MARKER}"`);
    if (seen.errors.length) problems.push(`${seen.errors.length} error(s) above`);
    for (const problem of problems) console.error(`eez: ${problem}`);
    return problems.length ? 1 : 0;
}

process.exit(await main());
