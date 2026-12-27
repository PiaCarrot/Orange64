// Orthographic map editor. One scene unit is one movement square (two
// field units). Public x/y positions are in map blocks and CSS pixels.
const terrainColors = {
    '#': '#963c53', '.': '#7fda98', g: '#47bf84', '=': '#d6deed', ':': '#fbd180',
    '~': '#319adb', ',': '#8fdada', w: '#474bbe', c: '#e8ae47', W: '#468553',
    '>': '#ff9654', v: '#ff9654', ']': '#ff9654', '[': '#ff9654', V: '#ff9654',
    r: '#c79664', C: '#c79664', s: '#effaff', u: '#242238', I: '#b4edff',
    F: '#57ceff', d: '#e25965', '^': '#e25965', l: '#fdd363', D: '#fdd363',
    H: '#fdd363', L: '#fdd363', R: '#fdd363', S: '#fdd363', U: '#fdd363',
    i: '#5d85ea', j: '#5d85ea', t: '#b48ce6', T: '#b48ce6', o: '#aa7d7b',
    h: '#ed7999', a: '#9b99bc', p: '#28b5ae'
};

export function collisionColor(map, key) {
    if (key === 'T' && map.legend?.T === 'Headbutt tree') return terrainColors.W;
    return map.cellInfo?.[key]?.color || terrainColors[key] || '#adbad0';
}

export function eventColor(event) {
    if (event.trainer) return '#ff745d';
    switch (event.type) {
        case 'WARP': case 'DOOR': case 'LANDING': return '#ffd45b';
        case 'ITEM': case 'TM': case 'BURIED': case 'SHELL': return '#40dfed';
        case 'TRAINER': return '#ff745d';
        case 'LOCAL': case 'NPC': return '#5ce19b';
        default: return '#b992ff';
    }
}

const clamp = (v, lo, hi) => Math.min(hi, Math.max(lo, v));
const rgb = str => parseInt(str.slice(1), 16);
const TAU = Math.PI * 2;
const OVERVIEW = .92;
const STRIDE = 10;
const DAY = 0, VERTEX = 1, PIN = 2, ACTIVE_PIN = 3, TARGET = 4;
const WATER = -1, PLANK = -2, GLASS = -3, TILE = -4, ROOF = -5;

function seed(x, z) {
    let v = Math.imul(x + 91, 2654435761) ^ Math.imul(z + 53, 1597334677);
    v = Math.imul(v ^ (v >>> 15), 2246822519);
    return (v ^ (v >>> 13)) >>> 0;
}

function mix(a, b, t) {
    const channel = i => Math.round(((a >> i) & 255) * (1-t) + ((b >> i) & 255) * t);
    return channel(16) << 16 | channel(8) << 8 | channel(0);
}

const vertexSource = `#version 300 es
layout(location=0) in vec3 position;
layout(location=1) in vec4 paint;
layout(location=2) in vec3 material;
layout(location=3) in vec4 offset;
layout(location=4) in vec4 shape;
uniform mat4 camera;
uniform vec3 shift;
uniform float bias, size, screenHeight;
uniform int marker;
out vec4 color;
out vec3 uv;
out vec2 plane;
void main(){
  if(marker<0){
    vec2 xy=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
    gl_Position=vec4(xy*2.-1.,0.,1.); return;
  }
  vec3 p=position*shape.xyz;
  float c=cos(offset.w),s=sin(offset.w);
  p.xz=mat2(c,-s,s,c)*p.xz;
  p+=offset.xyz+shift;
  gl_Position=camera*vec4(p,1.);
  gl_Position.z-=bias;
  gl_PointSize=size;
  if(marker==2||marker==3)gl_Position.y+=.80*size/screenHeight;
  color=vec4(paint.rgb*shape.w,paint.a); uv=material; plane=p.xz;
}
`;

const fragmentSource = `#version 300 es
precision highp float;
precision highp int;
in vec4 color;
in vec3 uv;
in vec2 plane;
uniform vec2 resolution;
uniform sampler2D tiles;
uniform float fade, opacity;
uniform int marker;
out vec4 outColor;
void main(){
  if(marker<0){
    vec2 q=gl_FragCoord.xy/resolution-.5;
    outColor=vec4(mix(vec3(.132,.245,.305),vec3(.055,.108,.168),min(dot(q,q)*2.1+.15-q.y*.23,1.)),1.);
    return;
  }
  vec3 ink=color.rgb;
  if(marker>0){
    bool pin=marker==2||marker==3;
    vec2 d=gl_PointCoord-vec2(.5,pin?.36:.5);
    float dist=length(d);
    float r=pin?.335:.47;
    float edge=dist-r;
    if(pin&&d.y>.06)edge=min(edge,abs(d.x)-(.55-d.y)*.52);
    float aa=max(.002,fwidth(edge));
    if(edge>aa)discard;
    vec3 rim=marker>=3?vec3(1.):vec3(.06,.12,.2);
    ink=mix(ink,rim,smoothstep(-.076-aa,-.076,edge));
    if(pin)ink=mix(vec3(.055,.12,.18),ink,smoothstep(.086,.086+aa,dist));
    outColor=vec4(ink,color.a*(1.-smoothstep(-aa,aa,edge))); return;
  }
  if(uv.z>0.)ink=mix(ink,texture(tiles,uv.xy).rgb,uv.z);
  if(uv.z<-.5&&uv.z>-1.5){
    float phase=plane.y*6.+.19*sin(plane.x*3.+plane.y*1.2);
    float dash=sin(plane.x*3.+floor(phase)*41.)+.35*sin(plane.x*7.);
    float ripple=1.-smoothstep(.025,.06+min(fwidth(phase),.38),abs(fract(phase)-.5));
    ink+=vec3(.34,.31,.20)*ripple*smoothstep(.52,1.25,dash)*max(0.,1.-fwidth(phase));
  } else if(uv.z< -1.5&&uv.z> -2.5){
    vec2 q=plane*vec2(.42,2.05); q.x+=mod(floor(q.y),2.)*.51;
    vec2 m=smoothstep(vec2(0.),max(fwidth(q),vec2(.012)),abs(fract(q+.5)-.5));
    ink*=.80+.20*m.x*m.y+.035*sin(floor(q.y)*7.5);
  } else if(uv.z< -2.5&&uv.z> -3.5){
    vec2 edge=abs(fract(uv.xy)-.5);
    float trim=max(smoothstep(.33,.45,edge.x),smoothstep(.28,.41,edge.y));
    ink=mix(ink+vec3(.08,.10,.10)*step(.65,fract(uv.x*.6+uv.y*.23)),vec3(.78,.85,.86),trim*.87);
  } else if(uv.z< -3.5&&uv.z> -4.5){
    vec2 q=plane*2.;
    vec2 m=smoothstep(vec2(0.),max(fwidth(q),vec2(.012)),abs(fract(q+.5)-.5));
    ink*=.86+.14*m.x*m.y;
  } else if(uv.z< -4.5){
    vec2 q=uv.xy;
    q.x+=.5*mod(floor(q.y),2.);
    float flank=abs(fract(q.x)-.5);
    float tile=fract(q.y)-.16*flank*flank;
    float edge=smoothstep(.0,.09,tile);
    float detail=1.-smoothstep(.5,1.2,fwidth(uv.x)+fwidth(uv.y));
    ink*=1.+detail*(.065*cos(q.x*6.28318)-.16*(1.-edge));
  }
  outColor=vec4(mix(ink,vec3(.09,.17,.23),fade),color.a*opacity);
}
`;

function program(gl) {
    const p = gl.createProgram();
    for (const [type, text] of [[gl.VERTEX_SHADER, vertexSource], [gl.FRAGMENT_SHADER, fragmentSource]]) {
        const s = gl.createShader(type);
        gl.shaderSource(s, text);
        gl.compileShader(s);
        if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s));
        gl.attachShader(p, s);
        gl.deleteShader(s);
    }
    gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(p));
    return p;
}

