// Loaded into EEZ Studio's hidden window before its own code (see studio-main-hook.js).
// It makes up for two things Studio's `--build-project` leaves out, both present in
// 0.29.0 and still on Studio's main branch on 2027-01-01. Messages sent on
// "on-build-project-message" are printed by Studio's main process; build-project.mjs
// reads them.
const Module = require("module");
const { ipcRenderer } = require("electron");

const say = (text) => ipcRenderer.send("on-build-project-message", text);

// 1. Fonts. The build opens the project in a "read-only" store, which has no fonts
//    cache, and Font.buildLvglFontDefinition() dereferences it. The TypeError is caught
//    and dropped, so no font source is written and the last build's fonts/*.c are then
//    deleted as orphans. A read-only store gets the cache the editor's store has.
function giveFontsCache(ProjectStore, FontsCacheStore) {
    const create = ProjectStore.create;
    ProjectStore.create = function (context) {
        const store = create.call(this, context);
        if (!store.fontsCacheStore) {
            store.fontsCacheStore = new FontsCacheStore(store);
            say("eez-hook: fonts cache added to the read-only project store");
        }
        return store;
    };
}

// 2. Checks. The editor checks the project in the background and the build reports what
//    that found; nothing runs the check here, so "No error and no warning detected" is
//    said of any project, and a button whose action does not exist gets an empty
//    handler. The check is run before the build and its findings are printed.
const MESSAGE_ERROR = 1; // MessageType in Studio's packages/project-editor/core/object.ts
const MESSAGE_WARNING = 2;

function checkBeforeBuild(ProjectStore, ProjectEditor) {
    const build = ProjectStore.prototype.build;
    ProjectStore.prototype.build = function () {
        const print = (messages, path) => {
            for (const message of messages) {
                if (message.messages) {
                    print(message.messages, [...path, message.text]);
                } else if (message.type === MESSAGE_ERROR || message.type === MESSAGE_WARNING) {
                    const kind = message.type === MESSAGE_ERROR ? "error" : "warning";
                    say(`eez-check: ${kind}: ${[...path, message.text].join(" / ")}`);
                }
            }
        };
        print(ProjectEditor.build.backgroundCheck(this), []);
        say("eez-hook: project checked");
        return build.call(this);
    };
}

const load = Module._load;
let hooked = false;

Module._load = function (request, parent, isMain) {
    const loaded = load.call(this, request, parent, isMain);
    const ProjectStore = loaded && loaded.ProjectStore;
    if (!hooked && typeof ProjectStore === "function" && typeof ProjectStore.create === "function") {
        hooked = true;
        // Resolved as Studio's own module resolves them; this file is outside Studio's paths.
        const studio = (name) => load.call(this, name, parent, false);
        giveFontsCache(ProjectStore, studio("project-editor/store/fonts-cache").FontsCacheStore);
        checkBeforeBuild(ProjectStore, studio("project-editor/project-editor-interface").ProjectEditor);
    }
    return loaded;
};
