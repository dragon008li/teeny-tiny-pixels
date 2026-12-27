"use strict";

const $ = id => document.getElementById(id);
const all = selector => Array.from(document.querySelectorAll(selector));
const pack = window.ttpFiles;
const core = TeenyTinyPixels;
const MAX = Number($("edge").max);
const params = new URLSearchParams(location.search);
const opt = params.get("lang");
let lang = opt === "zh" ? 0 : opt === "en" ? 1 : Number(!navigator.language.toLowerCase().startsWith("zh"));
const t = id => words[id][lang];
const fileURL = name => pack ? pack.assets[name] : name;
const sizeLabel = n => n + " × " + n;
const state = {
  edge: 30, backdrop: "paper", lines: false, format: "large", code: "python",
  selected: null, upload: null, crop: null, source: null, samples: [], generation: 0, ready: false
};
let frames = new Map();
let pending = null;
let activeBackground = true;
let worker, workerURL, timer, noticeTimer;
let cropStart = null;
let selectedArea;

function errorMessage(key) {
  $("error").textContent = key ? t(key) : "";
  $("error").hidden = !key;
}

function notice(message) {
  clearTimeout(noticeTimer);
  $("toast").textContent = message;
  $("toast").hidden = false;
  noticeTimer = setTimeout(() => { $("toast").hidden = true; }, 2200);
}

function changePage() {
  const page = ["gallery", "guide"].includes(location.hash.slice(1)) ? location.hash.slice(1) : "studio";
  for (const section of all(".page")) section.hidden = section.id !== page;
  for (const link of all("nav a")) {
    if (link.hash === "#" + page) link.setAttribute("aria-current", "page");
    else link.removeAttribute("aria-current");
  }
  showFormats(false);
  if (page === "gallery") buildGallery();
  window.scrollTo(0, 0);
}

function setLanguage() {
  document.documentElement.lang = lang ? "en" : "zh-CN";
  document.title = lang ? "Teeny Tiny Pixels · Image to pixel art" : "Teeny Tiny Pixels · 像素小极了";
  $("language").textContent = lang ? "中文" : "EN";
  for (const el of all("[data-t]")) el.textContent = t(el.dataset.t);
  for (const el of all("[data-label]")) {
    el.setAttribute("aria-label", t(el.dataset.label));
    if (el.matches("button, .switch, select")) el.title = t(el.dataset.label);
  }
  for (const button of all("#samples button")) {
    const entry = state.samples.find(sample => sample.id === button.dataset.key);
    button.title = entry.title[lang];
    button.setAttribute("aria-label", entry.title[lang]);
  }
  $("guideBody").replaceChildren();
  for (const [heading, description] of notes) {
    const box = document.createElement("div");
    box.className = "guide-copy";
    const h = document.createElement("h2"), p = document.createElement("p");
    h.textContent = heading[lang];
    p.textContent = description[lang];
    box.append(h, p);
    $("guideBody").append(box);
  }
  setCode(state.code);
  updateFormats();
  render();
  if (!$("gallery").hidden) buildGallery();
}

function setCode(key) {
  state.code = key;
  $("code").textContent = snippets[key];
  $("runGuide").textContent = setup[key][lang];
  for (const button of all("[data-code]")) button.setAttribute("aria-pressed", String(button.dataset.code === key));
}

function renderGalleryItem(entry, edge) {
  if (edge) state.edge = edge;
  location.hash = "studio";
  choose(entry);
}

function buildGallery() {
  $("galleryRows").replaceChildren();
  for (const entry of state.samples) {
    const row = document.createElement("article");
    row.className = "gallery-row";
    const block = document.createElement("div");
    const title = document.createElement("h2"), credit = document.createElement("small");
    title.textContent = entry.title[lang];
    credit.textContent = {generated: t("generated"), cc0: "CC0", code: t("codeArt")}[entry.credit];
    title.append(credit);
    const description = document.createElement("p"), use = document.createElement("button");
    description.textContent = entry.caption[lang];
    use.textContent = t("use") + " →";
    use.className = "text-link";
    use.onclick = () => renderGalleryItem(entry, 30);
    block.append(title, description, use);
    const series = document.createElement("div");
    series.className = "series";
    for (const n of [0, 5, 8, 15, 30]) {
      const button = document.createElement("button"), image = new Image();
      image.loading = "lazy";
      image.alt = entry.title[lang];
      const label = n ? sizeLabel(n) : t("original");
      image.className = n ? "sample-grid" : "gallery-icon";
      image.src = fileURL(n ? "steps/" + entry.id + "-" + n + ".png" : "gallery/" + entry.id + ".png");
      button.append(image, label);
      button.onclick = () => renderGalleryItem(entry, n || 30);
      series.append(button);
    }
    row.append(block, series);
    $("galleryRows").append(row);
  }
}

