class LmmsSynthProcessor extends AudioWorkletProcessor {
  constructor() {
    super();
    this.voices = [];
    this.port.onmessage = (event) => {
      const message = event.data;
      if (message?.type === "all-off") this.voices = [];
      if (message?.type === "note") {
        this.voices.push({
          pitch: message.pitch,
          velocity: message.velocity / 127,
          waveform: message.waveform,
          drum: message.drum,
          startAt: message.startAt,
          endAt: message.startAt + Math.max(0.04, message.duration),
          phase: 0,
          seed: Math.random() * 1000
        });
      }
    };
  }

  process(_inputs, outputs) {
    const output = outputs[0];
    if (!output || !output[0]) return true;
    const left = output[0];
    const right = output[1] || left;
    left.fill(0);
    if (right !== left) right.fill(0);

    const now = currentTime;
    const sampleRateValue = sampleRate;
    const keep = [];
    for (const voice of this.voices) {
      const startFrame = Math.max(0, Math.floor((voice.startAt - now) * sampleRateValue));
      const endTime = voice.endAt + 0.08;
      if (now > endTime) continue;
      keep.push(voice);
      const baseFrequency = 440 * Math.pow(2, (voice.pitch - 69) / 12);
      for (let i = startFrame; i < left.length; i++) {
        const time = now + i / sampleRateValue;
        const elapsed = time - voice.startAt;
        if (elapsed < 0) continue;
        const release = voice.endAt - time;
        const envelope = Math.min(1, elapsed / 0.012) * (release >= 0 ? 1 : Math.max(0, 1 + release / 0.08));
        if (envelope <= 0) continue;
        let sample = 0;
        if (voice.drum === "kick") {
          const f = Math.max(38, baseFrequency * Math.exp(-elapsed * 18));
          voice.phase += 2 * Math.PI * f / sampleRateValue;
          sample = Math.sin(voice.phase);
        } else if (voice.waveform === "noise") {
          voice.seed = (voice.seed * 16807) % 2147483647;
          sample = (voice.seed / 1073741823.5) - 1;
          sample *= voice.drum === "hat" ? Math.max(0, 1 - elapsed / 0.055) : Math.max(0, 1 - elapsed / 0.19);
        } else {
          voice.phase += 2 * Math.PI * baseFrequency / sampleRateValue;
          const phase = (voice.phase / (2 * Math.PI)) % 1;
          if (voice.waveform === "sine") sample = Math.sin(voice.phase);
          else if (voice.waveform === "triangle") sample = 1 - 4 * Math.abs(phase - 0.5);
          else if (voice.waveform === "square") sample = phase < 0.5 ? 1 : -1;
          else sample = 2 * phase - 1;
        }
        const value = sample * envelope * voice.velocity * (voice.drum ? 0.22 : 0.17);
        left[i] += value;
        if (right !== left) right[i] += value;
      }
    }
    this.voices = keep;
    return true;
  }
}
registerProcessor("lmms-synth", LmmsSynthProcessor);