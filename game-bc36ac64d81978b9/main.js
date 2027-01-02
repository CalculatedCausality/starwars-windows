"use strict";

const host = document.querySelector("#game");
const notice = document.querySelector("#notice");
const dialog = document.querySelector("dialog");
const gameTitle = document.title;
const sound = document.querySelector("#sound");
const runtimeScript = document.currentScript.src;
let manifest, current, context, controller;
const touch = createTouchControls(host, document.querySelector("#touch"), () => playing() && current.worker);

function showNotice(text, stopped = false) {
    notice.querySelector("p").textContent = text;
    notice.querySelector("nav").hidden = !stopped;
    notice.hidden = false;
    if (stopped) {
        document.title = gameTitle;
        notice.querySelector("a").focus();
    }
}

// Queue the first title music blocks until the browser allows playback.
// Give each waiting level its own mute switch.
function audioForLevel() {
    const gain = context.createGain();
    gain.connect(context.destination);
    const audio = createTPMAudio({
        get currentTime() { return context.currentTime; },
        sampleRate: context.sampleRate,
        createBuffer: context.createBuffer.bind(context),
        createBufferSource: context.createBufferSource.bind(context),
        destination: gain
    });
    return {
        receive: audio.receive,
        mute: muted => { gain.gain.value = muted ? 0 : 1; },
        close() { audio.close(); gain.disconnect(); }
    };
}

function enableAudio() {
    sound.hidden = true;
    if (current?.video) current.video.muted = false;
    context ??= new AudioContext();
    if (context.state !== "running") context.resume().catch(console.warn);
    for (let level = current; level; level = level.parent) {
        if (level.audio) continue;
        level.audio = audioForLevel();
        level.audio.mute(!level.active);
        for (const message of level.pending) level.audio.receive(message);
        level.pending.length = 0;
    }
}
sound.addEventListener("click", enableAudio);
for (const event of ["keydown", "pointerdown", "pointerup"]) {
    // Leave the button under the pointer until click. Hiding it on the
    // initial press can send the matching mouse event to the movie and skip it.
    window.addEventListener(event, e => { if (e.target !== sound) enableAudio(); }, true);
}

function syncFocus() {
    if (!current) return;
    const active = !document.hidden && document.hasFocus() && !dialog.open;
    if (active === current.active) return;
    current.active = active;
    current.audio?.mute(!active);
    if (current.video) {
        if (active) current.resumeMovie();
        else current.video.pause();
    }
    const pause = !active && !dialog.open && !current.controls?.nativePause && touch.playing();
    current.worker.postMessage({type:"focus", active, pause});
    if (!active) {
        touch.cancel();
        current.pad = null;
        releasePointer();
        rumble(0, 0);
    }
}
window.addEventListener("focus", syncFocus);
window.addEventListener("blur", syncFocus);
document.addEventListener("visibilitychange", syncFocus);

function stopMovie(level) {
    const video = level.video;
    if (!video) return;
    level.video = level.resumeMovie = null;
    video.onended = video.onerror = video.onplaying = null;
    video.pause();
    video.removeAttribute("src");
    video.load();
    video.remove();
    level.view.style.opacity = "";
    sound.hidden = true;
    if (current === level) notice.hidden = level.painted;
}

function startMovie(level, {url, serial}) {
    stopMovie(level);
    const video = level.video = document.createElement("video");
    const complete = result => {
        if (level.video === video) level.worker.postMessage({type:"movieEnd", serial, result});
    };
    video.onended = () => complete(1);
    video.onerror = () => complete(0);
    video.playsInline = true;
    video.muted = !context;
    video.onloadedmetadata = () => {
        // Same centred, double-scanned 4:3 picture as native movieDraw.
        const h = video.videoHeight;
        video.style.width = `${video.videoWidth / 320 * 75}%`;
        video.style.height = `${(h > 240 ? h / 2 : h) / 240 * 100}%`;
    };
    video.src = url;
    host.append(video);
    level.view.style.opacity = "0";
    level.painted = true;
    touch.show(level.controls);
    showNotice(level.active ? "Loading movie…" : "Return to the game to play the movie.");
    video.onplaying = () => {
        if (current !== level || level.video !== video) return;
        notice.hidden = true;
        sound.hidden = !video.muted;
    };
    level.resumeMovie = async () => {
        try {
            await video.play();
        } catch (err) {
            if (level.video !== video || !level.active) return;
            if (err.name !== "NotAllowedError" || video.muted) return complete(0);
            video.muted = true;
            try { await video.play(); } catch { if (level.active) complete(0); }
        }
    };
    if (level.active) level.resumeMovie();
}

