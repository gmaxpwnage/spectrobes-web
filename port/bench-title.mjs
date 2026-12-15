import { runner } from './bench-runner.mjs';
import { createHash } from 'node:crypto';

const video = createHash("sha256");
const audio = createHash("sha256");
const phases = {idle:[], transition:[], menu:[]};
for (let frame = 1; frame <= 1950; frame++) {
  const start = frame > 1120 && frame < 1128;
  const touch = frame > 1650 && frame <= 1656;
  const before = performance.now();
  if (!runner._web_frame(start ? 8 : 0, 128, 145, +touch)) throw Error("Stopped at frame " + frame);
  const elapsed = performance.now() - before;
  const samples = runner._web_audio();
  if (frame <= 1500) continue;
  const phase = frame <= 1650 ? "idle" : frame <= 1830 ? "transition" : "menu";
  phases[phase].push(elapsed);
  const heap = runner.HEAPU32.buffer;
  for (const screen of [0, 1]) {
    video.update(new Uint8Array(heap, runner._web_screen(screen), 256 * 192 * 4));
  }
  audio.update(new Uint8Array(heap, runner._web_audio_buffer(), samples * 4));
}

for (const [phase, times] of Object.entries(phases)) {
  times.sort((a,b) => a-b);
  const mean = times.reduce((a,b) => a+b) / times.length;
  const p95 = times[Math.ceil(times.length * .95)-1];
  console.log(phase, {meanMs:mean.toFixed(2), p95Ms:p95.toFixed(2),
    overBudget:times.filter(t => t > 1000/59.826).length, frames:times.length});
}
console.log("video", video.digest("hex"));
console.log("audio", audio.digest("hex"));
