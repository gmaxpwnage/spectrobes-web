// The microphone of the player: the game reads its last 16 ms once in each frame, as 128 samples of 16 bits.
const count = 128, rate = 8000;

export function setUpMicrophone({ button, meter, sensitivity, say }) {
  let audio, stream, source, analyser, wave, pending = false, asked = false, peak = 0, wasRead = false;
  const allowed = 'mediaDevices' in navigator;

  function stop(text) {
    source?.disconnect();
    stream?.getTracks().forEach(track => track.stop());
    stream = source = analyser = undefined;
    meter.value = peak = 0;
    button.textContent = 'Turn on microphone';
    say(text);
  }
  async function start() {
    if (pending || stream) return;
    asked = pending = true;
    say('Your browser asks whether the page may use the microphone.');
    try {
      if (!allowed) throw new DOMException('', 'NotSupportedError');
      // The processing for calls would take a breath for noise and remove it.
      stream = await navigator.mediaDevices.getUserMedia({ audio: { echoCancellation: false, noiseSuppression: false, autoGainControl: false } });
      audio ??= new AudioContext();
      audio.resume();
      source = audio.createMediaStreamSource(stream);
      analyser = new AnalyserNode(audio, { fftSize: 2 ** Math.ceil(Math.log2(count * audio.sampleRate / rate)) });
      wave = new Float32Array(analyser.fftSize);
      source.connect(analyser);
      stream.getAudioTracks()[0].addEventListener('ended', () => stop('The microphone was disconnected.'));
      button.textContent = 'Turn off microphone';
      say('The microphone is on. What it hears stays on this device.');
    } catch (error) {
      stop({ NotAllowedError: 'The microphone is blocked. Allow it for this page in your browser, or hold B to blow.',
             NotFoundError: 'No microphone was found. Hold B to blow instead.' }[error.name] ?? 'The microphone could not be turned on. Hold B to blow instead.');
    }
    pending = false;
  }
  button.addEventListener('click', () => { audio?.resume(); stream ? stop('The microphone is off. Hold B to blow instead.') : start(); });

  return {
    get on() { return Boolean(analyser); },
    // Writes the samples of this frame
    fill(out) {
      if (!analyser) return;
      analyser.getFloatTimeDomainData(wave);
      const step = audio.sampleRate / rate, from = wave.length - count * step, louder = 2 ** Number(sensitivity.value);
      let highest = 0;
      for (let i = 0; i < count; ++i) {
        const first = Math.max(0, Math.floor(from + i * step)), end = Math.max(first + 1, Math.floor(from + (i + 1) * step));
        let sum = 0;
        for (let at = first; at < end; ++at) sum += wave[at];
        const v = sum / (end - first) * louder;
        highest = Math.max(highest, Math.abs(v)), out[i] = Math.max(-32768, Math.min(32767, Math.round(v * 32768)));
      }
      peak = Math.max(highest, peak * 0.85), meter.value = Math.min(1, peak);
    },
    // The first time the game listens, the page asks for the microphone.
    listened(now) {
      if (now && !wasRead && !asked) start();
      wasRead = now;
    },
  };
}