// Most triangles belong to repeated objects. Instance them once per design,
// even when the visible maps span different terrain palettes.
class Mesh {
    constructor(capacity = 256) {
        this.data = new Float32Array(capacity * STRIDE);
        this.count = 0;
    }
    point(p, color, light = 1, u = 0, v = 0, mode = 0, alpha = 1) {
        const i = this.count++ * STRIDE;
        if (i === this.data.length) {
            const old = this.data;
            this.data = new Float32Array(old.length * 2);
            this.data.set(old);
        }
        const d = this.data;
        d[i] = p[0]; d[i+1] = p[1]; d[i+2] = p[2];
        d[i+3] = (color >> 16) * light / 255;
        d[i+4] = ((color >> 8) & 255) * light / 255;
        d[i+5] = (color & 255) * light / 255;
        d[i+6] = alpha; d[i+7] = u; d[i+8] = v; d[i+9] = mode;
    }
    tri(a,b,c,color,k=1) {
        this.point(a,color,k); this.point(b,color,k); this.point(c,color,k);
    }
    face(a,b,c,d,color,k=1) {
        this.tri(a,b,c,color,k); this.tri(a,c,d,color,k);
    }
    // NW, NE, SW, SE. Match the game's NW-to-SE terrain diagonal.
    surface(p, color, light=1, mode=0, alpha=1, u=0, v=0, w=1, h=1) {
        const [a,b,c,d] = p;
        this.point(a,color,light,u,v,mode,alpha);
        this.point(b,color,light,u+w,v,mode,alpha);
        this.point(d,color,light,u+w,v+h,mode,alpha);
        this.point(a,color,light,u,v,mode,alpha);
        this.point(d,color,light,u+w,v+h,mode,alpha);
        this.point(c,color,light,u,v+h,mode,alpha);
    }
    line(a,b,color,opacity=1) {
        this.point(a,color,1,0,0,0,opacity); this.point(b,color,1,0,0,0,opacity);
    }
    box(x,y,z,w,h,d,c, windows=0) {
        const l=x-w/2,r=x+w/2,n=z-d/2,s=z+d/2,t=y+h;
        const a=[l,y,n],b=[r,y,n],e=[r,y,s],f=[l,y,s];
        const A=[l,t,n],B=[r,t,n],E=[r,t,s],F=[l,t,s];
        this.face(A,B,E,F,c,1.09);
        if (!windows) {
            this.face(a,b,B,A,c,.89); this.face(b,e,E,B,c,.70);
            this.face(e,f,F,E,c,.82); this.face(f,a,A,F,c,.98);
        } else {
            const across = Math.max(2,Math.round(w*2)), along = Math.max(2,Math.round(d*2));
            this.surface([a,b,A,B],c,.9,GLASS,1,0,0,across,windows);
            this.surface([b,e,B,E],c,.73,GLASS,1,0,0,along,windows);
            this.surface([e,f,E,F],c,.84,GLASS,1,0,0,across,windows);
            this.surface([f,a,F,A],c,1,GLASS,1,0,0,along,windows);
        }
    }
    ring(x,y,z,r,h,top,color,n=7,skew=1,angle=.23) {
        const edge = (i,up) => {
            const a=angle+i*TAU/n, radius=up?top:r;
            return [x+Math.cos(a)*radius,y+(up?h:0),z+Math.sin(a)*radius*skew];
        };
        let a=edge(0,false), b=edge(0,true);
        for (let i=1; i<=n; i++) {
            const u=edge(i,false), v=edge(i,true);
            const k=.84-.15*Math.cos(angle+(i-.5)*TAU/n-.35);
            if (r) this.tri(a,u,v,color,k);
            if (top) {
                this.tri(a,v,b,color,k);
                if (i>1 && i<n) this.tri(edge(0,true),b,v,color,1.06);
            }
            a=u; b=v;
        }
    }
    shadow(x,z,r,ratio=.73,y=.013) {
        const center=[x,y,z];
        const at=i=>[x+Math.cos(i*TAU/9)*r,y,z+Math.sin(i*TAU/9)*r*ratio];
        let last = at(0);
        for (let i=1;i<=9;i++) {
            const next=at(i);
            for (const p of [last,next,center]) this.point(p,0x133638,1,0,0,0,.26);
            last=next;
        }
    }
}

function bounds(canvas) {
    const rect=canvas.getBoundingClientRect();
    return [Math.max(1,rect.width || canvas.clientWidth),Math.max(1,rect.height || canvas.clientHeight)];
}

function project(frame,p) {
    const {x,y,z,c,s,cs,sn,w,h,k}=frame;
    const dx=p[0]-x, dy=p[1]-y, dz=p[2]-z;
    const depth=dx*s+dz*c;
    return [w*.5+(dx*c-dz*s)*k,h*.5+(depth*sn-dy*cs)*k,depth*cs+dy*sn];
}

function projectMesh(frame,land) {
    const count=land.faces.length;
    const out=new Float32Array((count+land.links.length)*12);
    const {x,y,z,c,s,cs,sn,w,h,k}=frame;
    for (let i=0;i<count+land.links.length;i++) {
        const p=i<count?land.faces[i]:land.links[i-count].p;
        for (let j=0;j<4;j++) {
            const q=p[j],t=i*12+j*3;
            const X=q[0]-x,Y=q[1]-y,Z=q[2]-z,D=X*s+Z*c;
            out[t]=w*.5+(X*c-Z*s)*k;
            out[t+1]=h*.5+(D*sn-Y*cs)*k;
            out[t+2]=D*cs+Y*sn;
        }
    }
    return out;
}

// Barycentric coordinates give logical block positions on compressed banks
// as well as unshifted squares. Use the nearest visible face at an overlap.
function intersect(land,mesh,x,y) {
    let best=-Infinity,result=null;
    for (let i=0;i<mesh.length;i+=12) {
        if (x<Math.min(mesh[i],mesh[i+3],mesh[i+6],mesh[i+9]) ||
            x>Math.max(mesh[i],mesh[i+3],mesh[i+6],mesh[i+9]) ||
            y<Math.min(mesh[i+1],mesh[i+4],mesh[i+7],mesh[i+10]) ||
            y>Math.max(mesh[i+1],mesh[i+4],mesh[i+7],mesh[i+10])) continue;
        const px=x-mesh[i],py=y-mesh[i+1],dx=mesh[i+9]-mesh[i],dy=mesh[i+10]-mesh[i+1];
        for (const corner of [3,6]) {
            const ax=mesh[i+corner]-mesh[i],ay=mesh[i+corner+1]-mesh[i+1];
            const det=ax*dy-ay*dx;
            if (Math.abs(det)<1e-8) continue;
            const a=(px*dy-py*dx)/det,b=(py*ax-px*ay)/det;
            if (a< -1e-6 || b< -1e-6 || a+b>1.000001) continue;
            const depth=mesh[i+2]*(1-a-b) + a*mesh[i+corner+2] + b*mesh[i+11];
            if (depth<=best) continue;
            best=depth;
            let u=corner===3?a+b:b,v=corner===3?b:a+b;
            const n=i/12;
            let cx=n%land.w, cz=Math.floor(n/land.w);
            if (n>=land.faces.length) {
                const cliff=land.links[n-land.faces.length];
                cx=cliff.x; cz=cliff.z;
                const p=cliff.p,side=p[0][1]+p[1][1]>p[2][1]+p[3][1]?0:1;
                if (cliff.horizontal) v=side;
                else { v=u; u=side; }
            }
            result={x:(cx+clamp(u,.000001,.999999))/2, y:(cz+clamp(v,.000001,.999999))/2};
        }
    }
    return result;
}

export class View3D {
    constructor(canvas,{transparent=false}={}) {
        this.canvas=canvas;
        this.gl=canvas.getContext('webgl2',{alpha:transparent, antialias:true, depth:true, stencil:false});
        if (!this.gl) throw new Error('The terrain view needs WebGL 2.');
        this.state={x:0,y:0,yaw:0,pitch:OVERVIEW,scale:1};
        this.neighbors=[];
        this.lastOptions={};
        this.lost=false;
        this.init();
        canvas.addEventListener('webglcontextlost',event=>{
            event.preventDefault();
            this.lost=true;
        });
        canvas.addEventListener('webglcontextrestored',()=>{
            this.lost=false;
            this.init();
            if (this.land) {
                this.upload(this.land);
                for (const n of this.neighbors) this.upload(n.land);
                this.draw(this.lastOptions);
            }
        });
    }

