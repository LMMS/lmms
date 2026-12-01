(() => {
"use strict";
const $ = (s,root=document) => root.querySelector(s);
const $$ = (s,root=document) => Array.from(root.querySelectorAll(s));
const stepNames = ["Kick","Snare","Closed Hat"];
const defaultProject = () => ({
  name:"Untitled Session", bpm:120, bars:4,
  tracks:[
    {id:"lead",name:"Lead Synth",kind:"synth",color:"#a58bf5",wave:"sawtooth",volume:0.78,pan:0,mute:false,solo:false,clips:[true,true,true,true],notes:[{pitch:72,start:0,duration:2,velocity:95},{pitch:76,start:4,duration:2,velocity:88},{pitch:79,start:8,duration:3,velocity:96},{pitch:76,start:12,duration:2,velocity:90}]},
    {id:"bass",name:"Bass",kind:"bass",color:"#65b7dc",wave:"triangle",volume:0.72,pan:0,mute:false,solo:false,clips:[true,true,true,true],notes:[{pitch:48,start:0,duration:4,velocity:100},{pitch:48,start:8,duration:4,velocity:96}]},
    {id:"drums",name:"Drum Kit",kind:"drums",color:"#e4b96b",volume:0.82,pan:0,mute:false,solo:false,clips:[true,true,true,true],steps:[[0,8],[4,12],[2,6,10,14]]}
  ]
});
let project = defaultProject(), selectedTrack = "lead", currentView = "song";
let audio = null, timer = null, playing = false, tick = 0, nextTime = 0;
const status = $("#transport-status");
const midiNames = ["C","C♯","D","D♯","E","F","F♯","G","G♯","A","A♯","B"];
const pitchName = p => midiNames[p%12] + (Math.floor(p/12)-1);
const esc = s => String(s).replace(/[&<>"']/g, c => ({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[c]));
const selected = () => project.tracks.find(t => t.id === selectedTrack) || project.tracks[0];
function setStatus(message,live=false){status.innerHTML = live ? "<strong>"+esc(message)+"</strong>" : esc(message);}
function download(name,data,type){const blob=new Blob([data],{type}),url=URL.createObjectURL(blob),a=document.createElement("a");a.href=url;a.download=name;a.click();setTimeout(()=>URL.revokeObjectURL(url),1200);}
function saveProject(){project.name=$("#project-name").value.trim()||"Untitled Session";project.bpm=clamp(Number($("#bpm").value)||120,40,240);const data=JSON.stringify({format:"lmms-web-project",version:1,project},null,2);try{localStorage.setItem("lmms-web-autosave",data)}catch(e){}download(fileBase(project.name)+".lmmsw.json",data,"application/json");setStatus("Project saved");}
function fileBase(name){return name.toLowerCase().replace(/[^a-z0-9-_]+/g,"-").replace(/^-|-$/g,"")||"session";}
function clamp(n,min,max){return Math.max(min,Math.min(max,n));}
function normalizeProject(raw){
 if(!raw||raw.format!=="lmms-web-project"||!raw.project||!Array.isArray(raw.project.tracks))throw new Error("Invalid project format");
 const p=raw.project;if(p.tracks.length<1||p.tracks.length>16)throw new Error("Track count is outside the supported range");
 const clean=defaultProject();clean.name=String(p.name||"Imported Session").slice(0,80);clean.bpm=clamp(Number(p.bpm)||120,40,240);
 clean.tracks=p.tracks.map((t,i)=>{const base=clean.tracks.find(x=>x.id===t.id)||clean.tracks[i]||clean.tracks[0];const kind=["synth","bass","drums"].includes(t.kind)?t.kind:base.kind;const x={...base,id:String(t.id||("track"+i)),name:String(t.name||base.name).slice(0,50),kind,color:base.color,wave:["sine","triangle","sawtooth","square"].includes(t.wave)?t.wave:base.wave,volume:clamp(Number(t.volume??base.volume),0,1),pan:clamp(Number(t.pan)||0,-1,1),mute:!!t.mute,solo:!!t.solo,clips:Array.from({length:4},(_,j)=>!!(t.clips||base.clips)[j])};
 if(kind==="drums"){x.steps=stepNames.map((_,j)=>Array.isArray((t.steps||base.steps)[j])?(t.steps||base.steps)[j].filter(n=>Number.isInteger(n)&&n>=0&&n<16):[]);}
 else{x.notes=Array.isArray(t.notes)?t.notes.filter(n=>Number.isInteger(n.pitch)&&n.pitch>=36&&n.pitch<=83&&Number.isInteger(n.start)&&n.start>=0&&n.start<16).map(n=>({pitch:n.pitch,start:n.start,duration:clamp(Number(n.duration)||1,1,8),velocity:clamp(Number(n.velocity)||90,1,127)})):[];}
 return x;});
 return clean;
}
function renderTracks(){
 const host=$("#track-list");host.innerHTML="";
 project.tracks.forEach(t=>{const item=document.createElement("div");item.className="track-item"+(t.id===selectedTrack?" selected":"");item.innerHTML='<span class="track-color" style="background:'+t.color+'"></span><div class="track-meta"><b>'+esc(t.name)+'</b><small>'+esc(t.kind==="drums"?"Beat pattern":"Instrument")+'</small></div><button class="mini-toggle '+(t.mute?"on":"")+'" data-action="mute" title="Mute">M</button><button class="mini-toggle '+(t.solo?"on":"")+'" data-action="solo" title="Solo">S</button>';item.addEventListener("click",e=>{const action=e.target.dataset.action;if(action){e.stopPropagation();t[action]=!t[action==="mute"?"mute":"solo"];renderTracks();renderMixer();return;}selectedTrack=t.id;renderAll();});host.append(item);});
}
function setView(view){currentView=view;$$(".view").forEach(el=>el.classList.toggle("active",el.id==="view-"+view));$$(".tab").forEach(el=>el.classList.toggle("active",el.dataset.view===view));$$(".side-btn[data-view]").forEach(el=>el.classList.toggle("active",el.dataset.view===view));const titles={song:["Song Editor","Arrange patterns across four bars."],"piano":["Piano Roll","Draw notes, change pitches, and shape a melody."],"beat":["Beat + Bassline","Program a 16-step rhythm pattern."],"mixer":["Mixer","Balance instrument channels and stereo position."]};$("#view-title").textContent=titles[view][0];$("#view-description").textContent=titles[view][1];if(view==="piano")renderPiano();if(view==="beat")renderBeat();if(view==="song")renderArrangement();if(view==="mixer")renderMixer();}
function renderArrangement(){
 const host=$("#arrangement");host.innerHTML='<div class="timeline"><div class="bar-ruler"><span>TRACK / BAR</span>'+[1,2,3,4].map(n=>'<span>BAR '+n+'</span>').join("")+'</div>'+project.tracks.map(t=>'<div class="arr-row"><div class="arr-label"><i style="background:'+t.color+'"></i>'+esc(t.name)+'</div>'+[0,1,2,3].map(i=>'<div class="clip-cell '+(playing&&Math.floor(tick/16)===i?"arr-playhead":"")+'"><button class="clip '+(t.clips[i]?"":"off")+'" data-track="'+esc(t.id)+'" data-bar="'+i+'">'+(t.clips[i]?"Pattern · "+(i+1):"+ Add clip")+'</button></div>').join("")+'</div>').join("")+'</div>';
 $$(".clip",host).forEach(btn=>btn.addEventListener("click",()=>{const t=project.tracks.find(x=>x.id===btn.dataset.track);t.clips[Number(btn.dataset.bar)]=!t.clips[Number(btn.dataset.bar)];renderArrangement();}));
}
function renderPiano(){
 const t=selected();if(t.kind==="drums"){setStatus("Select an instrument track for Piano Roll");return;}
 $("#piano-track-name").textContent=t.name;
 const keyboard=$("#piano-keys"),roll=$("#piano-roll");keyboard.innerHTML="";roll.innerHTML="";
 for(let pitch=83;pitch>=48;pitch--){const black=[1,3,6,8,10].includes(pitch%12),key=document.createElement("div");key.className="piano-key"+(black?" black":"");key.textContent=pitch%12===0?pitchName(pitch):"";keyboard.append(key);
 const lane=document.createElement("div");lane.className="piano-lane"+(Math.floor((83-pitch)/12)%2===0?"":" beat");lane.dataset.pitch=pitch;
 t.notes.filter(n=>n.pitch===pitch).forEach(n=>{const note=document.createElement("button");note.className="note";note.title=pitchName(pitch)+" · step "+(n.start+1)+" · velocity "+n.velocity;note.style.left=(n.start/16*100)+"%";note.style.width=(n.duration/16*100)+"%";note.addEventListener("click",e=>{e.stopPropagation();t.notes=t.notes.filter(x=>x!==n);renderPiano();});lane.append(note);});
 lane.addEventListener("click",e=>{const rect=lane.getBoundingClientRect(),col=clamp(Math.floor((e.clientX-rect.left)/rect.width*16),0,15);const existing=t.notes.find(n=>n.pitch===pitch&&col>=n.start&&col<n.start+n.duration);if(existing)t.notes=t.notes.filter(n=>n!==existing);else t.notes.push({pitch,start:col,duration:clamp(Number($("#note-length").value)||1,1,8),velocity:90});renderPiano();});
 roll.append(lane);
 }
 const bars=$("#velocity-bars");bars.innerHTML="";t.notes.slice().sort((a,b)=>a.start-b.start).forEach(n=>{const b=document.createElement("div");b.className="velocity-bar";b.style.height=(n.velocity/127*100)+"%";b.title=pitchName(n.pitch)+" velocity "+n.velocity;bars.append(b);});
}
function renderBeat(){
 const t=project.tracks.find(x=>x.kind==="drums");const host=$("#beat-grid");host.innerHTML="";
 if(!t){host.innerHTML='<div class="empty-state">Add a drum track to use the step sequencer.</div>';return;}
 const rows=["Kick","Snare","Closed Hat"],colors=["#e4b96b","#e58a9c","#75b5e3"];
 host.innerHTML='<div class="step-grid"><div></div>'+Array.from({length:16},(_,i)=>'<div class="step-number">'+(i%4===0?i+1:"")+'</div>').join("")+rows.map((name,r)=>'<div class="step-label"><i class="step-dot" style="background:'+colors[r]+'"></i>'+name+'</div>'+Array.from({length:16},(_,i)=>'<button class="step '+(t.steps[r].includes(i)?"active":"")+'" data-row="'+r+'" data-step="'+i+'" aria-label="'+name+' step '+(i+1)+'"></button>').join("")).join("")+'</div>';
 $$(".step",host).forEach(btn=>btn.addEventListener("click",()=>{const r=Number(btn.dataset.row),s=Number(btn.dataset.step),arr=t.steps[r],index=arr.indexOf(s);if(index<0)arr.push(s);else arr.splice(index,1);arr.sort((a,b)=>a-b);renderBeat();}));
}
function renderMixer(){
 const host=$("#mixer");host.innerHTML=project.tracks.map(t=>'<div class="channel" data-id="'+esc(t.id)+'"><div class="channel-name">'+esc(t.name)+'</div><div class="channel-type">'+(t.kind==="drums"?"DRUM BUS":"INSTRUMENT")+'</div><div class="meter"><div class="meter-fill" style="height:'+(t.mute?0:Math.round(t.volume*60))+'%"></div></div><label>LEVEL <span data-level>'+Math.round(t.volume*100)+'%</span></label><input class="fader" data-control="volume" type="range" min="0" max="100" value="'+Math.round(t.volume*100)+'"><label>PAN <span data-pan>'+Math.round((t.pan+1)*50)+'</span></label><input class="pan" data-control="pan" type="range" min="-100" max="100" value="'+Math.round(t.pan*100)+'"><button class="mute-btn '+(t.mute?"on":"")+'" data-control="mute">'+(t.mute?"MUTED":"MUTE")+'</button></div>').join("");
 $$(".channel input",host).forEach(input=>input.addEventListener("input",()=>{const t=project.tracks.find(x=>x.id===input.closest(".channel").dataset.id);if(input.dataset.control==="volume"){t.volume=Number(input.value)/100;$("[data-level]",input.parentElement).textContent=input.value+"%";$(".meter-fill",input.parentElement).style.height=(t.volume*60)+"%";}else{t.pan=Number(input.value)/100;$("[data-pan]",input.parentElement).textContent=Math.round((t.pan+1)*50); }if(audio)applyChannel(t);}));
 $$(".mute-btn",host).forEach(btn=>btn.addEventListener("click",()=>{const t=project.tracks.find(x=>x.id===btn.closest(".channel").dataset.id);t.mute=!t.mute;renderMixer();renderTracks();if(audio)applyChannel(t);}));
}
function renderAll(){renderTracks();renderArrangement();if(currentView!=="song")setView(currentView);$("#project-name").value=project.name;$("#bpm").value=project.bpm;}
function ensureAudio(){
 if(audio)return audio;
 const AC=window.AudioContext||window.webkitAudioContext;if(!AC)throw new Error("Web Audio API is not available in this browser");
 const ctx=new AC(),master=ctx.createGain(),compressor=ctx.createDynamicsCompressor();master.gain.value=.78;master.connect(compressor).connect(ctx.destination);
 const channels={};project.tracks.forEach(t=>{const gain=ctx.createGain(),pan=ctx.createStereoPanner();gain.connect(pan).connect(master);channels[t.id]={gain,pan};});
 audio={ctx,master,channels};project.tracks.forEach(applyChannel);return audio;
}
function applyChannel(t){if(!audio)return;let ch=audio.channels[t.id];if(!ch){const gain=audio.ctx.createGain(),pan=audio.ctx.createStereoPanner();gain.connect(pan).connect(audio.master);audio.channels[t.id]=ch={gain,pan};}ch.gain.gain.value=t.mute?0:t.volume;ch.pan.pan.value=t.pan;}
function destinationFor(t){applyChannel(t);return audio.channels[t.id].gain;}
function audible(t){const solo=project.tracks.some(x=>x.solo);return !t.mute&&(!solo||t.solo);}
function noteSound(t,n,when,stepSeconds){
 const ctx=audio.ctx,osc=ctx.createOscillator(),gain=ctx.createGain(),dest=destinationFor(t);osc.type=t.wave||"sawtooth";osc.frequency.setValueAtTime(440*Math.pow(2,(n.pitch-69)/12),when);
 gain.gain.setValueAtTime(0.0001,when);gain.gain.linearRampToValueAtTime(Math.max(.0001,n.velocity/127*.22),when+.012);gain.gain.setValueAtTime(Math.max(.0001,n.velocity/127*.18),when+Math.max(.02,n.duration*stepSeconds-.04));gain.gain.exponentialRampToValueAtTime(.0001,when+n.duration*stepSeconds);
 osc.connect(gain).connect(dest);osc.start(when);osc.stop(when+n.duration*stepSeconds+.02);
}
function drumSound(t,row,when,stepSeconds){
 const ctx=audio.ctx,dest=destinationFor(t),gain=ctx.createGain();
 if(row===0){const osc=ctx.createOscillator();osc.type="sine";osc.frequency.setValueAtTime(150,when);osc.frequency.exponentialRampToValueAtTime(42,when+.14);gain.gain.setValueAtTime(.9,when);gain.gain.exponentialRampToValueAtTime(.001,when+.2);osc.connect(gain).connect(dest);osc.start(when);osc.stop(when+.21);}
 else{const duration=row===1?.19:.055,length=Math.floor(ctx.sampleRate*duration),buffer=ctx.createBuffer(1,length,ctx.sampleRate),data=buffer.getChannelData(0);for(let i=0;i<length;i++)data[i]=Math.random()*2-1;const src=ctx.createBufferSource(),filter=ctx.createBiquadFilter();src.buffer=buffer;filter.type="highpass";filter.frequency.value=row===1?1000:6500;gain.gain.setValueAtTime(row===1?.32:.13,when);gain.gain.exponentialRampToValueAtTime(.001,when+duration);src.connect(filter).connect(gain).connect(dest);src.start(when);src.stop(when+duration);}
}
function schedule(){
 const stepSeconds=60/project.bpm/4;
 while(nextTime<audio.ctx.currentTime+.12){
  const bar=Math.floor(tick/16),step=tick%16;
  project.tracks.forEach(t=>{if(!t.clips[bar]||!audible(t))return;if(t.kind==="drums"){t.steps.forEach((steps,row)=>{if(steps.includes(step))drumSound(t,row,nextTime,stepSeconds);});}else t.notes.forEach(n=>{if(n.start===step)noteSound(t,n,nextTime,stepSeconds);});});
  tick=(tick+1)%64;nextTime+=stepSeconds;
 }
 $("#position").textContent="BAR "+(Math.floor(tick/16)+1)+" · STEP "+(tick%16+1);
 if(currentView==="song")renderArrangement();
}
async function play(){try{const a=ensureAudio();await a.ctx.resume();if(playing)return;playing=true;nextTime=a.ctx.currentTime+.04;timer=setInterval(schedule,25);$("#play").textContent="Ⅱ Pause";setStatus("PLAYING",true);}catch(e){setStatus(e.message);}}
function stop(){playing=false;if(timer)clearInterval(timer);timer=null;tick=0;$("#play").textContent="▶ Play";$("#position").textContent="BAR 1 · STEP 1";setStatus(audio?"AUDIO READY":"AUDIO LOCKED");if(currentView==="song")renderArrangement();}
function midiVar(value){let buffer=value&127;while((value>>=7)){buffer<<=8;buffer|=((value&127)|128);}const out=[];while(true){out.push(buffer&255);if(buffer&128)buffer>>=8;else break;}return out;}
function makeMidi(){
 const ppq=480,tempo=Math.round(60000000/project.bpm),tracks=[];
 const tempoData=[0,255,81,3,(tempo>>16)&255,(tempo>>8)&255,tempo&255,0,255,47,0];tracks.push(tempoData);
 project.tracks.forEach(t=>{const ev=[];if(t.kind==="drums"){t.steps.forEach((steps,row)=>steps.forEach(s=>{const pitch=[36,38,42][row];ev.push({time:s*120,data:[0x99,pitch,100]},{time:s*120+90,data:[0x89,pitch,0]});}));}else t.notes.forEach(n=>{ev.push({time:n.start*120,data:[0x90,n.pitch,n.velocity]},{time:(n.start+n.duration)*120,data:[0x80,n.pitch,0]});});
 ev.sort((a,b)=>a.time-b.time);let bytes=[0,255,3,...Array.from(new TextEncoder().encode(t.name))],last=0;ev.forEach(e=>{bytes.push(...midiVar(e.time-last),...e.data);last=e.time;});bytes.push(...midiVar(0),255,47,0);tracks.push(bytes);});
 const u16=n=>[(n>>8)&255,n&255],u32=n=>[(n>>>24)&255,(n>>>16)&255,(n>>>8)&255,n&255],chunk=(id,arr)=>[...Array.from(new TextEncoder().encode(id)),...u32(arr.length),...arr];
 return new Uint8Array([...chunk("MThd",[...u16(1),...u16(tracks.length),...u16(ppq)]),...tracks.flatMap(t=>chunk("MTrk",t))]);
}
function exportMidi(){const bytes=makeMidi();download(fileBase(project.name)+".mid",bytes,"audio/midi");setStatus("MIDI exported");}
function bind(){
 $("#tabs").addEventListener("click",e=>{const b=e.target.closest("[data-view]");if(b)setView(b.dataset.view);});
 $("#side-nav").addEventListener("click",e=>{const b=e.target.closest("[data-view]");if(b)setView(b.dataset.view);});
 $("#play").addEventListener("click",()=>playing?stop():play());$("#stop").addEventListener("click",stop);
 $("#bpm").addEventListener("change",()=>{project.bpm=clamp(Number($("#bpm").value)||120,40,240);$("#bpm").value=project.bpm;});
 $("#new-project").addEventListener("click",()=>{if(!confirm("Start a new session? Downloaded changes are not affected."))return;stop();project=defaultProject();selectedTrack="lead";renderAll();setView("song");setStatus("New session ready");});
 $("#save-project").addEventListener("click",saveProject);$("#export-midi").addEventListener("click",exportMidi);
 $("#open-project").addEventListener("click",()=>$("#project-file").click());
 $("#project-file").addEventListener("change",async e=>{const f=e.target.files[0];if(!f)return;try{const data=JSON.parse(await f.text());project=normalizeProject(data);selectedTrack=project.tracks[0].id;renderAll();setView("song");try{localStorage.setItem("lmms-web-autosave",JSON.stringify(data));}catch(ignore){}setStatus("Project opened");}catch(err){alert("Could not open this file: "+err.message);}e.target.value="";});
 $("#project-name").addEventListener("change",()=>{project.name=$("#project-name").value.trim()||"Untitled Session";$("#project-name").value=project.name;});
}
function init(){
 $("#bpm").value=project.bpm;$("#project-name").value=project.name;bind();
 try{const saved=localStorage.getItem("lmms-web-autosave");if(saved){project=normalizeProject(JSON.parse(saved));}}catch(e){}
 $("#project-name").value=project.name;$("#bpm").value=project.bpm;renderAll();setView("song");
 if("serviceWorker" in navigator && location.protocol!=="file:")navigator.serviceWorker.register("./sw.js").catch(()=>{});
}
init();
})();