function activate(level) {
    touch.show(null);
    sound.hidden = true;
    if (current) {
        releasePointer();
        rumble(0, 0);
        current.audio?.mute(true);
        current.worker.postMessage({type:"focus", active:false});
        current.active = false;
        current.pad = null;
        // Detaching a transferred canvas while the level waits can destroy
        // its presentation surface. Only dispose() removes the view.
        current.view.hidden = true;
    }
    current = level;
    if (!level) return;
    if (!level.view.isConnected) host.prepend(level.view);
    level.view.hidden = false;
    document.title = level.title;
    notice.hidden = level.painted;
    if (!level.painted) showNotice(level.loading);
    else if (!level.editor) touch.show(level.controls);
    level.view.focus({preventScroll:true});
    syncFocus();
}

function dispose(level) {
    stopMovie(level);
    level.worker.terminate();
    level.display.close();
    for (const message of level.pending) message.port?.close();
    level.audio?.close();
    level.editor?.close();
    level.view.remove();
    level.closed = true;
}

function finish(level, code, error) {
    if (level.closed) return;
    if (level === current) {
        if (dialog.open) dialog.close();
        const parent = level.parent;
        activate(parent);
        if (parent) {
            parent.worker.postMessage({type:"returned", code});
            if (error) {
                console.error(error);
                // Restore failures already have native notices.
                if (level.fromEditor) window.alert(error);
            }
        } else {
            showNotice(error || (code ? "The game stopped unexpectedly." : "Game closed."), true);
        }
    } else {
        // A waiting worker failed, or the old menu exited after a restore.
        for (let child = current; child; child = child.parent) {
            if (child.parent === level) child.parent = level.parent;
        }
        if (error) console.error(error);
    }
    dispose(level);
}

function ask(level, {title, text, flags}) {
    const buttons = (flags & 15) === 4 ? [["Yes",6],["No",7]] :
                    (flags & 15) === 5 ? [["Retry",4],["Cancel",2]] : [["OK",1]];
    dialog.querySelector("h2").textContent = title;
    dialog.querySelector("p").textContent = text;
    dialog.querySelector("form").replaceChildren(...buttons.map(([label, value], i) => {
        const button = document.createElement("button");
        button.textContent = label;
        button.value = value;
        button.autofocus = i === Number(!!(flags & 256));
        return button;
    }));
    dialog.returnValue = String(buttons.at(-1)[1]);
    dialog.onclose = () => {
        if (level !== current) return;
        level.worker.postMessage({type:"answer", value:Number(dialog.returnValue)});
        syncFocus();
    };
    waitForRelease = true;
    dialog.showModal();
    syncFocus();
}

function waitsForChild(args) {
    return ["--editor","--play-edited","--load"]
        .some(option => args.includes(option));
}

function receive(level, data) {
    if (level.closed) return;
    if (data.type === "exit") return finish(level, data.code, data.error);
    if (data.type === "display") {
        level.display.receive(data).catch(error => finish(level, 1, error.message));
        return;
    }
    if (data.type === "audio") {
        if (level.audio) level.audio.receive(data);
        else if (data.op === "reset" || data.op === "close") {
            // A skipped movie can own a large PCM buffer before the first
            // gesture. Keep only the open channel if it will be reused.
            level.pending = level.pending.filter(message => {
                if (message.id !== data.id) return true;
                if (data.op === "reset" && message.op === "open") return true;
                message.port?.close();
                return false;
            });
        } else level.pending.push(data);
        return;
    }
    if (level !== current) return;
    switch (data.type) {
    case "movie": startMovie(level, data); break;
    case "movieStop": stopMovie(level); break;
    case "controls":
        level.controls = data;
        if (level.painted) touch.show(data);
        break;
    case "gpu": console.info(data.info.backend, data.info); break;
    case "title": document.title = level.title = data.title; break;
    case "editor":
        level.editor.receive(data);
        if (data.event !== "start") break;
        document.title = level.title = "Map editor";
        // The editor paints its own map without a SwapBuffers message.
        level.view.querySelector("canvas").focus();
        // fall through
    case "paint":
        level.painted = true;
        notice.hidden = true;
        if (!level.editor) touch.show(level.controls);
        break;
    case "ask": ask(level, data); break;
    case "aim":
        level.view.classList.toggle("aim", data.on);
        if (!data.on) releasePointer();
        break;
    case "rumble": rumble(data.strong, data.weak); break;
    case "launch":
        try { launch(data.args); }
        catch (error) {
            if (!waitsForChild(data.args)) throw error;
            level.worker.postMessage({type:"returned", code:1});
            if (data.args.includes("--editor")) window.alert(error.message);
        }
        break;
    case "restored": {
        // The paused menu must survive until SetEvent, even if the replay
        // drew a loading frame. It exits its own loop on confirmation.
        const menu = level.parent;
        level.parent = menu.parent;
        menu.worker.postMessage({type:"restored"});
        break;
    }
    }
}

