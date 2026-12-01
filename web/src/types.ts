export type ViewId = "song" | "beat" | "piano" | "mixer";
export type TrackKind = "instrument" | "drums";
export type Waveform = "sine" | "triangle" | "sawtooth" | "square" | "noise";
export interface Note { id: string; pitch: number; step: number; length: number; velocity: number; }
export interface Track {
  id: string; name: string; kind: TrackKind; color: string; waveform: Waveform;
  volume: number; pan: number; muted: boolean; solo: boolean; clips: boolean[];
  notes: Note[]; drumPatterns: number[][];
}
export interface Project { id: string; name: string; bpm: number; tracks: Track[]; updatedAt: number; }
export const NOTE_NAMES = ["C","C♯","D","D♯","E","F","F♯","G","G♯","A","A♯","B"];
export function noteName(midi: number): string { return `${NOTE_NAMES[midi % 12]}${Math.floor(midi / 12) - 1}`; }
const BARS=24;
const clipMap=(bars:number[])=>Array.from({length:BARS},(_,i)=>bars.includes(i));
function makeNotes(prefix:string,items:Array<[number,number,number,number]>):Note[]{
 return items.map(([pitch,step,length,velocity],i)=>({id:`${prefix}-${i}`,pitch,step,length,velocity}));
}
function synth(id:string,name:string,waveform:Waveform,color:string,bars:number[],notes:Array<[number,number,number,number]>,volume=.72,muted=false):Track{
 return {id,name,kind:"instrument",color,waveform,volume,pan:0,muted,solo:false,clips:clipMap(bars),notes:makeNotes(id,notes),drumPatterns:[]};
}
function drums(id:string,name:string,bars:number[],patterns:number[][]):Track{
 return {id,name,kind:"drums",color:"#1ebba4",waveform:"noise",volume:.8,pan:0,muted:false,solo:false,clips:clipMap(bars),notes:[],drumPatterns:patterns};
}
export function createDefaultProject():Project{
 const riff:Array<[number,number,number,number]>=[[72,0,2,96],[76,4,2,92],[79,8,3,100],[76,12,2,90]];
 return {
  id:crypto.randomUUID(),name:"Untitled Session",bpm:146,updatedAt:Date.now(),
  tracks:[
   synth("lead","Plucked Synth 01","sawtooth","#35bd78",[0,1,2,3,8,9,10,11,16,17,18,19],riff,.68),
   synth("keys-a","Vintage Keys A","triangle","#36c17a",[2,3,4,5,10,11,12,13,18,19,20,21],[[67,0,4,82],[72,4,4,90],[76,8,4,86],[72,12,4,88]],.62),
   synth("keys-b","Vintage Keys B","sine","#39bd7e",[0,1,6,7,8,9,14,15,16,17,22,23],[[60,0,4,74],[64,4,4,78],[67,8,4,82],[64,12,4,78]],.48,true),
   synth("triple-lead","TripleOscillator Lead","sawtooth","#32b775",[4,5,6,7,12,13,14,15,20,21,22,23],[[79,0,2,86],[84,4,2,90],[83,8,2,86],[79,12,2,82]],.54),
   synth("solo-a","Solo Synth A","square","#3cc083",[0,4,8,12,16,20],[[84,0,2,86],[88,6,2,80],[91,12,2,88]],.42,true),
   synth("keys-c","Vintage Keys C","triangle","#2bb16f",[1,2,3,9,10,11,17,18,19],[[55,0,4,70],[59,4,4,72],[62,8,4,76],[59,12,4,74]],.52),
   synth("pad-a","Soft Pad Layer","sine","#35bb78",[0,4,8,12,16,20],[[48,0,8,58],[55,8,8,62]],.46,true),
   synth("pluck-a","Pizzicato Pluck","triangle","#38c47c",[2,3,6,7,10,11,14,15,18,19,22,23],[[76,1,1,88],[79,5,1,92],[84,9,1,90],[79,13,1,88]],.58),
   synth("bass-a","Fuzzy Analog Bass","sawtooth","#3ac17b",[0,1,2,3,8,9,10,11,16,17,18,19],[[48,0,4,108],[48,8,4,104]],.78),
   synth("bass-b","Fuzzy Analog Bass 02","triangle","#32b976",[4,5,6,7,12,13,14,15,20,21,22,23],[[43,0,4,100],[43,8,4,102]],.66,true),
   synth("bass-c","Sub Bass","sine","#39bd7a",[0,2,4,6,8,10,12,14,16,18,20,22],[[36,0,8,110],[38,8,8,108]],.7),
   drums("kick","Kick 01",[0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23],[[0,4,8,12],[],[]]),
   drums("beat-a","Beat/Bassline 01",[0,1,2,3,8,9,10,11,16,17,18,19],[[0,8],[4,12],[2,6,10,14]]),
   drums("beat-b","Beat/Bassline 02",[4,5,6,7,12,13,14,15,20,21,22,23],[[0,8],[4,12],[0,2,4,6,8,10,12,14]]),
   synth("arp-a","Arpeggiator","square","#37bd79",[0,2,4,6,8,10,12,14,16,18,20,22],[[72,0,1,72],[76,2,1,74],[79,4,1,76],[84,6,1,78],[79,8,1,75],[76,10,1,73],[72,12,1,72],[76,14,1,74]],.38,true),
   synth("pad-b","Atmosphere Pad","sine","#31ae73",[0,8,16],[[60,0,8,54],[67,8,8,58]],.36,true),
   drums("beat-c","Clone Beat Pattern",[0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23],[[0,8],[4,12],[2,6,10,14]]),
   synth("automation","Automation Lane","sine","#a17ce1",[0,4,8,12,16,20],[],0,true),
   synth("audio-a","Audio Clip Placeholder","sine","#a17ce1",[3,7,11,15,19,23],[],0,true)
  ]
 };
}