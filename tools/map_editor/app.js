import {View3D, TerrainPreviews, collisionColor, eventColor} from "./view3d.js";

const $ = id => document.getElementById(id);
const many = selector => [...document.querySelectorAll(selector)];
const on = (id, type, fn) => $(id).addEventListener(type, fn);
const esc = text => String(text ?? "").replace(/[&<>"']/g, c => ({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[c]));
const icon = (id, cls="") => `<svg class="ico ${cls}" aria-hidden="true"><use href="icons.svg#${id}"/></svg>`;
const clamp = (v, a, b) => Math.max(a, Math.min(v, b));
const clone = obj => structuredClone(obj);
const pressed = (node, yes) => node.setAttribute("aria-pressed", String(!!yes));
const names = ["Valencia", "Tangelo", "Jungle", "Mikan", "Thicket", "Altering Cave", "Sunburst",
    "Mandarin", "Crystal Cave", "Pinkan", "Fukuhara", "Kinnow", "Ovale", "Grapefruit",
    "Navel", "Moro", "Fukuhara Cave", "Past", "Mt. Navel", "Navel Gym"];
const dirs = {U:"North",R:"East",D:"South",L:"West"};
const directory = new Map(), tabs = new Map(), sheets = new Map(), cache = new Map();
const display = {grid:false, collision:false, events:false, neighbors:true};
const height = {op:"raise", value:0, amount:.25, radius:1};
const stage = $("stage");
let catalog, page, request=0, loading=false, working=false, baking=false, view;
let frame=0, mesh=true, drag, hover, space=false, toastTimer, group="field", lastBake, jobKey;
let previewRegion, sampling=false;
const collapsed = new Set();
const brushes = {
    paint:["paint","Pencil","B"], rect:["rect","Rectangle","R"], fill:["fill","Flood fill","G"],
    pick:["pick","Sample terrain","I"], select:["select","Sample area","M"],
    events:["pin","Select or move event","E"], heights:["mountains","Sculpt terrain","H"],
    hand:["hand","Pan","P"], orbit:["compass","Orbit","O"]
};
many("[data-i]").forEach(n => { n.outerHTML=icon(n.dataset.i); });
many("button").filter(b=>!b.textContent.trim() && b.querySelector("svg")).forEach(b=>b.classList.add("iconBtn"));
many("button[title]").forEach(n => n.setAttribute("aria-label",n.title));
const notify = (text, bad=false) => {
    clearTimeout(toastTimer);
    $("toast").textContent=text;
    $("toast").hidden=false;
    $("toast").classList.toggle("bad",bad);
    toastTimer=setTimeout(()=>{$("toast").hidden=true;}, bad?7000:3300);
};
const error = e => notify(e.message || String(e), true);
function dialog(title, html, confirm="Done", cancel=false) {
    if ($("popup").open) return Promise.resolve(false);
    $("popTitle").textContent=title;
    $("popBody").innerHTML=html;
    $("cancel").hidden=!cancel;
    $("confirm").textContent=confirm;
    const d=$("popup");
    d.returnValue="cancel";
    d.showModal();
    $(cancel?"cancel":"confirm").focus();
    return new Promise(resolve=>d.addEventListener("close",()=>resolve(d.returnValue==="ok"),{once:true}));
}
async function api(path, body) {
    const options=body===undefined ? {} : {method:"POST",headers:{
        "Content-Type":"application/json","X-Editor-Token":catalog.token
    },body:JSON.stringify(body)};
    const res=await fetch("/api/"+path,options);
    const json=await res.json();
    if (!res.ok) throw new Error(json.error || res.statusText);
    return json;
}
function getMap(id) {
    if (!cache.has(id)) cache.set(id,api("map/"+id).catch(e=>{cache.delete(id);throw e;}));
    return cache.get(id);
}
function atlas(m) {
    const file=catalog.tiles[m.id];
    if (!file) return null;
    if (!sheets.has(file)) {
        const img=new Image();
        img.src="tiles/"+file;
        sheets.set(file,img.decode().then(()=>img).catch(()=>{sheets.delete(file);throw new Error("Cannot load "+file);}));
    }
    return sheets.get(file);
}
const inMap = (m,x,y) => x>=0 && y>=0 && x<m.w && y<m.h;
const squares = m => m.w*2;
const stepIndex = (m,x,y) => y*squares(m)+x;
const vIndex = (m,x,y) => y*(squares(m)+1)+x;
const destination = e => [e?.room,e?.to].find(id=>directory.has(id));
const blockLabel = id => "$"+id.toString(16).toUpperCase().padStart(2,"0");
const targetName = id => directory.get(id)?.name ?? id;
function mapIcon(m) {
    if (m.indoor) return icon("home");
    if (/CAVE|CRYSTAL|NAVEL_|FUKUHARA_/.test(m.id)) return icon("mountains","mountains");
    if (m.id.startsWith("ROUTE") || m.id==="NORTH") return icon("route");
    if (/THICKET|JUNGLE|RANCH/.test(m.id)) return icon("tree","island");
    return icon("map","island");
}
function showBrowser(reveal=false) {
    const previous=$("maps").scrollTop;
    const q=$("filter").value.trim().toLowerCase();
    const groups=new Map();
    for (const m of directory.values()) {
        if ((group==="rooms")!==!!m.indoor) continue;
        if (q && !(m.id+" "+m.name+" "+(m.layout||"")).toLowerCase().includes(q)) continue;
        const name=m.indoor ? m.name.split(" ")[0] : names[m.district] || "More maps";
        if (!groups.has(name)) groups.set(name,[]);
        groups.get(name).push(m);
    }
    const list=[...groups];
    if (group==="rooms") list.sort(([a],[b])=>a.localeCompare(b));
    $("mapCount").textContent=list.reduce((n,[,ms])=>n+ms.length,0);
    $("maps").innerHTML=list.map(([name,maps])=>{
        const key=group+":"+name;
        if (reveal && maps.some(m=>m.id===page?.d.id)) collapsed.delete(key);
        const rows=maps.map(m=>`<button data-open="${m.id}" title="${esc(m.name)} · ${m.id} · ${m.w} × ${m.h}"
            class="map ${m.id===page?.d.id?"active":""} ${tabs.get(m.id)?.dirty?"dirty":""}">${mapIcon(m)}
            <span class="trunc">${esc(m.name)}</span></button>`).join("");
        return `<details data-group="${esc(key)}" ${q||!collapsed.has(key)?"open":""}>
           <summary>${icon("chevron")}${esc(name)}</summary>${rows}</details>`;
    }).join("") || '<p class="empty">No matching maps</p>';
    $("maps").scrollTop=previous;
    if (reveal) $("maps").querySelector(".active")?.scrollIntoView({block:"nearest"});
    many("[data-set]").forEach(b=>pressed(b,b.dataset.set===group));
}
$("maps").addEventListener("toggle",e=>{
    const g=e.target.dataset.group;
    if (g && !$("filter").value) {
        if(e.target.open) collapsed.delete(g); else collapsed.add(g);
    }
},true);
function showTabs() {
    const old=$("tabs").scrollLeft;
    $("tabs").innerHTML=[...tabs.values()].map(t=>`<div class="tab ${t===page?"current":""}">
      <button role="tab" aria-selected="${t===page}" data-open="${t.d.id}" class="${t.dirty?"dirty":""}">
        ${mapIcon(t.d)}<span class="trunc">${esc(t.d.name)}</span></button>
      <button class="iconBtn" data-close="${t.d.id}" title="Close ${esc(t.d.name)}">${icon("close")}</button></div>`).join("");
    $("tabs").scrollLeft=old;
    $("tabs").querySelector(".current")?.scrollIntoView({inline:"nearest",block:"nearest"});
    document.title=(page.dirty?"• ":"")+page.d.name+" · Orange 64 Map Editor";
}
function showLinks() {
    $("links").innerHTML=page.d.connections.length?'<h3>Connections</h3>'+page.d.connections.map(c=>
      `<button data-open="${c.to}" title="${dirs[c.side]} · ${c.length} blocks">${icon(c.gate?"door":"go")}
      <span class="trunc">${esc(targetName(c.to))}</span><span class="grow"></span><small>${dirs[c.side]}</small></button>`
    ).join(""):"";
}
const stamp = id => ({w:1,h:1,blocks:[id]});
function createPage(base,image) {
    const m=clone(base);
    const mode=m.indoor?"events":"blocks";
    const first=m.palette.find(p=>p.paintable!==false && m.blocks.includes(p.id)) || m.palette[0];
    return {d:m,base,image,palette:new Map(m.palette.map(p=>[p.id,p])),locked:new Set(m.heightLocked||[]),
        undo:[],redo:[],dirty:false,warnings:m.warnings||[], tool:mode==="blocks"?"paint":mode, mode,
        brush:stamp(first.id),selected:null,filter:"",sampleScroll:0,eventScroll:0,neighbors:[],
        camera:null,pendingBake:false,revision:0};
}
function sides(c,m,n) {
    const dx=c.side==="L"?-n.w:c.side==="R"?m.w:c.offset;
    const dy=c.side==="U"?-n.h:c.side==="D"?m.h:c.offset;
    return {dx,dy};
}
async function loadNeighbors(t) {
    const key=++t.revision;
    if (!display.neighbors || !t.d.connections.length) { t.neighbors=[]; redraw(true);return; }
    try {
        const ns=await Promise.all(t.d.connections.map(async c=>{
            const n=tabs.get(c.to)?.d ?? await getMap(c.to);
            return {map:n,image:await atlas(n),...sides(c,t.d,n)};
        }));
        if (key===t.revision && t===page) { t.neighbors=ns; redraw(true); }
    } catch (e) { if (t===page) error(e); }
}
function remember() {
    if (!page) return;
    page.camera=view.camera;
    if ($("samples")) page.sampleScroll=$("samples").scrollTop;
    if ($("events")) page.eventScroll=$("events").scrollTop;
}
async function openMap(id, reload=false, warp) {
    if (working || drag || !directory.has(id)) return;
    if (page?.d.id===id && !reload && warp==null) return;
    const seq=++request;
    loading=true;
    $("busy").hidden=false;
    $("busy").textContent="Opening "+targetName(id)+"…";
    try {
        let t=tabs.get(id);
        if (!t || reload) {
            if (reload) cache.delete(id);
            const m=await getMap(id), img=await atlas(m);
            if (seq!==request) return;
            const prev=t;
            t=createPage(m,img);
            if (prev) {
                t.camera=prev.camera;
                t.pendingBake=prev.pendingBake;
            }
        }
        if (seq!==request) return;
        $("toast").hidden=true;
        remember();
        tabs.set(id,t); page=t; hover=null; previewRegion=null;
        if (warp!=null) {
            const e=t.d.events.find(e=>e.warp===warp);
            if (e) { t.mode="events"; t.selected=e.id; t.tool="events"; }
        }
        group=t.d.indoor?"rooms":"field";
        if ($("filter").value && !$("maps").querySelector('[data-open="'+id+'"]')) $("filter").value="";
        if (window.innerWidth<=920) document.body.classList.add("no-left");
        showLinks(); showBrowser(true); showTabs(); showInspector(); showTools(); status();
        view.setMap(t.d,t.image,t.neighbors);
        if(t.camera)view.camera=t.camera;
        else view.fit();
        mesh=false;
        redraw();loadNeighbors(t);
    } catch(e) {
        if(seq===request) { error(e); $("busy").textContent=e.message; }
    } finally {
        if(seq===request) { loading=false; $("busy").hidden=!!page; status(); }
    }
}
async function closeMap(id) {
    const t=tabs.get(id);
    if (!t || working || loading || drag) return;
    if (t.dirty && !await dialog("Discard edits to "+t.d.name+"?", "<p>Unsaved edits will be lost.</p>","Discard",true)) return;
    if (tabs.size===1) {
        if (t.dirty) return openMap(id,true);
        return notify("Open another map before closing this tab.");
    }
    const ids=[...tabs.keys()], next=ids[ids.indexOf(id)-1] || ids[1];
    tabs.delete(id); cache.delete(id);
    if (page===t) await openMap(next); else { showTabs(); showBrowser(); loadNeighbors(page); }
}

function showTools() {
    const tools=page.mode==="blocks"?(page.d.editableBlocks===false?[]:["paint","rect","fill","pick","select"]):[page.mode];
    tools.push("hand","orbit");
    $("tools").innerHTML=tools.map(k=>{
        const [i,name,key]=brushes[k];
        return (k==="hand"?'<span class="divider"></span>':"")+`<button class="iconBtn" data-tool="${k}" aria-pressed="${k===page.tool}" title="${name} (${key})"
                aria-label="${name}">${icon(i)}</button>`;
    }).join("");
    $("hint").textContent=page.mode==="events"?"Drag to move · Shift-click to follow":
        page.mode==="heights"?"Shift reverses · Alt-click samples height":
        "Right-drag to orbit · Space to pan · Alt-click to sample";
    const layers=[["grid","grid","Grid"],["collision","wall","Collision"],["events","pin","Events"]];
    if (page.d.connections.length) layers.push(["neighbors","layers","Neighbors"]);
    $("overlays").innerHTML=layers.map(([key,i,name])=>
        `<button data-layer="${key}" aria-pressed="${key==="events"?pins():display[key]}" title="${name}"
        ${key==="events" && page.mode==="events"?"disabled":""}>${icon(i)}${name}</button>`).join("");
    cursor();
}
function pins() { return page.mode==="events" || display.events; }
function cursor() {
    const tool=drag?.tool ?? (space?"hand":page.tool);
    $("orbit").style.cursor=(tool==="hand" || tool==="orbit") ?
        (drag?"grabbing":"grab") : tool==="events"?"default":"crosshair";
}
function setTool(tool) {
    if (!page || loading || drag) return;
    let mode=page.mode;
    if (tool==="events"||tool==="heights") mode=tool;
    else if(tool!=="hand" && tool!=="orbit") mode="blocks";
    if(mode==="blocks" && page.d.editableBlocks===false && tool!=="orbit")tool="hand";
    if (mode==="heights" && page.d.indoor) return notify("Room geometry uses fixed heights.");
    if (mode!==page.mode) {
        remember();
        page.mode=mode;
        showInspector();
    }
    page.tool=tool;
    showTools(); redraw();
}
function showInspector() {
    many("[data-mode]").forEach(b=>{
        pressed(b,b.dataset.mode===page.mode);
        b.disabled=b.dataset.mode==="heights" && !!page.d.indoor;
    });
    if(page.mode==="blocks") blockPanel();
    if(page.mode==="events") eventPanel();
    if(page.mode==="heights") heightPanel();
}
function swatch(color) { return `<span class="swatch" style="background:${color}"></span>`; }
function describe(m,p) { return [...new Set([...p.quads].map(q=>m.legend[q] || q))].join(" / "); }
let previews;
const families=m=>{
    const patterns=new Map(),used=new Set(m.blocks);
    for(const p of m.palette) {
        if(p.paintable===false)continue;
        let family=patterns.get(p.quads);
        if(!family)patterns.set(p.quads,family=[]);
        family.push(p);
    }
    for (const variants of patterns.values())
        variants.sort((a,b)=>Number(used.has(b.id))-Number(used.has(a.id)));
    return patterns;
};
function blockPanel() {
    const m=page.d;
    if (m.editableBlocks===false) {
        $("content").innerHTML=`<div class="section"><h3>Fixed floor plan</h3>
            <p class="quiet">${esc(m.editNote)}</p>
            <button data-tool="events" class="choice">${icon("pin")}View markers</button>
            </div><div id="legend"></div>`;
        legend();return;
    }
    const options=Object.entries(m.legend).map(([s,n])=>`<option value="${esc(s)}">${esc(n)}</option>`);
    if(!previews) previews=new TerrainPreviews();
    previews.bind(m,page.image);
    page.patterns=families(m);
    $("content").innerHTML=`<div class="section brushHead">
        <div class="row blockPreview"><canvas width="152" height="152" id="sample"></canvas><div id="preview"></div></div>
        <div id="variants" hidden></div>
        </div>
        ${m.editNote?`<div class="note">${esc(m.editNote)}</div>`:""}
        <div class="row label"><h3>Brushes</h3><span class="pill" id="sampleCount"></span>
        <select id="quad" aria-label="Filter brushes by collision"><option value="">All terrain</option>${options.join("")}</select></div>
        <div id="samples"></div><div id="legend" hidden></div>`;
    $("quad").value=page.filter;
    showSamples();
    on("quad","change",()=>{ page.filter=$("quad").value;page.sampleScroll=0;showSamples(); });
    legend();
}
function brushButton(p,count=1,variant=false) {
    const title=describe(page.d,p)+" · "+blockLabel(p.id)+(count>1?" · "+count+" variants":"");
    return `<button data-block="${p.id}" aria-label="${esc(title)}" title="${esc(title)}">
        <canvas width="120" height="120"></canvas>${variant?'<span class="variantCount">'+blockLabel(p.id)+'</span>':count>1?'<span class="variantCount">'+count+'</span>':""}</button>`;
}
function paintSamples(parent) {
    for(const b of parent.querySelectorAll("[data-block]"))previews.paint(b.querySelector("canvas"),stamp(+b.dataset.block));
}
function showSamples() {
    const used=new Set(page.d.blocks);
    const groups=[...page.patterns.values()].filter(([p])=>p.quads.includes(page.filter));
    const rank=([p])=>(used.has(p.id)?0:2)+(new Set(p.quads).size>1?1:0);
    groups.sort((a,b)=>rank(a)-rank(b));
    $("sampleCount").textContent=groups.length;
    $("samples").innerHTML=groups.map(family=>brushButton(family[0],family.length)).join("") || '<p class="empty">No editable brushes</p>';
    paintSamples($("samples"));
    $("samples").scrollTop=page.sampleScroll;
    preview();
}
function legend() {
    if (!$("legend")) return;
    const m=page.d;
    $("legend").hidden=!display.collision && !m.indoor;
    $("legend").innerHTML=Object.entries(m.legend).map(([symbol,name])=>
        `<div title="${esc(name)}">${swatch(collisionColor(m,symbol))}<span class="trunc">${esc(name)}</span></div>`).join("");
}
function preview() {
    if(!$("sample"))return;
    const {w,h,blocks}=page.brush;
    const single=w*h===1, p=page.palette.get(blocks[0]), name=single?describe(page.d,p):"Area stamp";
    previews.paint($("sample"),page.brush);
    const family=single?page.patterns.get(p.quads):null;
    $("preview").innerHTML=`<b title="${esc(name)}">${esc(name)}</b>
        <span class="quiet">${2*w} × ${2*h} squares${single?" · "+blockLabel(p.id):""}</span>
        <span class="brushInfo">Ground + collision</span>`;
    const row=$("variants");
    row.hidden=!(family?.length>1);
    if(!row.hidden) {
        if(row.dataset.pattern!==p.quads) {
            row.dataset.pattern=p.quads;
            row.innerHTML=`<h3>Variants <small>Same collision</small></h3><div>${family.map(v=>brushButton(v,1,true)).join("")}</div>`;
            paintSamples(row);
        }
        row.querySelectorAll("button").forEach(b=>pressed(b,+b.dataset.block===p.id));
        row.querySelector('[aria-pressed=true]')?.scrollIntoView({block:"nearest",inline:"nearest"});
    }
    for(const b of $("samples").querySelectorAll("[data-block]")) {
        const group=page.palette.get(+b.dataset.block);
        const selected=single&&group.quads===p.quads;
        pressed(b,selected);
        // The active family echoes the chosen variation, even if it was
        // sampled directly on the landscape with Alt-click.
        const id=selected?p.id:page.patterns.get(group.quads)[0].id;
        if (+b.dataset.block!==id) {
            b.dataset.block=id;
            previews.paint(b.querySelector("canvas"),stamp(id));
            b.title=b.getAttribute("aria-label").replace(blockLabel(group.id),blockLabel(id));
            b.setAttribute("aria-label",b.title);
        }
    }
}
function pickBrush(value) {
    if (page.d.editableBlocks===false) return notify(page.d.editNote);
    if (value.blocks.some(id=>page.palette.get(id)?.paintable===false))
        return notify("This room block is fixed to its 3D model.");
    page.brush=value;
    if(page.mode==="blocks") preview();
    setTool("paint");
}
function selectedEvent() { return page.d.events.find(e=>e.id===page.selected); }
function eventPanel() {
    const events=page.d.events;
    const types=[...new Set(events.map(e=>e.type))].sort();
    $("content").innerHTML=`<div class="row label"><h3>Markers</h3><span class="pill">${events.length}</span>
        <select id="types" aria-label="Filter events"><option value="">All types</option>
        ${types.map(k=>`<option value="${esc(k)}">${esc(k)}</option>`).join("")}</select></div>
        <div class="scroll" id="events"></div><div id="detail"></div>`;
    $("types").value=page.type||"";
    on("types","change",()=>{ page.type=$("types").value; eventList(); });
    eventList(); detail();
    $("events").scrollTop=page.eventScroll;
}
function eventList() {
    const old=$("events").scrollTop;
    $("events").innerHTML=page.d.events.filter(e=>!page.type||e.type===page.type).map(e=>
        `<button data-marker="${esc(e.id)}" class="event ${page.selected===e.id?"active":""}">
        ${swatch(eventColor(e))}<span class="text"><span class="trunc">${esc(e.name||e.type)}</span>
        <small>${esc(e.type)}</small></span>${!e.movable?icon("lock"):""}<span class="number">${e.x}, ${e.y}</span></button>`
    ).join("") || '<p class="empty">No markers here</p>';
    $("events").scrollTop=old;
}
function detail() {
    const e=selectedEvent(), el=$("detail"), m=page.d;
    if(!e) { el.innerHTML='<p class="quiet">Select a marker to see its details. Locked markers belong to doors, scripts or fixed props.</p>'; return; }
    const dest=destination(e);
    const extra=[];
    if(e.trainer!=null)extra.push("Trainer "+e.trainer);
    if(e.sight!=null)extra.push("Sight "+e.sight);
    if(e.facing!=null)extra.push("Facing "+(["south","north","west","east"][e.facing]||e.facing));
    if(e.warp!=null)extra.push("Warp "+e.warp);
    if(e.toWarp!=null)extra.push("Exit "+e.toWarp);
    el.innerHTML=`<h3>${esc(e.type)} · ${e.movable?"Movable":"Locked"}</h3>
        <b>${esc(e.name)}</b>
        ${e.value && e.value!==e.name?`<p>${esc(e.value)}</p>`:""}
        ${extra.length?`<p class="quiet">${esc(extra.join(" · "))}</p>`:""}
        <form id="location" class="fields">
        <label>Square X<input type="number" required min="0" max="${m.w*2-1}" id="ex" value="${e.x}" ${e.movable?"":"disabled"}></label>
        <label>Square Y<input type="number" required min="0" max="${m.h*2-1}" id="ey" value="${e.y}" ${e.movable?"":"disabled"}></label>
        ${e.movable?'<button class="mutedBtn">Move</button>':""}</form>
        ${e.note?`<p class="quiet">${esc(e.note)}</p>`:""}
        ${dest?`<button class="mutedBtn" id="follow">${icon("go")}<span class="trunc">${esc(targetName(dest))}</span></button>`:""}`;
    on("location","submit",ev=>{
        ev.preventDefault();
        if (e.movable && !working && !drag) editOnce(()=>move(e,+$("ex").value,+$("ey").value));
    });
    if (dest) on("follow","click",()=>openMap(dest,false,e.toWarp));
}
function select(e, center=false) {
    page.selected=e?.id || null;
    if (e && page.type && page.type!==e.type) {page.type="";$("types").value="";}
    eventList();detail();
    $("events").querySelector(".active")?.scrollIntoView({block:"nearest"});
    if(e && center) {
        const x=(e.x+.5)/2,y=(e.y+.5)/2;
        view.camera={x,y,scale:Math.max(1.35,view.scale)};
    }
    redraw();
}
function heightPanel() {
    $("content").innerHTML=`<div id="sculpt" class="scroll"><div class="section">
        <h3>Terrain brush</h3>
        <div class="switch">${["raise","lower","set"].map(k=>
            `<button data-op="${k}" aria-pressed="${k===height.op}">${k[0].toUpperCase()+k.slice(1)}</button>`).join("")}</div>
        <div class="row"><button class="choice" data-op="smooth">Smooth</button>
        <button class="choice" data-op="restore">Restore baked</button></div>
        <label for="depth" id="depthLabel"></label><input type="number" step="any" id="depth">
        <label for="radius">Radius <output id="size">${height.radius} squares</output></label>
        <input type="range" min="0" max="6" id="radius" value="${height.radius}">
        <p class="quiet">Drag to sculpt. Hold Shift to reverse a raise or lower stroke. Alt-click a vertex to sample its height.</p>
        <div id="vertex"></div>
        </div><div class="section"><h3>Elevation</h3>
        <p class="quiet">Heights use game units. One movement square is two units across. Locked cliff edges and map joins keep their original shape.</p>
        <p class="quiet">Save and bake the district before building the ROM.</p></div></div>`;
    const sync=()=>{
        many("[data-op]").forEach(b=>pressed(b,b.dataset.op===height.op));
        const fixed=height.op==="set";
        $("depth").hidden=$("depthLabel").hidden=["smooth","restore"].includes(height.op);
        $("depthLabel").textContent=fixed?"Target height":"Amount per stroke";
        $("depth").value=fixed?height.value:height.amount;
    };
    sync();
    many("[data-op]").forEach(b=>b.onclick=()=>{height.op=b.dataset.op;sync();setTool("heights");});
    on("depth","change",()=>{
        const v=$("depth").valueAsNumber;
        if(Number.isFinite(v)) {
            if(height.op==="set") height.value=clamp(v,-256,255.9921875);
            else height.amount=clamp(v,1/128,256);
        }
        sync();
    });
    on("radius","input",()=>{height.radius=+$("radius").value;$("size").value=height.radius+" squares";redraw();});
}

// Everything in the viewport uses block coordinates. Each block contains
// four movement squares. Vertex (0,0) is the upper left of the first one.
function zoom(factor,x,y) {
    view.zoom(factor,x,y);
    redraw();
}
function selection() {
    if (!drag || !["select","rect"].includes(drag.tool)) return null;
    return {x:Math.min(drag.first.x,drag.end.x),y:Math.min(drag.first.y,drag.end.y),
        x2:Math.max(drag.first.x,drag.end.x),y2:Math.max(drag.first.y,drag.end.y)};
}
function redraw(rebuild=false) {
    if (rebuild) mesh=true;
    if(!frame && page) frame=requestAnimationFrame(draw);
}
// Use the stroke logic for a temporary landscape, including protected floors
// and shoreline changes. Save, sample and undo always read the actual map.
function displayTerrain(m,brush,rect) {
    let next=null;
    if(brush && (rect || hover) && (!drag || rect)) {
        const x=rect?rect.x:Math.floor(hover.x), y=rect?rect.y:Math.floor(hover.y);
        next={brush,x,y,w:rect?rect.x2-x+1:brush.w,h:rect?rect.y2-y+1:brush.h};
    }
    const prev=previewRegion;
    if(!mesh && ((!next && !prev) || (next && prev && next.brush===prev.brush &&
        next.x===prev.x && next.y===prev.y && next.w===prev.w && next.h===prev.h))) return;
    let shown=m;
    if(next) {
        const copy={...m,blocks:m.blocks.slice(),cells:m.cells.slice()};
        if(paint(next.x,next.y,next.w,next.h,copy)) shown=copy;
    }
    if(mesh || view.land.map!==shown) view.setMap(shown,page.image,page.neighbors);
    previewRegion=next;
    mesh=false;
}
function draw() {
    frame=0;
    const m=page.d;
    const rect=selection();
    const brush=["paint","rect"].includes(page.tool) && !space && !sampling && m.editableBlocks!==false ? page.brush:null;
    displayTerrain(m,brush,rect);
    view.draw({grid:display.grid,collision:display.collision,events:pins(),heights:page.mode==="heights",
        hover,selected:page.mode==="events"?page.selected:null,rect,brush});
    $("north").querySelector("svg").style.transform="rotate("+view.camera.yaw+"rad)";
    $("zoom").textContent=Math.round(view.scale*100)+"%";
    $("coords").textContent="";
    if($("vertex")) $("vertex").textContent="";
    if(hover) {
        const x=Math.floor(hover.x*2),y=Math.floor(hover.y*2),cell=m.cells[stepIndex(m,x,y)];
        const vx=Math.round(hover.x*2),vy=Math.round(hover.y*2),i=vIndex(m,vx,vy);
        if($("vertex")) $("vertex").textContent=`Vertex ${vx}, ${vy} · ${+m.heights[i].toFixed(3)}${page.locked.has(i)?" · Locked":""}`;
        const bx=x>>1,by=y>>1;
        $("coords").textContent=rect ? `${rect.x2-rect.x+1} × ${rect.y2-rect.y+1} blocks` :
            `Block ${bx},${by}  ${blockLabel(m.blocks[by*m.w+bx])}  ·  Square ${x},${y}  ${m.legend[cell]||""}`;
    }
}
function point(e) {
    const b=view.canvas.getBoundingClientRect();
    return {x:e.clientX-b.left,y:e.clientY-b.top};
}
function updateHover(pos) {
    const p=view.pick(pos.x,pos.y);
    hover=p && inMap(page.d,p.x,p.y)?p:null;
    redraw(); return p;
}

// A stroke is one undo step, including terrain interpolation, fill and imports.
// Save payloads contain only editable fields. Never take marker metadata from a patch.
function snapshot(m) {
    return {blocks:m.blocks.slice(),heights:m.heights.slice(),events:m.events.map(({id,x,y})=>({id,x,y}))};
}
function equals(a,b) {
    return a.blocks.every((v,i)=>b.blocks[i]===v) && a.heights.every((v,i)=>b.heights[i]===v) &&
        a.events.every((e,i)=>e.x===b.events[i].x && e.y===b.events[i].y);
}
function rebuildCells(m) {
    for(let i=0;i<m.blocks.length;i++) {
        const p=page.palette.get(m.blocks[i]),x=2*(i%m.w),y=2*Math.floor(i/m.w);
        for(let q=0;q<4;q++) m.cells[stepIndex(m,x+(q&1),y+(q>>1))]=p.quads[q];
    }
}
function restore(m,copy) {
    m.heights=copy.heights.slice();m.blocks=copy.blocks.slice();
    m.events.forEach((e,i)=>Object.assign(e,copy.events[i]));
    rebuildCells(m);
}
function refresh() {
    page.dirty=!equals(page.d,page.base);
    page.warnings=page.dirty?[]:page.base.warnings||[];
    if (page.mode==="events"){eventList();detail();}
    showTabs();showBrowser();status();redraw(true);
}
function record(before) {
    if(!before || equals(page.d,before)) return;
    page.undo.push(before);
    if (page.undo.length>90) page.undo.shift();
    page.redo.length=0;
    refresh();
}
function editOnce(fn) {
    const before=snapshot(page.d);
    fn();record(before);
}
function historyStep(back) {
    if(!page || drag || working || loading) return;
    const from=back?page.undo:page.redo,to=back?page.redo:page.undo;
    if (!from.length) return;
    to.push(snapshot(page.d));restore(page.d,from.pop());refresh();
}
function replace(x,y,id,m=page.d) {
    if (!inMap(m,x,y))return;
    const i=y*m.w+x,old=m.blocks[i];
    if (id===old || (m.indoor && !m.paintable.includes(i))) return;
    const p=page.palette.get(id);
    if(p.paintable===false || page.palette.get(old)?.paintable===false) return;
    m.blocks[i]=id;
    for(let q=0;q<4;q++) m.cells[stepIndex(m,2*x+(q&1),2*y+(q>>1))]=p.quads[q];
    if(m===page.d) redraw(true);
    return true;
}
function paint(x,y,w=page.brush.w,h=page.brush.h,m=page.d) {
    const b=page.brush;
    let changed=false;
    for(let j=0;j<h;j++)for(let i=0;i<w;i++) {
        if(replace(x+i,y+j,b.blocks[(j%b.h)*b.w+i%b.w],m)) changed=true;
    }
    return changed;
}
function flood(x,y) {
    const m=page.d, b=page.brush, wanted=m.blocks[y*m.w+x];
    const seen=new Set(), stack=[[x,y]];
    while(stack.length) {
        const [i,j]=stack.pop(), k=j*m.w+i;
        if(!inMap(m,i,j)||m.blocks[k]!==wanted||seen.has(k))continue;
        seen.add(k);
        if(m.indoor && !m.paintable.includes(k))continue;
        replace(i,j,b.blocks[((j-y)%b.h+b.h)%b.h*b.w+((i-x)%b.w+b.w)%b.w]);
        stack.push([i-1,j],[i+1,j],[i,j-1],[i,j+1]);
    }
}
function sample(box) {
    const blocks=[];
    for(let y=box.y;y<=box.y2;y++)for(let x=box.x;x<=box.x2;x++)blocks.push(page.d.blocks[y*page.d.w+x]);
    pickBrush({w:box.x2-box.x+1,h:box.y2-box.y+1,blocks});
}
function sculpt(x,y,reverse) {
    const m=page.d,r=height.radius,before=drag.before.heights;
    for (let a=Math.max(0,x-r);a<=Math.min(x+r,2*m.w);a++) for (let b=Math.max(0,y-r);b<=Math.min(y+r,2*m.h);b++) {
        const dist=Math.hypot(a-x,b-y),i=vIndex(m,a,b);
        if(dist>r || page.locked.has(i))continue;
        const k=1-dist/(r+1);
        if(k<=(drag.weights.get(i)||0))continue;
        drag.weights.set(i,k);
        const initial=before[i], pitch=2*m.w+1;
        let goal;
        switch(height.op) {
            case "set": goal=height.value;break;
            case "smooth": goal=(before[i+1]+before[i-1]+before[i+pitch]+before[i-pitch])/4;break;
            case "restore": goal=m.bakedHeights[i];break;
            default: goal=initial+height.amount*((height.op==="raise")!==reverse?1:-1);
        }
        const v=initial+(goal-initial)*k;
        if(Number.isFinite(v)) m.heights[i]=clamp(Math.round(v*128),-32768,32767)/128;
    }
    redraw(true);
}
function move(e,x,y) {
    if (!e.movable || !Number.isInteger(x)||!Number.isInteger(y)||!inMap(page.d,x/2,y/2))return;
    e.x=x;e.y=y;redraw(true);
}
function interpolate(p,q,fn) {
    const count=Math.max(1,Math.abs(q.x-p.x),Math.abs(q.y-p.y));
    for(let j=1;j<=count;j++)fn(Math.round(p.x+(q.x-p.x)*j/count),Math.round(p.y+(q.y-p.y)*j/count));
}
function pointFor(tool) {
    if(tool==="heights")return {x:Math.round(hover.x*2),y:Math.round(hover.y*2)};
    const scale=tool==="events"?2:1;
    return {x:Math.floor(hover.x*scale),y:Math.floor(hover.y*scale)};
}
function pointerDown(e) {
    if(!page || drag || working || loading || !e.isPrimary || e.button>2) return;
    e.preventDefault();e.target.focus({preventScroll:true});
    const pos=point(e);
    updateHover(pos);
    let tool=page.tool;
    if(space || e.button===1) tool="hand";
    else if (e.button===2) tool="orbit";
    else if(e.altKey) tool=page.mode==="heights"?"sampleZ":"pick";
    const pan=tool==="hand"||tool==="orbit";
    if(!pan && !hover) {
        if(e.button===0 && !e.altKey) {
            const next=view.pickNeighbor(pos.x,pos.y);
            if(next)openMap(next);
        }
        return;
    }
    const first=pan?null:pointFor(tool);
    if(tool==="pick") return pickBrush(stamp(page.d.blocks[first.y*page.d.w+first.x]));
    if(tool==="sampleZ") {
        const p=pointFor("heights");
        height.value=page.d.heights[vIndex(page.d,p.x,p.y)];
        height.op="set";heightPanel();return;
    }
    if(!pan && page.mode==="blocks" && page.d.editableBlocks===false) return notify(page.d.editNote);
    if(!pan && page.mode==="blocks" && page.d.indoor && !page.d.paintable.includes(first.y*page.d.w+first.x))return notify("This block is protected.");
    if(tool==="events") {
        const options=page.d.events.filter(v=>v.x===first.x&&v.y===first.y);
        const marker=options.find(v=>v.id===page.selected)||options[0];
        select(marker);
        if(!marker)return;
        if (e.shiftKey && destination(marker)) return openMap(destination(marker),false,marker.toWarp);
        if (!marker.movable || e.button!==0)return;
    }
    if(tool==="fill")return editOnce(()=>flood(first.x,first.y));
    const before=pan||tool==="select"?null:snapshot(page.d);
    drag={pos,pan,before,tool,first,end:first,weights:new Map(),id:e.pointerId,canvas:e.target};
    e.target.setPointerCapture(e.pointerId);
    if(tool==="paint") paint(first.x,first.y);
    if(tool==="heights") sculpt(first.x,first.y,e.shiftKey);
    cursor();redraw();
}
function pointerMove(e) {
    if (!page || loading || (drag && drag.id!==e.pointerId))return;
    const pos=point(e);
    if (!drag) {updateHover(pos);return;}
    const dx=pos.x-drag.pos.x,dy=pos.y-drag.pos.y;
    drag.pos=pos;
    if (drag.pan) {
        hover=null;
        if (drag.tool==="orbit") view.orbit(dx,dy);
        else view.pan(dx,dy);
        redraw();return;
    }
    updateHover(pos);
    if(!hover)return;
    const q=pointFor(drag.tool), old=drag.end;
    if(old.x===q.x && old.y===q.y)return;
    if(drag.tool==="paint") interpolate(old,q,(x,y)=>paint(x,y));
    if(drag.tool==="events") move(selectedEvent(),q.x,q.y);
    if(drag.tool==="heights")interpolate(old,q,(x,y)=>sculpt(x,y,e.shiftKey));
    drag.end=q;
}
function finish(cancel=false) {
    if (!drag) return;
    const {tool,before,canvas,id,weights}=drag, box=selection();
    drag=null;
    if (canvas.hasPointerCapture(id)) canvas.releasePointerCapture(id);
    if(cancel) {
        if(before)restore(page.d,before);
    } else {
        if(tool==="rect")paint(box.x,box.y,box.x2-box.x+1,box.y2-box.y+1);
        if(tool==="select")sample(box);
        if(tool==="heights"&&!weights.size)notify("That area contains only locked vertices.");
        record(before);
    }
    cursor();redraw(!!before);
}
{
    const key="orbit";
    on(key,"contextmenu",e=>e.preventDefault());
    on(key,"pointerdown",pointerDown);
    on(key,"pointermove",pointerMove);
    on(key,"pointerup",e=>{if(drag?.id===e.pointerId){pointerMove(e);finish();}});
    on(key,"pointercancel",()=>finish(true));
    on(key,"lostpointercapture",e=>{if(drag?.id===e.pointerId)finish(true);});
    on(key,"pointerleave",()=>{if(!drag){hover=null;redraw();}});
    $(key).addEventListener("wheel",e=>{
        if(!page || drag || loading)return;
        e.preventDefault();
        const p=point(e);
        zoom(Math.exp(-clamp(e.deltaY*(e.deltaMode?22:1),-200,200)*.002),p.x,p.y);
        updateHover(p);
    },{passive:false});
}
new ResizeObserver(()=>redraw()).observe(stage);

// Disk operations are explicit. The server checks the source revision again
// under its write lock, takes a backup and reparses the affected files.
function status() {
    if(!page)return;
    const m=page.d,busy=loading||working;
    $("disk").textContent=working?"Working…":page.dirty?"Unsaved changes":page.pendingBake?"Ready to bake":"Saved";
    $("undo").disabled=busy||!page.undo.length;
    $("redo").disabled=busy||!page.redo.length;
    $("save").disabled=busy||!page.dirty||baking;
    $("check").disabled=busy;
    $("job").hidden=!baking;
    $("summary").innerHTML=mapIcon(m)+`<strong class="trunc">${esc(m.name)}</strong><span class="secondary">${m.w} × ${m.h} blocks</span>
        <span class="secondary">${m.events.length} events</span>`;
    $("check").innerHTML=page.warnings.length?icon("alert")+page.warnings.length+" notices":icon("check")+"Check";
    $("check").classList.toggle("warning",!!page.warnings.length);
    const menu=k=>document.querySelector('#fileMenu [data-action="'+k+'"]');
    menu("save").disabled=$("save").disabled;
    menu("bake").disabled=m.indoor || busy || baking || [...tabs.values()].some(t=>t.dirty && t.d.district===m.district);
    menu("log").disabled=!lastBake?.log;
}
function payload() { return {rev:page.d.rev,...snapshot(page.d)}; }
function report(check) {
    const list=check.files.map(s=>`<div><code>${esc(s)}</code></div>`).join("");
    return `<p>${list?"Source files affected":"No source changes"}</p>${list}`+
        check.warnings.map(w=>`<p class="warning">${esc(w)}</p>`).join("");
}
async function persist(save) {
    if(!page||working||loading||drag||(save && (baking||!page.dirty)))return;
    working=true;status();
    try {
        const m=page.d, body=payload(), check=await api("check/"+m.id,body);
        page.warnings=check.warnings;
        if(!save) return await dialog("Check · "+m.name,report(check));
        if(check.warnings.length && !await dialog("Review changes",report(check),"Save anyway",true))return;
        const alter=!m.indoor && (m.blocks.some((b,i)=>b!==page.base.blocks[i]) ||
            m.heights.some((v,i)=>v!==page.base.heights[i]));
        const result=await api("save/"+m.id,body);
        cache.clear();
        page.base=result.map;page.d=clone(result.map);
        page.pendingBake ||= alter;
        page.palette=new Map(page.d.palette.map(p=>[p.id,p]));
        page.locked=new Set(page.d.heightLocked||[]);
        remember();showInspector();refresh();loadNeighbors(page);
        page.warnings=result.warnings;
        notify("Saved "+m.name+(page.pendingBake?". Bake the district before building.":".")+
            (result.backup?"\nBackup · "+result.backup:""));
    } catch(e) {
        await dialog(save?"Couldn’t save":"Check failed",`<p>${esc(e.message)}</p><p class="quiet">Your edits remain open. You can export a copy before reloading.</p>`);
    } finally {working=false;status();}
}
function exportFile() {
    const patch={format:"Orange64-map-1",id:page.d.id,...payload()};
    const url=URL.createObjectURL(new Blob([JSON.stringify(patch)],{type:"application/json"}));
    const a=document.createElement("a");a.href=url;a.download=page.d.id+".orange64.json";a.click();
    setTimeout(()=>URL.revokeObjectURL(url),2000);
}
async function importFile(file) {
    if(!file || working || loading || drag)return;
    working=true;status();
    try {
        if(file.size>2097152)throw new Error("Patch exceeds 2 MiB.");
        const data=JSON.parse(await file.text());
        if(data.format!=="Orange64-map-1" || data.id!==page.d.id)throw new Error("Choose an Orange 64 patch for this map.");
        if(data.rev!==page.d.rev)throw new Error("This patch was made from a different source revision.");
        const {blocks,events,heights,rev}=data;
        const edits={blocks,events:events.map(({id,x,y})=>({id,x,y})),heights};
        const check=await api("check/"+data.id,{...edits,rev});
        if(!await dialog("Import into "+page.d.name+"?",report(check)+"<p>This replaces the current edits as one undo step. Save separately when ready.</p>","Import",true))return;
        editOnce(()=>restore(page.d,edits));
        page.warnings=check.warnings;
    } catch(e){error(e);}
    finally {working=false;status();}
}
const logView = () => `<p>${baking?"In progress":lastBake?.ok?"Completed":"Stopped"}</p>
    <pre>${esc(lastBake?.log||"No bake recorded in this session.")}</pre>`;
let polling=false;
async function pollBake() {
    if(polling)return;
    polling=true;
    let refreshing=false;
    try {
        const previous=baking;
        lastBake=await api("bake");
        baking=lastBake.running;
        if($("popup").open && $("popTitle").textContent==="Bake log") $("popBody").innerHTML=logView();
        if(previous && !baking) {
            if(lastBake.ok) {
                while(drag || working || loading) await new Promise(r=>setTimeout(r,80));
                refreshing=working=true;
                cache.clear();
                for (const t of tabs.values()) {
                    if (t.d.indoor || t.dirty || (jobKey!=null && t.d.district!==jobKey)) continue;
                    const base=await getMap(t.d.id);
                    if (t.dirty || !tabs.has(t.d.id))continue;
                    t.base=base;t.d=clone(base);t.locked=new Set(base.heightLocked||[]);
                    t.palette=new Map(base.palette.map(p=>[p.id,p]));t.warnings=base.warnings||[];
                    t.undo.length=t.redo.length=0;
                    t.pendingBake=false;
                }
                if(page) {loadNeighbors(page);redraw(true);}
                notify("Bake complete. Build the ROM to play the new terrain.");
            } else notify("Bake failed. Open File → View bake log for details.",true);
        }
    } catch(e) { error(e); }
    finally {
        if(refreshing)working=false;
        if(!baking)jobKey=null;
        polling=false;status();
        if(baking)setTimeout(pollBake,1000);
    }
}
async function bake() {
    if (page.d.indoor || baking || working || $("fileMenu").querySelector('[data-action="bake"]').disabled)return;
    const m=page.d;
    const list=[...directory.values()].filter(v=>v.district===m.district).map(v=>esc(v.name));
    if(!await dialog("Bake district?",`<p>This rebuilds saved terrain, scenery, lighting and map art for ${list.join(", ")}.</p>
        <p>Keep source files unchanged until it finishes. The district’s undo history will be cleared. Building a ROM is a separate step.</p>`,"Bake",true))return;
    working=true;status();
    try {
        lastBake=await api("bake/"+m.id,{rev:m.rev});
        jobKey=m.district;baking=true;setTimeout(pollBake,600);
    } catch(e){error(e);}
    finally {working=false;status();}
}
function help() {
    const keys=[
        ["Paint · Rectangle · Fill","B","R","G"],["Sample terrain · Sample area","I","M"],
        ["Events · Sculpt height","E","H"],["Pan · Orbit in 3D","P","O"],
        ["Fit · Reset zoom","F","1"],["Grid · Collision","Q","C"],
        ["Undo · Redo","Ctrl Z","Ctrl Y"],["Save · Cancel stroke","Ctrl S","Esc"]
    ];
    dialog("Orange 64 Map Editor",`<p>Terrain brushes paint the ground and collision of four movement squares at a time. Hover to preview. Variants share the same collision. Height, buildings and event markers are separate.</p>
        ${keys.map(([label,...ks])=>`<div class="row">${label}<span class="grow"></span>${ks.map(k=>`<kbd>${k}</kbd>`).join("")}</div>`).join("")}
        <h4>Navigate</h4><p>Scroll to zoom at the pointer. Hold Space or the middle button to drag. Right-drag to orbit. Use Alt-click to sample a block or height.</p>
        <p>In Events, Shift-click a door or warp to follow it. Click the ground on a faded neighbor to open it.</p>
        <h4>Build</h4><p>Save writes to the source tree with backups. After a block or height edit, use File → Bake district before building the game. Rooms with fixed models support marker edits only. The 3D view uses simplified scenery.</p>
        <p class="quiet">${esc(catalog.root)}</p>`);
}
async function action(what) {
    if(what==="help") return help();
    if(what==="left"||what==="right") {
        document.body.classList.toggle("no-"+what);return;
    }
    if(!page||working||drag||loading)return;
    switch(what) {
        case "save":return persist(true);
        case "check":return persist(false);
        case "bake":return bake();
        case "log":return dialog("Bake log",logView());
        case "reload":
            if(!page.dirty || await dialog("Reload "+page.d.name+"?","<p>Discard unsaved edits and read the source again?</p>","Reload",true))
                await openMap(page.d.id,true);
            break;
        case "export":exportFile();break;
        case "import":$("importFile").click();break;
        case "undo":case "redo":historyStep(what==="undo");break;
        case "fit":view.fit();hover=null;redraw();break;
        case "zoomIn":zoom(1.25);break;
        case "zoomOut":zoom(.8);break;
        case "resetZoom":zoom(1/view.scale);break;
    }
}
function toggleLayer(key) {
    display[key]=!display[key];
    if(key==="neighbors")loadNeighbors(page);
    showTools();legend();redraw();
}
function menu(open) {
    $("fileMenu").hidden=!open;
    $("file").setAttribute("aria-expanded",String(open));
}
document.addEventListener("click",e=>{
    const b=e.target.closest("button");
    if(b===$("file"))return menu($("fileMenu").hidden);
    menu(false);
    if(!b||b.disabled||drag||working)return;
    const d=b.dataset;
    if(d.action) action(d.action);
    else if(d.open)openMap(d.open);
    else if(d.close)closeMap(d.close);
    else if(d.set){group=d.set;$("filter").value="";showBrowser(true);}
    else if(d.tool)setTool(d.tool);
    else if(d.mode)setTool(d.mode==="blocks"?"paint":d.mode);
    else if(d.layer)toggleLayer(d.layer);
    else if(d.block!=null)pickBrush(stamp(+d.block));
    else if(d.marker){setTool("events");select(page.d.events.find(v=>v.id===d.marker),true);}
});
for (const key of ["help","save","undo","redo","check"])$(key).dataset.action=key;
$("job").dataset.action="log";
on("north","click",()=>{view.camera={yaw:0};redraw();});
on("filter","input",()=>showBrowser());
on("filter","keydown",e=>{if(e.key==="Enter")$("maps").querySelector("button")?.click();});
on("importFile","change",e=>{importFile(e.target.files[0]);e.target.value="";});
$("tabs").addEventListener("wheel",e=>{$("tabs").scrollLeft+=e.deltaY;});
window.addEventListener("keydown",e=>{
    if($("popup").open)return;
    const k=e.key.toLowerCase();
    if (k==="escape"){menu(false);finish(true);return;}
    if (e.target.matches("input,select,textarea")&&!(k==="s"&&(e.ctrlKey||e.metaKey)))return;
    if(e.ctrlKey||e.metaKey) {
        const what=({s:"save",z:e.shiftKey?"redo":"undo",y:"redo"})[k];
        if(what) {e.preventDefault(); if(!e.repeat)action(what);}
        return;
    }
    if(e.key==="Alt" && !drag){sampling=true;redraw();}
    if(!page || loading || working || e.altKey)return;
    if(k===" " && !e.target.matches("button:focus-visible")) {
        e.preventDefault();space=true;cursor();redraw();return;
    }
    if(drag)return;
    if(k==="q"||k==="c")toggleLayer(k==="q"?"grid":"collision");
    else {
        const a=({"?":"help",f:"fit","1":"resetZoom","+":"zoomIn","=":"zoomIn","-":"zoomOut"})[k];
        if(a)action(a);
        else {
            const key=Object.keys(brushes).find(t=>brushes[t][2].toLowerCase()===k);
            if(key)setTool(key);
        }
    }
});
window.addEventListener("keyup",e=>{
    if(e.key==="Alt") { sampling=false;redraw(); }
    if(e.key===" ") { space=false;if(page)cursor();redraw(); }
});
window.addEventListener("blur",()=>{space=false;sampling=false;hover=null;finish(true);if(page)cursor();redraw();});
window.addEventListener("beforeunload",e=>{
    if(working || baking || drag?.before || [...tabs.values()].some(t=>t.dirty)) {
        e.preventDefault();e.returnValue="";
    }
});
async function start() {
    if(innerWidth<=920)document.body.classList.add("no-left");
    if(innerWidth<=730)document.body.classList.add("no-right");
    try {
        view=new View3D($("orbit"));
        catalog=await api("catalog");
        catalog.maps.forEach(m=>directory.set(m.id,m));
        const id=new URL(location.href).searchParams.get("map");
        await openMap(directory.has(id)?id:"VALENCIA");
        await pollBake();
    } catch(e) { $("busy").hidden=false;$("busy").textContent=e.message; }
}
start();
