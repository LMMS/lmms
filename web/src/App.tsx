import { useEffect, useMemo, useRef, useState } from "react";
import type { CSSProperties, ReactNode } from "react";
import { BrowserAudioEngine } from "./lib/audio";
import { deleteProject, getProjects, saveProject } from "./lib/projectStore";
import { createDefaultProject, noteName, type Project, type Track, type ViewId } from "./types";

type MidiInputLike = {
  id: string; name?: string;
  onmidimessage: ((event: { data: Uint8Array }) => void) | null;
};
type MidiAccessLike = {
  inputs: Map<string, MidiInputLike>;
  onstatechange: (() => void) | null;
};
type NavigatorWithMidi = Navigator & {
  requestMIDIAccess?: (options?: { sysex?: boolean }) => Promise<MidiAccessLike>;
};

const VIEWS: { id: ViewId; label: string; icon: string }[] = [
  { id: "song", label: "Song Editor", icon: "▦" },
  { id: "beat", label: "Beat+Bassline", icon: "▥" },
  { id: "piano", label: "Piano Roll", icon: "▤" },
  { id: "mixer", label: "FX Mixer", icon: "≋" }
];
const TRACK_COLORS = ["#a6b8d5", "#8cb7a1", "#d8b277", "#bd9fd3", "#d28d8d"];

function download(name: string, content: string, mime: string) {
  const url = URL.createObjectURL(new Blob([content], { type: mime }));
  const a = document.createElement("a");
  a.href = url; a.download = name; a.click();
  window.setTimeout(() => URL.revokeObjectURL(url), 1000);
}
function defaultTrack(name: string, kind: "instrument" | "drums", color: string): Track {
  return {
    id: crypto.randomUUID(), name, kind, color, waveform: "sawtooth",
    volume: 0.72, pan: 0, muted: false, solo: false, clips: Array.from({length:24}, (_, i) => i === 0),
    notes: [], drumPatterns: kind === "drums" ? [[0,8],[4,12],[2,6,10,14]] : []
  };
}
function IconButton({ label, children, onClick, active = false }: {
  label: string; children: ReactNode; onClick: () => void; active?: boolean;
}) {
  return <button className={`icon-button ${active ? "active" : ""}`} title={label} aria-label={label} onClick={onClick}>{children}</button>;
}

function getClipRuns(clips: boolean[]): Array<{start:number;length:number}> {
  const runs: Array<{start:number;length:number}> = [];
  let start = -1;
  for (let i=0;i<24;i++) {
    if (clips[i] && start < 0) start = i;
    const isEnd = start >= 0 && (!clips[i] || i === 23);
    if (isEnd) {
      const end = clips[i] && i === 23 ? i + 1 : i;
      runs.push({start,length:end-start});
      start = -1;
    }
  }
  return runs;
}

