"use strict";
if (!self.TeenyTinyPixels) importScripts("pixels.js");

let engine, source;

self.onmessage = async event => {
  const {id, type, payload} = event.data;
  try {
    if (type === "init") {
      engine = await TeenyTinyPixels.create(payload ?? "pixels.wasm");
      self.postMessage({id, value: true});
    } else if (type === "source") {
      source = payload;
      self.postMessage({id, value: true});
    } else if (type === "convert") {
      const value = engine.pixelate(source.rgba, source.width, source.height, payload);
      self.postMessage({id, value}, [value.rgba.buffer]);
    } else {
      throw new Error("Unknown operation");
    }
  } catch (error) {
    self.postMessage({id, error: String(error.message || error)});
  }
};