function configureControls() {
  const busy = !state.ready;
  for (const el of all("#edge, #edgeValue, #presets button, #download, #choices, #crop, #undo, #remove, [data-show]")) el.disabled = busy;
  $("less").disabled = busy || state.edge === 1;
  $("more").disabled = busy || state.edge === MAX;
}

function canvasFor(width, height) {
  const canvas = document.createElement("canvas");
  canvas.width = width;
  canvas.height = height;
  return canvas;
}

function loadWorker() {
  if (pack && !workerURL) {
    const source = "self.embeddedWasm=Uint8Array.from(atob(" + JSON.stringify(pack.wasm) + "), c=>c.charCodeAt(0));\n" + pack.worker;
    workerURL = URL.createObjectURL(new Blob([source], {type: "text/javascript"}));
  }
  return new Worker(workerURL || "worker.js");
}

function cancelPending() {
  if (pending && !pending.id && pending !== state.upload) URL.revokeObjectURL(pending.url);
  pending = null;
}

function fail(id, reason) {
  if (id !== state.generation) return;
  clearTimeout(timer);
  if (worker) worker.terminate();
  worker = null;
  $("workspace").setAttribute("aria-busy", "false");
  cancelPending();
  state.ready = frames.size === MAX;
  $("remove").checked = activeBackground;
  if (state.ready) render();
  else configureControls();
  errorMessage(reason);
}

function openImage(file) {
  if (!file) return;
  if (file.size > 20 * 1024 * 1024) return errorMessage("limit");
  if (!/^image\/(png|jpeg|webp|gif|avif|bmp|x-ms-bmp)$/i.test(file.type)) return errorMessage("error");
  choose({url: URL.createObjectURL(file), name: file.name});
}

async function choose(entry, crop = null) {
  const id = ++state.generation;
  cancelPending();
  pending = entry;
  clearTimeout(timer);
  showFormats(false);
  if (worker && !state.ready) {
    worker.terminate();
    worker = null;
  }
  state.ready = false;
  configureControls();
  errorMessage(null);
  $("workspace").setAttribute("aria-busy", "false");
  timer = setTimeout(() => $("workspace").setAttribute("aria-busy", "true"), 220);
  const removeBackground = $("remove").checked;
  try {
    const picture = new Image();
    picture.src = entry.url;
    await picture.decode();
    if (id !== state.generation) return;
    const w = picture.naturalWidth, h = picture.naturalHeight;
    if (Math.max(w,h)>16384 || w*h>32000000) return fail(id, "limit");
    const [sx,sy,width,height] = crop || [0,0,w,h];
    const input = canvasFor(width,height);
    const context = input.getContext("2d", {willReadFrequently: true});
    context.drawImage(picture,sx,sy,width,height,0,0,width,height);
    const pixels = context.getImageData(0,0,width,height).data;
    let visible = false;
    for (let i=3; i<pixels.length; i+=4) {
      if (pixels[i]>=40) { visible = true; break; }
    }
    if (!visible) return fail(id, "empty");
    const prepared = crop ? input.toDataURL() : entry.url;
    input.width = input.height = 1;
    worker ||= loadWorker();
    const next = new Map();
    let shown = false;
    worker.onerror = () => fail(id,"failed");
    worker.onmessage = ({data}) => {
      if (id !== state.generation || data.id !== id) return;
      if (data.error) return fail(id,"failed");
      for (const frame of data.frames) next.set(frame.size, frame.pixels);
      if (!shown && next.has(state.edge)) {
        shown = true;
        clearTimeout(timer);
        $("workspace").setAttribute("aria-busy", "false");
        if (!entry.id && entry !== state.upload) {
          if (state.upload) URL.revokeObjectURL(state.upload.url);
          state.upload = entry;
        }
        pending = null;
        activeBackground = removeBackground;
        state.selected = entry;
        state.source = picture;
        state.crop = crop;
        frames = next;
        $("source").src = prepared;
        $("source-size").textContent = sizeLabelOf(width, height);
        $("undo").hidden = !crop;
        $("mine").hidden = !state.upload || entry === state.upload;
        for (const button of all("#samples button")) button.setAttribute("aria-pressed", String(button.dataset.key === entry.id));
        render();
      }
      if (data.done) {
        if (next.size !== MAX) return fail(id, "failed");
        state.ready = true;
        configureControls();
      }
    };
    worker.postMessage({id, pixels, width, height, edge:state.edge, maxEdge:MAX, removeBackground}, [pixels.buffer]);
  } catch {
    fail(id, "error");
  }
}

