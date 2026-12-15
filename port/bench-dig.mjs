// node port/bench-dig.mjs Spectrobes.nds local-excavation-state.gz [--rings]
import { readFileSync } from "node:fs";
import { gunzipSync } from "node:zlib";
import { createHash } from "node:crypto";
import { runner } from "./bench-runner.mjs";

const state = gunzipSync(readFileSync(process.argv[3]));
const heap = new Uint8Array(runner.HEAPU32.buffer);
if (state.length !== heap.length) throw Error("Incompatible state size");
heap.set(state);

const times = [];
let changed = 0, repeats = 0, longestRepeat = 0;
const previous = Buffer.alloc(256 * 192 * 4);
const digest = createHash("sha256");
const rings = process.argv.includes("--rings");
const warmup = rings ? 45 : 40;
let windowStart = 0;
for (let frame = 0; frame < (rings ? 405 : 300); ++frame) {
  // Two turns at each radius. Hold the stylus down across all five rings.
  const i = frame - 30;
  const radius = 82 - 12 * (Math.floor(i / 30) % 5);
  const angle = i * 2 * Math.PI / 15;
  const x = rings ? Math.round(112 + radius * Math.cos(angle))
                  : 30 + Math.abs(frame % 150 - 75) * 2;
  const y = rings ? Math.round(96 + radius * Math.sin(angle))
                  : 155 + Math.floor(frame / 150) * 5;
  const mic = runner._web_audio_buffer() / 2;
  runner.HEAP16.fill(0, mic, mic + 1024);
  const start = performance.now();
  if (!runner._web_frame(0, x, y, +(frame >= 30))) throw Error("Game stopped");
  const elapsed = performance.now() - start;
  const samples = runner._web_audio();
  const screen = Buffer.from(heap.buffer, runner._web_screen(1), previous.length);
  if (frame >= warmup) {
    times.push(elapsed);
    if (!previous.equals(screen)) {
      changed++;
      repeats = 0;
    } else longestRepeat = Math.max(longestRepeat, ++repeats);
    if (rings && times.length % 60 === 0) {
      const ms = times.slice(-60).reduce((a,b) => a+b);
      console.log({endFrame:frame, changed:changed-windowStart, meanMs:(ms/60).toFixed(2)});
      windowStart = changed;
    }
  }
  screen.copy(previous);
  digest.update(screen);
  digest.update(Buffer.from(heap.buffer, mic * 2, samples * 4));
}
times.sort((a,b) => a-b);
console.log({
  frames:times.length, changed, longestRepeat,
  meanMs:(times.reduce((a,b) => a+b) / times.length).toFixed(2),
  p95Ms:times[Math.ceil(times.length * 0.95)-1].toFixed(2),
  overBudget:times.filter(t => t > 1000/59.826).length,
  digest:digest.digest("hex")
});
