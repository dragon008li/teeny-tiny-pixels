"use strict";
const fs = require("node:fs");
const assert = require("node:assert/strict");
const {createHash} = require("node:crypto");
require("../web/pixels.js");
require("../web/comparisons.js");

async function main() {
  const {sample, image, dimensions, cases} = JSON.parse(fs.readFileSync(0, "utf8"));
  const pixels = Buffer.from(image, "base64");
  const api = await TeenyTinyPixels.create(fs.readFileSync("web/pixels.wasm"));
  assert.throws(() => api.pixelate(pixels, 1, 1, {size: [0, 4]}), RangeError);
  assert.throws(() => api.pixelate(pixels, 1, 1), TypeError);
  assert.throws(() => TeenyTinyPixels.parsePalette(["bad"]), TypeError);
  assert.deepEqual(TeenyTinyPixels.parsePalette([[0, 255, 255], "#00ffff"]), ["#00FFFF"]);
  const run = options => api.pixelate(pixels, ...dimensions, options);
  assert.throws(() => run({colors:"auto", palette:["#000000"]}), RangeError);
  for (const value of ["AUTO", -1, 0, 257]) assert.throws(() => run({colors:value}), RangeError);
  assert.deepEqual(run({size:16}), run({size:16, colors:null}));
  const empty = api.pixelate(new Uint8Array(8), 2, 1, {size:2, colors:"auto"});
  assert.deepEqual(empty.palette, []);
  assert.deepEqual(empty.indices, [[-1,-1]]);
  const grids = cases.map(options => {
    const {rgba, ...grid} = run(options);
    return {...grid, pixels:Buffer.from(rgba).toString("base64")};
  });
  const source = {width:dimensions[0], height:dimensions[1], rgba:pixels};
  const palettes = JSON.parse(fs.readFileSync("web/palettes.json", "utf8"));
  const previews = {};
  function record(name, result) {
    previews["docs/" + name + ".png"] = {
      input:sample,
      dimensions:[result.width, result.height],
      colors_used:result.palette.length,
      rgba_sha256:createHash("sha256").update(result.rgba).digest("hex")
    };
  }
  record("gallery/" + sample, run(cases[0]));
  if (sample === "panda") record("compare/panda-auto", run({size:64, colors:"auto"}));
  for (const [mode, id] of Object.entries(TeenyTinyComparisons.samples)) {
    if (sample !== id) continue;
    const items = await TeenyTinyComparisons.compare(mode, source, palettes, run);
    for (const {key, result} of items) record("compare/" + key, result);
  }
  process.stdout.write(JSON.stringify({grids, previews}));
}
main().catch(error => { console.error(error); process.exitCode=1; });