    init() {
        const gl=this.gl;
        this.shader=program(gl);
        this.models=new Map();
        this.textures=new WeakMap();
        this.uniform={};
        for (const key of ['shift','camera','marker','size','bias','screenHeight','resolution','fade','opacity'])
            this.uniform[key]=gl.getUniformLocation(this.shader,key);
        this.solid=gl.createTexture();
        gl.bindTexture(gl.TEXTURE_2D,this.solid);
        gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,1,1,0,gl.RGBA,gl.UNSIGNED_BYTE,new Uint8Array([255,255,255,255]));
        gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.NEAREST);
        gl.enable(gl.BLEND);
        gl.blendFunc(gl.SRC_ALPHA,gl.ONE_MINUS_SRC_ALPHA);
        gl.depthFunc(gl.LEQUAL);
        this.dynamic={buffer:gl.createBuffer(),count:0};
        this.scratch=new Mesh(128);
    }

    get camera() { return {...this.state}; }
    set camera(v) {
        if (!v) return;
        const next={...this.state};
        for (const k of Object.keys(next)) if (Number.isFinite(v[k])) next[k]=v[k];
        next.scale=clamp(next.scale,.12,32);
        next.pitch=clamp(next.pitch,.29,Math.PI/2);
        next.yaw%=TAU;
        this.state=next;
        this.hit=null;
    }
    get scale() { return this.state.scale; }
    fit() {
        if (!this.land) return;
        this.camera={x:this.land.w*.25,y:this.land.h*.25,yaw:0,pitch:OVERVIEW,scale:1};
    }
    frame() {
        const a=this.land,d=this.state;
        const [w,h]=bounds(this.canvas);
        const sn=Math.sin(d.pitch),cs=Math.cos(d.pitch),s=Math.sin(d.yaw),c=Math.cos(d.yaw);
        const k=.91*d.scale*Math.min(w/(a.w+.6),h/((a.h+.6)*Math.sin(OVERVIEW)+
                       (a.top-a.bottom)*Math.cos(OVERVIEW)));
        const x=2*d.x,z=2*d.y,y=(a.top+a.bottom)*.5;
        const sx=2*k/w,sy=-2*k/h,sz=-1/512;
        const matrix=new Float32Array([
            c*sx, sn*s*sy, cs*s*sz, 0,
            0, -cs*sy, sn*sz, 0,
            -s*sx, sn*c*sy, cs*c*sz, 0,
            (-x*c+z*s)*sx, (cs*y-sn*(x*s+z*c))*sy, (-sn*y-cs*(x*s+z*c))*sz, 1
        ]);
        return {x,y,z,c,s,cs,sn,w,h,k,matrix};
    }
    pan(dx,dy) {
        if (!this.land) return;
        const f=this.frame();
        this.camera={x:this.state.x-(f.c*dx+f.s*dy/f.sn)/(2*f.k),
                     y:this.state.y-(-f.s*dx+f.c*dy/f.sn)/(2*f.k)};
    }
    orbit(dx,dy) {
        this.camera={yaw:this.state.yaw-dx*.008, pitch:this.state.pitch+dy*.007};
    }
    zoom(factor,x,y) {
        if (!this.land || !Number.isFinite(factor) || factor<=0) return;
        const f=this.frame(), old=this.scale;
        this.camera={scale:old*factor};
        const amount=1-this.scale/old;
        this.pan(((x??f.w/2)-f.w/2)*amount,((y??f.h/2)-f.h/2)*amount);
    }
    pick(x,y) {
        if (!this.land || !Number.isFinite(x+y)) return null;
        const f=this.frame(),a=this.land;
        if (x<0 || x>f.w || y<0 || y>f.h) return null;
        if (!this.hit || this.hit.w!==f.w || this.hit.h!==f.h)
            this.hit={w:f.w,h:f.h,mesh:projectMesh(f,a)};
        const opts=this.lastOptions;
        if (opts.events && !opts.heights && opts.brush==null && !opts.rect) {
            let nearest=Infinity,point;
            for (const m of a.markers) {
                const [px,py]=project(f,m.p),n=pinSize(f,m.event.id===opts.selected);
                const d=Math.hypot(x-px,y-py+.54*n);
                if (d<.38*n && d<nearest) { nearest=d; point=m.event; }
            }
            if (point) return {x:(point.x+.5)/2, y:(point.y+.5)/2};
        }
        return intersect(a,this.hit.mesh,x,y);
    }

    // The live map owns the brush. Only test neighboring terrain on a
    // click outside that map, with the same offset used by drawPatch.
    pickNeighbor(x,y) {
        if (!this.neighbors.length || !Number.isFinite(x+y)) return null;
        const f=this.frame();
        for (const {land,dx,dy} of this.neighbors) {
            const local={...f,x:f.x-2*dx,z:f.z-2*dy};
            if (intersect(land,projectMesh(local,land),x,y)) return land.map.id;
        }
        return null;
    }
    buffer(data,stride=STRIDE) {
        const gl=this.gl;
        const buffer=gl.createBuffer();
        gl.bindBuffer(gl.ARRAY_BUFFER,buffer);
        gl.bufferData(gl.ARRAY_BUFFER,data,gl.STATIC_DRAW);
        return {buffer,count:data.length/stride};
    }
    texture(image) {
        if (!image) return this.solid;
        if (this.textures.has(image)) return this.textures.get(image);
        const gl=this.gl,t=gl.createTexture();
        gl.bindTexture(gl.TEXTURE_2D,t);
        gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.NEAREST_MIPMAP_LINEAR);
        gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.NEAREST);
        gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_S,gl.CLAMP_TO_EDGE);
        gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_WRAP_T,gl.CLAMP_TO_EDGE);
        gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,gl.RGBA,gl.UNSIGNED_BYTE,image);
        gl.generateMipmap(gl.TEXTURE_2D);
        this.textures.set(image,t);
        return t;
    }
    upload(a) {
        a.gpu=[];
        a.texture=this.texture(a.image);
        const store=(name,data,stride)=>{
            const b=this.buffer(data,stride);
            a[name]=b;
            a.gpu.push(b.buffer);
        };
        a.draws=[];
        for (const mesh of ['ground','grid','minor','outline','nodes','details','cover','pins','models']) {
            if (a.map.miniature && !['ground','models','outline','details'].includes(mesh))continue;
            const m=a[mesh];
            if (m) store(mesh+'Buffer',m.data.subarray(0,m.count*STRIDE),STRIDE);
        }
        for (const [type,placements] of a.instances) {
            if (!this.models.has(type)) {
                const model=design(type);
                this.models.set(type,this.buffer(model.data.subarray(0,model.count*STRIDE)));
            }
            const list=this.buffer(new Float32Array(placements),8);
            a.gpu.push(list.buffer);
            a.draws.push([this.models.get(type),list]);
        }
    }
    release(a) {
        if (a && !this.lost) for (const b of a.gpu) this.gl.deleteBuffer(b);
    }
    setMap(map,image,neighbors=[]) {
        const first=!this.land;
        const make=(m,t)=>{
            const a=new Landscape(m,t);
            a.top=Math.max(a.visualTop || -Infinity,a.high+(m.indoor?1.8:2.35));
            if (!this.lost) this.upload(a);
            return a;
        };
        const next=make(map,image);
        this.release(this.land);
        this.land=next;
        const older=this.neighbors.slice();
        this.neighbors=neighbors.map(({map:m,image:t,dx,dy})=>{
            const j=older.findIndex(n=>n.land.map===m && n.land.image===t);
            return {land:j<0?make(m,t):older.splice(j,1)[0].land,dx,dy};
        });
        for (const n of older) this.release(n.land);
        this.hit=null;
        if (first) this.fit();
    }
    submit(b,mode=this.gl.TRIANGLES,bias=0,marker=DAY,size=1,instances=null) {
        if (!b?.count) return;
        const g=this.gl,u=this.uniform;
        g.uniform1f(u.bias,bias);
        g.uniform1i(u.marker,marker);
        g.uniform1f(u.size,size*this.dpr);
        g.bindBuffer(g.ARRAY_BUFFER,b.buffer);
        g.vertexAttribPointer(0,3,g.FLOAT,false,STRIDE*4,0);
        g.vertexAttribPointer(1,4,g.FLOAT,false,STRIDE*4,12);
        g.vertexAttribPointer(2,3,g.FLOAT,false,STRIDE*4,28);
        if (!instances) {
            g.drawArrays(mode,0,b.count);
            return;
        }
        g.bindBuffer(g.ARRAY_BUFFER,instances.buffer);
        for (let i=3;i<=4;i++) {
            g.enableVertexAttribArray(i);
            g.vertexAttribPointer(i,4,g.FLOAT,false,32,(i-3)*16);
            g.vertexAttribDivisor(i,1);
        }
        g.drawArraysInstanced(mode,0,b.count,instances.count);
        for (let i=3;i<=4;i++) {
            g.disableVertexAttribArray(i);
            g.vertexAttribDivisor(i,0);
        }
    }
    stream(mode,bias,marker=DAY,size=1) {
        const m=this.scratch;
        if (!m.count) return;
        const g=this.gl,b=this.dynamic;
        g.bindBuffer(g.ARRAY_BUFFER,b.buffer);
        g.bufferData(g.ARRAY_BUFFER,m.data.subarray(0,m.count*STRIDE),g.DYNAMIC_DRAW);
        b.count=m.count; m.count=0;
        this.submit(b,mode,bias,marker,size);
    }
    draw(options={}) {
        this.lastOptions=options;
        if (!this.land || this.lost) return;
        const f=this.frame(),g=this.gl,u=this.uniform;
        this.dpr=clamp(window.devicePixelRatio||1,1,2);
        const w=Math.round(f.w*this.dpr),h=Math.round(f.h*this.dpr);
        if (this.canvas.width!==w || this.canvas.height!==h) {
            this.canvas.width=w; this.canvas.height=h;
        }
        g.viewport(0,0,w,h);
        g.useProgram(this.shader);
        g.uniform2f(u.resolution,w,h);
        g.uniform1f(u.screenHeight,h);
        g.uniformMatrix4fv(u.camera,false,f.matrix);
        g.uniform1f(u.opacity,1);
        g.uniform1i(u.marker,-1);
        g.clear(g.DEPTH_BUFFER_BIT);
        g.disable(g.DEPTH_TEST);
        g.bindTexture(g.TEXTURE_2D,this.solid);
        for (let i=0;i<3;i++) g.disableVertexAttribArray(i);
        g.drawArrays(g.TRIANGLES,0,3);
        g.enable(g.DEPTH_TEST);
        for (let i=0;i<3;i++) g.enableVertexAttribArray(i);
        g.vertexAttrib4f(3,0,0,0,0);
        g.vertexAttrib4f(4,1,1,1,1);
        for (const n of this.neighbors) this.drawPatch(n.land,n.dx,n.dy,f,options,true);
        this.drawPatch(this.land,0,0,f,options,false);
        this.overlay(f,options);
    }
    drawPatch(a,x,z,f,opts,adjacent) {
        const g=this.gl,u=this.uniform;
        g.uniform3f(u.shift,2*x,0,2*z);
        g.uniform1f(u.fade,adjacent?.52:0);
        g.bindTexture(g.TEXTURE_2D,a.texture);
        this.submit(a.groundBuffer);
        this.submit(a.detailsBuffer,g.LINES,.000025);
        if (!adjacent) {
            if (opts.collision) this.submit(a.coverBuffer,g.TRIANGLES,.000033);
            if (opts.grid || opts.heights) {
                if (f.k>11 || opts.heights) this.submit(a.minorBuffer,g.LINES,.000056);
                this.submit(a.gridBuffer,g.LINES,.00006);
            }
            this.submit(a.outlineBuffer,g.LINES,.00008);
        }
        if (!opts.heights && !opts.collision) {
            this.submit(a.modelsBuffer);
            for (const [model,list] of a.draws) this.submit(model,g.TRIANGLES,0,DAY,1,list);
        }
    }
    overlay(f,opts) {
        const a=this.land,g=this.gl,m=this.scratch;
        const {hover,rect,selected,brush,heights,events}=opts;
        g.disable(g.DEPTH_TEST);
        if (heights) {
            const r=clamp(f.k*.24,3,9);
            this.submit(a.nodesBuffer,g.POINTS,0,VERTEX,r);
            if (hover) {
                const x=clamp(Math.round(2*hover.x),0,a.w), z=clamp(Math.round(2*hover.y),0,a.h);
                const i=x+z*(a.w+1);
                m.point(a.handles[i],a.map.heightLocked?.includes(i)?0xff705a:0xffcc45);
                this.stream(g.POINTS,0,TARGET,Math.max(10,r+4));
            }
        } else if (hover || rect) {
            const x0=rect?Math.min(rect.x,rect.x2):Math.floor(hover.x);
            const z0=rect?Math.min(rect.y,rect.y2):Math.floor(hover.y);
            const x1=Math.min(a.map.w-1,rect?Math.max(rect.x,rect.x2):x0+(brush?.w||1)-1);
            const z1=Math.min(a.map.h-1,rect?Math.max(rect.y,rect.y2):z0+(brush?.h||1)-1);
            for (let by=z0;by<=z1;by++) for (let bx=x0;bx<=x1;bx++) {
                const index=by*a.map.w+bx;
                const id=brush?.blocks[((by-z0)%brush.h)*brush.w+(bx-x0)%brush.w];
                const fill=a.palette[id];
                const blocked=brush && (a.protected.has(index) ||
                    a.palette[a.map.blocks[index]]?.paintable===false || fill?.paintable===false);
                for(let z=2*by;z<2*by+2;z++) for(let x=2*bx;x<2*bx+2;x++) {
                    const p=a.at(x,z);
                    if (!p) continue;
                    if (blocked) m.surface(p,0xff715b,1,0,.38);
                    else m.surface(p,0xffe18b,1,0,fill ? .09 : .23);
                }
            }
            this.stream(g.TRIANGLES,0);
            const edge=(p,i,j)=>{ if (p) m.line(p[i],p[j],0xfff6bc); };
            for (let x=2*x0;x<2*x1+2;x++) {
                edge(a.at(x,2*z0),0,1); edge(a.at(x,2*z1+1),2,3);
            }
            for (let z=2*z0;z<2*z1+2;z++) {
                edge(a.at(2*x0,z),0,2); edge(a.at(2*x1+1,z),1,3);
            }
            this.stream(g.LINES,0);
        }
        if (events) {
            this.submit(a.pinsBuffer,g.POINTS,0,PIN,pinSize(f,false));
            const focused=a.markers.find(v=>v.event.id===selected);
            if (focused) {
                m.point(focused.p,rgb(eventColor(focused.event)));
                this.stream(g.POINTS,0,ACTIVE_PIN,pinSize(f,true));
            }
        }
    }
}

