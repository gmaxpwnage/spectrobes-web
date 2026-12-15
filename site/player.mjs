import {setupMicrophone} from './microphone.mjs';
import {setupStates} from './states.mjs';
import {stereoBuffer} from './audio.mjs';
let mic, stateBusy = false;

let worker, serial = 0, generation = 0;
const pending = new Map();
function request(type, data = {}, transfer = []) {
  const id = ++serial;
  return new Promise((resolve, reject) => {
    worker.postMessage({id, type, ...data}, transfer);
    pending.set(id, {resolve, reject});
  });
}

function startWorker() {
  worker = new Worker(new URL("./engine.mjs", import.meta.url), {type:"module"});
  worker.onmessage = ({data:{id, result, error}}) => {
    const task = pending.get(id);
    pending.delete(id);
    if (error) task.reject(Error(error));
    else task.resolve(result);
  };
  worker.onerror = event => {
    const error = Error(event.message || "Could not start the game engine.");
    for (const task of pending.values()) task.reject(error);
    pending.clear();
    worker.terminate();
  };
}

let output = new ArrayBuffer(256*384*4);
function draw(buffer) {
  const pixels = new ImageData(new Uint8ClampedArray(buffer), 256, 384);
  upper.putImageData(pixels,0,0,0,0,256,192);
  ctx.putImageData(pixels,0,-192,0,192,256,192);
}

const el = id => document.getElementById(id);
const canvas = el("touch");
const upper = el("top").getContext("2d", {alpha:false});
const ctx = canvas.getContext("2d", {alpha:false});
const storageKey = "spectrobes-ASUE-save-v1";
const keys = ["KeyZ","KeyX","Backspace","Enter","ArrowRight","ArrowLeft","ArrowUp","ArrowDown","KeyW","KeyQ","KeyS","KeyA"];
let audio, audioAt = 0, keyboard = 0, touch = false, x = 0, y = 0, running = false, paused = false, nextFrame = 0, lastSave = "";
const padKeys = new Map();
const message = text => el("status").textContent = text;
function persist(save) {
  if (save === undefined || save === lastSave) return;
  try {
    localStorage.setItem(storageKey, save);
    lastSave = save;
  } catch { message("Browser storage is unavailable. Game saves cannot be kept here."); }
}
const frameMs = 1000 / 59.826;
const queuedAudio = new Set();

function resetPlayback() {
  generation++;
  clearStylus();
  nextFrame = audioAt = 0;
  for (const source of queuedAudio) source.stop();
  queuedAudio.clear();
}

function queueAudio(samples) {
  if (!samples.length || audio.state !== "running") return;
  // Refill only on startup or a real underrun. Keep late buffers contiguous.
  const now = audio.currentTime;
  if (audioAt <= now) audioAt = now + (audioAt ? 0.040 : 0.096);
  if (audioAt - now > 0.130) return;
  const buffer = stereoBuffer(audio, samples, audioAt - now);
  const source = audio.createBufferSource();
  source.buffer = buffer;
  source.connect(audio.destination);
  source.onended = () => queuedAudio.delete(source);
  queuedAudio.add(source);
  source.start(audioAt);
  audioAt += buffer.duration;
}

