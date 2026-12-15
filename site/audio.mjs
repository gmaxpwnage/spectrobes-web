const sampleRate = 32728;
const overlap = 128;

// When the queue is draining, repeat a short section at its original pitch.
// Find similar stereo waveforms near the desired delay for the crossfade.
function matchDelay(samples, count, wanted) {
  const limit = Math.min(count - overlap, wanted + 64);
  let best = Infinity, delay = 0;
  const minimum = Math.max(64, Math.min(wanted - 64, limit - 80));
  for (let d = minimum; d <= limit; d++) {
    const start = (count - overlap - d) >> 1;
    let error = 0;
    for (let i = start * 2; i < (start + overlap) * 2; i += 8) {
      const l = samples[i] - samples[i + d*2];
      const r = samples[i+1] - samples[i + d*2 + 1];
      error += l*l + r*r;
    }
    if (error < best) {
      best = error;
      delay = d;
    }
  }
  return delay;
}

export function stereoBuffer(audio, samples, lead) {
  const count = samples.length / 2;
  const deficit = Math.round((0.080 - lead) * sampleRate);
  if (deficit < 96 || count < overlap + 96) {
    const buffer = audio.createBuffer(2, count, sampleRate);
    for (let ch = 0; ch < 2; ch++) {
      const out = buffer.getChannelData(ch);
      for (let i = 0; i < count; i++) out[i] = samples[i*2 + ch] / 32768;
    }
    return buffer;
  }
  // During digging, a single slow frame can drain more than one splice
  // can restore. Bound recovery to three repeats and keep joins separate.
  const repeats = count >= 3 * overlap ? Math.min(3, Math.ceil(deficit / (count - overlap))) : 1;
  const delay = matchDelay(samples, count, Math.round(deficit / repeats));
  const extra = repeats * delay;
  const buffer = audio.createBuffer(2, count + extra, sampleRate);
  const join = ((count - overlap - delay) >> 1) + delay;
  for (let ch = 0; ch < 2; ch++) {
    const out = buffer.getChannelData(ch);
    for (let i = 0; i < join; i++) out[i] = samples[i*2 + ch] / 32768;
    for (let n = 0; n < repeats; n++) {
      const offset = n * delay;
      for (let i = join; i < join + overlap; i++) {
        const mix = (i - join) / (overlap - 1);
        out[i + offset] = ((1-mix)*samples[i*2 + ch] + mix*samples[(i-delay)*2 + ch]) / 32768;
      }
      if (n + 1 < repeats) {
        for (let i = join + overlap; i < join + delay; i++) {
          out[i + offset] = samples[(i-delay)*2 + ch] / 32768;
        }
      }
    }
    for (let i = join + overlap - delay; i < count; i++) out[i + extra] = samples[i*2 + ch] / 32768;
  }
  return buffer;
}