// Reuse a single offscreen WebGL renderer for the whole inspector. Each
// miniature is a real patch of the current landscape, with its four movement
// squares, surface shader and automatic scenery. A brush never copies a
// building, marker, fixed prop or elevation from its source.
export class TerrainPreviews extends View3D {
    constructor() {
        super(document.createElement("canvas"), {transparent:true});
        this.dpr=1;
        this.shapes=new Map();
    }
    bind(map,image) {
        if (map===this.source && this.sheet) return;
        const all=map.palette.map(p=>({w:1,h:1,blocks:[p.id]}));
        const sheet=this.renderSheet(map,image,all,120);
        this.source=map;
        this.image=image;
        this.positions=new Map(map.palette.map((p,i)=>[p.id,i]));
        this.sheet=sheet;
    }
    paint(canvas,stamp) {
        const single=stamp.blocks.length===1;
        const sheet=single?this.sheet:this.renderSheet(this.source,this.image,[stamp],192);
        const slot=single?this.positions.get(stamp.blocks[0]):0;
        const {size,cols,bitmap}=sheet;
        const pen=canvas.getContext('2d');
        pen.clearRect(0,0,canvas.width,canvas.height);
        pen.imageSmoothingEnabled=true;
        pen.imageSmoothingQuality='high';
        pen.drawImage(bitmap,slot%cols*size,Math.floor(slot/cols)*size,size,size,
            0,0,canvas.width,canvas.height);
    }
    renderSheet(map,image,stamps,size) {
        const cols=Math.ceil(Math.sqrt(stamps.length)), rows=Math.ceil(stamps.length/cols);
        const g=this.gl, u=this.uniform, w=cols*size,h=rows*size;
        this.canvas.width=w;this.canvas.height=h;
        g.useProgram(this.shader);
        g.clearColor(0,0,0,0);
        g.clear(g.DEPTH_BUFFER_BIT|g.COLOR_BUFFER_BIT);
        g.enable(g.DEPTH_TEST);
        g.uniform2f(u.resolution,w,h);
        g.uniform1f(u.screenHeight,h);
        g.uniform1f(u.opacity,1);
        for (let i=0;i<3;i++) g.enableVertexAttribArray(i);
        g.vertexAttrib4f(3,0,0,0,0);
        g.vertexAttrib4f(4,1,1,1,1);
        for (let i=0;i<stamps.length;i++) {
            const {w:width,h:height,blocks}=stamps[i];
            const sample={...map,miniature:true,w:width,h:height,blocks,cells:[],caveStyle:map.cells.includes("a"),
                heights:Array((2*width+1)*(2*height+1)).fill(0),
                heightEdits:[],heightLocked:[],cuts:[],shifts:[],events:[],seats:[]};
            const a=new Landscape(sample,image);
            this.upload(a);
            try {
                g.viewport((i%cols)*size,(rows-1-Math.floor(i/cols))*size,size,size);
                g.uniformMatrix4fv(u.camera,false,this.projection(a));
                this.drawPatch(a,0,0,null,{},false);
            } finally { this.release(a); }
        }
        // A single GPU readback per palette. Every button samples this atlas.
        const bitmap=document.createElement("canvas");
        bitmap.width=w;bitmap.height=h;
        bitmap.getContext('2d').drawImage(this.canvas,0,0);
        return {bitmap,size,cols};
    }
    projection(a) {
        // Fit the actual vertices, including treetops and overhanging rocks.
        const yaw=.48,pitch=.69,c=Math.cos(yaw),s=Math.sin(yaw),sn=Math.sin(pitch),cs=Math.cos(pitch);
        let left=Infinity,right=-Infinity,low=Infinity,high=-Infinity;
        function measure(shape,placements=[0,0,0,0,1,1,1,1]) {
            const v=shape.data;
            for (let i=0;i<placements.length;i+=8) {
                const co=Math.cos(placements[i+3]),si=Math.sin(placements[i+3]);
                for (let j=0;j<shape.count*STRIDE;j+=STRIDE) {
                    const X=v[j]*placements[i+4],Z=v[j+2]*placements[i+6];
                    const x=placements[i]+X*co+Z*si,z=placements[i+2]+Z*co-X*si;
                    const y=placements[i+1]+v[j+1]*placements[i+5];
                    const u=c*x-s*z,t=cs*y-sn*(s*x+c*z);
                    left=Math.min(left,u);right=Math.max(right,u);
                    low=Math.min(low,t);high=Math.max(high,t);
                }
            }
        }
        measure(a.ground);measure(a.models);
        for(const [type,placements] of a.instances) {
            if(!this.shapes.has(type))this.shapes.set(type,design(type));
            measure(this.shapes.get(type),placements);
        }
        const k=1.82/Math.max(right-left,high-low,.01),d=-1/512;
        return new Float32Array([
            c*k,-s*sn*k,s*cs*d,0, 0,cs*k,sn*d,0, -s*k,-c*sn*k,c*cs*d,0,
            -(left+right)*.5*k,-(low+high)*.5*k,0,1]);
    }
}

function pinSize(f,selected) {
    return clamp(f.k*.78,13,23)+(selected?6:0);
}

const wet = c => !!c && '~iwjhp,F'.includes(c);
const woods = (a,c) => c === 'W' || c === 'T' && a.map.legend?.T === 'Headbutt tree';
const centerY = p => (p[0][1] + p[3][1]) * .5;

function patch(mesh, p, bid, x, z, color, light, mode, alpha) {
    // Each movement square covers one 16px quadrant of the source block.
    const u=((bid&15)*32+(x&1)*16+.35)/512;
    const v=((bid>>4)*32+(z&1)*16+.35)/512;
    mesh.surface(p,color,light,mode,alpha,u,v,15.3/512,15.3/512);
}

function surfaceStyle(a,x,z,c,k,grade) {
    const m = a.map;
    if (m.indoor) {
        const info=m.cellInfo[c];
        if (!info?.walkable || c==='=') {
            if (c==='~') return [0x3bb6c7,WATER];
            if (a.radio) return [mix(0x8295a8,0x94adb7,(x+z)%2*.55),TILE];
            if (a.clinic) return [(x+z)%2 ? 0xc7e8e7 : 0xe8f3ea,TILE];
            if (a.barn) return [mix(0xc4995b,0xe0b978,(k&15)/15),0];
            return [a.shop?0xedd6ab:0xe0ac72, a.shop?TILE:PLANK];
        }
        return [rgb(info.color),0];
    }
    if (wet(c)) {
        if (c==='i' || c==='j') return [0x1974ac,WATER];
        if (c==='p') return [0x30af9d,WATER];
        if (c==='h') return [0x5bcfc4,WATER];
        if (c==='F') return [0x8dedfb,WATER];
        if (c==='w') return [0x2764a2,.62];
        if (a.past) return [0x872966,WATER];
        const shore = a.near(x,z, s => !wet(s));
        const sea = c===',' ? 0x75dbcd : shore ? 0x37c4ce :
            a.cave ? 0x3486b6 : a.snow ? 0x489fc3 : 0x219ec3;
        return [mix(sea,0x177aad,.05*(1+Math.sin(.44*x+.36*z))),WATER];
    }
    if (a.past) return [woods(a,c)?0x80452d:c==='#'?0x613a36:0xab653e, .39];
    if (a.climb) {
        if (c==='=' || c==='S') return [0xbdd8ce,.59];
        return [mix(0x778ca3,0x8ea3b6,(k&7)/7),.37];
    }
    if (c==='I') return [0xb0e8f1,.42];
    if (c==='a') return [a.crystal?0x887ca4:0xa78972,.46];
    if (c==='s' || a.snow && c==='#') return [0xd4e7e6,.29];
    if (a.cave && c==='#') return [a.crystal?0x6b6b96:a.snow?0x85b9d8:0x74575b,.32];
    if (a.city) {
        if (woods(a,c)) return [0x81c570,.08];
        const quay = m.z+z*2 >= 86 && m.x+x*2 >= 150;
        return [quay ? 0xd0a069 : 0xc8d5d8,quay ? PLANK : .38];
    }
    if (woods(a,c) || c==='c') return [a.snow?0xb7cec0:0x659d5d,.075];
    if (c==='g') return [0x6db653,.28];
    if (c==='.') return [a.snow?0xcde8ce:0xa6d966,.21];
    if (c===':') return [0xf4d590,.21];
    if (c==='=') return [a.snow?0xf2e8d6:0xe4c488,.48];
    if (c==='t'||c==='T'||c==='V') return [0x9d8774,.82];
    if ('#or^dC'.includes(c)) {
        const shore = a.near(x,z,wet);
        if (grade>.45) return [0xa28472,.19];
        return [shore ? 0x93a49b : 0x88ac70,.31];
    }
    return [0xd8b780,.62];
}

