import createRunner from "./spectrobes.mjs";

const el = id => document.getElementById(id);
const canvas = document.querySelector("canvas");
const ctx = canvas.getContext("2d", {alpha:false});
const pixels = ctx.createImageData(256,384);
const rgb = new Uint32Array(pixels.data.buffer);
const storageKey = "spectrobes-ASUE-save-v1";
const keys = ["KeyZ","KeyX","Backspace","Enter","ArrowRight","ArrowLeft","ArrowUp","ArrowDown","KeyW","KeyQ","KeyS","KeyA"];
let module, audio, audioAt = 0, keyboard = 0, touch = false, x = 0, y = 0, running = false, paused = false, nextFrame = 0, lastSave = "";
const padKeys = new Map();
const message = text => el("status").textContent = text;
function persist() {
  if (!module?.FS.analyzePath("/game.sav").exists) return;
  const data = module.FS.readFile("/game.sav");
  let raw = "";
  for (let i = 0; i < data.length; i += 4096) raw += String.fromCharCode(...data.subarray(i,i+4096));
  if (raw !== lastSave) {
    try { localStorage.setItem(storageKey,btoa(raw)); lastSave = raw; }
    catch { message("Browser storage is unavailable. Game saves cannot be kept here."); }
  }
}
function frame(now) {
  if (!running) return;
  if (!paused && !document.hidden && now >= nextFrame) {
    nextFrame = Math.max(nextFrame+1000/59.826, now-8);
    try {
      let mask = keyboard;
      for (const bit of padKeys.values()) mask |= bit;
      if (!module._web_frame(mask,x,y,touch?1:0)) throw Error("Game stopped.");
      const heap = module.HEAPU32;
      for (let s=0; s<2; s++) {
        const start = module._web_screen(s)>>>2;
        for (let i=0;i<49152;i++) {
          const c=heap[start+i];
          rgb[s*49152+i]=0xff000000|((c&255)<<16)|(c&0xff00)|((c>>>16)&255);
        }
      }
      ctx.putImageData(pixels,0,0);
      const count=module._web_audio();
      if (count && audio?.state==="running" && audioAt<audio.currentTime+0.16) {
        const buffer=audio.createBuffer(2,count,32728);
        const first=module._web_audio_buffer()>>>1;
        for(let ch=0;ch<2;ch++) {
          const samples=buffer.getChannelData(ch);
          for(let i=0;i<count;i++) samples[i]=module.HEAP16[first+i*2+ch]/32768;
        }
        const source=audio.createBufferSource(); source.buffer=buffer; source.connect(audio.destination);
        audioAt=Math.max(audio.currentTime+0.012,audioAt); source.start(audioAt); audioAt+=buffer.duration;
      }
    } catch (e) { running=false; message("Playback stopped. "+e.message); persist(); return; }
  }
  requestAnimationFrame(frame);
}
function pointer(e) {
  const bounds=canvas.getBoundingClientRect();
  x=Math.max(0,Math.min(255,Math.floor((e.clientX-bounds.left)*256/bounds.width)));
  const sy=(e.clientY-bounds.top)*384/bounds.height-192;
  y=Math.max(0,Math.min(191,Math.floor(sy)));
  return sy>=0;
}
canvas.onpointerdown=e=>{ if(pointer(e)){touch=true;canvas.setPointerCapture(e.pointerId);} };
canvas.onpointermove=e=>{if(touch)pointer(e);};
canvas.onpointerup=canvas.onpointercancel=()=>touch=false;
for(const event of ["keydown","keyup"]) window.addEventListener(event,e=>{
  const i=keys.indexOf(e.code); if(!running||i<0)return;
  e.preventDefault(); if(event==="keydown")keyboard|=1<<i;else keyboard&=~(1<<i);
});
window.addEventListener("blur",()=>{keyboard=0;touch=false;padKeys.clear();});
for (const [i,label] of ["A","B","Select","Start","→","←","↑","↓","R","L","X","Y"].entries()) {
  const b=document.createElement("button"); b.textContent=label;
  b.onpointerdown=e=>{b.setPointerCapture(e.pointerId);padKeys.set(e.pointerId,1<<i);};
  b.onpointerup=b.onpointercancel=e=>padKeys.delete(e.pointerId);
  el("pad").append(b);
}
el("pause").onclick=()=>{paused=!paused;el("pause").textContent=paused?"Resume":"Pause";if(paused)persist();};
document.addEventListener("visibilitychange",()=>{if(document.hidden)persist();});
window.addEventListener("pagehide",persist);
el("rom").onchange=async e=>{
  const file=e.target.files[0]; if(!file||running)return;
  try {
    if(file.size!==67108864)throw Error("Choose the 64 MiB USA release of Spectrobes (ASUE).");
    audio??=new AudioContext(); await audio.resume();
    message("Checking cartridge…");
    const rom=new Uint8Array(await file.arrayBuffer());
    const digest=await crypto.subtle.digest("SHA-1",rom);
    if(Array.from(new Uint8Array(digest),b=>b.toString(16).padStart(2,"0")).join("")!=="114121829efdb64d4cc8cb178f0af1a32cdfe30a")throw Error("This cartridge does not match the supported USA release.");
    message("Loading WebAssembly…");
    const response=await fetch("./spectrobes.pack"); if(!response.ok)throw Error("Could not load game module.");
    const pack=new Uint8Array(await response.arrayBuffer());
    const key=await crypto.subtle.importKey("raw",await crypto.subtle.digest("SHA-256",rom),"AES-GCM",false,["decrypt"]);
    const gz=await crypto.subtle.decrypt({name:"AES-GCM",iv:pack.slice(0,12)},key,pack.slice(12));
    const wasmBinary=await new Response(new Blob([gz]).stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer();
    module=await createRunner({wasmBinary,noInitialRun:true});
    module.FS.writeFile("/game.nds",rom,{canOwn:true});
    module.FS.writeFile("/game.toml",await (await fetch("./game.toml")).text());
    const save=localStorage.getItem(storageKey);
    if(save)module.FS.writeFile("/game.sav",Uint8Array.from(atob(save),c=>c.charCodeAt(0)));
    const code=module.callMain(["--rom","/game.nds","--config","/game.toml","--freebios","--generated-firmware","--boot","direct","--execution-model","faithful","--network","off","--save-path","/game.sav","--no-coverage-manifest"]);
    if(code)throw Error("Game initialization failed ("+code+").");
    running=true; el("rom").disabled=true;document.querySelector(".button").hidden=true;
    el("pause").hidden=false;el("pad").hidden=false;message("Spectrobes USA · Cartridge loaded");
    setInterval(persist,2000);requestAnimationFrame(frame);
  } catch(error){message(error.message);e.target.value="";}
};