function launch(args) {
    const editor = args.includes("--editor");
    const load = args.includes("--load");
    // A playtest returns to the same editor document and undo history.
    const nested = waitsForChild(args);
    const previous = current;
    const level = {
        worker: globalThis.tpmPortable ? tpmPortable.worker() : new Worker(new URL("worker.js", runtimeScript)),
        pending: [],
        fromEditor: editor || args.includes("--play-edited"),
        parent: nested ? previous : previous?.parent,
        view: document.createElement(editor ? "div" : "canvas"),
        title: gameTitle,
        loading: editor ? "Opening map editor…" : load ? "Restoring saved game…" : "Loading game…"
    };
    level.display = createTPMDisplay(level.worker);
    level.worker.onerror = e => finish(level, 1, e.message || "Could not start the game worker.");
    level.worker.onmessageerror = () => finish(level, 1, "Could not read the game response.");
    level.worker.onmessage = ({data}) => {
        try { receive(level, data); }
        catch (error) { finish(level, 1, error.message); }
    };
    try {
        const message = {type:"start", args, manifest,
            loadingPictures:!navigator.webdriver || new URLSearchParams(location.search).has("loadingPictures")};
        if (editor) {
            level.editor = createTPMEditor(level.view, level.worker, level.display);
            level.worker.postMessage(message);
        } else {
            if (context) level.audio = audioForLevel();
            Object.assign(level.view, {width:1280, height:720, tabIndex:0});
            level.view.setAttribute("aria-label", gameTitle);
            level.display.attach(level.view, view => { level.view = view; }, message);
        }
        activate(level);
        if (previous && !nested) dispose(previous);
    } catch (error) {
        dispose(level);
        throw error;
    }
}

function playing() {
    return current?.active && !current.editor && current.painted;
}
function input(msg, key, param = 0, dx = 0, dy = 0) {
    current.worker.postMessage({type:"input", event:[msg, key, param], dx, dy});
}

function keyboard(e) {
    if (!playing()) return;
    // The native handlers use Windows virtual key codes and bit 30 for repeats.
    const key = e.keyCode;
    if (!key || key > 255) return;
    const down = e.type === "keydown";
    // Alt is sidestep. Leave browser shortcuts alone, but always forward
    // releases, including a key released after another modifier was pressed.
    const reserved = e.metaKey || (key >= 112 && key <= 123) ||
        (e.altKey && ![16,17,18,65,68,83,87].includes(key));
    if (down && reserved) return;
    if (!reserved) e.preventDefault();
    input(down ? 256 : 257, key, e.repeat ? 1 << 30 : 0);
}
window.addEventListener("keydown", keyboard);
window.addEventListener("keyup", keyboard);

let locked;
function releasePointer() {
    locked = null;
    if (document.pointerLockElement) document.exitPointerLock();
}
document.addEventListener("pointerlockchange", () => {
    const target = document.pointerLockElement;
    if (target && (target !== current?.view || !target.classList.contains("aim"))) {
        releasePointer();
        return;
    }
    // Escape is normally consumed by the browser when leaving pointer lock.
    if (!target && locked === current?.view && playing()) {
        input(256, 27);
        input(257, 27);
    }
    locked = target;
});

