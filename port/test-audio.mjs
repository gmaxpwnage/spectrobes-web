import assert from "node:assert/strict";
import {stereoBuffer} from "../site/audio.mjs";

const audio = {
  createBuffer(channels, length, rate) {
    assert.equal(channels, 2);
    assert.equal(rate, 32728);
    const data = [new Float32Array(length), new Float32Array(length)];
    return {length, duration: length / rate, getChannelData: ch => data[ch]};
  }
};

// A repeated waveform should match at a whole period, with the channels
// staying in phase and the original sample rate preserved.
const samples = new Int16Array(547 * 2);
for (let i = 0; i < 547; i++) {
  samples[i*2] = Math.round(30000 * Math.sin(2*Math.PI*i/74));
  samples[i*2+1] = -samples[i*2];
}
for (const lead of [0.08, 0.045, 0.04, 0.01]) {
  const buffer = stereoBuffer(audio, samples, lead);
  if (lead >= 0.08) assert.equal(buffer.length, 547);
  else assert.ok(buffer.length > 547 && buffer.length < 2188);
  for (let ch = 0; ch < 2; ch++) {
    const out = buffer.getChannelData(ch);
    for (let i = 0; i < out.length; i++) {
      assert.ok(out[i] === samples[(i%74)*2 + ch] / 32768);
    }
  }
}

// Simulate a busy field scene followed by full-speed playback.
let lead = 0.08;
for (let i = 0; i < 600; i++) {
  const buffer = stereoBuffer(audio, samples, lead);
  lead += buffer.duration - (i < 75 ? 1/22 : i < 150 ? 1/30 : i < 300 ? 1/40 : 1/59.826);
  assert.ok(lead > 0 && lead < 0.1);
  if (i > 310) assert.equal(buffer.length, 547);
}
console.log("Stereo playback, pitch and queue checks passed");