export default function App() {
  const [project, setProject] = useState<Project>(() => createDefaultProject());
  const [view, setView] = useState<ViewId>("song");
  const [selectedTrackId, setSelectedTrackId] = useState("lead");
  const [playing, setPlaying] = useState(false);
  const [status, setStatus] = useState("Audio engine stopped");
  const [menuOpen, setMenuOpen] = useState<string | null>(null);
  const [toolMode, setToolMode] = useState<"select" | "draw" | "erase">("select");
  const [browserTab, setBrowserTab] = useState("Instruments");
  const [savedProjects, setSavedProjects] = useState<Project[]>([]);
  const [midiNames, setMidiNames] = useState<string[]>([]);
  const [midiReady, setMidiReady] = useState(false);
  const [showAbout, setShowAbout] = useState(false);
  const engine = useRef<BrowserAudioEngine | null>(null);
  const timer = useRef<number | null>(null);
  const stepRef = useRef(0);
  const nextTimeRef = useRef(0);
  const midiAccess = useRef<MidiAccessLike | null>(null);
  const fileInput = useRef<HTMLInputElement>(null);

  const selectedTrack = project.tracks.find(t => t.id === selectedTrackId) ?? project.tracks[0];
  const instruments = useMemo(() => project.tracks.filter(t => t.kind === "instrument"), [project.tracks]);

  useEffect(() => {
    getProjects().then(setSavedProjects).catch(() => setStatus("IndexedDB unavailable"));
  }, []);

  useEffect(() => {
    if (!engine.current) return;
    project.tracks.forEach(track => engine.current?.updateTrack(track));
  }, [project.tracks]);

  function updateTrack(trackId: string, patch: Partial<Track>) {
    setProject(current => ({
      ...current, updatedAt: Date.now(),
      tracks: current.tracks.map(track => track.id === trackId ? { ...track, ...patch } : track)
    }));
  }

  function newProject() {
    stopPlayback();
    const next = createDefaultProject();
    setProject(next);
    setSelectedTrackId(next.tracks[0].id);
    setStatus("New project");
  }

  async function saveToBrowser() {
    try {
      await saveProject({ ...project, updatedAt: Date.now() });
      setSavedProjects(await getProjects());
      setStatus("Project saved in this browser");
    } catch (error) {
      setStatus(error instanceof Error ? error.message : "Could not save project");
    }
  }

  function exportProject() {
    download(`${project.name.toLowerCase().replace(/[^a-z0-9]+/g, "-") || "project"}.lmmsw.json`,
      JSON.stringify({ format: "lmms-web-project", version: 1, project }, null, 2), "application/json");
    setStatus("Project file exported");
  }

  async function loadProjectFromFile(file: File) {
    try {
      const data = JSON.parse(await file.text()) as { format?: string; project?: Project };
      if (data.format !== "lmms-web-project" || !data.project || !Array.isArray(data.project.tracks)) {
        throw new Error("Unsupported project format");
      }
      stopPlayback();
      setProject(data.project);
      setSelectedTrackId(data.project.tracks[0]?.id ?? "");
      setStatus("Project imported");
    } catch (error) {
      setStatus(error instanceof Error ? error.message : "Import failed");
    }
  }

  async function startAudio() {
    try {
      if (!engine.current) engine.current = new BrowserAudioEngine();
      await engine.current.start(project.tracks);
      setStatus("Audio engine ready");
    } catch (error) {
      setStatus(error instanceof Error ? error.message : "Audio could not start");
    }
  }

  function stopPlayback() {
    if (timer.current !== null) window.clearInterval(timer.current);
    timer.current = null;
    engine.current?.stopAll();
    stepRef.current = 0;
    setPlaying(false);
    setStatus(engine.current?.ready ? "Audio engine ready" : "Audio engine stopped");
  }

  async function togglePlayback() {
    if (playing) { stopPlayback(); return; }
    if (!engine.current) engine.current = new BrowserAudioEngine();
    try {
      await engine.current.start(project.tracks);
      const audio = engine.current;
      stepRef.current = 0;
      nextTimeRef.current = audio.currentTime + 0.04;
      const snapshot = project;
      const interval = 60 / snapshot.bpm / 4;
      const hasSolo = snapshot.tracks.some(track => track.solo);
      timer.current = window.setInterval(() => {
        while (nextTimeRef.current < audio.currentTime + 0.11) {
          const absoluteStep = stepRef.current;
          const bar = Math.floor(absoluteStep / 16);
          const localStep = absoluteStep % 16;
          snapshot.tracks.forEach(track => {
            if (!track.clips[bar] || track.muted || (hasSolo && !track.solo)) return;
            if (track.kind === "drums") {
              const patterns = track.drumPatterns;
              if (patterns[0]?.includes(localStep)) audio.note(track, 36, 116, interval * 0.8, nextTimeRef.current, "kick");
              if (patterns[1]?.includes(localStep)) audio.note(track, 38, 92, interval * 0.55, nextTimeRef.current, "snare");
              if (patterns[2]?.includes(localStep)) audio.note(track, 42, 72, interval * 0.22, nextTimeRef.current, "hat");
            } else {
              track.notes.filter(note => note.step === localStep).forEach(note =>
                audio.note(track, note.pitch, note.velocity, interval * note.length, nextTimeRef.current)
              );
            }
          });
          stepRef.current = (absoluteStep + 1) % 384;
          nextTimeRef.current += interval;
        }
      }, 25);
      setPlaying(true);
      setStatus("Playing");
    } catch (error) {
      setStatus(error instanceof Error ? error.message : "Playback failed");
    }
  }

  function addInstrument(name: string, waveform: Track["waveform"] = "sawtooth") {
    const track = defaultTrack(name, "instrument", TRACK_COLORS[project.tracks.length % TRACK_COLORS.length]);
    track.waveform = waveform;
    setProject(current => ({ ...current, tracks: [...current.tracks, track] }));
    setSelectedTrackId(track.id);
    setView("piano");
  }

  async function connectMidi() {
    if (!engine.current) engine.current = new BrowserAudioEngine();
    try {
      await engine.current.start(project.tracks);
    } catch (error) {
      setStatus(error instanceof Error ? error.message : "Audio engine could not initialize");
      return;
    }
    const request = (navigator as NavigatorWithMidi).requestMIDIAccess;
    if (!request) {
      setStatus("Web MIDI is not supported in this browser");
      return;
    }
    try {
      const access = await request.call(navigator);
      midiAccess.current = access;
      const refresh = () => setMidiNames(Array.from(access.inputs.values()).map(port => port.name || port.id));
      for (const input of access.inputs.values()) {
        input.onmidimessage = event => {
          const [command, pitch, velocity] = event.data;
          if ((command & 0xf0) === 0x90 && velocity > 0) {
            const track = project.tracks.find(t => t.id === selectedTrackId && t.kind === "instrument") ?? instruments[0];
            if (track && engine.current?.ready) engine.current.note(track, pitch, velocity, 0.42);
          }
        };
      }
      access.onstatechange = refresh;
      refresh();
      setMidiReady(true);
      setStatus("MIDI input connected");
    } catch (error) {
      setStatus(error instanceof Error ? error.message : "MIDI permission was not granted");
    }
  }

  function toggleNote(track: Track, pitch: number, step: number) {
    const exists = track.notes.find(note => note.pitch === pitch && note.step === step);
    const notes = exists
      ? track.notes.filter(note => note.id !== exists.id)
      : [...track.notes, { id: crypto.randomUUID(), pitch, step, length: 2, velocity: 96 }];
    updateTrack(track.id, { notes });
  }

  function toggleDrumStep(track: Track, lane: number, step: number) {
    const patterns = track.drumPatterns.map((pattern, index) => index === lane
      ? (pattern.includes(step) ? pattern.filter(n => n !== step) : [...pattern, step].sort((a,b) => a-b))
      : [...pattern]);
    updateTrack(track.id, { drumPatterns: patterns });
  }

  const fileMenu = [
    ["New project", newProject], ["Open project file…", () => fileInput.current?.click()],
    ["Save to browser", saveToBrowser], ["Export project…", exportProject]
  ] as const;
  const viewMenu = VIEWS.map(item => [item.label, () => setView(item.id)] as const);

  return (
    <div className="lmms-shell min-h-screen flex flex-col">
      <header className="title-bar flex items-center justify-between">
        <div className="flex items-center gap-2"><span className="app-mark">♫</span><strong>LMMS Web</strong><span className="app-version">0.3 · WEB EXPERIMENT</span></div>
        <div className="title-center">{project.name} — LMMS Web</div>
        <div className="title-window-controls"><span>–</span><span>□</span><span>×</span></div>
      </header>

      <nav className="menu-bar flex items-center gap-1" aria-label="Application menu">
        {["File","Edit","View","Tools","Help"].map(name => (
          <div className="menu-holder" key={name}>
            <button className={`menu-button ${menuOpen === name ? "selected" : ""}`} onClick={() => setMenuOpen(menuOpen === name ? null : name)}>{name}</button>
            {menuOpen === name && <div className="menu-dropdown">
              {(name === "File" ? fileMenu : name === "View" ? viewMenu : name === "Tools" ? [["Connect MIDI input",connectMidi],["Start audio engine",startAudio]] as const : name === "Help" ? [["About LMMS Web",()=>setShowAbout(true)]] as const : [["Undo (coming soon)",()=>setStatus("Undo is not implemented yet")],["Preferences",()=>setView("mixer")]] as const).map(([label,action]) =>
                <button key={label} onClick={() => { action(); setMenuOpen(null); }}>{label}</button>
              )}
            </div>}
          </div>
        ))}
        <span className="menu-note">Independent browser edition</span>
      </nav>

      <section className="main-toolbar flex flex-wrap items-center gap-2">
        <div className="toolbar-group">
          <IconButton label="New project" onClick={newProject}>＋</IconButton>
          <IconButton label="Open project" onClick={() => fileInput.current?.click()}>▱</IconButton>
          <IconButton label="Save project to browser" onClick={saveToBrowser}>▣</IconButton>
        </div>
        <div className="toolbar-separator" />
        <div className="toolbar-group">
          <button className="transport-control stop-control" onClick={stopPlayback} title="Stop">■</button>
          <button className="transport-control play-control" onClick={togglePlayback} title="Play / pause">{playing ? "Ⅱ" : "▶"}</button>
          <button className="transport-control" onClick={() => { void startAudio(); }} title="Initialize audio">◖))</button>
        </div>
        <div className="tempo-control"><label htmlFor="bpm">BPM</label><input id="bpm" type="number" min="40" max="240" value={project.bpm} onChange={e => setProject(p => ({ ...p, bpm: Math.max(40,Math.min(240,Number(e.target.value)||120)) }))} /><span>4/4</span></div>
        <div className="toolbar-spacer" />
        <button className={`midi-button ${midiReady ? "connected" : ""}`} onClick={connectMidi}>♬ MIDI IN</button>
        <button className="small-toolbar-button" onClick={exportProject}>Export</button>
        <span className="engine-status"><i className={playing ? "led led-live" : "led"} />{status}</span>
        <input ref={fileInput} type="file" accept="application/json,.json" hidden onChange={e => { const file=e.target.files?.[0]; if(file) void loadProjectFromFile(file); e.currentTarget.value=""; }} />
      </section>

      <div className="workspace flex-1 min-h-0">
        <aside className="vertical-tools" aria-label="Song tools">
          {([["select","↖","Select clips"],["draw","✎","Draw clips"],["erase","⌫","Erase clips"]] as const).map(([mode,icon,label]) =>
            <button key={mode} className={`vertical-tool ${toolMode===mode?"active":""}`} title={label} aria-label={label} aria-pressed={toolMode===mode} onClick={()=>setToolMode(mode)}>{icon}</button>
          )}
          <span className="tool-spacer" />
          <button className="vertical-tool" title="Beat+Bassline" onClick={()=>setView("beat")}>▦</button>
          <button className="vertical-tool" title="Piano Roll" onClick={()=>setView("piano")}>▤</button>
          <button className="vertical-tool" title="FX Mixer" onClick={()=>setView("mixer")}>≋</button>
        </aside>
        <aside className="browser-panel">
          {view === "song" ? <>
            <div className="panel-title"><span>▥</span> Track Controls <span className="panel-collapse">⌄</span></div>
            <div className="track-list-ruler"><span>INSTRUMENT / TRACK</span><span>M</span><span>S</span><span>VOL</span><span>PAN</span></div>
            <div className="track-sidebar-list">
              {project.tracks.map(track=><div className={`track-sidebar-row ${selectedTrackId===track.id?"selected":""}`} key={track.id}>
                <button className="track-gear" title={`Select ${track.name}`} onClick={()=>setSelectedTrackId(track.id)}>⚙</button>
                <span className="track-led" style={{background:track.color}} />
                <button className="track-sidebar-name" title={track.name} onClick={()=>setSelectedTrackId(track.id)}>{track.name}</button>
                <button className={`track-state-button ${track.muted?"enabled":""}`} title="Mute track" aria-label={`Mute ${track.name}`} onClick={()=>updateTrack(track.id,{muted:!track.muted})}>M</button>
                <button className={`track-state-button ${track.solo?"solo-enabled":""}`} title="Solo track" aria-label={`Solo ${track.name}`} onClick={()=>updateTrack(track.id,{solo:!track.solo})}>S</button>
                <input className="track-mini-slider" aria-label={`${track.name} volume`} title={`Volume ${Math.round(track.volume*100)}%`} type="range" min="0" max="1" step="0.01" value={track.volume} onChange={e=>updateTrack(track.id,{volume:Number(e.target.value)})}/>
                <input className="track-mini-pan" aria-label={`${track.name} pan`} title={`Pan ${Math.round(track.pan*100)}`} type="range" min="-1" max="1" step="0.05" value={track.pan} onChange={e=>updateTrack(track.id,{pan:Number(e.target.value)})}/>
              </div>)}
              <div className="track-add-row"><button onClick={()=>addInstrument("TripleOscillator")}>＋ Instrument</button><button onClick={()=>{const t=defaultTrack("Beat/Bassline","drums","#20b9a6");setProject(p=>({...p,tracks:[...p.tracks,t]}));setSelectedTrackId(t.id);}}>＋ Beat</button></div>
            </div>
            <div className="browser-footer">TRACKS: {project.tracks.length}<br/>M / S · VOLUME · PAN</div>
          </> : <>
            <div className="panel-title"><span>▤</span> Browser <span className="panel-collapse">⌄</span></div>
            <div className="browser-tabs">
              {["Instruments","Presets","Projects"].map(tab => <button key={tab} className={browserTab===tab?"active":""} onClick={() => setBrowserTab(tab)}>{tab}</button>)}
            </div>
            {browserTab === "Instruments" && <div className="tree-list">
              <div className="tree-heading">▾ FACTORY</div>
              <button onClick={() => addInstrument("TripleOscillator","sawtooth")}>▸ Triple Oscillator</button>
              <button onClick={() => addInstrument("LB302 Bass","triangle")}>▸ LB302</button>
              <button onClick={() => addInstrument("BitInvader","square")}>▸ BitInvader</button>
              <button onClick={() => addInstrument("Monstro","sine")}>▸ Monstro</button>
              <div className="tree-heading">▾ DRUMS</div>
              <button onClick={() => { const t=defaultTrack("Beat/Bassline","drums","#c5a36a"); setProject(p=>({...p,tracks:[...p.tracks,t]})); setSelectedTrackId(t.id); setView("beat"); }}>▸ Beat/Bassline</button>
              <div className="tree-heading">▾ AUDIO</div><button onClick={() => setStatus("Sample browser is planned for the next milestone")}>▸ My Samples</button>
            </div>}
            {browserTab === "Presets" && <div className="tree-list"><div className="tree-heading">▾ USER PRESETS</div><button onClick={() => addInstrument("Soft Pad","sine")}>▸ Soft Pad</button><button onClick={() => addInstrument("Bright Lead","sawtooth")}>▸ Bright Lead</button><button onClick={() => addInstrument("Sub Bass","triangle")}>▸ Sub Bass</button></div>}
            {browserTab === "Projects" && <div className="tree-list">
              <div className="tree-heading">▾ SAVED LOCALLY</div>
              {savedProjects.length===0 ? <p className="browser-empty">No saved projects yet.</p> : savedProjects.map(item => <div className="saved-project" key={item.id}><button onClick={() => { setProject(item); setSelectedTrackId(item.tracks[0]?.id??""); setStatus("Project opened from IndexedDB"); }}>{item.name}</button><button title="Delete saved project" onClick={async () => { await deleteProject(item.id); setSavedProjects(await getProjects()); }}>×</button></div>)}
            </div>}
            <div className="browser-footer">LOCAL WORKSPACE<br/>IndexedDB · {savedProjects.length} saved projects</div>
          </>}
        </aside>
        <main className="editor-area">
          <div className={`editor-tabs ${view==="song"?"song-tabs-hidden":""}`}>
            {VIEWS.map(item => <button key={item.id} onClick={() => setView(item.id)} className={view===item.id?"active":""}><span>{item.icon}</span>{item.label}</button>)}
            <span className="editor-tabs-spacer" /><span className="view-status">{midiReady ? `MIDI: ${midiNames.length} input(s)` : "Ready"}</span>
          </div>
          {view === "song" && <section className="editor-window song-window">
            <div className="window-heading"><b>Song Editor</b><span className="song-toolbar-tools"><button title="Zoom out" onClick={()=>setStatus("Timeline zoom out is planned")}>−</button><button title="Zoom in" onClick={()=>setStatus("Timeline zoom in is planned")}>＋</button><button title="Fit song" onClick={()=>setStatus("Showing all 24 bars")}>□</button></span><span>▣</span><span>⌄</span><span>×</span></div>
            <div className="arrangement-scroll"><div className="arrangement">
              <div className="arr-ruler">{Array.from({length:24},(_,n)=><div key={n} className={n%4===0?"bar-start":""}>{n+1}</div>)}</div>
              {project.tracks.map(track=><div className="arr-track" key={track.id}>
                <div className="arr-track-lane" onClick={e=>{
                  if(e.target!==e.currentTarget)return;
                  const rect=e.currentTarget.getBoundingClientRect();
                  const bar=Math.max(0,Math.min(23,Math.floor((e.clientX-rect.left)/rect.width*24)));
                  updateTrack(track.id,{clips:Array.from({length:24},(_,i)=>i===bar?(toolMode==="erase"?false:toolMode==="draw"?true:!Boolean(track.clips[i])):Boolean(track.clips[i]))});
                }}>
                  {getClipRuns(track.clips).map(run=><button key={run.start} className="arr-clip-group"
                    style={{gridColumn:`${run.start+1} / span ${run.length}`}}
                    title={`${track.name} · bars ${run.start+1}–${run.start+run.length}`}
                    onClick={e=>{
                      e.stopPropagation();
                      const rect=e.currentTarget.getBoundingClientRect();
                      const offset=Math.max(0,Math.min(0.999,(e.clientX-rect.left)/rect.width));
                      const bar=run.start+Math.floor(offset*run.length);
                      updateTrack(track.id,{clips:Array.from({length:24},(_,i)=>i===bar?(toolMode==="draw"?true:false):Boolean(track.clips[i]))});
                    }}>
                    <span className="clip-pattern">{Array.from({length:Math.min(run.length*9,72)},(_,n)=><i key={n} style={{height:`${20+((run.start*13+n*17+track.name.length*5)%72)}%`}} />)}</span>
                  </button>)}
                </div>
              </div>)}
            </div></div>
            <div className="editor-bottom-bar"><span>▦ Song arrangement</span><span>4/4</span><span>{project.tracks.length} tracks</span><span>24 bars</span><span>{toolMode.toUpperCase()} TOOL</span></div>
          </section>}
          {view === "beat" && <section className="editor-window">
            <div className="window-heading"><b>Beat+Bassline Editor</b><span>▣</span><span>×</span></div>
            <div className="beat-editor">
              {!selectedTrack || selectedTrack.kind!=="drums" ? <p>Select a drum track in the browser or track list.</p> : ["Kick","Snare","Closed HiHat"].map((name,lane)=><div className="beat-lane" key={name}><button className="beat-lane-name" onClick={() => setSelectedTrackId(selectedTrack.id)}>{name}</button><div className="beat-steps">{Array.from({length:16},(_,step)=><button key={step} className={`beat-step ${selectedTrack.drumPatterns[lane]?.includes(step)?"on":""} ${step%4===0?"beat-major":""}`} onClick={() => toggleDrumStep(selectedTrack,lane,step)} aria-label={`${name} step ${step+1}`} />)}</div></div>)}
            </div>
          </section>}
          {view === "piano" && <section className="editor-window">
            <div className="window-heading"><b>Piano Roll</b><select aria-label="Selected instrument" value={selectedTrackId} onChange={e=>setSelectedTrackId(e.target.value)}>{instruments.map(t=><option key={t.id} value={t.id}>{t.name}</option>)}</select><span>×</span></div>
            {selectedTrack?.kind==="instrument" ? <div className="piano-scroll"><div className="piano-grid">
              <div className="piano-keys">{Array.from({length:36},(_,i)=>83-i).map(pitch=><div className={`piano-key ${[1,3,6,8,10].includes(pitch%12)?"black":""}`} key={pitch}>{pitch%12===0?noteName(pitch):""}</div>)}</div>
              <div className="piano-roll">{Array.from({length:36},(_,i)=>83-i).map(pitch=><div className={`piano-row ${[1,3,6,8,10].includes(pitch%12)?"black-row":""}`} key={pitch} onClick={e=>{const rect=e.currentTarget.getBoundingClientRect();const step=Math.max(0,Math.min(15,Math.floor((e.clientX-rect.left)/rect.width*16)));toggleNote(selectedTrack,pitch,step);}}>
                {selectedTrack.notes.filter(n=>n.pitch===pitch).map(note=><button key={note.id} className="piano-note" style={{left:`${note.step/16*100}%`,width:`${note.length/16*100}%`}} title={`${noteName(note.pitch)} · velocity ${note.velocity}`} onClick={e=>{e.stopPropagation();updateTrack(selectedTrack.id,{notes:selectedTrack.notes.filter(n=>n.id!==note.id)});}} />)}
              </div>)}</div>
            </div></div> : <div className="empty-editor">Choose an instrument track to edit notes.</div>}
          </section>}
          {view === "mixer" && <section className="editor-window">
            <div className="window-heading"><b>FX Mixer</b><span>▣</span><span>×</span></div>
            <div className="mixer-channels">{project.tracks.map((track,index)=><div className="mixer-channel" key={track.id}>
              <b>{track.name}</b><div className="mixer-meter"><i style={{height:track.muted?"0%":`${track.volume*75}%`}} /></div>
              <label>VOL <strong>{Math.round(track.volume*100)}%</strong></label><input type="range" min="0" max="1" step="0.01" value={track.volume} onChange={e=>updateTrack(track.id,{volume:Number(e.target.value)})}/>
              <label>PAN <strong>{track.pan===0?"C":track.pan<0?`L${Math.abs(Math.round(track.pan*100))}`:`R${Math.round(track.pan*100)}`}</strong></label><input type="range" min="-1" max="1" step="0.01" value={track.pan} onChange={e=>updateTrack(track.id,{pan:Number(e.target.value)})}/>
              <button className={`mute-track ${track.muted?"muted":""}`} onClick={()=>updateTrack(track.id,{muted:!track.muted})}>MUTE</button>
              <small>FX CH {index+1}</small>
            </div>)}</div>
          </section>}
          <div className="status-bar"><span>● {playing?"PLAYING":"STOPPED"}</span><span>{project.name}</span><span>{project.bpm} BPM</span><span>Web Audio / AudioWorklet</span><span className="status-right">LMMS Web · Experimental</span></div>
        </main>
      </div>

      {showAbout && <div className="modal-backdrop" onClick={()=>setShowAbout(false)}><section className="about-dialog" onClick={e=>e.stopPropagation()}><h2>LMMS Web</h2><p>Independent experimental browser workstation in the bodriodroid/lmms repository.</p><p>React · TypeScript · Vite · Tailwind CSS<br/>Web Audio · AudioWorklet · IndexedDB · Web MIDI</p><button onClick={()=>setShowAbout(false)}>Close</button></section></div>}
    </div>
  );
}