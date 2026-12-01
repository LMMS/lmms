class LmmsSynthProcessor extends AudioWorkletProcessor {
  constructor() {
    super(); this.voices = [];
    this.port.onmessage = (event) => {
      const message = event.data;
      if (message?.type === "all-off") this.voices = [];
      if (message?.type === "note") this.voices.push({
        pitch: message.pitch, velocity: message.velocity / 127,
        waveform: message.waveform, drum: message.drum,
        startAt: message.startAt, endAt: message.startAt + Math.max(0.04, message.duration),
        phase: 0, seed: Math.random() * 1000
      });
    };
  }
  process(_inputs, outputs) {
    const output = outputs[0]; if (!output?.[0]) return true;
    const left = output[0], right = output[1] || left;
    left.fill(0); if (right !== left) right.fill(0);
    const now = currentTime, rate = sampleRate, keep = [];
    for (const voice of this.voices) {
      if (now > voice.endAt + 0.08) continue;
      keep.push(voice);
      const frequency = 440 * Math.pow(2, (voice.pitch - 69) / 12);
      for (let i = Math.max(0, Math.floor((voice.startAt-now)*rate)); i < left.length; i++) {
        const time = now + i/rate, elapsed = time-voice.startAt;
        if (elapsed < 0) continue;
        const release = voice.endAt-time;
        const envelope = Math.min(1,elapsed/0.012) * (release >= 0 ? 1 : Math.max(0,1+release/0.08));
        let sample = 0;
        if (voice.drum === "kick") {
          voice.phase += 2*Math.PI*Math.max(38,frequency*Math.exp(-elapsed*18))/rate;
          sample = Math.sin(voice.phase);
        } else if (voice.waveform === "noise") {
          voice.seed = (voice.seed*16807)%2147483647;
          sample = ((voice.seed/1073741823.5)-1) * (voice.drum==="hat" ? Math.max(0,1-elapsed/0.055) : Math.max(0,1-elapsed/0.19));
        } else {
          voice.phase += 2*Math.PI*frequency/rate;
          const phase = (voice.phase/(2*Math.PI))%1;
          sample = voice.waveform==="sine" ? Math.sin(voice.phase) : voice.waveform==="triangle" ? 1-4*Math.abs(phase-0.5) : voice.waveform==="square" ? (phase<0.5?1:-1) : 2*phase-1;
        }
        const value = sample*envelope*voice.velocity*(voice.drum?0.22:0.17);
        left[i]+=value; if (right!==left) right[i]+=value;
      }
    }
    this.voices=keep; return true;
  }
}
registerProcessor("lmms-synth", LmmsSynthProcessor);
