(() => {
  "use strict";

  const samples = Object.freeze({
    size: "panda", colors: "pilot", details: "chelsea",
    lines: "cable", palette: "lake", sampling: "tram"
  });

  function nearest(src, size) {
    const [w,h]=TeenyTinyPixels.sizeOf(src.width,src.height,size);
    const rgba = new Uint8ClampedArray(w*h*4);
    const set = new Set();
    for(let y=0;y<h;y++) for(let x=0;x<w;x++) {
      const u = Math.floor((x+.5)*src.width/w);
      const v = Math.floor((y+.5)*src.height/h);
      const from=(v*src.width+u)*4, to=(y*w+x)*4;
      if (src.rgba[from+3]<128) continue;
      rgba.set(src.rgba.subarray(from,from+3),to);
      rgba[to+3]=255;
      set.add(rgba[to]*65536+rgba[to+1]*256+rgba[to+2]);
    }
    return {width:w,height:h,rgba,palette:[...set]};
  }

  async function compare(mode, source, palettes, run) {
    const items = [];
    const add = (key, options) => items.push({key, options});
    if (mode === "size" || mode === "details" || mode === "lines") {
      const size = mode === "size" ? 64 : 48;
      const reference = await run({size, colors: mode === "lines" ? 16 : 24});
      if (!reference) return [];
      const palette = reference.palette.length ? reference.palette : null;
      if (mode === "size") {
        for (const length of [24, 48, 96]) add("size-" + length, {size:length, palette});
      } else if (mode === "details") {
        for (const percent of [0, 50, 100]) add("detail-" + percent, {size, palette, detail:percent/100});
      } else {
        add("lines-off", {size, palette, lines:false});
        add("lines-on", {size, palette, lines:true});
      }
    } else if (mode === "colors") {
      for (const colors of [4, 8, 16, 32]) add("colors-" + colors, {size:48, colors});
    } else if (mode === "palette") {
      for (const id of ["dusk", "mint", "berry", "mono"]) add(id, {size:64, palette:palettes[id]});
    } else if (mode === "sampling") {
      items.push({key:"nearest", result:nearest(source, 48)});
      add("area", {size:48, detail:0});
      add("structure", {size:48, detail:1});
    } else {
      throw new RangeError("comparison mode");
    }
    for (const item of items) {
      item.result ??= await run(item.options);
      if (!item.result) return [];
    }
    return items;
  }

  globalThis.TeenyTinyComparisons = Object.freeze({samples, compare});
})();
