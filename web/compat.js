// Keep this standalone and ES5: older browsers may fail to parse main.js.
(function () {
    "use strict";
    var wasm = window.WebAssembly;
    // (module (func i32.const 0 i8x16.splat drop))
    window.tpmCompatible = typeof Object.hasOwn === "function" &&
        !!wasm && typeof wasm.validate === "function" && wasm.validate(new Uint8Array([
            0,97,115,109,1,0,0,0, 1,4,1,96,0,0, 3,2,1,0, 10,9,1,7,0,65,0,253,15,26,11
        ]));
    if (!window.tpmCompatible) {
        document.querySelector("#notice p").textContent =
            "This browser can’t run the game. Update your browser or, on iPhone and iPad, update iOS or iPadOS.";
    }
}());
