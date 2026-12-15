export function setupMicrophone(audio) {
  const button = document.getElementById("mic");
  const status = document.getElementById("micStatus");
  const meter = document.getElementById("level");
  const gain = document.getElementById("gain");
  const samples = Math.round(audio.sampleRate / 59.826);
  const input = new Int16Array(1024);
  const waveform = new Float32Array(2 ** Math.ceil(Math.log2(samples)));
  let stream, source, analyser, requested = false, pending = false;

  let lastRead = 0;
  let cancelled = false;

  function stop(reason = "Microphone off") {
    cancelled = true;
    lastRead = 0;
    waveform.fill(0);
    source?.disconnect();
    stream?.getTracks().forEach(track => track.stop());
    stream = source = analyser = null;
    meter.value = 0;
    button.textContent = "Enable microphone";
    status.textContent = reason;
  }

  async function enable() {
    if (pending || document.hidden) return;
    cancelled = false;
    requested = pending = button.disabled = true;
    status.textContent = "Waiting for microphone permission…";
    try {
      if (!navigator.mediaDevices?.getUserMedia) {
        stop("Microphone unavailable. Use HTTPS or localhost in a supported browser.");
        return;
      }
      await audio.resume();
      stream = await navigator.mediaDevices.getUserMedia({
        audio: {channelCount:1, noiseSuppression:false, autoGainControl:false, echoCancellation:true}
      });
      if (document.hidden || cancelled) return stop();
      source = audio.createMediaStreamSource(stream);
      analyser = audio.createAnalyser();
      analyser.fftSize = waveform.length;
      source.connect(analyser);
      stream.getAudioTracks()[0].onended = () => stop("Microphone disconnected.");
      button.textContent = "Turn off microphone";
      status.textContent = "Microphone on";
    } catch (error) {
      stop(error.name === "NotAllowedError"
        ? "Microphone blocked. Allow access in site settings, then try again."
        : "Could not start the microphone. Check your input device and try again.");
    } finally {
      pending = button.disabled = false;
    }
  }

  button.onclick = () => stream ? stop() : enable();
  window.addEventListener("pagehide", () => stop());
  document.addEventListener("visibilitychange", () => {
    if (document.hidden && (stream || pending)) stop();
  });
  document.getElementById("microphone").hidden = false;

  return {
    prepare() {
      if (!analyser) return null;
      analyser.getFloatTimeDomainData(waveform);
      const scale = Number(gain.value);
      let peak = 0;
      for (let i = 0; i < 1024; i++) {
        const index = waveform.length - samples + Math.floor(i * samples / 1024);
        const value = waveform[index] * scale;
        peak = Math.max(peak, Math.abs(value));
        input[i] = Math.max(-32768, Math.min(32767, Math.round(value * 32768)));
      }
      meter.value = Math.max(peak, meter.value * 0.85);
      return input;
    },
    finish(reading) {
      if (reading && !requested) enable();
      if (stream) {
        if (reading) lastRead = performance.now();
        else if (lastRead && performance.now() - lastRead > 2000) {
          stop();
          requested = false;
          return;
        }
        const text = reading ? "Game reading microphone" : "Microphone on";
        if (status.textContent !== text) status.textContent = text;
      }
    },
    stop
  };
}
