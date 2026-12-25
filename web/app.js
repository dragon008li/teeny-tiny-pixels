"use strict";

const $ = id => document.getElementById(id);
const all = selector => [...document.querySelectorAll(selector)];
const embedded = globalThis.ttpFiles;
const languageQuery = new URLSearchParams(location.search).get("lang");
const localChoice = () => { try { return localStorage.getItem("ttp-language"); } catch { return null; } };
let language = languageQuery || localChoice() || (navigator.language.startsWith("zh") ? "zh" : "en");
const pick = pair => pair[language === "zh" ? 0 : 1];
const t = key => pick(dictionary[key]);
const say = (zh, en) => pick([zh, en]);
const uri = name => embedded?.assets[name] || name;
const samplePath = id => uri("gallery/" + id + ".png");
const sizeText = (w, h) => w + " × " + h;
const clamp = (n, low, high) => Math.max(low, Math.min(n, high));
const svg = name => '<svg viewBox="0 0 24 24" aria-hidden="true" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round">' + vectors[name] + '</svg>';
const element = (tag, className = "", text = "") => {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text) node.textContent = text;
  return node;
};
function button(text, className, action) {
  const node = element("button", className, text);
  node.type = "button";
  node.addEventListener("click", action);
  return node;
}
function named(node, label) {
  node.setAttribute("aria-label", label);
  node.title = label;
}
function press(node, pressed) {
  node.setAttribute("aria-pressed", String(pressed));
}
function hide(node, hidden) { node.hidden = hidden; }
let toastTimer;
function notify(message) {
  const toast = $("toast");
  toast.textContent = message;
  hide(toast, false);
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => hide(toast, true), 2800);
}
async function copyText(text, message) {
  try {
    await navigator.clipboard.writeText(text);
    notify(message);
  } catch {
    const input = document.createElement("textarea");
    input.value = text;
    input.style.position = "fixed";
    input.style.top = "-1000px";
    document.body.append(input);
    input.select();
    const success = document.execCommand("copy");
    input.remove();
    if (success) notify(message);
    else window.prompt(t("copy"), text);
  }
}

const autoColors = {colors:"auto", palette:null, paletteSource:null, sampleColors:false};
const studioDefaults = () => ({size:64, detail:1, lines:false, ...autoColors});
let settings = studioDefaults();
let current, userImage, rendered, entries = [];
let split = 50, comparing = true, showGrid = false, scale = 1;
let view = "studio", viewRevision = 0, sceneRevision = 0, loadRevision = 0;
let ready = false, loading = false;
const imageCache = new Map();
let converting, delayTimer, spinnerTimer;

function workerClient() {
  let worker, fallback, active, queue = Promise.resolve(), counter = 0;
  const pending = new Map();
  function send(type, payload) {
    if (!worker) {
      if (type === "source") return Promise.resolve();
      return Promise.resolve(fallback.pixelate(active.rgba, active.width, active.height, payload));
    }
    return new Promise((resolve, reject) => {
      const id = ++counter;
      pending.set(id, {resolve, reject});
      worker.postMessage({id, type, payload});
    });
  }
  async function start() {
    const bytes = embedded
      ? Uint8Array.from(atob(embedded.wasm), c => c.charCodeAt(0))
      : await fetch("pixels.wasm").then(r => { if (!r.ok) throw Error("wasm"); return r.arrayBuffer(); });
    try {
      const location = embedded ? URL.createObjectURL(new Blob([embedded.worker], {type:"text/javascript"})) : "worker.js";
      worker = new Worker(location);
      worker.onmessage = ({data}) => {
        const task = pending.get(data.id);
        if (!task) return;
        pending.delete(data.id);
        if (data.error) task.reject(new Error(data.error));
        else task.resolve(data.value);
      };
      worker.onerror = () => {
        for (const task of pending.values()) task.reject(new Error("worker"));
        pending.clear();
      };
      await send("init", bytes);
      if (embedded) URL.revokeObjectURL(location);
    } catch {
      worker?.terminate();
      worker = null;
      fallback = await TeenyTinyPixels.create(bytes);
    }
  }
  function run(source, opts, stale = () => false) {
    const job = async () => {
      if (stale()) return null;
      if (active !== source) {
        await send("source", {width:source.width, height:source.height, rgba:source.rgba});
        active = source;
      }
      if (stale()) return null;
      return send("convert", opts);
    };
    queue = queue.catch(() => {}).then(job);
    return queue;
  }
  return {start, run};
}
const engine = workerClient();

