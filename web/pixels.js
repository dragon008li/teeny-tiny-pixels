(() => {
  "use strict";

  const MAX_EDGE = 160;

  function sizeOf(size) {
    const pair = Array.isArray(size) ? size : [size, size];
    if (pair.length !== 2 || pair.some(n => !Number.isInteger(n) || n < 1 || n > MAX_EDGE)) {
      throw new RangeError("Use a square size or [width, height] with edges from 1 to 160.");
    }
    return [...pair];
  }

  function indexed(rgba, width, height) {
    const keys = new Int32Array(width * height);
    const colors = new Set();
    for (let i = 0; i < keys.length; i++) {
      const n = i * 4;
      if (!rgba[n + 3]) {
        keys[i] = -1;
      } else {
        keys[i] = (rgba[n] << 16) + (rgba[n + 1] << 8) + rgba[n + 2];
        colors.add(keys[i]);
      }
    }
    const sorted = [...colors].sort((a, b) => a - b);
    const ids = new Map(sorted.map((color, i) => [color, i]));
    const palette = sorted.map(n => "#" + n.toString(16).padStart(6, "0").toUpperCase());
    const indices = Array.from({length: height}, (_, y) =>
      Array.from(keys.subarray(y * width, (y + 1) * width), k => k === -1 ? -1 : ids.get(k)));
    return {width, height, palette, indices};
  }

  function settings(options, allowed) {
    if (!options || typeof options !== "object" || Array.isArray(options) ||
        Object.keys(options).some(k => !allowed.includes(k))) throw new TypeError("Unknown pixel settings");
  }

  async function create(input = "pixels.wasm") {
    const source = typeof input === "string" || input instanceof URL
      ? await fetch(input).then(response => {
        if (!response.ok) throw new Error("Cannot load pixels.wasm");
        return response.arrayBuffer();
      }) : input;
    const unavailable = () => 8;
    const result = await WebAssembly.instantiate(source, {
      wasi_snapshot_preview1: {fd_close: unavailable, fd_seek: unavailable, fd_write: unavailable}
    });
    const api = (result.instance ?? result).exports;
    api._initialize?.();
    if (api.ttp_abi_version() !== 2) throw new Error("Incompatible Teeny Tiny Pixels runtime");
    function alloc(bytes) {
      const ptr = api.malloc(bytes);
      if (!ptr) throw new Error("Cannot allocate image memory");
      return ptr;
    }
    function prepare(rgba, width, height, options = {}) {
      settings(options, ["removeBackground"]);
      const {removeBackground = true} = options;
      if (typeof removeBackground !== "boolean") throw new TypeError("removeBackground must be a boolean");
      if (![width, height].every(n => Number.isInteger(n) && n >= 1 && n <= 16384) ||
          width * height > 32000000) throw new RangeError("Invalid image dimensions");
      if (!(rgba instanceof Uint8ClampedArray || rgba instanceof Uint8Array) ||
          rgba.byteLength !== width * height * 4) throw new TypeError("Expected RGBA8 image data");
      const ptr = alloc(rgba.length);
      let handle = 0;
      try {
        new Uint8Array(api.memory.buffer, ptr, rgba.length).set(rgba);
        handle = api.ttp_prepare_rgba(ptr, width, height, +removeBackground);
      } finally {
        api.free(ptr);
      }
      if (!handle) throw new Error("Could not prepare the image");
      function raster(size = 30) {
        if (!handle) throw new Error("Drawing already released");
        const [w, h] = sizeOf(size);
        const length = w * h * 4;
        const out = alloc(length);
        try {
          if (api.ttp_render_rgba(handle, w, h, out) !== 1) throw new Error("Could not render the grid");
          return new Uint8ClampedArray(api.memory.buffer, out, length).slice();
        } finally {
          api.free(out);
        }
      }
      function render(size = 30) {
        const [w, h] = sizeOf(size);
        const rgba = raster(size);
        return {...indexed(rgba, w, h), rgba};
      }
      function close() {
        if (handle) api.ttp_destroy(handle);
        handle = 0;
      }
      return {raster, render, close};
    }
    function pixelate(rgba, width, height, options = {}) {
      settings(options, ["size", "removeBackground"]);
      const {size = 30, removeBackground = true} = options;
      sizeOf(size);
      const drawing = prepare(rgba, width, height, {removeBackground});
      try {
        return drawing.render(size);
      } finally {
        drawing.close();
      }
    }
    return {pixelate, prepare};
  }

  globalThis.TeenyTinyPixels = Object.freeze({create, indexed, sizeOf, MAX_EDGE});
})();