class Landscape {
    constructor(map,image) {
        this.map=map;
        this.image=image;
        this.w=map.w*2; this.h=map.h*2;
        this.city=map.id==='KINNOW';
        this.climb=map.id==='NAVEL_GYM';
        this.past=map.id.includes('PAST');
        this.crystal=map.id.startsWith('CRYSTAL_');
        this.cave=this.crystal || /^NAVEL_\w*F$/.test(map.id) || (map.caveStyle ?? map.cells.includes('a')) && !map.indoor;
        this.snow=map.id.startsWith('NAVEL') || map.id==='ROUTE58_EAST';
        this.radio=map.id.startsWith('ROOM_RADIO');
        this.clinic=map.id.endsWith('_CENTER') || map.id.includes('LAB') || map.id.includes('POKECENTER');
        this.shop=/MART|SKATE|MAIL|GATE|GYM/.test(map.id);
        this.barn=map.id==='ROOM_RANCH_BARN';
        const w=this.w,h=this.h;
        this.types=Array.from(map.cells);
        this.palette=[];
        for (const p of map.palette || []) this.palette[p.id]=p;
        const editable=map.indoor?new Set(map.paintable):null;
        this.protected=new Set();
        for (let i=0; i<map.blocks.length; i++) {
            if (editable && !editable.has(i)) this.protected.add(i);
            const q=this.palette[map.blocks[i]]?.quads;
            if (!q) continue;
            const t=2*(i%map.w)+2*w*Math.floor(i/map.w);
            this.types[t]=q[0]; this.types[t+1]=q[1]; this.types[t+w]=q[2]; this.types[t+w+1]=q[3];
        }
        this.faces=[];
        this.links=[];
        this.instances=new Map();
        this.occupied=new Set();
        this.low=Infinity; this.high=-Infinity;
        this.ground=new Mesh(6*w*h);
        this.cover=new Mesh(6*w*h);
        this.details=new Mesh();
        this.grid=new Mesh();
        this.minor=new Mesh();
        this.outline=new Mesh();
        this.nodes=new Mesh();
        this.pins=new Mesh();
        this.markers=[];
        this.gpu=[];
        this.build();
        scenery(this);
        for (const e of map.events) {
            const p=this.at(e.x,e.y);
            if (!p) continue;
            const q=[(p[0][0]+p[3][0])*.5, centerY(p)+.05, (p[0][2]+p[3][2])*.5];
            this.markers.push({p:q,event:e});
            this.pins.point(q,rgb(eventColor(e)));
        }
    }
    inside(x,z) { return x>=0 && z>=0 && x<this.w && z<this.h; }
    at(x,z) { return this.inside(x,z) ? this.faces[z*this.w+x] : null; }
    cell(x,z) { return this.inside(x,z) ? this.types[z*this.w+x] : ''; }
    near(x,z,check) {
        return x>0 && check(this.types[z*this.w+x-1]) ||
            x+1<this.w && check(this.types[z*this.w+x+1]) ||
            z>0 && check(this.types[(z-1)*this.w+x]) ||
            z+1<this.h && check(this.types[(z+1)*this.w+x]);
    }
    place(type,x,y,z,sx=1,sy=sx,sz=sx,angle=0,light=1) {
        if (!this.instances.has(type)) this.instances.set(type, []);
        this.instances.get(type).push(x,y,z,angle,sx,sy,sz,light);
    }
    build() {
        const m=this.map,w=this.w,h=this.h,stride=w+1;
        const cuts=new Map((m.cuts || []).map(v=>[v.y*w+v.x,v.heights]));
        const points=m.heights.map((v,i)=>[i%stride,v*.5,Math.floor(i/stride)]);
        for (const t of m.shifts || []) {
            const p=points[t.y*stride+t.x];
            p[0]+=t.dx*.5; p[2]+=t.dz*.5;
        }
        const locks=new Set(m.heightLocked || []);
        const edits=new Set((m.heightEdits || []).map(e=>e[1]*stride+e[0]));
        this.handles=points.map(p=>p.slice());
        for (let z=0;z<h;z++) for (let x=0;x<w;x++) {
            const id=z*w+x,i=z*stride+x, cut=cuts.get(id);
            const corners=[i,i+1,i+stride,i+stride+1];
            const p=corners.map((n,j)=>{
                const v=points[n];
                const y=cut?cut[j]*.5:v[1];
                const handle=this.handles[n];
                handle[1]=Math.max(y,handle[1]);
                this.low=Math.min(this.low,y);
                this.high=Math.max(this.high,y);
                return cut?[v[0],y,v[2]]:v;
            });
            this.faces.push(p);
            const dx=(p[1][1]+p[3][1]-p[0][1]-p[2][1])*.5;
            const dz=(p[2][1]+p[3][1]-p[0][1]-p[1][1])*.5;
            const slope=Math.hypot(dx,dz);
            const c=this.types[id],k=seed(x,z);
            const [color,mode]=surfaceStyle(this,x,z,c,k,slope);
            const base=wet(c)?1:1+((k&7)-3)*.005;
            const light=base*clamp((1+dx*.3+dz*.18)/Math.sqrt(1+.55*slope*slope),.52,1.12);
            const b=m.blocks[(z>>1)*m.w+(x>>1)];
            patch(this.ground,p,b,x,z,color,light,mode>0&&!this.image?0:mode,1);
            this.cover.surface(p,rgb(collisionColor(m,c)),1,0,.71);
        }
        this.handles.forEach((p,i)=>{
            this.nodes.point(p,locks.has(i)?0x76879d:edits.has(i)?0xffaf52:0xa3faf6);
        });
        this.bottom=this.low-(m.indoor || m.miniature ? .39 : .81);
        for (let z=0;z<h;z++) for (let x=0;x<w;x++) {
            const p=this.at(x,z),c=this.cell(x,z);
            this.edge(x,z,p[0],p[1],x,z-1,2,3,c);
            this.edge(x,z,p[0],p[2],x-1,z,1,3,c);
            if (z+1===h || cuts.size) this.edge(x,z,p[2],p[3],x,z+1,0,1,c);
            if (x+1===w || cuts.size) this.edge(x,z,p[1],p[3],x+1,z,0,2,c);
        }
    }
    edge(x,z,p,q,nx,nz,i,j,kind) {
        const adjacent=this.at(nx,nz), horizontal=nz!==z;
        const back=nx<x||nz<z;
        if (adjacent && !back && adjacent[i][1]===p[1] && adjacent[j][1]===q[1]) return;
        // The logical line belongs to the unshifted grid.
        const boundary = horizontal ? z+(back?0:1) : x+(back?0:1);
        const thin=boundary%2===1;
        (thin?this.minor:this.grid).line(p,q,0x152536,thin?.22:.50);
        if (!adjacent) {
            const depth=this.bottom;
            const a=[p[0],depth,p[2]], b=[q[0],depth,q[2]];
            const mid=t=>[t[0],Math.max(depth+.12,t[1]-.17),t[2]];
            const P=mid(p), Q=mid(q);
            const sea=wet(kind)&&!this.map.indoor;
            const top=sea?0x36b4c9:this.map.indoor?0xbd8854:0xc3a477;
            this.ground.face(p,q,Q,P,top,horizontal?.91:.8);
            this.ground.face(P,Q,b,a,sea?0x21648a:this.map.indoor?0x62493f:0x705849,horizontal?.96:.8);
            this.outline.line(p,q,0xb6ffef,.72);
            return;
        }
        const a=adjacent[i],b=adjacent[j];
        if (a[1]!==p[1]||b[1]!==q[1]) {
            if (!back) return;
            const color=this.city?0x738493:this.crystal?0x78779a:0xa0846e;
            this.ground.face(p,q,b,a,color,horizontal?.97:.8);
            const lead=(p[1]+q[1])>(a[1]+b[1]);
            const A=lead?p:a,B=lead?q:b;
            this.details.line(A,B,0xf7e8b9,.58);
            this.links.push({p:[p,q,a,b],x:lead?x:nx,z:lead?z:nz,horizontal});
        }
        // A narrow foam ribbon along open shores follows the warped grid.
        if (back && !this.map.indoor && wet(kind)!==wet(this.cell(nx,nz))) {
            const sea=wet(kind)?this.at(x,z):adjacent;
            const start=wet(kind)?0:i, end=wet(kind)?(horizontal?1:2):j;
            const inset=(n,t)=>{
                const v=sea[n],u=sea[n^(horizontal?2:1)];
                return [v[0]+t*(u[0]-v[0]),v[1]+t*(u[1]-v[1])+.012,v[2]+t*(u[2]-v[2])];
            };
            this.ground.face(inset(start,0),inset(end,0),inset(end,.06),inset(start,.06),0xb9f6df);
        }
    }
}

