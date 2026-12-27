"use strict";

const fs = require("node:fs");
const assert = require("node:assert/strict");
const {createHash} = require("node:crypto");
require("../web/pixels.js");

async function verifyStudio(source, pixels, width, height, hashes) {
  const frames = [];
  let complete = false;
  const worker = {
    TeenyTinyPixels,
    embeddedWasm: source,
    postMessage(message) {
      assert.equal(message.id, 1);
      assert(!message.error, message.error);
      assert(!complete);
      frames.push(...message.frames);
      complete = Boolean(message.done);
    }
  };
  global.self = worker;
  try {
    require("../web/worker.js");
    await worker.onmessage({data: {
      id: 1, pixels, width, height, edge: 25, maxEdge: 64, removeBackground: true
    }});
  } finally {
    delete global.self;
  }
  assert(complete);
  assert.equal(frames.length, 64);
  assert.equal(frames[0].size, 25);
  assert.equal(new Set(frames.map(frame => frame.size)).size, 64);
  for (const frame of frames) {
    assert(frame.size >= 1 && frame.size <= 64);
    assert.equal(createHash("sha256").update(frame.pixels).digest("hex"), hashes[frame.size-1]);
  }
}

async function main() {
  const item = JSON.parse(fs.readFileSync(0, "utf8"));
  const pixels = Buffer.from(item.image, "base64");
  const source = fs.readFileSync("web/pixels.wasm");
  const api = await TeenyTinyPixels.create(source);
  const [w,h] = item.dimensions;
  const once = options => api.pixelate(pixels,w,h,options);
  for (const size of [0, -1, 161, true, [15], [1, 0], [2, 3, 1], 1.1, "30"]) {
    assert.throws(() => once({size}), RangeError);
  }
  assert.throws(() => once({colors: 5}), TypeError);
  assert.throws(() => once({removeBackground: 1}), TypeError);
  assert.throws(() => api.prepare(pixels, 1, 1), TypeError);
  assert.throws(() => api.prepare(pixels, 16385, 1), RangeError);
  const empty = api.pixelate(new Uint8Array(8), 2, 1, {size:2});
  assert.deepEqual(empty.palette, []);
  assert.deepEqual(empty.indices,[[-1,-1],[-1,-1]]);
  const drawing = api.prepare(pixels,w,h);
  const out = [];
  for (const size of item.sizes) {
    const grid = drawing.render(size);
    const {rgba,...obj} = grid;
    assert.deepEqual(TeenyTinyPixels.indexed(rgba,grid.width,grid.height),obj);
    if (size===30) assert.deepEqual(grid, once());
    out.push({...obj, pixels:Buffer.from(rgba).toString("base64")});
  }
  const {rgba,...obj} = once({size:30,removeBackground:false});
  out.push({...obj,pixels:Buffer.from(rgba).toString("base64")});
  const hashes = [];
  for (let n=1;n<=160;n++) {
    const values = drawing.raster(n);
    assert.equal(values.length,4*n*n);
    hashes.push(createHash("sha256").update(values).digest("hex"));
  }
  drawing.close();
  drawing.close();
  assert.throws(()=>drawing.render(15));
  await verifyStudio(source,pixels,w,h,hashes);
  process.stdout.write(JSON.stringify({out,hashes}));
}
main().catch(e=>{ console.error(e);process.exitCode=1; });
