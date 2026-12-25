(() => {
  "use strict";

  const dimension = (value, name) => {
    if (!Number.isSafeInteger(value) || value < 1) throw new RangeError(name);
    return value;
  };

  function sizeOf(width, height, size) {
    dimension(width, "width");
    dimension(height, "height");
    if (Array.isArray(size)) {
      if (size.length !== 2) throw new RangeError("size");
      return size.map(n => dimension(n, "size"));
    }
    dimension(size, "size");
    const longest = Math.max(width, height);
    return [width, height].map(n => Math.max(1, Math.round(size * n / longest)));
  }

  function parsePalette(input) {
    const values = Array.isArray(input) ? input : input?.palette;
    if (!Array.isArray(values) || !values.length) throw new TypeError("palette");
    const colors = new Set();
    for (let color of values) {
      if (Array.isArray(color) && color.length === 3 &&
          color.every(n => Number.isInteger(n) && n >= 0 && n < 256)) {
        color = "#" + color.map(n => n.toString(16).padStart(2, "0")).join("");
      }
      if (typeof color !== "string" || !/^#[0-9a-f]{6}$/i.test(color)) throw new TypeError("palette");
      colors.add(color.toUpperCase());
      if (colors.size > 1024) throw new RangeError("palette");
    }
    return [...colors];
  }

  async function create(input = "pixels.wasm") {
    const source = typeof input === "string" || input instanceof URL
      ? await fetch(input).then(response => {
          if (!response.ok) throw new Error("Cannot load WebAssembly");
          return response.arrayBuffer();
        })
      : input;
    const unavailable = () => 8;
    const imports = {wasi_snapshot_preview1: {
      fd_close: unavailable, fd_seek: unavailable, fd_write: unavailable
    }};
    const result = await WebAssembly.instantiate(source, imports);
    const api = (result.instance ?? result).exports;
    api._initialize?.();
    if (api.ttp_abi_version() !== 1 || !api.ttp_pixelate_rgba) throw new Error("Incompatible WebAssembly");

    function pixelate(rgba, width, height, options = {}) {
      const {size = 32, colors = null, palette = null, detail = 1, lines = false} = options;
      const [cols, rows] = sizeOf(width, height, size);
      const count = cols * rows;
      if (count > 65536 || width * height > 33554432) throw new RangeError("size");
      if (!(rgba instanceof Uint8Array || rgba instanceof Uint8ClampedArray) ||
          rgba.length !== width * height * 4) throw new TypeError("RGBA8");
      if (typeof lines !== "boolean" || !Number.isFinite(detail) || detail < 0 || detail > 1)
        throw new RangeError("detail");
      const fixed = palette == null ? [] : parsePalette(palette);
      if (colors === "auto" && fixed.length)
        throw new RangeError("auto colors cannot be combined with a fixed palette");
      if (colors != null && colors !== "auto" && dimension(colors, "colors") > 256 && !fixed.length)
        throw new RangeError("colors");
      const cap = colors === "auto" ? -1 : fixed.length ? Math.min(colors ?? fixed.length, fixed.length) : colors ?? 0;
      const ptrs = [];
      function alloc(bytes) {
        const ptr = api.malloc(bytes);
        if (!ptr) throw new Error("out of memory");
        ptrs.push(ptr);
        return ptr;
      }
      try {
        const image = alloc(rgba.length);
        const fixedPtr = fixed.length ? alloc(fixed.length * 3) : 0;
        const rgbPtr = alloc(count * 3);
        const gridPtr = alloc(count * 4);
        const bytes = new Uint8Array(api.memory.buffer);
        bytes.set(rgba, image);
        fixed.forEach((hex, i) => {
          const n = parseInt(hex.slice(1), 16);
          bytes[fixedPtr + i * 3] = n >> 16;
          bytes[fixedPtr + i * 3 + 1] = n >> 8;
          bytes[fixedPtr + i * 3 + 2] = n;
        });
        const used = api.ttp_pixelate_rgba(image, width, height, cols, rows,
          fixedPtr, fixed.length, cap, detail, +lines, rgbPtr, gridPtr);
        if (used < 0 || used > count) throw new Error("Invalid image or settings");
        const rgb = new Uint8Array(api.memory.buffer, rgbPtr, used * 3);
        const ids = new Int32Array(api.memory.buffer, gridPtr, count);
        const entries = Array.from({length: used}, (_, i) =>
          "#" + ((rgb[i*3] << 16) | (rgb[i*3+1] << 8) | rgb[i*3+2]).toString(16).padStart(6, "0").toUpperCase());
        const pixels = new Uint8ClampedArray(count * 4);
        for (let i = 0; i < count; i++) {
          const k = ids[i];
          if (k < 0) continue;
          pixels[i*4] = rgb[k*3];
          pixels[i*4+1] = rgb[k*3+1];
          pixels[i*4+2] = rgb[k*3+2];
          pixels[i*4+3] = 255;
        }
        const indices = Array.from({length: rows}, (_, y) => Array.from(ids.subarray(y*cols, (y+1)*cols)));
        return {width: cols, height: rows, palette: entries, indices, rgba: pixels};
      } finally {
        ptrs.reverse().forEach(p => api.free(p));
      }
    }
    return {pixelate};
  }

  globalThis.TeenyTinyPixels = Object.freeze({create, parsePalette, sizeOf});
})();
