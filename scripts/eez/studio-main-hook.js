// Loaded into EEZ Studio's main process by build-project.mjs, through the debugger.
// Its only job is to load studio-renderer-hook.js into Studio's windows.
const path = require("path");
const { app, session } = require("electron");

app.once("ready", () => {
    session.defaultSession.setPreloads([path.join(__dirname, "studio-renderer-hook.js")]);
});