function mouse(e) {
    if (e.sourceCapabilities?.firesTouchEvents) return;
    if (e.type === "mousedown") syncFocus();
    if (!playing()) return;
    const canvas = current.view;
    if (e.target !== canvas && e.type !== "mouseup") return;
    const rect = canvas.getBoundingClientRect();
    const sx = 1280 / rect.width, sy = 720 / rect.height;
    const x = Math.floor((e.clientX - rect.left) * sx);
    const y = Math.floor((e.clientY - rect.top) * sy);
    const pos = (x & 65535) | (y << 16);
    if (e.type === "mousemove") {
        // Bit 16 distinguishes physical motion from layout and touch events in replyEvent.
        const moved = !document.pointerLockElement && (e.movementX || e.movementY);
        input(512, e.buttons | (moved ? 0x10000 : 0), pos, e.movementX * sx, e.movementY * sy);
    } else if (e.type === "wheel") {
        e.preventDefault();
        input(522, (-Math.sign(e.deltaY) * 120 << 16) | e.buttons, pos);
    } else if (e.button === 0 || e.button === 2) {
        const down = e.type === "mousedown";
        if (down) {
            canvas.focus();
            if (canvas.classList.contains("aim") && !document.pointerLockElement)
                canvas.requestPointerLock?.()?.catch(console.warn);
        }
        input((e.button === 0 ? 513 : 516) + Number(!down), e.buttons, pos);
    }
}
host.addEventListener("contextmenu", e => { if (playing()) e.preventDefault(); });
host.addEventListener("mousedown", mouse);
host.addEventListener("mousemove", mouse);
host.addEventListener("wheel", mouse, {passive:false});
window.addEventListener("mouseup", mouse);

const padBits = [4096,8192,16384,32768,256,512,0,0,32,16,64,128,1,2,4,8];
let waitForRelease = false;
function pollPad() {
    requestAnimationFrame(pollPad);
    if (dialog.open ? document.hidden || !document.hasFocus() : !playing()) return;
    controller = Array.from(navigator.getGamepads()).find(p => p?.mapping === "standard");
    if (dialog.open || waitForRelease) {
        // Consume both the opening press and the answer until neutral.
        const {buttons, axes} = controller || {buttons:[], axes:[]};
        const held = buttons.some(b => b.pressed) || axes.some(a => Math.abs(a) > .5);
        if (dialog.open && held && !waitForRelease) {
            const choices = dialog.querySelector("form").elements;
            if (buttons[1]?.pressed) dialog.close();
            else if (buttons[0]?.pressed) dialog.querySelector("button:focus")?.click();
            else if (buttons[12]?.pressed || buttons[14]?.pressed || axes[0] < -.5 || axes[1] < -.5) choices[0].focus();
            else if (buttons[13]?.pressed || buttons[15]?.pressed || axes[0] > .5 || axes[1] > .5) choices[choices.length-1].focus();
        }
        waitForRelease = held;
        return;
    }
    let state = null;
    if (controller) {
        const {buttons, axes} = controller;
        const mask = padBits.reduce((bits, bit, i) => buttons[i]?.pressed ? bits | bit : bits, 0);
        const trigger = i => Math.round(255 * (buttons[i]?.value || 0));
        const axis = i => Math.round(32767 * (axes[i] || 0));
        state = [mask, trigger(6), trigger(7), axis(0), -axis(1), axis(2), -axis(3)];
        if (mask && context?.state !== "running") sound.hidden = false;
    } else if (!current.video?.muted) sound.hidden = true;
    if (state?.every((n, i) => n === current.pad?.[i]) || (!state && !current.pad)) return;
    current.pad = state;
    current.worker.postMessage({type:"pad", state});
}
function rumble(strong, weak) {
    const motor = controller?.vibrationActuator;
    if (!motor) return;
    if (!strong && !weak) motor.reset?.().catch(console.warn);
    else if (playing()) motor.playEffect?.("dual-rumble", {
        duration:500, strongMagnitude:strong, weakMagnitude:weak
    }).catch(console.warn);
}

async function start() {
    if (globalThis.tpmPortable) manifest = await tpmPortable.files(notice);
    else {
        const response = await fetch(new URL("assets", runtimeScript));
        if (!response.ok) throw new Error("Could not load the game files. Reload the page to try again.");
        manifest = await response.json();
    }
    launch(["--title","--original"]);
    if (navigator.getGamepads) requestAnimationFrame(pollPad);
}
if (window.tpmCompatible) start().catch(error => showNotice(error.message, true));