async function decode(url, id, name) {
  const img = new Image();
  img.src = url;
  await img.decode();
  const width = img.naturalWidth, height = img.naturalHeight;
  if (width < 1 || height < 1 || width * height > 32000000 || Math.max(width,height) > 16384)
    throw Error("memory");
  const canvas = document.createElement("canvas");
  canvas.width = width;
  canvas.height = height;
  const context = canvas.getContext("2d", {willReadFrequently:true});
  context.drawImage(img, 0, 0);
  const rgba = context.getImageData(0, 0, width, height).data;
  const still = id === "upload" ? canvas.toDataURL("image/png") : url;
  canvas.width = canvas.height = 0;
  return {id, name, url:still, width, height, rgba};
}

function sampleAsset(id) {
  if (id === "upload") return Promise.resolve(userImage);
  if (!imageCache.has(id)) {
    const item = entries.find(entry => entry.id === id);
    imageCache.set(id, decode(samplePath(id), id, item.title).catch(err => {
      imageCache.delete(id);
      throw err;
    }));
  }
  return imageCache.get(id);
}

function paint(canvas, output) {
  canvas.width = output.width;
  canvas.height = output.height;
  canvas.getContext("2d").putImageData(new ImageData(output.rgba, output.width, output.height), 0, 0);
}

function options() {
  const {size, colors, palette, detail, lines} = settings;
  return {size, colors, palette, detail, lines};
}

function fit() {
  if (!current || view !== "studio") return;
  const stage = $("stage");
  const w = stage.clientWidth, h = stage.clientHeight;
  const [cols, rows] = TeenyTinyPixels.sizeOf(current.width, current.height, settings.size);
  const factor = Math.min(w / cols, h / rows);
  const a = Math.max(1,Math.round(factor*cols)), b = Math.max(1,Math.round(factor*rows));
  stage.style.setProperty("--image-width",a+"px");
  stage.style.setProperty("--image-left",Math.round((w-a)/2)+"px");
  Object.assign($("frame").style, {height:b+"px",top:Math.round((h-b)/2)+"px"});
  $("gridOverlay").style.setProperty("--cw", 100/cols + "%");
  $("gridOverlay").style.setProperty("--ch", 100/rows + "%");
  $("dimensions").textContent = sizeText(cols, rows) + " px";
}

function setSplit(amount) {
  split = clamp(amount, 0, 100);
  $("stage").style.setProperty("--fraction", String(split/100));
  $("splitter").setAttribute("aria-valuenow", String(Math.round(split)));
  $("splitter").setAttribute("aria-valuetext", t("original") + " " + Math.round(split) + "%");
  $("stage").querySelector(".original").style.visibility = split < 18 ? "hidden" : "";
  $("stage").querySelector(".output").style.visibility = split > 82 && comparing ? "hidden" : "";
}
function updateViews() {
  $("stage").classList.toggle("single", !comparing);
  hide($("gridOverlay"), !showGrid);
  press($("gridView"), showGrid);
  press($("compareView"), comparing);
  setSplit(split);
}

function setBusy(busy) {
  converting = busy;
  $("savePng").disabled = $("saveJson").disabled = $("scale").disabled = busy || loading || !rendered;
  $("viewer").setAttribute("aria-busy", String(busy || loading));
  clearTimeout(spinnerTimer);
  if (busy || loading) spinnerTimer = setTimeout(() => hide($("waiting"),false),180);
  else hide($("waiting"),true);
}

function schedule(wait = 0) {
  if (!current) return;
  const revision = ++sceneRevision;
  const source = current;
  const stale = () => revision !== sceneRevision;
  clearTimeout(delayTimer);
  setBusy(true);
  fit();
  delayTimer = setTimeout(async () => {
    try {
      const result = await engine.run(source, options(), stale);
      if (!result || stale()) return;
      rendered = result;
      paint($("pixels"),result);
      $("pixels").setAttribute("aria-label", pick(source.name)+" · "+sizeText(result.width,result.height));
      swatches();
      scales();
      hide($("failure"),true);
    } catch (error) {
      if (!stale()) {
        rendered = null;
        $("failure").textContent = t("error");
        hide($("failure"),false);
        notify(t("error"));
      }
    } finally {
      if (!stale()) setBusy(false);
    }
  }, wait);
}