// One geometry buffer per repeated form, one transform per occurrence. A grove
// reuses its crown geometry across edited blocks and connected maps.
function design(type) {
    const m=new Mesh();
    const tree={tree:[0x248154,0x55bd5d,0x8ed45c],lime:[0x47924b,0x81c948,0xbddd5b],
        fruit:[0x348453,0x65b845,0x9dd449],rose:[0xb25578,0xef8093,0xffb6a7],
        amber:[0x77382f,0xbb593b,0xe08843]}[type];
    if (tree) {
        m.shadow(.13,.13,.66);
        m.ring(0,-.13,0,.16,.69,.085,0x945535,5);
        m.ring(0,.31,0,.34,.21,.62,tree[0]);
        m.ring(0,.52,0,.62,.33,.48,tree[1]);
        m.ring(-.035,.75,-.04,.49,.37,.23,tree[2]);
        if (type==='fruit' || type==='rose') for (const [x,z] of [[-.25,.44],[.4,.32],[.13,-.46]]) {
            m.ring(x,.74,z,.105,.16,.07,type==='rose'?0xac305d:0xff9128,5);
        }
    } else if (type==='palm') {
        m.shadow(.08,.16,.64);
        m.ring(0,-.12,0,.135,1.25,.081,0xbd7742,6);
        for (let j=0;j<8;j++) {
            const c=Math.cos(j*TAU/8),s=Math.sin(j*TAU/8),h=1.27+j%2*.12;
            const a=[0,1.13,0],b=[.92*c,.89+j%2*.18,.92*s],p=[.39*c,h,.39*s];
            for (const t of [-.2,.2]) {
                const q=[p[0]+s*t,h-.16,p[2]-c*t];
                m.tri(a,p,q,t>0?0x9ddd55:0x57b954);
                m.tri(p,b,q,t>0?0x54b34c:0x258959);
            }
        }
        m.ring(.13,1,.08,.12,.18,.1,0xd58b34,5);
    } else if (type==='fir') {
        m.shadow(.12,.12,.64);
        m.ring(0,-.12,0,.1,.44,.1,0x875543,6);
        for (let i=0;i<3;i++) {
            m.ring(0,.24+i*.33,0,.63-i*.13,.62,0,0x347363,7);
            m.ring(0,.35+i*.33,0,.54-i*.11,.56,0,0xe6fcfd,7);
        }
    } else if (type==='grass') {
        for (let i=-1;i<=1;i++) {
            const x=i*.18;
            m.tri([x-.095,-.05,0],[x+.095,-.05,0],[x+i*.09,.22-Math.abs(x)*.45,-.12],i?0x328d4d:0xade75a);
        }
    } else if (type==='gem') {
        m.ring(0,-.11,0,.34,.79,.32,0x5cb9fa,5);
        m.ring(0,.68,0,.32,.45,0,0xb2eeff,5);
        m.ring(.23,-.07,.17,.18,.49,.17,0x8d8ce9,5);
        m.ring(.23,.42,.17,.17,.25,0,0xe0cfff,5);
    } else if (['stone','snow','bluff','cavern','moss'].includes(type)) {
        const body={stone:0x869a9c,snow:0x8bb5c9,bluff:0xa5775f,cavern:0x806577,moss:0x718960}[type];
        m.ring(0,-.25,0,.58,.54,.49,body,6,.93);
        m.ring(0,.29,0,.49,.22,.28,type==='snow'?0xeefaff:mix(body,0xffefca,.21),6,.93);
    } else if (type==='trainer'||type==='local'||type==='pet') {
        const pet=type==='pet';
        const color=pet?0xffbb58:type==='local'?0x41b0bc:0xf25942;
        m.shadow(.04,.03,.33);
        m.box(0,0,0,.32,.18,.19,0x33405b);
        m.ring(0,.12,0,.23,.31,.159,color);
        m.ring(0,.42,0,.225,.28,.205,pet?color:0xffc791);
        if (!pet) {
            m.ring(0,.61,0,.25,.14,.16,type==='local'?0x624858:0xda473b);
            m.box(0,.56,-.16,.37,.12,.17,0x624858);
        }
        for (const side of [-1,1]) {
            if (pet) m.ring(side*.157,.68,0,.084,.174,0,0xc37940,4);
            m.box(side*.08,.505,.203,.047,.075,.022,0x232838);
        }
    } else if (type==='item') {
        m.shadow(.035,.038,.28);
        m.ring(0,.03,0,.1,.149,.19,0xfffcf1,8);
        m.ring(0,.179,0,.19,.048,.19,0x344256,8);
        m.ring(0,.227,0,.19,.135,.1,0xff5134,8);
    } else if (type==='sign') {
        m.box(0,-.03,0,.105,.5,.1,0x8c5634);
        m.box(0,.32,0,.72,.42,.1,0x965330);
        m.box(0,.357,.061,.63,.34,.04,0xffde9f);
        for (let i=0;i<2;i++) m.box(0,.46+i*.105,.087,.4+i*.09,.04,.01,0x996039);
    } else if (type==='chair') {
        m.shadow(0,0,.49);
        for (const dx of [-.23,.23]) for (const dz of [-.22,.22])
            m.box(dx,0,dz,.084,.31,.084,0x935635);
        m.box(0,.30,0,.65,.12,.62,0xc68142);
        m.box(0,.42,-.28,.64,.39,.095,0x995431);
        m.box(0,.41,.025,.55,.06,.48,0x53b2a3);
    }
    return m;
}

function occupants(a) {
    const inside=a.map.indoor;
    for (const e of a.map.events) {
        const p=a.at(e.x,e.y);
        if (!p) continue;
        const x=(p[0][0]+p[3][0])/2, z=(p[0][2]+p[3][2])/2;
        let y=centerY(p);
        const id=e.y*a.w+e.x;
        const type=e.type;
        if (type==='LOCAL' || type==='CREATURE' || type==='TRAINER' || type==='NPC') {
            if (e.baseHeight<0) y=Math.max(-.2,y+e.baseHeight*.5);
            if (inside && a.map.seats?.some(s=>s.x===e.x && s.y===e.y)) y+=.41;
            const k=inside?1:.94;
            a.place(type==='CREATURE'?'pet':e.trainer||type==='TRAINER'?'trainer':'local',
                x,y,z,k,k,k,[0,Math.PI,-Math.PI/2,Math.PI/2][e.facing]||0);
            a.occupied.add(id);
        } else if (type==='BERRY') {
            a.place('fruit',x,y,z,.91);
            a.occupied.add(id);
        } else if (type==='SIGN') {
            a.place('sign',x,y,z);
            a.occupied.add(id);
        } else if (type==='ITEM'||type==='TM'||type==='SHELL') {
            a.place('item',x,y+(inside&&a.cell(e.x,e.y)==='#'?.67:0),z);
        }
    }
}

function scenery(a) {
    a.models=new Mesh();
    occupants(a);
    if (a.map.indoor) {
        room(a);
        return;
    }
    if (a.city && !a.map.miniature) city(a);
    else for (const e of a.map.events) {
        if (e.type!=='DOOR' || !e.room || !a.inside(e.x,e.y) || a.occupied.has(e.y*a.w+e.x)) continue;
        const facade=a.cell(e.x,e.y);
        if (!['D','H'].includes(facade)) continue;
        const solid=(x,z)=>['#','D','H'].includes(a.cell(x,z)) && !a.occupied.has(z*a.w+x);
        let left=e.x, right=e.x, north=e.y;
        while (left>e.x-3 && solid(left-1,e.y) && solid(left-1,e.y-1)) left--;
        while (right<e.x+4 && solid(right+1,e.y) && solid(right+1,e.y-1)) right++;
        while (north>e.y-4 && solid(e.x,north-1)) north--;
        if (right-left<1 || north===e.y) continue;
        for (let j=north;j<=e.y;j++) for (let i=left;i<=right;i++)
            if (solid(i,j)) a.occupied.add(j*a.w+i);
        cottage(a,e,left,north,right-left+1,e.y-north+1);
    }
    const pink=a.map.id.startsWith('PINKAN');
    for (let z=0;z<a.h;z++) for (let x=0;x<a.w;x++) {
        const id=z*a.w+x,c=a.cell(x,z);
        if (a.occupied.has(id)) continue;
        const p=a.at(x,z),y=centerY(p),k=seed(x,z);
        const X=(p[0][0]+p[3][0])*.5,Z=(p[0][2]+p[3][2])*.5;
        const angle=(k&255)*TAU/256,light=.90+((k>>8)&15)*.012;
        if (a.climb) {
            // Navel encodes its four switch colours in bits 1 and 2. The
            // loaded quadrants determine which climbing strips are active.
            const b=a.map.blocks[(z>>1)*a.map.w+(x>>1)];
            const shade=[0xff5042,0x418bff,0x35d071,0xffcc30][(b>>1)&3];
            if (c==='C') {
                for (const t of [.18,.5,.82]) {
                    const Y=p[0][1]*(1-t)+p[2][1]*t;
                    a.models.ring(X+(t===.5?.14:-.14),Y-.061,z+t,.177,.196,.133,shade,6,.77);
                }
            } else if (c==='#' && b>=64 && a.cell(x-1,z)==='=' && a.cell(x+1,z)==='=') {
                a.models.ring(X,y,Z,.41,.39,.38,0x384961,8);
                a.models.ring(X,y+.39,Z,.325,.11,.3,shade,8);
            }
        } else if (woods(a,c) || c==='c') {
            const large=c!=='c' && [id+1,id+a.w,id+a.w+1].every(n=>
                x+1<a.w && woods(a,a.types[n]) && !a.occupied.has(n) && Math.abs(centerY(a.faces[n])-y)<.45);
            if (large) for (const n of [id+1,id+a.w,id+a.w+1]) a.occupied.add(n);
            const r=(large?1.81:c==='c'?.61:.96)*light;
            const tree=pink?'rose':a.snow?'fir':a.past?'amber':a.near(x,z,wet)&&k%3?'palm':k%5?'tree':'lime';
            const dx=large?.5:0;
            a.place(tree,X+dx,y,Z+dx,r,r*(.92+(k%7)*.03),r,angle,light);
        } else if (c==='g' || c==='.' && k%8===0) {
            a.place('grass',X,y,Z,1,1,1,angle*.16,light);
        } else if (c==='#'||c==='o'||c==='r'||c==='C') {
            if (a.city) continue;
            const shore=a.near(x,z,wet);
            const rocky=a.cave||c!=='#'||shore;
            const type=a.crystal && k%5===0?'gem':a.snow?'snow':a.cave?'cavern':shore?'stone':a.past?'bluff':'moss';
            const r=rocky?1.04:.95;
            a.place(type,X,y,Z,r,a.cave?1.65+(k%5)*.31:shore?.59+(k%8)*.075:.88+(k%5)*.18,r,angle,light);
        }
    }
}