function sizeLabelOf(w,h) { return w + " × " + h; }

function pixelsAt(n) {
  const canvas = canvasFor(n,n);
  canvas.getContext("2d").putImageData(new ImageData(frames.get(n),n,n),0,0);
  return canvas;
}

function draw(canvas,n) {
  const size = state.lines ? n * Math.max(4, Math.ceil(800/n)) : n;
  canvas.width = canvas.height = size;
  const ctx = canvas.getContext("2d");
  ctx.imageSmoothingEnabled = false;
  if (!state.lines) {
    ctx.putImageData(new ImageData(frames.get(n),n,n),0,0);
  } else {
    ctx.drawImage(pixelsAt(n),0,0,size,size);
    ctx.strokeStyle = "rgba(38,35,44,.32)";
    ctx.lineWidth = Math.max(1,size/700);
    ctx.beginPath();
    for (let i=1; i<n; i++) {
      const p = i*size/n+.5;
      ctx.moveTo(p,0);ctx.lineTo(p,size);
      ctx.moveTo(0,p);ctx.lineTo(size,p);
    }
    ctx.stroke();
  }
}

function render() {
  const n = state.edge;
  $("edge").value = n;
  $("edge").style.setProperty("--progress", 100*(n-1)/(MAX-1)+"%");
  $("edgeValue").value = n;
  $("dimensions").textContent = sizeLabel(n);
  for (const button of all("#presets button")) button.setAttribute("aria-pressed", String(+button.value === n));
  configureControls();
  if (!frames.has(n)) return;
  draw($("current"),n);
  const data = frames.get(n);
  const palette = new Set();
  let count = 0;
  for (let j=0;j<data.length;j+=4) if (data[j+3]) {
    palette.add((data[j]<<16)+(data[j+1]<<8)+data[j+2]);
    count++;
  }
  $("source").alt = state.selected.title?.[lang] || state.selected.name;
  $("source").title = $("source").alt;
  $("summary").textContent = lang ? count+" filled cells  ·  "+palette.size+" colors" : "实色 "+count+" 格  ·  "+palette.size+" 色";
  updateFormats();
}

function resize(n) {
  if (!state.ready || !Number.isInteger(n)) return;
  state.edge = Math.min(MAX,Math.max(1,n));
  render();
}

function showFormats(open) {
  $("formats").hidden = !open;
  $("choices").setAttribute("aria-expanded",String(open));
}

function largeSize(n) {
  return n * Math.round(960/n);
}

function updateFormats() {
  const n = state.edge, dim = largeSize(n);
  const names = {large:t("png"),native:t("native"),data:t("json"),pair:t("sheet")};
  $("exportLabel").textContent = names[state.format];
  $("download").title = t(state.format);
  $("formats").replaceChildren();
  for (const [key,label] of Object.entries({large:sizeLabel(dim), native:sizeLabel(n), pair:"1000 × 540", data:".json"})) {
    const button = document.createElement("button");
    const small = document.createElement("small");
    small.textContent = label;
    button.append(t(key),small);
    button.setAttribute("aria-pressed", String(key===state.format));
    button.onclick = () => {
      state.format = key;
      showFormats(false);
      updateFormats();
      $("download").focus();
    };
    $("formats").append(button);
  }
}

function download(blob,extension,n,format) {
  if (!blob) return notice(t("failed"));
  const a = document.createElement("a");
  a.href = URL.createObjectURL(blob);
  a.download = "teeny-"+n+"x"+n+"-"+format+"."+extension;
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href),30000);
}

function compareImage() {
  const sheet = canvasFor(1000,540), ctx = sheet.getContext("2d");
  ctx.fillStyle="#f6f5ef";
  ctx.fillRect(0,0,1000,540);
  ctx.fillStyle="#242329";
  ctx.textAlign="center";
  ctx.font="bold 22px DM, sans-serif";
  ctx.fillText(t("original"),250,506);
  ctx.fillText(sizeLabel(state.edge),750,506);
  const image = $("source"), w=image.naturalWidth, h=image.naturalHeight, fit=430/Math.max(w,h);
  ctx.drawImage(image,250-w*fit/2,243-h*fit/2,w*fit,h*fit);
  ctx.imageSmoothingEnabled = false;
  const n = state.edge;
  const scale = n*Math.floor(460/n);
  ctx.drawImage(pixelsAt(n),Math.round(750-scale/2),Math.round(243-scale/2),scale,scale);
  return sheet;
}