async function frame() {
  if (!running) return;
  if (stateBusy || paused || document.hidden) {
    setTimeout(frame, 32);
    return;
  }
  const now = performance.now();
  try {
    let mask = keyboard;
    for (const bit of padKeys.values()) mask |= bit;
    // Stay on the DS clock even when the browser throttles display callbacks.
    // Discard long backlogs and yield to input between every pair of frames.
    nextFrame = Math.max(nextFrame || now, now - frameMs) + frameMs;
    // Only one frame can be outstanding. Sample the newest input right
    // before sending it, while the browser remains free to process movement.
    const epoch = generation;
    const down = touch || pendingTouch;
    pendingTouch = false;
    sampledX = x;
    sampledY = y;
    const result = await request("frame", {
      mask, x, y, down, microphone:mic.prepare(), output
    }, [output]);
    output = result.output;
    persist(result.save);
    if (epoch === generation) {
      draw(output);
      mic.finish(result.reading);
      queueAudio(result.samples);
    }
  } catch (e) {
    running=false;
    resetPlayback();
    mic.stop();
    message("Playback stopped. "+e.message);
    worker.terminate();
    return;
  }
  const delay = nextFrame - performance.now();
  if (delay > 1) setTimeout(frame, delay);
  else frame();
}
let pointerId = null, pendingTouch = false, sampledX, sampledY;
function clearStylus() {
  pointerId = null;
  touch = pendingTouch = false;
}
function pointer(e) {
  const bounds=canvas.getBoundingClientRect();
  x=Math.max(0,Math.min(255,Math.floor((e.clientX-bounds.left)*256/bounds.width)));
  const sy=(e.clientY-bounds.top)*192/bounds.height;
  y=Math.max(0,Math.min(191,Math.floor(sy)));
  return sy>=0 && sy<192;
}
canvas.onpointerdown = e => {
  if (!running || paused || stateBusy || pointerId !== null || !pointer(e)) return;
  pointerId = e.pointerId;
  touch = pendingTouch = true;
  canvas.setPointerCapture(pointerId);
};
// Raw updates avoid waiting for the next paint before delivering a drag.
canvas.addEventListener("onpointerrawupdate" in window ? "pointerrawupdate" : "pointermove", e => {
  if (e.pointerId === pointerId) pointer(e);
}, {passive:true});
canvas.onpointerup = e => {
  if (e.pointerId !== pointerId) return;
  // A short tap or the last segment of a drag can fall between DS polls.
  // Deliver that position once, without extending a stationary press.
  pointer(e);
  pendingTouch ||= x !== sampledX || y !== sampledY;
  pointerId = null;
  touch = false;
};
canvas.onpointercancel = canvas.onlostpointercapture = e => {
  if (e.pointerId === pointerId) clearStylus();
};
for(const event of ["keydown","keyup"]) window.addEventListener(event,e=>{
  const i=keys.indexOf(e.code); if(!running||stateBusy||i<0||(event==="keydown" && e.code==="Enter" && e.target.closest?.("#states")))return;
  e.preventDefault(); if(event==="keydown")keyboard|=1<<i;else keyboard&=~(1<<i);
});
window.addEventListener("blur",()=>{keyboard=0;clearStylus();padKeys.clear();});
for (const [i,label] of ["A","B","Select","Start","→","←","↑","↓","R","L","X","Y"].entries()) {
  const b=document.createElement("button"); b.textContent=label;
  b.onpointerdown=e=>{b.setPointerCapture(e.pointerId);padKeys.set(e.pointerId,1<<i);};
  b.onpointerup=b.onpointercancel=e=>padKeys.delete(e.pointerId);
  el("pad").append(b);
}
el("pause").onclick=()=>{paused=!paused;el("pause").textContent=paused?"Resume":"Pause";if(paused){resetPlayback();mic.stop();}};
document.addEventListener("visibilitychange",()=>{if(document.hidden){resetPlayback();}});

el("rom").onchange=async e=>{
  const file=e.target.files[0]; if(!file||running)return;
  try {
    if(file.size!==67108864)throw Error("Choose the 64 MiB USA release of Spectrobes (ASUE).");
    e.target.disabled=true;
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
    lastSave = localStorage.getItem(storageKey);
    startWorker();
    await request("boot", {rom, wasmBinary, save:lastSave}, [rom.buffer, wasmBinary]);
    mic=setupMicrophone(audio);
    running=true; el("rom").disabled=true;document.querySelector(".button").hidden=true;
    el("pause").hidden=false;el("pad").hidden=false;message("Spectrobes USA · Cartridge loaded");
    setupStates(request, pack.slice(0,12).join("-"), value => {
      stateBusy = value;
      keyboard = 0;
      padKeys.clear();
      resetPlayback();
    }, draw, message);
    frame();
  } catch(error){worker?.terminate();message(error.message);e.target.disabled=false;e.target.value="";}
};
