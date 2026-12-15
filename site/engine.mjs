import createRunner from "./spectrobes.mjs";

let runner, lastWrite;

async function boot({rom, wasmBinary, save}) {
  runner = await createRunner({wasmBinary, noInitialRun:true});
  runner.FS.writeFile("/game.nds", rom, {canOwn:true});
  runner.FS.writeFile("/game.toml", await (await fetch("./game.toml")).text());
  if (save) runner.FS.writeFile("/game.sav", Uint8Array.from(atob(save), c=>c.charCodeAt(0)));
  const code = runner.callMain(["--rom","/game.nds","--config","/game.toml","--freebios",
    "--generated-firmware","--boot","direct","--execution-model","faithful","--network","off",
    "--save-path","/game.sav","--no-coverage-manifest"]);
  if (code) throw Error("Game initialization failed (" + code + ").");
}

function saveChanges() {
  const file = runner.FS.analyzePath("/game.sav");
  if (!file.exists || lastWrite === file.object.mtime) return;
  lastWrite = file.object.mtime;
  const bytes = runner.FS.readFile("/game.sav");
  let raw = "";
  for (let i = 0; i < bytes.length; i += 4096) raw += String.fromCharCode(...bytes.subarray(i, i+4096));
  return btoa(raw);
}

// Reuse the transferred display buffer. The WASM heap stays in the worker.
function screens(output = new ArrayBuffer(256*384*4)) {
  const rgb = new Uint32Array(output);
  const heap = runner.HEAPU32;
  for (let s=0; s<2; s++) {
    const start = runner._web_screen(s) >>> 2;
    for (let i=0; i<49152; i++) {
      const c = heap[start+i];
      rgb[s*49152+i] = 0xff000000 | ((c&255)<<16) | (c&0xff00) | ((c>>>16)&255);
    }
  }
  return output;
}

function step({mask, x, y, down, microphone, output}) {
  // The engine reuses the microphone scratch space for stereo output.
  const first = runner._web_audio_buffer() >>> 1;
  const heap = runner.HEAP16;
  heap[first+2047] = 0;
  if (microphone) heap.set(microphone, first);
  else heap.fill(0, first, first+1024);
  if (!runner._web_frame(mask, x, y, down ? 1 : 0)) throw Error("Game stopped.");
  const reading = runner.HEAP16[first+2047] === 1;
  runner.HEAP16.fill(0, first, first+1024);
  const count = runner._web_audio();
  const samples = runner.HEAP16.slice(first, first+count*2);
  return {output:screens(output), samples, reading, save:saveChanges()};
}

self.onmessage = async ({data}) => {
  const {id, type} = data;
  try {
    let result;
    switch (type) {
      case "boot":
        await boot(data);
        break;
      case "frame":
        result = step(data);
        break;
      case "snapshot":
        result = {blob:new Blob([runner.HEAPU32.buffer])};
        break;
      case "restore": {
        const heap = new Uint8Array(runner.HEAPU32.buffer);
        if (data.state.byteLength !== heap.length) throw Error("Incompatible memory size.");
        heap.set(new Uint8Array(data.state));
        result = {output:screens()};
        break;
      }
      default: throw Error("Unknown engine request.");
    }
    self.postMessage({id,result}, result?.output ? [result.output] : []);
  } catch (error) {
    self.postMessage({id,error:error.message});
  }
};
