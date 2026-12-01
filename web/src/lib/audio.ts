import type { Track, Waveform } from "../types";

type WorkletMessage = {
  type: "note";
  pitch: number;
  velocity: number;
  waveform: Waveform;
  startAt: number;
  duration: number;
  drum?: "kick" | "snare" | "hat";
};

interface Channel {
  node: AudioWorkletNode;
  gain: GainNode;
  pan: StereoPannerNode;
}

export class BrowserAudioEngine {
  private context: AudioContext | null = null;
  private master: GainNode | null = null;
  private channels = new Map<string, Channel>();
  private moduleReady = false;

  get currentTime(): number { return this.context?.currentTime ?? 0; }
  get ready(): boolean { return this.context !== null; }

  async start(tracks: Track[]): Promise<void> {
    if (!this.context) {
      const Context = window.AudioContext;
      this.context = new Context({ latencyHint: "interactive" });
      this.master = this.context.createGain();
      this.master.gain.value = 0.82;
      const limiter = this.context.createDynamicsCompressor();
      limiter.threshold.value = -6;
      limiter.ratio.value = 8;
      this.master.connect(limiter).connect(this.context.destination);
    }
    if (!this.moduleReady) {
      await this.context.audioWorklet.addModule(`${import.meta.env.BASE_URL}worklets/synth-processor.js`);
      this.moduleReady = true;
    }
    for (const track of tracks) this.ensureChannel(track);
    await this.context.resume();
  }

  private ensureChannel(track: Track): Channel {
    const existing = this.channels.get(track.id);
    if (existing) { this.updateTrack(track); return existing; }
    if (!this.context || !this.master) throw new Error("Start the audio engine first.");
    const node = new AudioWorkletNode(this.context, "lmms-synth", {
      numberOfInputs: 0, numberOfOutputs: 1, outputChannelCount: [1]
    });
    const gain = this.context.createGain();
    const pan = this.context.createStereoPanner();
    node.connect(gain).connect(pan).connect(this.master);
    const channel = { node, gain, pan };
    this.channels.set(track.id, channel);
    this.updateTrack(track);
    return channel;
  }

  updateTrack(track: Track): void {
    const channel = this.channels.get(track.id);
    if (!channel) return;
    channel.gain.gain.setTargetAtTime(track.muted ? 0 : track.volume, this.currentTime, 0.015);
    channel.pan.pan.setTargetAtTime(Math.max(-1, Math.min(1, track.pan)), this.currentTime, 0.015);
  }

  note(track: Track, pitch: number, velocity: number, duration: number, startAt = this.currentTime + 0.02, drum?: "kick" | "snare" | "hat"): void {
    const channel = this.channels.get(track.id);
    if (!channel || track.muted) return;
    const message: WorkletMessage = {
      type: "note", pitch, velocity, waveform: drum ? (drum === "kick" ? "sine" : "noise") : track.waveform,
      startAt, duration, drum
    };
    channel.node.port.postMessage(message);
  }

  stopAll(): void {
    for (const channel of this.channels.values()) channel.node.port.postMessage({ type: "all-off" });
  }

  async dispose(): Promise<void> {
    if (this.context) await this.context.close();
    this.context = null;
    this.master = null;
    this.channels.clear();
    this.moduleReady = false;
  }
}