function save() {
  showFormats(false);
  const {edge:n,format} = state;
  if (format === "data") {
    const grid = core.indexed(frames.get(n),n,n);
    download(new Blob([JSON.stringify(grid)],{type:"application/json"}),"json",n,format);
    return;
  }
  const size = state.format === "native" ? n : largeSize(n);
  const canvas = state.format === "pair" ? compareImage() : canvasFor(size,size);
  if (state.format !== "pair") {
    const ctx=canvas.getContext("2d");
    ctx.imageSmoothingEnabled = false;
    ctx.drawImage(pixelsAt(n),0,0,size,size);
  }
  canvas.toBlob(blob=>download(blob,"png",n,format));
}

function zoom(key) {
  if (!state.ready) return;
  const area = $("focusImage");
  const isSource = key === "source";
  const n = state.edge;
  const item = isSource ? $("source").cloneNode() : pixelsAt(n);
  item.removeAttribute("id");
  if (!isSource) draw(item,n);
  area.dataset.bg = state.backdrop;
  area.replaceChildren(item);
  $("lightTitle").textContent = isSource ? t("original")+"  "+$("source-size").textContent : sizeLabel(n);
  $("lightbox").showModal();
}

function cropPoint(event) {
  const area = $("cropPicture").getBoundingClientRect();
  const clip = value => Math.min(1,Math.max(0,value));
  return [clip((event.clientX-area.left)/area.width),clip((event.clientY-area.top)/area.height)];
}

function selectArea(rect) {
  selectedArea = rect;
  ["left","top","width","height"].forEach((attr,i) => {
    $("selection").style[attr] = (100*rect[i])+"%";
  });
}

function dragCrop(event) {
  if (!cropStart) return;
  const [x,y] = cropPoint(event), [a,b] = cropStart;
  selectArea([Math.min(x,a),Math.min(y,b),Math.abs(x-a),Math.abs(y-b)]);
}

function cropEvents() {
  $("crop").onclick = () => {
    if (!state.source) return;
    $("cropPicture").src = state.source.src;
    const w=state.source.naturalWidth,h=state.source.naturalHeight;
    selectArea(state.crop ? state.crop.map((v,i) => v/(i%2 ? h : w)) : [0,0,1,1]);
    $("editor").showModal();
  };
  $("cropArea").onpointerdown = event => {
    if (event.button || !event.isPrimary) return;
    $("cropArea").setPointerCapture(event.pointerId);
    cropStart = cropPoint(event);
    dragCrop(event);
  };
  $("cropArea").onpointermove = dragCrop;
  $("cropArea").onpointerup = event => { dragCrop(event); cropStart=null; };
  $("cropArea").onpointercancel = () => { cropStart=null; };
  $("clearCrop").onclick = () => selectArea([0,0,1,1]);
  $("applyCrop").onclick = () => {
    const [x,y,w,h] = selectedArea;
    const W = state.source.naturalWidth, H = state.source.naturalHeight;
    const left = Math.round(x*W), top = Math.round(y*H);
    const width = Math.round((x+w)*W)-left, height=Math.round((y+h)*H)-top;
    if (width < 1 || height < 1) {
      selectArea([0,0,1,1]);
      $("applyCrop").textContent=t("tooSmall");
      setTimeout(()=>{$("applyCrop").textContent=t("apply");},1500);
      return;
    }
    $("editor").close();
    choose(state.selected,width===W && height===H ? null : [left,top,width,height]);
  };
  $("undo").onclick = () => choose(state.selected);
}