function selectImage(source, preset) {
  if (!preset && source !== current && (settings.sampleColors || settings.paletteSource === "studyPalette")) {
    Object.assign(settings,autoColors);
  }
  current = source;
  if (preset) {
    settings = {...studioDefaults(), ...preset, sampleColors:true};
    $("colorOptions").open = false;
    comparing = true; showGrid = false; split = 50;
  }
  rendered = null;
  $("source").src = source.url;
  $("pixels").width = 1;
  loading = false;
  sync();
  schedule();
}

async function chooseSample(id, preset) {
  const revision = ++loadRevision;
  loading = true;
  setBusy(converting);
  try {
    const asset = await sampleAsset(id);
    if (revision === loadRevision) selectImage(asset, preset);
  } catch {
    if (revision === loadRevision) {
      loading = false;
      setBusy(converting);
      notify(t("badFile"));
    }
  }
}

async function openFile(file) {
  if (!ready || !file) return;
  if (file.size > 40 * 1024 * 1024) return notify(t("memory"));
  if (!/^image\/(png|jpeg|webp|gif|avif|bmp)$/i.test(file.type) &&
      !(file.type === "" && /\.(jpe?g|png|webp|gif|avif|bmp)$/i.test(file.name))) return notify(t("badFile"));
  const serial = ++loadRevision;
  const url = URL.createObjectURL(file);
  loading = true;
  setBusy(converting);
  try {
    const label = file.name || say("剪贴板图片","Clipboard image");
    const asset = await decode(url, "upload", [label,label]);
    if (serial !== loadRevision) return;
    userImage = asset;
    if (view !== "studio") location.hash = "studio";
    selectImage(asset);
  } catch (error) {
    if (serial !== loadRevision) return;
    loading = false;
    setBusy(converting);
    notify(t(error.message === "memory" ? "memory":"badFile"));
  } finally {
    URL.revokeObjectURL(url);
  }
}

function thumbs() {
  const container = $("samples");
  if (!container.childElementCount) {
    for (const item of entries) {
      const entry = button("", "sample"+(item.id==="elixir"?" sticker checker":""), () => chooseSample(item.id));
      const img = element("img");
      img.src = samplePath(item.id);
      img.alt = "";
      img.draggable = false;
      entry.append(img);
      entry.dataset.sample = item.id;
      container.append(entry);
    }
  }
  [...container.children].forEach((btn,i) => {
    named(btn, pick(entries[i].title));
    press(btn, entries[i].id === current?.id);
  });
  const backToUpload = userImage && current?.id !== "upload";
  hide($("backToUpload"), !backToUpload);
  $("sampleHint").textContent = !backToUpload && current && current.id !== "upload"
    ? pick(entries.find(x => x.id === current.id).caption) : "";
}

function choices() {
  const sizeOptions = [16,24,32,48,64];
  const isCustom = !sizeOptions.includes(settings.size);
  const buttons = sizeOptions.map(size => {
    const b = button(String(size), "", () => {
      settings.size = size;
      hide($("custom"),true);
      choices();
      schedule();
    });
    press(b, settings.size === size);
    return b;
  });
  const custom = button("", "", () => {
    const form = $("custom");
    if (form.hidden && current) {
      const [w,h] = TeenyTinyPixels.sizeOf(current.width,current.height,settings.size);
      $("customW").value = w;
      $("customH").value = h;
    }
    hide(form, !form.hidden);
    custom.setAttribute("aria-expanded",String(!form.hidden));
    if (!form.hidden) $("customW").focus();
  });
  if (isCustom && Number.isInteger(settings.size)) custom.textContent = settings.size;
  else custom.innerHTML = '<i data-icon="custom">'+svg("custom")+'</i>';
  named(custom, t("customSize"));
  press(custom, isCustom);
  custom.setAttribute("aria-expanded",String(!$("custom").hidden));
  $("sizes").replaceChildren(...buttons,custom);
}

function addOption(select, key, title) {
  const el = element("option", "", title);
  el.value = key;
  select.append(el);
}
function colorCount(count) {
  return say(count+" 色", count === 1 ? "1 color" : count+" colors");
}

function colorControls() {
  const {palette, colors} = settings;
  const limit = $("colorLimit");
  const automatic = !palette && colors === autoColors.colors;
  limit.max = palette?.length ?? 256;
  limit.placeholder = automatic ? t("autoLimit") : palette ? t("allColors") : "—";
  if (document.activeElement !== limit) limit.value = automatic ? "" : colors ?? palette?.length ?? "";
  $("clearLimit").textContent = t(palette ? "allColors" : "unlimited");
  $("clearLimit").disabled = colors == null || colors === palette?.length;
  hide($("autoColor"),automatic);
  colorSummary();
}

