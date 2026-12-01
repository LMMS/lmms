export type ViewId = "song" | "beat" | "piano" | "mixer";
export type TrackKind = "instrument" | "drums";
export type Waveform = "sine" | "triangle" | "sawtooth" | "square" | "noise";

export interface Note {
  id: string;
  pitch: number;
  step: number;
  length: number;
  velocity: number;
}
export interface Track {
  id: string;
  name: string;
  kind: TrackKind;
  color: string;
  waveform: Waveform;
  volume: number;
  pan: number;
  muted: boolean;
  clips: boolean[];
  notes: Note[];
  drumPatterns: number[][];
}
export interface Project {
  id: string;
  name: string;
  bpm: number;
  tracks: Track[];
  updatedAt: number;
}
export const NOTE_NAMES = ["C","C♯","D","D♯","E","F","F♯","G","G♯","A","A♯","B"];
export function noteName(midi: number): string {
  return `${NOTE_NAMES[midi % 12]}${Math.floor(midi / 12) - 1}`;
}
export function createDefaultProject(): Project {
  return {
    id: crypto.randomUUID(), name: "Untitled Session", bpm: 120, updatedAt: Date.now(),
    tracks: [
      {
        id: "lead", name: "TripleOscillator", kind: "instrument", color: "#9eb5d8",
        waveform: "sawtooth", volume: 0.72, pan: 0, muted: false, clips: [true,true,true,true,false,false,false,false],
        notes: [
          {id:"l1",pitch:72,step:0,length:2,velocity:100},
          {id:"l2",pitch:76,step:4,length:2,velocity:92},
          {id:"l3",pitch:79,step:8,length:3,velocity:100},
          {id:"l4",pitch:76,step:12,length:2,velocity:90}
        ], drumPatterns: []
      },
      {
        id: "bass", name: "LB302 Bass", kind: "instrument", color: "#85a8a0",
        waveform: "triangle", volume: 0.78, pan: 0, muted: false, clips: [true,true,true,true],
        notes: [
          {id:"b1",pitch:48,step:0,length:4,velocity:110},
          {id:"b2",pitch:48,step:8,length:4,velocity:105}
        ], drumPatterns: []
      },
      {
        id: "drums", name: "Beat/Bassline", kind: "drums", color: "#bfaa78",
        waveform: "noise", volume: 0.82, pan: 0, muted: false, clips: [true,true,true,true],
        notes: [], drumPatterns: [[0,8],[4,12],[2,6,10,14]]
      }
    ]
  };
}