function events() {
  for (const el of all("[data-file]")) {
    if (pack && !el.hasAttribute("download")) {
      el.download = el.dataset.file;
      el.removeAttribute("target");
    }
    el.href = fileURL(el.dataset.file);
  }
  $("pick").onclick = () => { $("file").value = ""; $("file").click(); };
  $("file").onchange = () => openImage($("file").files[0]);
  $("mine").onclick = () => choose(state.upload);
  $("remove").onchange = () => { if (state.selected) choose(state.selected,state.crop); };
  $("show-grid").onclick = () => {
    state.lines = !state.lines;
    $("show-grid").setAttribute("aria-pressed",String(state.lines));
    render();
  };
  for (const el of all("[data-fill]")) el.onclick = () => {
    state.backdrop = el.dataset.fill;
    $("pictures").dataset.bg = state.backdrop;
    for (const button of all("[data-fill]")) button.setAttribute("aria-pressed", String(button===el));
  };
  for (const el of all("[data-show]")) el.onclick = () => zoom(el.dataset.show);
  for (const key of ["current","source"]) $(key).onclick = () => zoom(key);
  for (const el of all("[data-close]")) el.onclick = () => $(el.dataset.close).close();
  for (const dialog of all("dialog")) dialog.onclick = event => {
    if (event.target!==dialog) return;
    const r = dialog.getBoundingClientRect();
    if (event.clientX<r.left || event.clientX>r.right || event.clientY<r.top || event.clientY>r.bottom) dialog.close();
  };
  cropEvents();
  const quick = [3,5,8,12,15,20,25,30,48,64];
  for (const n of quick) {
    const button = document.createElement("button");
    button.textContent = String(n);
    button.value = String(n);
    button.disabled = true;
    button.onclick = () => resize(n);
    $("presets").append(button);
  }
  $("edge").oninput = () => resize($("edge").valueAsNumber);
  $("less").onclick = () => resize(state.edge-1);
  $("more").onclick = () => resize(state.edge+1);
  $("edgeValue").onchange = () => {
    const n = $("edgeValue").valueAsNumber;
    resize(Number.isInteger(n) ? n : state.edge);
  };
  $("edgeValue").onkeydown = e => {
    if (e.key === "Enter") $("edgeValue").blur();
    if (e.key === "Escape") { $("edgeValue").value=state.edge; $("edgeValue").blur(); }
  };
  $("choices").onclick = () => showFormats($("formats").hidden);
  $("download").onclick = save;
  document.addEventListener("click",e => {if (!e.target.closest(".export")) showFormats(false);});
  document.addEventListener("keydown",e => { if (e.key==="Escape") showFormats(false); });
  $("locale").onclick = () => {
    lang=1-lang;
    if (!pack) {
      const url=new URL(location.href);
      url.searchParams.set("lang",lang?"en":"zh");
      history.replaceState(null,"",url);
    }
    setLanguage();
  };
  for (const button of all("[data-code]")) button.onclick = () => setCode(button.dataset.code);
  $("copy").onclick = async () => {
    try {
      await navigator.clipboard.writeText(snippets[state.code]);
      notice(t("copied"));
    } catch { notice(t("noCopy")); }
  };
  window.addEventListener("hashchange",changePage);
  window.addEventListener("paste",e => {
    if (document.querySelector("dialog[open]")) return;
    const file = Array.from(e.clipboardData?.files || []).find(f=>f.type.startsWith("image/"));
    if (file) { e.preventDefault();location.hash="studio";openImage(file); }
  });
  window.addEventListener("dragover",e => {
    if (!e.dataTransfer.types.includes("Files")) return;
    e.preventDefault();
    e.dataTransfer.dropEffect="copy";
    $("dropzone").hidden = false;
  });
  window.addEventListener("dragleave",e=>{if (!e.relatedTarget) $("dropzone").hidden=true;});
  window.addEventListener("drop",e => {
    e.preventDefault();
    $("dropzone").hidden=true;
    for (const dialog of all("dialog[open]")) dialog.close();
    location.hash="studio";
    openImage(e.dataTransfer.files[0]);
  });
}

async function start() {
  events();
  setLanguage();
  changePage();
  const items = pack?.gallery || await fetch("gallery.json").then(r=>r.json());
  for (const sample of items) {
    sample.url=fileURL("gallery/"+sample.id+".png");
    state.samples.push(sample);
    const button=document.createElement("button"), image=new Image();
    button.dataset.key=sample.id;
    button.className="thumb";
    button.title=sample.title[lang];
    button.setAttribute("aria-label",sample.title[lang]);
    button.setAttribute("aria-pressed","false");
    image.src=sample.url;
    image.alt="";
    button.append(image);
    button.onclick=()=>choose(sample);
    $("samples").append(button);
  }
  if (!$("gallery").hidden) buildGallery();
  if (!state.generation) choose(state.samples[0]);
}

start().catch(()=>fail(state.generation,"failed"));