function colorSummary() {
  const {palette, colors, paletteSource} = settings;
  let mode;
  if (palette) mode = t(paletteSource);
  else if (colors == null) mode = t("full");
  else if (colors !== "auto") mode = say("最多 ","Up to ") + colorCount(colors);
  else if (!rendered) mode = t("adaptive");
  else mode = t("autoLimit")+" · "+(rendered.palette.length ? colorCount(rendered.palette.length) : t("noColor"));
  $("colorMode").textContent = mode;
}

function changeColors(changes) {
  Object.assign(settings,changes,{sampleColors:false});
  colorControls();
  schedule(70);
}

function swatches() {
  colorSummary();
  hide($("swatchWrap"), !rendered);
  if (!rendered || !$("colorOptions").open) return;
  const values = rendered.palette;
  const max = Math.min(values.length, 32);
  const options = [];
  const initial = values.length ? t("used") + " " + values.length + (values.length > max
    ? say(" · 展示其中 32 色"," · 32 shown") : " · "+ t("copyHint")) : t("noColor");
  $("colorReadout").textContent = initial;
  for (let i=0; i<max; ++i) {
    const color = values[Math.floor(i*values.length/max)];
    const b = button("", "", () => copyText(color,t("copied")+" "+color));
    named(b,t("copy")+" "+color);
    b.style.backgroundColor = color;
    b.onmouseenter = b.onfocus = () => { $("colorReadout").textContent = color; };
    b.onmouseleave = b.onblur = () => { $("colorReadout").textContent = initial; };
    options.push(b);
  }
  $("swatches").replaceChildren(...options);
  $("swatches").classList.toggle("checker",!values.length);
}

function scales() {
  $("pngLabel").textContent = t("png") + (scale === 1 ? "" : " ×"+scale);
  if (!rendered) return;
  $("scaleMenu").replaceChildren();
  for (const value of [1,4,8,12,16]) {
    const option = button("", "", () => {
      scale = value;
      closeMenu();
      scales();
      $("scale").focus();
    });
    option.append(element("strong","",value===1?t("native"):value+"×"),
                  element("small","",sizeText(value*rendered.width,value*rendered.height)));
    press(option,value === scale);
    $("scaleMenu").append(option);
  }
}
function closeMenu() {
  hide($("scaleMenu"),true);
  $("scale").setAttribute("aria-expanded","false");
}

function detailLabel() {
  const value = Math.round(settings.detail*100);
  $("lines").disabled = value === 0;
  $("lines").checked = settings.lines && value > 0;
  $("lineHint").textContent = t(value === 0 ? "linesInactive" : "lineHint");
  $("detail").value = value;
  $("detail").style.setProperty("--value", value+"%");
  $("amount").textContent=value+"%";
}

function sync() {
  if (current) {
    const title = pick(current.name);
    $("currentName").textContent = title;
    $("currentName").title = title;
    $("sourceSize").textContent = sizeText(current.width,current.height);
    $("source").alt = title;
  }
  hide($("custom"),true);
  colorControls();
  choices();
  detailLabel();
  scales();
  swatches();
  thumbs();
  updateViews();
  fit();
}

function download(blob, name) {
  if (!blob) return notify(t("downloadError"));
  const url = URL.createObjectURL(blob);
  const link = element("a");
  link.href = url;
  link.download = name;
  document.body.append(link);
  link.click();
  link.remove();
  setTimeout(() => URL.revokeObjectURL(url), 30000);
}
function save(asJson) {
  if (!rendered || converting || loading) return;
  const {width,height,palette,indices} = rendered;
  const id = current.id === "upload" ? "custom" : current.id;
  const name = "ttp-"+id+"-"+width+"x"+height;
  if (asJson) {
    download(new Blob([JSON.stringify({width,height,palette,indices})+"\n"],{type:"application/json"}),name+".json");
    return;
  }
  const dest = element("canvas");
  dest.width=width*scale;
  dest.height=height*scale;
  const ctx=dest.getContext("2d");
  ctx.imageSmoothingEnabled=false;
  ctx.drawImage($("pixels"),0,0,dest.width,dest.height);
  dest.toBlob(blob => download(blob,name+(scale>1?"-"+scale+"x":"")+".png"));
}

