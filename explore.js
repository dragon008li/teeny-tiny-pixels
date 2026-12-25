"use strict";

const suggested = TeenyTinyComparisons.samples;
let mode = "size", studySample = suggested[mode], studyRevision = 0, pinnedStudy = false;
const galleryCache = new Map();
let studyPalettes;

function switchToStudio(source, options) {
  ++loadRevision;
  selectImage(source, {
    ...options,
    colors:options.colors ?? null,
    paletteSource:options.palette ? "studyPalette" : null
  });
  location.hash="studio";
}

function pixelCanvas(output) {
  const canvas = element("canvas", "pixel");
  paint(canvas,output);
  return canvas;
}
function renderGallery() {
  const revision = viewRevision;
  const stale = () => revision !== viewRevision;
  $("cards").replaceChildren();
  for (const item of entries) {
    const card = element("article","panel card");
    const open = () => {
      const {size,colors,lines} = item;
      location.hash="studio";
      chooseSample(item.id,{size,colors,lines});
    };
    const pair = button("", "pair", open);
    named(pair,t("useSample")+" · "+pick(item.title));
    const first = element("div","art checker");
    const source = element("img");
    source.src=samplePath(item.id);
    source.alt=pick(item.title);
    first.append(source);
    const second=element("div","art checker");
    const loading=element("span","",t("converting"));
    second.append(loading);
    pair.append(first,second);
    const body=element("div","card-bottom");
    const info=element("div");
    const title=element("h2","",pick(item.title));
    const metrics=element("small");
    const caption=element("p","",pick(item.caption));
    info.append(title,caption,metrics);
    body.append(info,button(t("useSample"),"chip",open));
    card.append(pair,body);
    $("cards").append(card);
    (async()=>{
      const {size,colors,lines} = item;
      const input=await sampleAsset(item.id);
      if (stale()) return;
      const result=galleryCache.get(item.id) ?? await engine.run(input,{size,colors,lines},stale);
      if (!result || stale()) return;
      galleryCache.set(item.id,result);
      second.replaceChildren(pixelCanvas(result));
      const credit = ["generated","procedural"].includes(item.credit) ? t(item.credit) : item.credit;
      metrics.textContent = [sizeText(result.width,result.height),colorCount(result.palette.length),credit].join("  ·  ");
    })().catch(()=>{ if(!stale()) loading.textContent=t("error"); });
  }
}

function comparisonLabel(key, options) {
  if (mode === "size") return options.size + " px";
  if (mode === "colors") return say("上限 " + options.colors + " 色", options.colors + " color limit");
  if (mode === "details") return t("detail") + " " + options.detail * 100 + "%";
  return t(key);
}

function renderCompare() {
  $("modes").replaceChildren();
  for (const [key, study] of Object.entries(studies)) {
    const chip=button(pick(study.title),"chip",()=>{
      mode=key;
      if(!pinnedStudy)studySample=suggested[mode];
      renderCompare();
    });
    press(chip,key===mode);
    $("modes").append(chip);
  }
  $("compareSample").replaceChildren();
  addOption($("compareSample"),"auto",say("随主题选图","Suggested sample"));
  if (userImage) addOption($("compareSample"),"upload",t("studioImage"));
  for(const item of entries) addOption($("compareSample"),item.id,pick(item.title));
  runStudy();
}

async function runStudy() {
  const revision=++studyRevision, page=viewRevision;
  const stale=()=>revision!==studyRevision || page!==viewRevision;
  const study=studies[mode];
  $("compareSample").value=pinnedStudy ? studySample : "auto";
  $("studyTitle").textContent=studySample===suggested[mode]?pick(study.heading):pick(study.title)+" · "+$("compareSample").selectedOptions[0].text;
  $("studyQuestion").textContent=pick(study.note);
  $("studyNotes").replaceChildren();
  const results=$("studyResults");
  results.replaceChildren(element("p","",t("studyLoad")));
  try {
    if (mode === "palette" && !studyPalettes) {
      studyPalettes = embedded?.palettes ?? await fetch("palettes.json").then(r=>r.json());
      if (stale()) return;
    }
    const source=await sampleAsset(studySample);
    if(stale())return;
    const list=await TeenyTinyComparisons.compare(mode,source,studyPalettes,opt=>engine.run(source,opt,stale));
    if(stale())return;
    results.dataset.count = list.length;
    results.style.setProperty("--cols",list.length);
    results.replaceChildren();
    for (const {key,result,options} of list) {
      const label=comparisonLabel(key,options);
      const item=element("figure","study-item");
      const frame=options ? button("","art checker actionable",()=>switchToStudio(source,options)) : element("div","art checker");
      if(options) named(frame,say("在工坊打开 ","Open in studio · ")+label);
      const canvas=pixelCanvas(result);
      named(canvas,label);
      frame.append(canvas);
      const caption=element("figcaption","study-caption");
      caption.append(element("strong","",label),element("span","",sizeText(result.width,result.height)+" · "+colorCount(result.palette.length)));
      item.append(frame,caption);
      results.append(item);
    }
    const preview=element("img");
    preview.src=source.url;
    preview.alt=pick(source.name);
    preview.className="study-source";
    const caption=element("p","",t("original")+" · "+pick(source.name)+" · "+sizeText(source.width,source.height));
    const hint=element("span","",mode==="sampling" ? say("点面积平均或结构感知结果，带入工坊。","Open the area average or structure-aware result in the studio.") : say("点任一结果，带着这组参数进入工坊。","Click a result to use those settings in the studio."));
    $("studyNotes").append(preview,caption,hint);
  } catch {
    if(!stale())results.replaceChildren(element("p","",t("error")));
  }
}
