"use strict";

if (!self.TeenyTinyPixels) importScripts("pixels.js");
const loaded = TeenyTinyPixels.create(self.embeddedWasm || "pixels.wasm");

self.onmessage = async ({data}) => {
  const {id, width, height, pixels, removeBackground, edge, maxEdge} = data;
  let drawing;
  try {
    const engine = await loaded;
    drawing = engine.prepare(pixels, width, height, {removeBackground});
    const keys = new Set([edge]);
    for (let n = 1; n <= maxEdge; n++) keys.add(n);
    let frames = [];
    let start = performance.now();
    let first = true;
    for (const size of keys) {
      frames.push({size, pixels: drawing.raster(size)});
      if (first || performance.now() - start > 28) {
        self.postMessage({id, frames}, frames.map(f => f.pixels.buffer));
        frames = [];
        start = performance.now();
        first = false;
      }
    }
    self.postMessage({id, frames, done: true}, frames.map(f => f.pixels.buffer));
  } catch (error) {
    self.postMessage({id, error: String(error)});
  } finally {
    drawing?.close();
  }
};