const pageNames = ["studio","compare","gallery","guide"];

function openZoom() {
  $("zoom").append($("viewer"));
  $("zoom").showModal();
  $("expand").innerHTML = svg("close");
  named($("expand"), t("close"));
  fit();
}

function listen() {
  $("choose").onclick = () => $("file").click();
  $("backToUpload").onclick = () => chooseSample("upload");
  $("file").onchange = () => {
    const file = $("file").files[0];
    $("file").value = "";
    openFile(file);
  };
  let depth = 0;
  window.addEventListener("dragenter", e => {
    if (!e.dataTransfer?.types.includes("Files")) return;
    e.preventDefault();
    ++depth;
    hide($("drop"),false);
  });
  window.addEventListener("dragover", e => {
    if (!e.dataTransfer?.types.includes("Files")) return;
    e.preventDefault();
    e.dataTransfer.dropEffect = "copy";
  });
  window.addEventListener("dragleave", () => {
    depth = Math.max(0,depth-1);
    if (!depth) hide($("drop"),true);
  });
  window.addEventListener("drop", e => {
    e.preventDefault();
    depth = 0;
    hide($("drop"),true);
    if (e.dataTransfer.files[0]) openFile(e.dataTransfer.files[0]);
  });
  document.addEventListener("paste", event => {
    const file = [...(event.clipboardData?.files || [])].find(f=>f.type.startsWith("image/"));
    if (file) {event.preventDefault(); openFile(file);}
  });
  $("reset").onclick = () => {
    settings = studioDefaults();
    $("colorOptions").open = false;
    split = 50; comparing = true; showGrid = false; scale = 1;
    closeMenu();
    sync();schedule();
  };
  $("custom").onsubmit = e => {
    e.preventDefault();
    if (!$("custom").reportValidity()) return;
    settings.size = [$("customW").valueAsNumber, $("customH").valueAsNumber];
    hide($("custom"),true);
    choices();
    schedule();
  };
  $("colorOptions").ontoggle = swatches;
  const limit = $("colorLimit");
  limit.oninput = () => {
    if (!limit.validity.valid) return;
    const empty = settings.palette ? null : "auto";
    changeColors({colors:limit.value === "" ? empty : limit.valueAsNumber});
  };
  limit.onblur = () => {
    if (!limit.validity.valid) notify(say("请输入 1 到 "+limit.max+" 之间的整数。","Enter a whole number from 1 to "+limit.max+"."));
    colorControls();
  };
  limit.onkeydown = e => { if (e.key === "Enter") limit.blur(); };
  $("clearLimit").onclick = () => changeColors({colors:null});
  $("autoColor").onclick = () => changeColors(autoColors);
  $("loadPalette").onclick = () => $("paletteFile").click();
  $("paletteFile").onchange = async () => {
    const file = $("paletteFile").files[0];
    if (!file) return;
    try {
      if (file.size > 2*1024*1024) throw Error();
      const values = TeenyTinyPixels.parsePalette(JSON.parse(await file.text()));
      changeColors({colors:null, palette:values, paletteSource:"uploadedPalette"});
    } catch { notify(t("badPalette")); }
    $("paletteFile").value = "";
  };
  $("detail").oninput = e => {
    settings.detail=e.target.valueAsNumber/100;
    detailLabel();
    schedule(60);
  };
  $("lines").onchange = e => {
    settings.lines = e.target.checked;
    schedule();
  };
  $("compareView").onclick = () => {
    comparing = !comparing;
    if (comparing && (split < 1 || split > 99)) split = 50;
    updateViews();
  };
  $("gridView").onclick = () => {
    showGrid = !showGrid;
    updateViews();
  };
  $("expand").onclick = () => $("zoom").open ? $("zoom").close() : openZoom();
  $("zoom").onclose = () => {
    $("previewHome").append($("viewer"));
    $("expand").innerHTML = svg("expand");
    named($("expand"),t("expand"));
    fit();
    $("expand").focus({preventScroll:true});
  };
  for (const dialog of [$("zoom"),$("about")]) {
    dialog.addEventListener("click", e => {if (e.target===dialog) dialog.close();});
  }
  $("closeAbout").onclick = () => $("about").close();
  $("license").onclick = $("viewCredits").onclick = () => $("about").showModal();
  $("language").onclick = () => {
    language = language==="zh"?"en":"zh";
    try {localStorage.setItem("ttp-language",language);} catch {}
    if (languageQuery) {
      try {
        const url=new URL(location.href);
        url.searchParams.set("lang",language);
        history.replaceState(null,"",url);
      } catch {}
    }
    translate();
    sync();
    route(false);
  };
  const stage=$("stage");
  let dragging = -1;
  function position(e) {
    const rect=$("frame").getBoundingClientRect();
    setSplit((e.clientX-rect.left)*100/rect.width);
  }
  stage.addEventListener("pointerdown", e => {
    if (!comparing || !e.isPrimary || e.button!==0) return;
    dragging = e.pointerId;
    stage.setPointerCapture(dragging);
    stage.classList.add("dragging");
    position(e);
  });
  stage.addEventListener("pointermove", e => { if (dragging===e.pointerId) position(e); });
  stage.addEventListener("lostpointercapture", () => {dragging=-1; stage.classList.remove("dragging");});
  $("splitter").onkeydown = e => {
    const step = e.shiftKey ? 10 : 2;
    const value = {ArrowLeft:split-step,ArrowRight:split+step,Home:0,End:100," ":50}[e.key];
    if (value != null) {e.preventDefault();setSplit(value);}
  };
  stage.ondblclick = () => {comparing=true;split=50;updateViews();};
  new ResizeObserver(fit).observe(stage);
  $("scale").onclick = () => {
    $("scaleMenu").hidden = !$("scaleMenu").hidden;
    $("scale").setAttribute("aria-expanded",String(!$("scaleMenu").hidden));
  };
  window.addEventListener("click",e=>{if(!e.target.closest(".download-group")) closeMenu();});
  window.addEventListener("keydown",e=>{
    if (e.key==="Escape" && !$("scaleMenu").hidden) {closeMenu();$("scale").focus();}
  });
  $("savePng").onclick=()=>save(false);
  $("saveJson").onclick=()=>save(true);
  $("compareSample").onchange=e=>{
    pinnedStudy=e.target.value!=="auto";
    studySample=pinnedStudy?e.target.value:suggested[mode];
    runStudy();
  };
  $("ownCase").onclick=()=>{pinnedStudy=true;studySample=current.id;runStudy();};
  window.addEventListener("hashchange",()=>route(true));
}