function entrance(m,x,y,z,tint) {
    m.box(x,y,z,.91,1.18,.14,0x82513f);
    m.box(x,y,z+.08,.72,1.06,.08,0x3b5765);
    m.box(x,y+.49,z+.135,.57,.46,.04,0x89dedc);
    m.box(x+.22,y+.37,z+.14,.087,.087,.055,0xffdb6e);
    m.box(x,y,z+.26,1.15,.12,.48,0xf7dcc1);
    m.box(x,y+1.16,z+.1,1.37,.15,.43,tint);
}

function cottage(a,e,left,north,w,d) {
    const m=a.models;
    const x=left+w*.5,z=north+d*.5,y=centerY(a.at(e.x,e.y));
    const tint=e.room.endsWith('CENTER')?0xf34339:e.room.endsWith('MART')?0x459af1:
        /LAB|GYM/.test(e.room)?0x328da1:[0xf06c3d,0xe6a23b,0x5db7aa,0xe26652][seed(left,north)%4];
    const h=/LAB|GYM/.test(e.room)?2:1.61;
    m.box(x,y-.31,z,w-.06,.58,d-.1,0xc08c6a);
    m.box(x,y+.25,z,w-.22,h-.25,d-.23,0xffe5ae);
    m.box(x,y+h-.09,z,w+.02,.14,d+.02,0x8c4e3b);
    const b=y+h,top=b+Math.min(w,d)*.31,L=x-w*.27,R=x+w*.27;
    const u=left-.12,v=north-.13,r=left+w+.12,s=north+d+.13;
    const p=[L,top,z],q=[R,top,z];
    for (const side of [v,s]) {
        for (const point of [[u,b,side],[r,b,side],q,[u,b,side],q,p])
            m.point(point,tint,side===v?1.12:.96,point[0]*3.3,Math.abs(point[2]-z)*3.1,ROOF);
    }
    m.tri([u,b,v],[u,b,s],p,tint,1.08);
    m.tri([r,b,v],[r,b,s],q,tint,.73);
    m.box(x,top-.08,z,R-L+.18,.15,.18,mix(tint,0xffefbe,.28));
    const door=e.x+.5;
    entrance(m,door,y,s-.22,tint);
    for (const side of [-1,1]) {
        const xx=x+side*(w*.5-.67);
        if (Math.abs(xx-door)>.93) {
            m.box(xx,y+.53,s-.23,.81,.77,.08,0x9e6948);
            m.box(xx,y+.61,s-.18,.67,.62,.04,0x95dfea);
            m.box(xx,y+.59,s-.15,.06,.68,.03,0xfff6d0);
        }
        m.box(x+side*(w*.5-.11),y+.51,z,.081,.74,.83,0x487f8f);
        m.box(x+side*(w*.5-.11),y+1.24,z,.18,.085,1,0xffe9b5);
    }
    if (e.room.endsWith('CENTER')) {
        m.box(x,top-.05,z,.91,.07,.34,0xfff7e5);
        m.box(x,top-.2,z,.31,.23,.97,0xfff7e5);
    } else m.box(x+w*.24,top-.55,z-d*.19,.45,.73,.44,0xbe6747);
}

// Model the native city by its lot corners (movement squares, local to Kinnow).
// Require a matching solid footprint so reauthoring terrain removes a tower.
function city(a) {
    const m=a.models;
    // Same five road centrelines as tools/world/kinnow.py. Draw the paint directly
    // over the edited terrain so it follows grades and never covers a warp.
    const vertical=(x,z)=>(x===11 || x===12) && z>=7 && z<32 ||
                         (x===28 || x===29) && z>=7 && z<23;
    const horizontal=(x,z)=>z>=6 && z<8 && x>=12 && x<38 ||
                           z>=13 && z<15 && x>=4 && x<38 ||
                           z>=22 && z<24 && x>=4 && x<36;
    for (let z=0;z<a.h;z++) for (let x=0;x<a.w;x++) {
        const v=vertical(x,z),h=horizontal(x,z);
        if (a.cell(x,z)!=='=' || !(v||h)) continue;
        const [nw,ne,sw,se]=a.at(x,z);
        const sample=(u,v)=>[0,1,2].map(i=>nw[i]*(1-u)*(1-v)+ne[i]*u*(1-v)+
                            sw[i]*(1-u)*v+se[i]*u*v+(i===1?.018:0));
        const stripe=(x1,z1,x2,z2,c)=>m.face(sample(x1,z1),sample(x2,z1),sample(x2,z2),sample(x1,z2),c);
        m.surface([nw,ne,sw,se].map(p=>[p[0],p[1]+.008,p[2]]),0x697f93);
        if (v&&h) continue;
        if (v) {
            if (horizontal(x,z+1)||horizontal(x,z-1)) {
                for (let i=0;i<3;i++) stripe(.083+i/3,.19,.25+i/3,.81,0xfff6dc);
            } else if (x===11 || x===28) stripe(.9,.24,1,.76,0xffce6f);
        } else if (vertical(x+1,z)||vertical(x-1,z)) {
            for (let i=0;i<3;i++) stripe(.19,.083+i/3,.81,.25+i/3,0xfff6dc);
        } else if (z===6 || z===13 || z===22) stripe(.24,.9,.76,1,0xffce6f);
    }
    const lots=[
        [3,3,4,5,21],[8,2,5,3,28],[14,3,4,2,14],[19,2,4,3,24],[24,2,3,3,30],
        [31,3,4,2,16],[3,10,6,2,11],[14,9,3,3,16],[32,9,5,3,22],
        [20,17,4,2,10],[25,17,2,2,13],[3,25,3,4,12],[7,25,2,4,17],[14,27,4,2,9],
        [14,17,5,4,0],[19,9,5,3,0],[4,17,5,4,0],[32,17,5,4,0]
    ];
    for (const [i,j,w,d,floors] of lots) {
        const ids=[];
        for (let v=j;v<j+d;v++) for (let u=i;u<i+w;u++)
            if (a.cell(u,v)==='#') ids.push(v*a.w+u);
        if (ids.length!==w*d) continue;
        for (const id of ids) a.occupied.add(id);
        const x=i+w/2,z=j+d/2,y=centerY(a.at(i,j)),h=floors?floors*.35+1:2.65;
        a.visualTop=Math.max(a.visualTop||0,y+h+.85-j*Math.tan(OVERVIEW));
        const tint=floors?[0x5793ad,0x719fc7,0x8692bd,0x49aaad][(i+j)%4]:
            [0xf05b52,0x4d9ceb,0x6c5ca6,0x4a9c83][[14,19,4,32].indexOf(i)];
        m.box(x,y-.1,z,w,.41,d,0x7d8b9b);
        m.box(x,y+.28,z,w-.22,h-.28,d-.22,floors?tint:0xf5e0c8,floors?Math.ceil(floors/2):0);
        m.box(x,y+h,z,w,.18,d,floors?0xd1ebed:tint);
        m.box(x,y+h+.18,z,w-.44,.045,d-.44,floors?0x8099af:mix(tint,0xffffff,.15));
        if (floors) {
            m.box(x,y+h+.21,z,w*.55,.48,d*.58,0xc7dad6);
            m.box(x,y+h+.69,z,w*.46,.11,d*.48,tint);
        }
        const door=a.map.events.find(e=>e.type==='DOOR' && e.y===j+d && e.x>=i && e.x<i+w);
        if (!door) continue;
        const s=j+d;
        m.box(x,y+.31,s-.1,w-.43,1.09,.11,0x236178);
        if (floors) {
            for (let b=0;b<11;b++) m.box(x+(b-5)*.41,y+1.41,s+.1,.41,.26,.75,b%2?0xff8a31:0xfff0c9);
        } else m.box(x,y+1.43,s,w-.24,.31,.53,tint);
        entrance(m,door.x+.5,y,s,tint);
    }
    for (let z=0;z<a.h;z++) for (let x=0;x<a.w;x++) {
        if (a.cell(x,z)==='#' && !a.occupied.has(z*a.w+x)) {
            if (z>=25 || x>=39) continue;
            a.place('palm',x+.5,centerY(a.at(x,z)),z+.5,1.04);
        }
    }
    // The pier and gangway are baked into the map. Keep their deck walkable
    // and place the Showboat cabins immediately behind them.
    if (a.cell(32,29)==='=') {
        const y=centerY(a.at(32,29));
        m.box(31,y-.52,32,15,.47,5.7,0x904b42);
        m.box(31,y-.05,32.9,14,.06,3.9,0xf1c987);
        for (let i=0;i<2;i++) {
            m.box(31,y+i*1.21,32.8,11-i*1.39,1.16,3.3-i*.58,0x749caf,1);
            m.box(31,y+1.13+i*1.21,32.8,12.3-i*1.4,.18,4.28-i*.68,0xe8503e);
        }
        m.box(29,y+2.52,32.61,2.1,1.2,1.88,0xffe7bd);
        m.box(29,y+3.71,32.61,2.31,.18,2.06,0xbc4943);
        for (const z of [32,33.6]) {
            m.ring(33,y+2.52,z,.38,1.71,.36,0x334251);
            m.ring(33,y+3.93,z,.41,.22,.41,0xf4744e);
        }
    }
}