function translate() {
  document.documentElement.lang=language==="zh"?"zh-CN":"en";
  $("locale").textContent=language==="zh"?"EN":"中文";
  named($("language"),language==="zh"?"Switch to English":"切换到中文");
  all("[data-t]").forEach(n=>n.textContent=t(n.dataset.t));
  all("[data-label]").forEach(n=>named(n,t(n.dataset.label)));
  named(document.querySelector(".docs-link"),t("guide"));
  fillGuide();
}

function route(scroll) {
  const key=location.hash.slice(1);
  view = pageNames.includes(key)?key:"studio";
  ++viewRevision;
  closeMenu();
  if ($("zoom").open) $("zoom").close();
  for (const id of pageNames) hide($(id),view!==id);
  for (const link of all("nav a,.docs-link")) {
    if (link.hash==="#"+view) link.setAttribute("aria-current","page");
    else link.removeAttribute("aria-current");
  }
  document.title = "Teeny Tiny Pixels · "+(view==="studio"?say("像素小极了","Pixel Art Studio"):t(view));
  if(scroll) window.scrollTo({top:0,behavior:"instant"});
  if (view==="studio") fit();
  if (!ready) return;
  if (view==="compare") renderCompare();
  if (view==="gallery") renderGallery();
}

async function bootstrap() {
  all("[data-icon]").forEach(el=>el.innerHTML=svg(el.dataset.icon));
  $("choose").disabled=true;
  try {
    entries = embedded?.gallery ?? await fetch("gallery.json").then(r=>r.json());
    translate();
    thumbs();
    listen();
    route(false);
    setBusy(true);
    const [, initial] = await Promise.all([engine.start(),sampleAsset("panda")]);
    ready=true;
    $("choose").disabled=false;
    $("ownCase").disabled=false;
    selectImage(initial);
    route(false);
  } catch (error) {
    console.error(error);
    translate();
    setBusy(false);
    $("failure").textContent=t(location.protocol==="file:" && !embedded ? "localError":"initError");
    hide($("failure"),false);
    $("failure").setAttribute("tabindex","-1");
    $("failure").focus();
  }
}

window.addEventListener("DOMContentLoaded",bootstrap);