function appliance(m,x,y,z,name) {
    if (name==='Table fan') {
        m.ring(x,y,z,.225,.084,.18,0x447d98);
        m.ring(x,y,z,.056,.38,.046,0xe7f2e7,6);
        for (let i=0;i<6;i++) {
            const point=t=>[x+.274*Math.cos(t),y+.47+.274*Math.sin(t),z];
            m.tri([x,y+.47,z],point(i*TAU/6),point((i+.89)*TAU/6),i%2?0xbbeadc:0x589fab);
        }
        m.box(x,y+.411,z,.111,.123,.128,0xffc16a);
        return;
    }
    if (name==='Mower') {
        m.box(x,.05,z,.64,.23,.75,0xd74c39);
        m.box(x,.28,z,.47,.22,.43,0xf8763e);
        for (const t of [-.298,.298]) {
            for (const u of [-.24,.24]) m.box(x+t,0,z+u,.15,.22,.2,0x353a46);
            m.box(x+t,.25,z-.29,.055,.47,.064,0x577080);
        }
        m.box(x,.71,z-.29,.65,.076,.08,0x3c5057);
        return;
    }
    const h=name==='Fridge'?1.43:.84;
    m.box(x,y,z,.81,h,.78,0xe7f0e3);
    m.box(x,y+h-.16,z+.41,.71,.1,.05,0x58afbb);
    if (name==='Fridge') {
        m.box(x,y+.92,z+.39,.81,.046,.05,0x7c918d);
        m.box(x-.32,y+.48,z+.41,.054,.32,.064,0xb59168);
    } else if (name==='Oven') {
        m.box(x,y+.14,z+.41,.54,.41,.04,0x436a7a);
        for (const t of [-.192,.192]) for (const u of [-.18,.18])
            m.ring(x+t,y+h,z+u,.129,.033,.12,0x465467);
    } else {
        m.box(x,y+.13,z+.42,.45,.42,.05,0xa4b7be);
        m.box(x,y+.18,z+.45,.35,.33,.03,0x426376);
        m.box(x,y+h,z,.62,.037,.56,0xbdddda);
    }
}

function room(a) {
    const m=a.models, width=a.w;
    const home=a.map.id==='ROOM_HOME_1F',loft=a.map.id==='ROOM_HOME_2F';
    const dining=home || a.map.id==='ROOM_NEIGHBOR' || a.map.id==='ROOM_CISSYS_HOUSE';
    const gym=a.map.id.endsWith('_GYM');
    const trim=a.radio?0x435579:a.clinic?0x409ba3:a.shop?0xba6b4a:0x96502f;
    const top=a.clinic||a.shop||a.radio?0xe5f2eb:0xe9aa64;
    for (const s of a.map.seats || []) {
        const p=a.at(s.x,s.y);
        if (p) a.place('chair',s.x+.5,centerY(p),s.y+.5,1,1,1,
            {left:-Math.PI/2,right:Math.PI/2,up:Math.PI}[s.facing]||0);
    }
    const deliveries=new Map(a.map.events.filter(e=>e.id.startsWith('delivery:')).map(e=>[e.y*width+e.x,e.name]));
    for (let j=0;j<a.h;j++) for (let i=0;i<width;i++) {
        const key=j*width+i,c=a.types[key],x=i+.5,z=j+.5,y=centerY(a.at(i,j));
        const box=(dx,dy,dz,w,h,d,c)=>m.box(x+dx,y+dy,z+dz,w,h,d,c);
        const delivery=deliveries.get(key);
        if (delivery && delivery!=='Table fan') {
            m.shadow(x+.055,z+.086,.61,.87);
            appliance(m,x,y,z,delivery);
            continue;
        }
        if (delivery) appliance(m,x,y+.65,z,delivery);
        if (c==='#' && j===0) {
            box(0,0,-.14,1,1.58,.65,a.barn?0xb0763d:a.clinic?0xa5dfe1:0xffddaa);
            box(0,1.53,-.13,1,.18,.74,trim);
            box(0,.43,.168,1,.125,.12,trim);
            if (i%4===1 && !a.barn) {
                box(0,.68,.19,.84,.69,.12,trim);
                box(0,.74,.25,.72,.57,.08,0x88dce1);
                box(0,.74,.29,.07,.58,.03,0xfff1c1);
            }
        } else if (a.map.seats?.some(s=>s.x===i && s.y===j) && c==='#') {
            continue;
        } else if (c==='#' && loft && !i && j>=4) {
            box(0,.09,0,.95,.22,.99,trim);
            box(0,.31,0,.91,.24,.99,0xf8e6bd);
            box(0,.51,j===4?.21:0,.91,.14,j===4?.57:.99,0x40acb7);
            if (j===4) {
                box(0,.52,-.281,.74,.17,.31,0xfff6e2);
                box(0,.27,-.482,.97,.64,.091,trim);
            } else box(0,.64,.17,.91,.025,.11,0xfbe3a1);
        } else if (c==='#' && dining && j>=3 && j<=4 && (!home || i===5 || i===6)) {
            m.shadow(x+.03,z+.07,.64,.93);
            const legX=a.cell(i-1,j)==='#'?.31:-.31;
            box(legX,0,j===3?-.28:.28,.127,.56,.127,trim);
            box(0,.43,0,.946,.126,.93,0xad6a37);
            box(0,.55,0,1,.095,1,0xe6a160);
            if (!delivery) {
                m.ring(x,y+.646,z,.24,.026,.27,0xffedbe,10);
                m.ring(x,y+.672,z,.175,.024,.18,0xfffbeb,10);
            }
        } else if (c==='#' && dining && j>=6) {
            if (a.cell(i,j-1)==='#') continue;
            m.ring(x,y,z,.27,.39,.35,0xcf693e);
            m.ring(x,y+.33,z,.37,.105,.36,0xf8a561);
            m.ring(x,y+.425,z,.29,.29,.41,0x3f9558);
            m.ring(x,y+.715,z,.41,.37,.133,0x8eca57);
        } else if (c==='#' && home && (i===3 || i===9)) {
            box(0,0,0,.19,.85,.99,0x9e572e);
            box(0,.85,0,.32,.086,.99,0xf0b765);
            if (j===3) box(0,0,.355,.34,1.03,.24,0xcb7f42);
        } else if (c==='#' && a.barn && (j===1 && i===2 || j===6 && i===2 || j===4 && i>=8)) {
            m.ring(x,y,z,.244,.41,.28,0xbacecd,9);
            m.ring(x,y+.41,z,.28,.12,.15,0xeff1d9,9);
            m.ring(x,y+.53,z,.15,.086,.16,0x677e85,9);
            m.ring(x,y+.616,z,.19,.055,.16,0x99b2b6,9);
        } else if (c==='#' && a.barn && (j===1 || j===3)) {
            box(0,0,0,1,.39,.74,0x996438);
            box(0,.39,0,.96,.02,.58,0x54b3b9);
            for (const t of [-.32,.32]) box(0,.34,t,1,.13,.11,0xedb160);
        } else if (c==='#' && a.barn && j===5) {
            box(0,0,0,.145,.87,.145,0xa27140);
            for (const t of [.22,.56]) box(0,t,0,1,.12,.09,0xce9152);
        } else if (c==='#' && a.barn) {
            box(0,0,0,.96,.47,.79,0xebad3f);
            for (const t of [-.26,.26]) box(t,.07,0,.082,.42,.83,0xb57435);
        } else if (c==='#' && gym) {
            box(0,0,0,.991,.31,.99,0x42898e);
            box(0,.31,0,.99,.071,.99,0x92c5b8);
        } else if (c==='#'|| c==='c'|| c==='u') {
            const h=c==='c'?.79:c==='u'?.42:.53;
            box(0,.011,0,.85,h,.79,trim);
            box(0,h,0,.995,.12,.96,top);
            if (c!=='u' && c!=='c') {
                box(0,.21,.408,.63,.17,.07,mix(trim,0xffefda,.23));
                box(0,.27,.45,.23,.06,.03,0xfdd574);
            }
        } else if (c==='b'||c==='h'||c==='m'||c==='i') {
            box(0,0,0,.99,1.42,.74,trim);
            for (let b=0;b<3;b++) {
                box(0,.1+b*.44,.13,.97,.076,.63,top);
                if (c==='b'||c==='h') for (let r=0;r<5;r++)
                    box(.164*(r-2),.18+b*.44,.38,.135,.21+(r+b)%2*.06,.12,
                        [0x469681,0xefc569,0x8497c9,0xe36843,0xcee9d6][(r+b+i)%5]);
            }
            if (c==='m'||c==='i') box(0,.59,.395,.86,.72,.11,0x9cd7bc);
        } else if (c==='p'||c==='t'||c==='M') {
            box(0,0,0,.94,.5,.91,trim);
            box(0,.5,0,.86,.74,.63,0x445467);
            box(0,.64,.33,.64,.48,.09,0x8cdbd7);
            box(.227,.56,.336,.17,.04,.06,0xff9860);
            if (c==='M') box(0,1.24,0,.93,.47,.8,0x90a3be);
        } else if (c==='s'||c==='l') {
            for (let s=0;s<5;s++) box(0,0,.4-s*.194,.91,.18+s*.16,.2,s%2?top:trim);
        } else if (c==='a') {
            box(0,0,0,.78,.36,.69,0xb8976b);
            m.ring(x,y+.36,z,.32,.65,.17,0xffc656,6);
            m.ring(x,y+.93,z,.3,.34,.27,0xffdb76,6);
        }
    }
}
