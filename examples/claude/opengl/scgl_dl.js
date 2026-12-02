// scgl_dl.js - JS side of scgl.h for 'Scinc -js': the window and OpenGL 1.x
// functions of scgl_dl.so, in a page, on WebGL 2.
//
// A program that includes scgl.h declares its functions with
// [[scinc::dynlink(SCGL_DL, "<name>_wrapper")]]; the VM takes them from
// scgl_dl.so, 'Scinc -js' embeds this file instead and calls the functions
// below. See the dynlink notes in ScincCRT0.js.
//
//   Scinc -js gears.cpp        # gears.cpp.html
//
// How GL 1.x is done on WebGL 2 (which has no fixed-function pipeline):
// - The matrix stacks, the current colour, normal and texture coordinate,
//   lights, materials, fog and the texture environment are kept here; one
//   shader (FF_VS, FF_FS) does the fixed-function work: per-vertex lighting
//   as GL computes it (up to 8 lights, spot lights, attenuation, two-sided,
//   colour material), texturing (GL_MODULATE, GL_REPLACE, GL_DECAL) and fog.
//   GL_FLAT is a second build of it with 'flat' outputs.
// - glBegin..glEnd collects the vertices and draws them at glEnd. Quads,
//   quad strips and polygons become triangles; each triangle ends with the
//   vertex GL takes the flat colour from.
// - A display list keeps the calls made while it is compiled; a
//   glBegin..glEnd or glDrawArrays in it is turned into buffers once.
// - Vertex arrays (glwVertexArray...) are read from Scinc memory at each
//   draw (Scinc floats are doubles) and converted to 32-bit floats.
// - Lines wider than 1 pixel (WebGL draws only 1) are drawn as quads,
//   offset along the minor axis as GL does for aliased lines.
//   glPolygonMode(GL_LINE) draws the edges of each polygon.
// - GLSL: shaders are written for GLSL 1.20 (desktop GL); glwCreateProgram
//   translates them to GLSL ES 3.00 (TranslateGLSL): gl_Vertex, gl_Normal,
//   gl_Color, gl_MultiTexCoord0 become attributes, gl_ModelViewMatrix and
//   the other matrices uniforms set from the stacks, gl_FragColor an output,
//   texture2D texture, and integer literals where a float is needed get
//   '.0' (GLSL ES has no implicit int to float).
// - Float textures and framebuffers (glwFloatTexture...) use RGBA32F and
//   EXT_color_buffer_float.
// - The window is a canvas on the page (with the page's zoom and Full
//   screen; full screen resizes the drawing buffer, and glwResized fires).
//   glwSwap shows the frame: the program goes on at the next animation
//   frame. Keys and the mouse fill the queues glwPoll moves on, as SDL's.
// - glwSaveBMP downloads the image. glwLoadProgram reads the shader files
//   with the runtime's files: 'Scinc -js' embeds them in the page.
// Under Node there is no window: glwInit says so and returns 0.

const GLW_KEYQ=64, GLW_EVQ=256;
const GL_QUADS=7, GL_QUAD_STRIP=8, GL_POLYGON=9;
const GL_LINES=1, GL_LINE_LOOP=2, GL_LINE_STRIP=3, GL_TRIANGLES=4, GL_TRIANGLE_STRIP=5, GL_TRIANGLE_FAN=6, GL_POINTS=0;
const GL_COMPILE_AND_EXECUTE=0x1301;
const GL_MODELVIEW=0x1700, GL_PROJECTION=0x1701, GL_TEXTURE=0x1702;
const GL_FRONT=0x404, GL_BACK=0x405, GL_FRONT_AND_BACK=0x408;
const GL_FLAT=0x1D00;
const GL_POINT=0x1B00, GL_LINE=0x1B01, GL_FILL=0x1B02;

let canvas=null;  // the window
let gl=null;      // its WebGL 2 context
let winId=0;
let baseW=0, baseH=0; // the size asked for (the canvas has it when not full screen)
let samples=0;
let t0=0;
let resized=false;
let quitAsked=false;
let swapInterval=1;
let extAniso=null, maxAniso=1, extFloat=null;

// ======================================================================
// input: events wait in 'pending' until glwPoll moves them on, as SDL's
// ======================================================================

let pending=[];               // functions applied by glwPoll
let keys=[];                  // glwGetKey queue
let evq=[];                   // glwNextEvent queue: [type, a, b, c, d]
let held=new Map();           // KeyboardEvent.code -> key held (as glwKeyDown takes it)
let mouseX=0, mouseY=0, mouseButtons=0, mouseWheel=0, mouseDX=0, mouseDY=0;

const specialKeys={ArrowLeft:1001, ArrowRight:1002, ArrowUp:1003, ArrowDown:1004, PageUp:1005, PageDown:1006,
	Home:1007, End:1008, Insert:1009, ContextMenu:1010, Escape:27, Enter:13, NumpadEnter:13, Tab:9,
	Backspace:8, Delete:127};
// the unshifted character of a key on a US keyboard (SDL key codes are unshifted)
const unshifted={Minus:'-', Equal:'=', BracketLeft:'[', BracketRight:']', Backslash:'\\', Semicolon:';',
	Quote:"'", Backquote:'`', Comma:',', Period:'.', Slash:'/', Space:' '};
for(let i=0;i<10;i++)unshifted['Digit'+i]=String(i);

function Mods(ev){return (ev.shiftKey?1:0)|(ev.ctrlKey?2:0)|(ev.altKey?4:0);}

// GLW_KEY_* or the character of a key: letters upper case with Shift or
// Caps Lock when withShift, as glwGetKey gives them; 0 for other keys
function KeyOf(ev, withShift)
{
	let k=specialKeys[ev.code];
	if(k)return k;
	let f=/^F([0-9]+)$/.exec(ev.code);
	if(f&&(+f[1]>=1)&&(+f[1]<=12))return 1100+(+f[1]);
	let s=ev.key;
	if((typeof s!=='string')||([...s].length!==1))return 0;
	let c=s.codePointAt(0);
	if(c>=128)return 0;
	if(((c>=65)&&(c<=90))||((c>=97)&&(c<=122)))
	{
		c|=32;
		if(withShift&&(ev.shiftKey||(ev.getModifierState&&ev.getModifierState('CapsLock'))))c-=32;
		return c;
	}
	if(ev.shiftKey&&unshifted[ev.code])return unshifted[ev.code].charCodeAt(0);
	return c;
}

// the Latin letter or digit at the key's place, whatever the layout
function ScanLetter(ev)
{
	let m=/^Key([A-Z])$/.exec(ev.code);
	if(m)return m[1].toLowerCase().charCodeAt(0);
	m=/^Digit([0-9])$/.exec(ev.code);
	if(m)return m[1].charCodeAt(0);
	return 0;
}

function Pend(f)
{
	pending.push(f);
	if((typeof SC_waitingEvent!=='undefined')&&SC_waitingEvent)
		SC_waitingEvent();
}

function PushEvent(type, a, b, c, d)
{
	if(evq.length<GLW_EVQ-1)
		evq.push([type, a|0, b|0, c|0, d|0]);
}

function OnKey(ev, down)
{
	if(down)
	{
		let g=KeyOf(ev, true), k=KeyOf(ev, false), letter=ScanLetter(ev), mods=Mods(ev), rep=ev.repeat?1:0;
		let text=(!ev.ctrlKey&&!ev.metaKey&&(typeof ev.key==='string')&&([...ev.key].length===1))?ev.key.codePointAt(0):0;
		if(k||letter)held.set(ev.code, k||letter);
		Pend(function()
		{
			if(g&&(keys.length<GLW_KEYQ-1))keys.push(g);
			if(k===0)k=letter;
			if(k)PushEvent(1, k, mods, letter, rep);
			if(text)PushEvent(5, text, mods, 0, 0);
		});
	}
	else
		held.delete(ev.code);
}

function MousePos(ev)
{
	let r=canvas.getBoundingClientRect();
	return [Math.floor((ev.clientX-r.left)*canvas.width/Math.max(1, r.width)),
		Math.floor((ev.clientY-r.top)*canvas.height/Math.max(1, r.height))];
}

function MouseButtons(ev){return ((ev.buttons&1)?1:0)|((ev.buttons&4)?2:0)|((ev.buttons&2)?4:0);}

function AttachInput(c)
{
	c.addEventListener('mousemove', function(ev)
	{
		let p=MousePos(ev), b=MouseButtons(ev), dx=ev.movementX||0, dy=ev.movementY||0;
		Pend(function(){mouseX=p[0];mouseY=p[1];mouseButtons=b;mouseDX+=dx;mouseDY+=dy;PushEvent(4, p[0], p[1], 0, 0);});
	});
	c.addEventListener('mousedown', function(ev)
	{
		c.focus({preventScroll:true});
		let p=MousePos(ev), b=MouseButtons(ev), m=Mods(ev), btn=(ev.button===1)?1:(ev.button===2)?2:0;
		Pend(function(){mouseX=p[0];mouseY=p[1];mouseButtons=b;PushEvent(2, p[0], p[1], btn, m);});
	});
	window.addEventListener('mouseup', function(ev)
	{
		if(!canvas)return;
		let p=MousePos(ev), b=MouseButtons(ev), m=Mods(ev), btn=(ev.button===1)?1:(ev.button===2)?2:0;
		Pend(function(){mouseX=p[0];mouseY=p[1];mouseButtons=b;PushEvent(3, p[0], p[1], btn, m);});
	});
	c.addEventListener('wheel', function(ev)
	{
		ev.preventDefault();
		let s=(ev.deltaY<0)?1:(ev.deltaY>0)?-1:0;
		if(s)Pend(function(){mouseWheel+=s;PushEvent(6, s, 0, 0, 0);});
	}, {passive:false});
	c.addEventListener('contextmenu', function(ev){ev.preventDefault();});
	window.addEventListener('blur', function(){held.clear();});
}

// ======================================================================
// matrices: Float64Array(16), column-major as in GL
// ======================================================================

function MIdent(){const m=new Float64Array(16);m[0]=m[5]=m[10]=m[15]=1;return m;}
function MMul(a, b)
{
	const r=new Float64Array(16);
	for(let c=0;c<4;c++)
		for(let i=0;i<4;i++)
			r[c*4+i]=a[i]*b[c*4]+a[4+i]*b[c*4+1]+a[8+i]*b[c*4+2]+a[12+i]*b[c*4+3];
	return r;
}
function MInverse(m)
{
	const a=m, r=new Float64Array(16);
	r[0]=a[5]*a[10]*a[15]-a[5]*a[11]*a[14]-a[9]*a[6]*a[15]+a[9]*a[7]*a[14]+a[13]*a[6]*a[11]-a[13]*a[7]*a[10];
	r[4]=-a[4]*a[10]*a[15]+a[4]*a[11]*a[14]+a[8]*a[6]*a[15]-a[8]*a[7]*a[14]-a[12]*a[6]*a[11]+a[12]*a[7]*a[10];
	r[8]=a[4]*a[9]*a[15]-a[4]*a[11]*a[13]-a[8]*a[5]*a[15]+a[8]*a[7]*a[13]+a[12]*a[5]*a[11]-a[12]*a[7]*a[9];
	r[12]=-a[4]*a[9]*a[14]+a[4]*a[10]*a[13]+a[8]*a[5]*a[14]-a[8]*a[6]*a[13]-a[12]*a[5]*a[10]+a[12]*a[6]*a[9];
	r[1]=-a[1]*a[10]*a[15]+a[1]*a[11]*a[14]+a[9]*a[2]*a[15]-a[9]*a[3]*a[14]-a[13]*a[2]*a[11]+a[13]*a[3]*a[10];
	r[5]=a[0]*a[10]*a[15]-a[0]*a[11]*a[14]-a[8]*a[2]*a[15]+a[8]*a[3]*a[14]+a[12]*a[2]*a[11]-a[12]*a[3]*a[10];
	r[9]=-a[0]*a[9]*a[15]+a[0]*a[11]*a[13]+a[8]*a[1]*a[15]-a[8]*a[3]*a[13]-a[12]*a[1]*a[11]+a[12]*a[3]*a[9];
	r[13]=a[0]*a[9]*a[14]-a[0]*a[10]*a[13]-a[8]*a[1]*a[14]+a[8]*a[2]*a[13]+a[12]*a[1]*a[10]-a[12]*a[2]*a[9];
	r[2]=a[1]*a[6]*a[15]-a[1]*a[7]*a[14]-a[5]*a[2]*a[15]+a[5]*a[3]*a[14]+a[13]*a[2]*a[7]-a[13]*a[3]*a[6];
	r[6]=-a[0]*a[6]*a[15]+a[0]*a[7]*a[14]+a[4]*a[2]*a[15]-a[4]*a[3]*a[14]-a[12]*a[2]*a[7]+a[12]*a[3]*a[6];
	r[10]=a[0]*a[5]*a[15]-a[0]*a[7]*a[13]-a[4]*a[1]*a[15]+a[4]*a[3]*a[13]+a[12]*a[1]*a[7]-a[12]*a[3]*a[5];
	r[14]=-a[0]*a[5]*a[14]+a[0]*a[6]*a[13]+a[4]*a[1]*a[14]-a[4]*a[2]*a[13]-a[12]*a[1]*a[6]+a[12]*a[2]*a[5];
	r[3]=-a[1]*a[6]*a[11]+a[1]*a[7]*a[10]+a[5]*a[2]*a[11]-a[5]*a[3]*a[10]-a[9]*a[2]*a[7]+a[9]*a[3]*a[6];
	r[7]=a[0]*a[6]*a[11]-a[0]*a[7]*a[10]-a[4]*a[2]*a[11]+a[4]*a[3]*a[10]+a[8]*a[2]*a[7]-a[8]*a[3]*a[6];
	r[11]=-a[0]*a[5]*a[11]+a[0]*a[7]*a[9]+a[4]*a[1]*a[11]-a[4]*a[3]*a[9]-a[8]*a[1]*a[7]+a[8]*a[3]*a[5];
	r[15]=a[0]*a[5]*a[10]-a[0]*a[6]*a[9]-a[4]*a[1]*a[10]+a[4]*a[2]*a[9]+a[8]*a[1]*a[6]-a[8]*a[2]*a[5];
	let det=a[0]*r[0]+a[1]*r[4]+a[2]*r[8]+a[3]*r[12];
	if(det===0)return MIdent();
	for(let i=0;i<16;i++)r[i]/=det;
	return r;
}
function MTranspose(m)
{
	const r=new Float64Array(16);
	for(let c=0;c<4;c++)for(let i=0;i<4;i++)r[i*4+c]=m[c*4+i];
	return r;
}
// the normal matrix: the inverse transpose of the upper 3x3, as a mat3
function MNormal(m)
{
	const a=m[0], b=m[4], c=m[8], d=m[1], e=m[5], f=m[9], g=m[2], h=m[6], k=m[10];
	const A=e*k-f*h, B=-(d*k-f*g), C=d*h-e*g;
	let det=a*A+b*B+c*C;
	if(det===0)det=1;
	const r=new Float32Array(9);
	// inverse(M)^T is the cofactor matrix over det; column-major
	r[0]=A/det; r[1]=-(b*k-c*h)/det; r[2]=(b*f-c*e)/det;
	r[3]=B/det; r[4]=(a*k-c*g)/det; r[5]=-(a*f-c*d)/det;
	r[6]=C/det; r[7]=-(a*h-b*g)/det; r[8]=(a*e-b*d)/det;
	return r;
}

const stacks={};
stacks[GL_MODELVIEW]=[MIdent()];
stacks[GL_PROJECTION]=[MIdent()];
stacks[GL_TEXTURE]=[MIdent()];
let matMode=GL_MODELVIEW;
let matVer=1;   // changes with any matrix

function Top(mode){const s=stacks[mode];return s[s.length-1];}
function SetTop(m){const s=stacks[matMode];s[s.length-1]=m;matVer++;}
function MultTop(m){SetTop(MMul(Top(matMode), m));}

function XMatrixMode(m){if(stacks[m])matMode=m;}
function XLoadIdentity(){SetTop(MIdent());}
function XPushMatrix(){const s=stacks[matMode];if(s.length<64)s.push(new Float64Array(s[s.length-1]));}
function XPopMatrix(){const s=stacks[matMode];if(s.length>1){s.pop();matVer++;}}
function XTranslate(x, y, z){const m=MIdent();m[12]=x;m[13]=y;m[14]=z;MultTop(m);}
function XScale(x, y, z){const m=MIdent();m[0]=x;m[5]=y;m[10]=z;MultTop(m);}
function XRotate(a, x, y, z)
{
	const l=Math.hypot(x, y, z);
	if(l===0)return;
	x/=l;y/=l;z/=l;
	const r=a*Math.PI/180, c=Math.cos(r), s=Math.sin(r), t=1-c;
	const m=MIdent();
	m[0]=x*x*t+c;   m[4]=x*y*t-z*s; m[8]=x*z*t+y*s;
	m[1]=y*x*t+z*s; m[5]=y*y*t+c;   m[9]=y*z*t-x*s;
	m[2]=z*x*t-y*s; m[6]=z*y*t+x*s; m[10]=z*z*t+c;
	MultTop(m);
}
function XFrustum(l, r, b, t, n, f)
{
	const m=new Float64Array(16);
	m[0]=2*n/(r-l); m[5]=2*n/(t-b);
	m[8]=(r+l)/(r-l); m[9]=(t+b)/(t-b); m[10]=-(f+n)/(f-n); m[11]=-1;
	m[14]=-2*f*n/(f-n);
	MultTop(m);
}
function XOrtho(l, r, b, t, n, f)
{
	const m=MIdent();
	m[0]=2/(r-l); m[5]=2/(t-b); m[10]=-2/(f-n);
	m[12]=-(r+l)/(r-l); m[13]=-(t+b)/(t-b); m[14]=-(f+n)/(f-n);
	MultTop(m);
}
function XPerspective(fovy, aspect, n, f)
{
	const ymax=n*Math.tan(fovy*Math.PI/360), xmax=ymax*aspect;
	XFrustum(-xmax, xmax, -ymax, ymax, n, f);
}
function XLookAt(ex, ey, ez, cx, cy, cz, ux, uy, uz)
{
	let f=[cx-ex, cy-ey, cz-ez];
	const fl=Math.hypot(f[0], f[1], f[2]);
	if(fl===0)return;
	f=f.map(v=>v/fl);
	let s=[f[1]*uz-f[2]*uy, f[2]*ux-f[0]*uz, f[0]*uy-f[1]*ux];
	const sl=Math.hypot(s[0], s[1], s[2]);
	if(sl===0)return;
	s=s.map(v=>v/sl);
	const u=[s[1]*f[2]-s[2]*f[1], s[2]*f[0]-s[0]*f[2], s[0]*f[1]-s[1]*f[0]];
	const m=new Float64Array([s[0], u[0], -f[0], 0, s[1], u[1], -f[1], 0, s[2], u[2], -f[2], 0, 0, 0, 0, 1]);
	MultTop(m);
	XTranslate(-ex, -ey, -ez);
}
function XLoadMatrix(a){SetTop(new Float64Array(a));}
function XMultMatrix(a){MultTop(new Float64Array(a));}

// ======================================================================
// fixed-function state
// ======================================================================

let cur={c:[1, 1, 1, 1], n:[0, 0, 1], t:[0, 0, 0, 1]};
let ff={lighting:false, texture2d:false, fog:false, normalize:false, colorMaterial:false,
	twoSide:false, lmAmbient:[.2, .2, .2, 1], cmFace:GL_FRONT_AND_BACK, cmMode:0x1602,
	shade:0x1D01, pointSize:1, lineWidth:1, programPointSize:false,
	fogMode:0x0800, fogDensity:1, fogStart:0, fogEnd:1, fogColor:[0, 0, 0, 0],
	polyFront:GL_FILL, polyBack:GL_FILL, vp:[0, 0, 1, 1], cull:false};
let lights=[];
for(let i=0;i<8;i++)
	lights.push({on:false, a:[0, 0, 0, 1], d:(i===0)?[1, 1, 1, 1]:[0, 0, 0, 1], s:(i===0)?[1, 1, 1, 1]:[0, 0, 0, 1],
		p:[0, 0, 1, 0], sd:[0, 0, -1], se:0, sc:180, at:[1, 0, 0]});
function NewMaterial(){return {a:[.2, .2, .2, 1], d:[.8, .8, .8, 1], s:[0, 0, 0, 1], e:[0, 0, 0, 1], sh:0};}
let mats=[NewMaterial(), NewMaterial()]; // front, back
let lightVer=1, matlVer=1, miscVer=1;    // change with lights, materials, the rest

// texture units: bound texture ids and environment mode
let units=[];
for(let i=0;i<16;i++)units.push({tex:0, env:0x2100});
const SPARE_UNIT=15; // never bound (glActiveTexture stops below it)
let activeUnit=0;
let textures=new Map(); // id -> {t, w, h, mip, image}
let nextTexture=1;

let programs=new Map(); // id -> program record (see MakeProgram)
let nextProgram=1;
let curProgram=0;

let fbos=new Map();
let nextFbo=1;
let curFbo=0;

function Cap(cap, on)
{
	switch(cap)
	{
		case 0x0B50: ff.lighting=on; break;           // GL_LIGHTING
		case 0x0DE1: ff.texture2d=on; break;          // GL_TEXTURE_2D
		case 0x0B60: ff.fog=on; break;                // GL_FOG
		case 0x0BA1: ff.normalize=on; break;          // GL_NORMALIZE
		case 0x0B57:                                  // GL_COLOR_MATERIAL
			if(ff.colorMaterial&&!on)ColorToMaterial(cur.c);
			ff.colorMaterial=on;
			if(on)ColorToMaterial(cur.c);
			break;
		case 0x8642: ff.programPointSize=on; break;   // GL_VERTEX_PROGRAM_POINT_SIZE
		case 0x0B20: case 0x809D: case 0x8861: case 0x2A02: break; // line smooth, multisample, point sprite, offset line
		case 0x0BE2: case 0x0B44: case 0x0B71: case 0x0B90: case 0x8037: case 0x0C11:
			if(on)gl.enable(cap); else gl.disable(cap); // blend, cull, depth, stencil, offset fill, scissor
			if(cap===0x0B44)ff.cull=on;
			return;
		default:
			if((cap>=0x4000)&&(cap<0x4008)){lights[cap-0x4000].on=on;lightVer++;return;}
			return;
	}
	miscVer++;
	matlVer++;
}

// GL_COLOR_MATERIAL: the material follows the colour, and keeps it
function ColorToMaterial(c)
{
	const faces=(ff.cmFace===GL_FRONT)?[0]:(ff.cmFace===GL_BACK)?[1]:[0, 1];
	for(const f of faces)
	{
		const m=mats[f];
		switch(ff.cmMode)
		{
			case 0x1200: m.a=c.slice(); break;
			case 0x1201: m.d=c.slice(); break;
			case 0x1202: m.s=c.slice(); break;
			case 0x1600: m.e=c.slice(); break;
			default: m.a=c.slice(); m.d=c.slice(); break;
		}
	}
	matlVer++;
}

function XLight(light, pname, v)
{
	const L=lights[light-0x4000];
	if(!L)return;
	const mv=Top(GL_MODELVIEW);
	switch(pname)
	{
		case 0x1200: L.a=v.slice(0, 4); break;
		case 0x1201: L.d=v.slice(0, 4); break;
		case 0x1202: L.s=v.slice(0, 4); break;
		case 0x1203: // GL_POSITION, in eye coordinates
		{
			const p=[0, 0, 0, 0];
			for(let i=0;i<4;i++)p[i]=mv[i]*v[0]+mv[4+i]*v[1]+mv[8+i]*v[2]+mv[12+i]*v[3];
			L.p=p;
			break;
		}
		case 0x1204:
		{
			const d=[0, 0, 0];
			for(let i=0;i<3;i++)d[i]=mv[i]*v[0]+mv[4+i]*v[1]+mv[8+i]*v[2];
			L.sd=d;
			break;
		}
		case 0x1205: L.se=v[0]; break;
		case 0x1206: L.sc=v[0]; break;
		case 0x1207: L.at[0]=v[0]; break;
		case 0x1208: L.at[1]=v[0]; break;
		case 0x1209: L.at[2]=v[0]; break;
	}
	lightVer++;
}

function XMaterial(face, pname, v)
{
	const faces=(face===GL_FRONT)?[0]:(face===GL_BACK)?[1]:[0, 1];
	for(const f of faces)
	{
		const m=mats[f];
		switch(pname)
		{
			case 0x1200: m.a=v.slice(0, 4); break;
			case 0x1201: m.d=v.slice(0, 4); break;
			case 0x1202: m.s=v.slice(0, 4); break;
			case 0x1600: m.e=v.slice(0, 4); break;
			case 0x1601: m.sh=v[0]; break;
			case 0x1602: m.a=v.slice(0, 4); m.d=v.slice(0, 4); break;
		}
	}
	matlVer++;
}

function XLightModel(pname, v)
{
	if(pname===0x0B53)ff.lmAmbient=v.slice(0, 4);
	else if(pname===0x0B52)ff.twoSide=(v[0]!==0);
	lightVer++;
	miscVer++;
}

function XColorMaterial(face, mode){ff.cmFace=face;ff.cmMode=mode;if(ff.colorMaterial)ColorToMaterial(cur.c);miscVer++;}

function XFog(pname, v)
{
	switch(pname)
	{
		case 0x0B65: ff.fogMode=v[0]; break;
		case 0x0B62: ff.fogDensity=v[0]; break;
		case 0x0B63: ff.fogStart=v[0]; break;
		case 0x0B64: ff.fogEnd=v[0]; break;
		case 0x0B66: ff.fogColor=v.slice(0, 4); break;
	}
	miscVer++;
}

function XColor(r, g, b, a)
{
	cur.c=[r, g, b, a];
	if(ff.colorMaterial&&!imm&&(!rec||recExec))ColorToMaterial(cur.c);
}
function XNormal(x, y, z){cur.n=[x, y, z];}
function XTexCoord(s, t){cur.t=[s, t, 0, 1];}

// ======================================================================
// shaders: the fixed-function one, user programs
// ======================================================================

const FF_VS=`
in vec4 a_v; in vec3 a_n; in vec4 a_c; in vec4 a_t; in vec4 a_o; in float a_s;
uniform mat4 u_mv, u_pr, u_tm; uniform mat3 u_nm;
uniform float u_ps, u_lw; uniform vec2 u_vp;
uniform bool u_lit, u_two, u_norm, u_cm; uniform int u_cmm;
uniform vec4 u_lma;
uniform vec4 u_ma[2], u_md[2], u_ms[2], u_me[2]; uniform float u_msh[2];
uniform bool u_le[8]; uniform vec4 u_la[8], u_ld[8], u_ls[8], u_lp[8];
uniform vec3 u_lsd[8], u_lat[8]; uniform float u_lse[8], u_lsc[8];
FLATQ out vec4 v_fc; FLATQ out vec4 v_bc; out vec4 v_t; out float v_fz;
vec4 Light(int f, vec3 n, vec3 p, vec4 col)
{
	vec4 ma=u_ma[f], md=u_md[f], ms=u_ms[f], me=u_me[f];
	if(u_cm)
	{
		if(u_cmm==0){ma=col;md=col;}
		else if(u_cmm==1)ma=col;
		else if(u_cmm==2)md=col;
		else if(u_cmm==3)ms=col;
		else me=col;
	}
	vec3 c=me.rgb+ma.rgb*u_lma.rgb;
	for(int i=0;i<8;i++)
	{
		if(!u_le[i])continue;
		vec4 lp=u_lp[i];
		vec3 L;
		float att=1.0;
		if(lp.w==0.0)L=normalize(lp.xyz);
		else
		{
			vec3 d=lp.xyz/lp.w-p;
			float dl=length(d);
			L=d/max(dl, 1e-30);
			att=1.0/(u_lat[i].x+u_lat[i].y*dl+u_lat[i].z*dl*dl);
		}
		if(u_lsc[i]!=180.0)
		{
			float ca=dot(-L, normalize(u_lsd[i]));
			if(ca<cos(radians(u_lsc[i])))att=0.0;
			else if(u_lse[i]!=0.0)att*=pow(max(ca, 0.0), u_lse[i]);
		}
		vec3 t=ma.rgb*u_la[i].rgb;
		float nl=dot(n, L);
		if(nl>0.0)
		{
			t+=nl*md.rgb*u_ld[i].rgb;
			float nh=max(dot(n, normalize(L+vec3(0.0, 0.0, 1.0))), 0.0);
			float sp=(u_msh[f]==0.0)?1.0:pow(nh, u_msh[f]);
			t+=sp*ms.rgb*u_ls[i].rgb;
		}
		c+=att*t;
	}
	return vec4(clamp(c, 0.0, 1.0), clamp(md.a, 0.0, 1.0));
}
void main()
{
	vec4 ep=u_mv*a_v;
	vec4 cp=u_pr*ep;
	if(u_lw>0.0)
	{
		vec4 cq=u_pr*(u_mv*a_o);
		vec2 d=(cq.xy/cq.w-cp.xy/cp.w)*u_vp;
		vec2 axis=(abs(d.x)>=abs(d.y))?vec2(0.0, 1.0):vec2(1.0, 0.0);
		cp.xy+=axis*a_s*u_lw/u_vp*cp.w;
	}
	gl_Position=cp;
	gl_PointSize=u_ps;
	if(u_lit)
	{
		vec3 n=u_nm*a_n;
		if(u_norm)n=normalize(n);
		vec3 p=ep.xyz/ep.w;
		v_fc=Light(0, n, p, a_c);
		v_bc=u_two?Light(1, -n, p, a_c):v_fc;
	}
	else
	{
		v_fc=a_c;
		v_bc=a_c;
	}
	v_t=u_tm*a_t;
	v_fz=abs(ep.z/ep.w);
}`;

const FF_FS=`
FLATQ in vec4 v_fc; FLATQ in vec4 v_bc; in vec4 v_t; in float v_fz;
uniform bool u_tex, u_twof; uniform int u_env; uniform sampler2D u_s;
uniform int u_fog; uniform vec4 u_fc; uniform vec3 u_fp;
out vec4 o_c;
void main()
{
	vec4 c=(u_twof&&!gl_FrontFacing)?v_bc:v_fc;
	if(u_tex)
	{
		vec4 t=texture(u_s, v_t.xy/v_t.w);
		if(u_env==1)c=t;
		else if(u_env==2)c=vec4(mix(c.rgb, t.rgb, t.a), c.a);
		else c*=t;
	}
	if(u_fog>0)
	{
		float f;
		if(u_fog==1)f=(u_fp.z-v_fz)/(u_fp.z-u_fp.y);
		else if(u_fog==2)f=exp(-u_fp.x*v_fz);
		else f=exp(-(u_fp.x*v_fz)*(u_fp.x*v_fz));
		c.rgb=mix(u_fc.rgb, c.rgb, clamp(f, 0.0, 1.0));
	}
	o_c=c;
}`;

const HEADER='#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n';
const ATTRS=['sc_Vertex', 'sc_Normal', 'sc_Color', 'sc_MultiTexCoord0', 'a_o', 'a_s'];
const FF_ATTRS=['a_v', 'a_n', 'a_c', 'a_t', 'a_o', 'a_s'];

function Log(s){SC_Write(1, String.fromCharCode.apply(null, SC_utf8enc.encode(s)));}

function Compile(type, src, what)
{
	const sh=gl.createShader(type);
	gl.shaderSource(sh, src);
	gl.compileShader(sh);
	if(!gl.getShaderParameter(sh, gl.COMPILE_STATUS))
	{
		Log(((type===gl.VERTEX_SHADER)?'vertex':'fragment')+' shader ('+what+') failed to compile:\n'+gl.getShaderInfoLog(sh)+'\n');
		gl.deleteShader(sh);
		return null;
	}
	return sh;
}

function Link(vs, fs, attrs, what)
{
	const p=gl.createProgram();
	gl.attachShader(p, vs);
	gl.attachShader(p, fs);
	for(let i=0;i<attrs.length;i++)gl.bindAttribLocation(p, i, attrs[i]);
	gl.linkProgram(p);
	gl.deleteShader(vs);
	gl.deleteShader(fs);
	if(!gl.getProgramParameter(p, gl.LINK_STATUS))
	{
		Log('shader program ('+what+') failed to link:\n'+gl.getProgramInfoLog(p)+'\n');
		gl.deleteProgram(p);
		return null;
	}
	return p;
}

// a program record: the WebGL program, its uniforms by name (looked up
// once), the values last set (so unchanged ones are not set again)
function MakeProgram(p, user)
{
	return {p:p, user:user, loc:new Map(), vals:new Map(), matVer:0, lightVer:0, matlVer:0, miscVer:0,
		ulocs:[], unames:new Map(), rename:new Map(), builtins:[]};
}

function ULoc(pr, name)
{
	let l=pr.loc.get(name);
	if(l===undefined)
	{
		l=gl.getUniformLocation(pr.p, name);
		pr.loc.set(name, l);
	}
	return l;
}

// uniform setters that skip a value already set
function U1i(pr, name, v)
{
	if(pr.vals.get(name)===v)return;
	pr.vals.set(name, v);
	const l=ULoc(pr, name);
	if(l)gl.uniform1i(l, v);
}
function U1f(pr, name, v)
{
	if(pr.vals.get(name)===v)return;
	pr.vals.set(name, v);
	const l=ULoc(pr, name);
	if(l)gl.uniform1f(l, v);
}
function UV(pr, name, v)
{
	const key=v.join(',');
	if(pr.vals.get(name)===key)return;
	pr.vals.set(name, key);
	const l=ULoc(pr, name);
	if(!l)return;
	if(v.length===2)gl.uniform2fv(l, v);
	else if(v.length===3)gl.uniform3fv(l, v);
	else gl.uniform4fv(l, v);
}
function UM4(pr, name, m)
{
	const l=ULoc(pr, name);
	if(l)gl.uniformMatrix4fv(l, false, new Float32Array(m));
}
function UM3(pr, name, m)
{
	const l=ULoc(pr, name);
	if(l)gl.uniformMatrix3fv(l, false, m);
}

let ffPrograms=[null, null]; // smooth, flat

function FFProgram()
{
	const flat=(ff.shade===GL_FLAT)?1:0;
	if(!ffPrograms[flat])
	{
		const q=flat?'flat':'';
		const vs=Compile(gl.VERTEX_SHADER, HEADER+FF_VS.replace(/FLATQ/g, q), 'fixed function');
		const fs=Compile(gl.FRAGMENT_SHADER, HEADER+FF_FS.replace(/FLATQ/g, q), 'fixed function');
		const p=Link(vs, fs, FF_ATTRS, 'fixed function');
		ffPrograms[flat]=MakeProgram(p, false);
	}
	return ffPrograms[flat];
}

function SetupFF(pr, lw)
{
	if(pr.matVer!==matVer)
	{
		pr.matVer=matVer;
		const mv=Top(GL_MODELVIEW);
		UM4(pr, 'u_mv', mv);
		UM4(pr, 'u_pr', Top(GL_PROJECTION));
		UM4(pr, 'u_tm', Top(GL_TEXTURE));
		UM3(pr, 'u_nm', MNormal(mv));
	}
	if(pr.lightVer!==lightVer)
	{
		pr.lightVer=lightVer;
		UV(pr, 'u_lma', ff.lmAmbient);
		for(let i=0;i<8;i++)
		{
			const L=lights[i];
			U1i(pr, 'u_le['+i+']', L.on?1:0);
			if(!L.on)continue;
			UV(pr, 'u_la['+i+']', L.a);
			UV(pr, 'u_ld['+i+']', L.d);
			UV(pr, 'u_ls['+i+']', L.s);
			UV(pr, 'u_lp['+i+']', L.p);
			UV(pr, 'u_lsd['+i+']', L.sd);
			UV(pr, 'u_lat['+i+']', L.at);
			U1f(pr, 'u_lse['+i+']', L.se);
			U1f(pr, 'u_lsc['+i+']', L.sc);
		}
	}
	if(pr.matlVer!==matlVer)
	{
		pr.matlVer=matlVer;
		for(let f=0;f<2;f++)
		{
			const m=mats[f];
			UV(pr, 'u_ma['+f+']', m.a);
			UV(pr, 'u_md['+f+']', m.d);
			UV(pr, 'u_ms['+f+']', m.s);
			UV(pr, 'u_me['+f+']', m.e);
			U1f(pr, 'u_msh['+f+']', m.sh);
		}
	}
	if(pr.miscVer!==miscVer)
	{
		pr.miscVer=miscVer;
		U1i(pr, 'u_lit', ff.lighting?1:0);
		U1i(pr, 'u_two', ff.twoSide?1:0);
		U1i(pr, 'u_twof', (ff.twoSide&&ff.lighting)?1:0);
		U1i(pr, 'u_norm', ff.normalize?1:0);
		U1i(pr, 'u_cm', ff.colorMaterial?1:0);
		const cmm={0x1602:0, 0x1200:1, 0x1201:2, 0x1202:3, 0x1600:4}[ff.cmMode];
		U1i(pr, 'u_cmm', (cmm===undefined)?0:cmm);
		U1f(pr, 'u_ps', ff.pointSize);
		const fm=ff.fog?({0x2601:1, 0x0800:2, 0x0801:3}[ff.fogMode]||0):0;
		U1i(pr, 'u_fog', fm);
		UV(pr, 'u_fc', ff.fogColor);
		UV(pr, 'u_fp', [ff.fogDensity, ff.fogStart, ff.fogEnd]);
	}
	// the texture of unit 0, if it has an image (GL leaves texturing off otherwise)
	const u=units[0];
	const tex=ff.texture2d?textures.get(u.tex):null;
	const texOn=!!(tex&&tex.image);
	U1i(pr, 'u_tex', texOn?1:0);
	U1i(pr, 'u_env', (u.env===0x1E01)?1:(u.env===0x2101)?2:0);
	// without texturing the sampler reads an empty unit: WebGL refuses to
	// draw into a framebuffer whose texture a sampler of the program is on
	U1i(pr, 'u_s', texOn?0:SPARE_UNIT);
	U1f(pr, 'u_lw', lw);
	if(lw>0)UV(pr, 'u_vp', [ff.vp[2], ff.vp[3]]);
}

// built-in uniforms of user shaders (TranslateGLSL declares the ones used)
const BUILTIN_MATRICES={
	ModelViewMatrix:()=>Top(GL_MODELVIEW),
	ProjectionMatrix:()=>Top(GL_PROJECTION),
	ModelViewProjectionMatrix:()=>MMul(Top(GL_PROJECTION), Top(GL_MODELVIEW)),
	TextureMatrix0:()=>Top(GL_TEXTURE),
};

function SetupUser(pr)
{
	if(pr.matVer!==matVer)
	{
		pr.matVer=matVer;
		for(const b of pr.builtins)
		{
			if(b==='NormalMatrix'){UM3(pr, 'sc_NormalMatrix', MNormal(Top(GL_MODELVIEW)));continue;}
			const m=/^(.*?)(InverseTranspose|Inverse|Transpose)?$/.exec(b);
			let v=BUILTIN_MATRICES[m[1]]();
			if(m[2]==='Inverse')v=MInverse(v);
			else if(m[2]==='Transpose')v=MTranspose(v);
			else if(m[2]==='InverseTranspose')v=MTranspose(MInverse(v));
			UM4(pr, 'sc_'+b, v);
		}
	}
	U1f(pr, 'sc_PointSize', ff.pointSize);
	U1i(pr, 'sc_ProgramPointSize', ff.programPointSize?1:0);
}

// ---- GLSL 1.20 to GLSL ES 3.00 ----

// names that are reserved in GLSL ES 3.00 but not in GLSL 1.20
const RESERVED=['texture', 'sample', 'flat', 'smooth', 'layout', 'uint', 'buffer', 'shared', 'filter',
	'active', 'common', 'partition', 'resource', 'patch', 'subroutine', 'noperspective', 'superp'];

// comments become spaces (same length), so positions and lines stay
function Masked(src)
{
	return src.replace(/\/\*[\s\S]*?\*\/|\/\/[^\n]*/g, m=>m.replace(/[^\n]/g, ' '));
}

// The translation: {head, body}; body is the program's source with the
// names changed, its lines where they were (head ends with '#line 1').
function TranslateGLSL(src, vertex, pr)
{
	let s=src.replace(/\r\n?/g, '\n');
	// #version and #extension lines go (blank, so line numbers stay)
	s=s.replace(/^[ \t]*#[ \t]*(version|extension)\b[^\n]*/gm, '');
	for(const r of RESERVED)
	{
		const re=new RegExp('\\b'+r+'\\b', 'g');
		if(re.test(Masked(s)))
		{
			pr.rename.set(r, 'sc_r_'+r);
			s=s.replace(re, 'sc_r_'+r);
		}
	}
	s=s.replace(/\btexture2D(Lod|Proj)?\s*\(/g, function(m, x){return (x==='Lod')?'textureLod(':(x==='Proj')?'textureProj(':'texture(';});
	s=s.replace(/\btextureCube\s*\(/g, 'texture(');
	let decl='';
	const used=function(name){return new RegExp('\\b'+name+'\\b').test(s);};
	if(vertex)
	{
		s=s.replace(/\battribute\b/g, 'in').replace(/\bvarying\b/g, 'out');
		const ins={gl_Vertex:'vec4 sc_Vertex', gl_Normal:'vec3 sc_Normal', gl_Color:'vec4 sc_Color', gl_MultiTexCoord0:'vec4 sc_MultiTexCoord0'};
		for(const k in ins)
			if(used(k)){decl+='in '+ins[k]+';\n';s=s.replace(new RegExp('\\b'+k+'\\b', 'g'), ins[k].split(' ')[1]);}
		if(used('gl_FrontColor')){decl+='out vec4 sc_FrontColor;\n';s=s.replace(/\bgl_FrontColor\b/g, 'sc_FrontColor');}
		decl+='uniform float sc_PointSize;\nuniform bool sc_ProgramPointSize;\n';
	}
	else
	{
		s=s.replace(/\bvarying\b/g, 'in');
		if(used('gl_Color')){decl+='in vec4 sc_FrontColor;\n';s=s.replace(/\bgl_Color\b/g, 'sc_FrontColor');}
		if(used('gl_FragColor')||used('gl_FragData'))
		{
			decl+='out vec4 sc_FragColor;\n';
			s=s.replace(/\bgl_FragData\s*\[\s*0\s*\]/g, 'sc_FragColor').replace(/\bgl_FragColor\b/g, 'sc_FragColor');
		}
	}
	for(let k=0;k<8;k++)
	{
		const re=new RegExp('\\bgl_TexCoord\\s*\\[\\s*'+k+'\\s*\\]', 'g');
		if(re.test(s)){decl+=(vertex?'out':'in')+' vec4 sc_TexCoord'+k+';\n';s=s.replace(re, 'sc_TexCoord'+k);}
	}
	s=s.replace(/\bgl_TextureMatrix\s*\[\s*0\s*\]/g, 'gl_TextureMatrix0');
	const builtins=[];
	s=s.replace(/\bgl_(ModelViewProjectionMatrix|ModelViewMatrix|ProjectionMatrix|TextureMatrix0)(InverseTranspose|Inverse|Transpose)?\b|\bgl_NormalMatrix\b/g, function(m, a, b)
	{
		const name=a?(a+(b||'')):'NormalMatrix';
		if(builtins.indexOf(name)<0)builtins.push(name);
		return 'sc_'+name;
	});
	for(const b of builtins)
	{
		decl+='uniform '+((b==='NormalMatrix')?'mat3':'mat4')+' sc_'+b+';\n';
		if(pr.builtins.indexOf(b)<0)pr.builtins.push(b);
	}
	if(vertex)
	{
		s=s.replace(/\bvoid\s+main\s*\(\s*(void)?\s*\)/, 'void sc_main()');
		s+='\nvoid main(){gl_PointSize=sc_PointSize;sc_main();if(!sc_ProgramPointSize)gl_PointSize=sc_PointSize;}\n';
	}
	return {head:HEADER+decl+'#line 1\n', body:s};
}

function TryCompile(type, src)
{
	const sh=gl.createShader(type);
	gl.shaderSource(sh, src);
	gl.compileShader(sh);
	if(gl.getShaderParameter(sh, gl.COMPILE_STATUS))return {sh:sh, log:''};
	const log=gl.getShaderInfoLog(sh)||'error';
	gl.deleteShader(sh);
	return {sh:null, log:log};
}

// the lines (of the body) with errors in a compile log
function ErrorLines(log)
{
	const out=[];
	const re=/ERROR:\s*\d+:(\d+):/g;
	let m;
	while((m=re.exec(log)))out.push(+m[1]);
	return out;
}

// Compiles a translation. GLSL ES has no implicit int to float, which GLSL
// 1.20 has (pow(x, 2), 2*v, float a=1): while the compiler rejects a line,
// its integer literals are made floats ('2' -> '2.0') one at a time, each
// kept only if the shader then has fewer errors (or its first error comes
// later). An int that has to stay one (an index, an int variable) is not
// changed, since changing it does not help.
function CompileGLSL(type, t, what)
{
	let lines=t.body.split('\n');
	let r=TryCompile(type, t.head+lines.join('\n'));
	const score=function(log){const e=ErrorLines(log);return [e.length, e.length?e[0]:0];};
	const better=function(a, b){return (a[0]<b[0])||((a[0]===b[0])&&(a[1]>b[1]));};
	for(let iter=0;!r.sh&&(iter<400);iter++)
	{
		const errs=ErrorLines(r.log);
		if(!errs.length)break;
		const L=errs[0]-1;
		if((L<0)||(L>=lines.length))break;
		const masked=Masked(lines.join('\n')).split('\n')[L];
		if(/^\s*#/.test(masked))break;
		const re=/(^|[^\w.])(\d+)(?![\w.])/g;
		const cand=[];
		let m;
		while((m=re.exec(masked)))cand.push(m.index+m[1].length+m[2].length);
		const s0=score(r.log);
		let improved=false;
		for(const end of cand)
		{
			const trial=lines.slice();
			trial[L]=trial[L].slice(0, end)+'.0'+trial[L].slice(end);
			const tr=TryCompile(type, t.head+trial.join('\n'));
			if(tr.sh||better(score(tr.log), s0))
			{
				lines=trial;
				r=tr;
				improved=true;
				break;
			}
		}
		if(!improved)break;
	}
	if(!r.sh)
		Log(((type===gl.VERTEX_SHADER)?'vertex':'fragment')+' shader ('+what+') failed to compile:\n'+r.log+'\n');
	return r.sh;
}

function CreateProgram(vsSrc, fsSrc, vsName, fsName)
{
	const pr=MakeProgram(null, true);
	const vs=CompileGLSL(gl.VERTEX_SHADER, TranslateGLSL(vsSrc, true, pr), vsName);
	if(!vs)return 0;
	const fs=CompileGLSL(gl.FRAGMENT_SHADER, TranslateGLSL(fsSrc, false, pr), fsName);
	if(!fs){gl.deleteShader(vs);return 0;}
	const p=Link(vs, fs, ATTRS, vsName+' + '+fsName);
	if(!p)return 0;
	pr.p=p;
	const id=nextProgram++;
	programs.set(id, pr);
	return id;
}
// ======================================================================
// drawing
// ======================================================================

// A draw: n vertices, attribute arrays by location (0 position, 1 normal,
// 2 colour, 3 texture coordinate, 4 the other end of a wide line, 5 its
// side), each {d:Float32Array, s:components} or null for the current value.

let streamBufs=[];
let streamIdx=null;

function StreamBuf(loc)
{
	if(!streamBufs[loc])streamBufs[loc]=gl.createBuffer();
	return streamBufs[loc];
}

// the vertex sequence of polygons as triangles; each triangle ends with the
// vertex GL takes a flat colour from
function Triangulate(mode, seq)
{
	const n=seq.length, out=[];
	if(mode===GL_QUADS)
		for(let i=0;i+3<n;i+=4)out.push(seq[i], seq[i+1], seq[i+3], seq[i+1], seq[i+2], seq[i+3]);
	else if(mode===GL_QUAD_STRIP)
		for(let i=0;i+3<n;i+=2)out.push(seq[i], seq[i+1], seq[i+3], seq[i+2], seq[i], seq[i+3]);
	else if(mode===GL_POLYGON)
		for(let i=1;i+1<n;i++)out.push(seq[i], seq[i+1], seq[0]);
	return out;
}

// the edges of each polygon (glPolygonMode GL_LINE)
function Edges(mode, seq)
{
	const n=seq.length, out=[];
	const poly=function(v){for(let k=0;k<v.length;k++)out.push(v[k], v[(k+1)%v.length]);};
	switch(mode)
	{
		case GL_TRIANGLES: for(let i=0;i+2<n;i+=3)poly([seq[i], seq[i+1], seq[i+2]]); break;
		case GL_TRIANGLE_STRIP: for(let i=0;i+2<n;i++)poly([seq[i], seq[i+1], seq[i+2]]); break;
		case GL_TRIANGLE_FAN: for(let i=1;i+1<n;i++)poly([seq[0], seq[i], seq[i+1]]); break;
		case GL_QUADS: for(let i=0;i+3<n;i+=4)poly([seq[i], seq[i+1], seq[i+2], seq[i+3]]); break;
		case GL_QUAD_STRIP: for(let i=0;i+3<n;i+=2)poly([seq[i], seq[i+1], seq[i+3], seq[i+2]]); break;
		case GL_POLYGON: poly(seq); break;
	}
	return out;
}

function Segments(mode, seq)
{
	const n=seq.length, out=[];
	if(mode===GL_LINES)for(let i=0;i+1<n;i+=2)out.push(seq[i], seq[i+1]);
	else
	{
		for(let i=0;i+1<n;i++)out.push(seq[i], seq[i+1]);
		if((mode===GL_LINE_LOOP)&&(n>2))out.push(seq[n-1], seq[0]);
	}
	return out;
}

function Seq(n, idx)
{
	if(idx)return Array.from(idx);
	const s=new Array(n);
	for(let i=0;i<n;i++)s[i]=i;
	return s;
}

const isPoly=m=>(m>=GL_TRIANGLES)&&(m<=GL_POLYGON);
const isLine=m=>(m>=GL_LINES)&&(m<=GL_LINE_STRIP);

// the primitives WebGL can draw: {mode, idx (Uint32Array or null)}
function Prims(mode, n, idx)
{
	if(isPoly(mode)&&(ff.polyFront!==GL_FILL))
	{
		const seq=Seq(n, idx);
		if(ff.polyFront===GL_POINT)return {mode:GL_POINTS, idx:new Uint32Array(seq)};
		return {mode:GL_LINES, idx:new Uint32Array(Edges(mode, seq))};
	}
	if(mode>=GL_QUADS)return {mode:GL_TRIANGLES, idx:new Uint32Array(Triangulate(mode, Seq(n, idx)))};
	return {mode:mode, idx:idx};
}

// lines wider than a pixel: 4 vertices per segment, drawn as 2 triangles
function WideLines(mode, n, attrs, idx)
{
	const seg=Segments(mode, Seq(n, idx));
	const ns=seg.length/2, m=ns*4;
	const out=[];
	for(let loc=0;loc<4;loc++)
	{
		const a=attrs[loc];
		if(!a){out.push(null);continue;}
		const s=a.s, d=new Float32Array(m*s);
		for(let k=0;k<ns;k++)
			for(let c=0;c<4;c++)
			{
				const v=seg[2*k+(c>>1)];
				for(let q=0;q<s;q++)d[(4*k+c)*s+q]=a.d[v*s+q];
			}
		out.push({d:d, s:s});
	}
	const p=attrs[0], s=p.s, o=new Float32Array(m*s), side=new Float32Array(m);
	for(let k=0;k<ns;k++)
		for(let c=0;c<4;c++)
		{
			const v=seg[2*k+1-(c>>1)];
			for(let q=0;q<s;q++)o[(4*k+c)*s+q]=p.d[v*s+q];
			side[4*k+c]=(c&1)?-1:1;
		}
	out.push({d:o, s:s}, {d:side, s:1});
	const ti=new Uint32Array(ns*6);
	for(let k=0;k<ns;k++)ti.set([4*k, 4*k+1, 4*k+2, 4*k+1, 4*k+3, 4*k+2], 6*k);
	return {n:m, attrs:out, idx:ti};
}

function CurAttr(loc)
{
	if(loc===1)return [cur.n[0], cur.n[1], cur.n[2], 1];
	if(loc===2)return cur.c;
	if(loc===3)return cur.t;
	if(loc===0)return [0, 0, 0, 1];
	return [0, 0, 0, 0];
}

// Draws n vertices. baked: a display list's draw (see Bake), whose
// attribute buffers are made once; its primitives are converted once for
// each glPolygonMode.
function Draw(mode, n, attrs, idx, baked)
{
	if(!gl||(n<=0))return;
	const user=curProgram?programs.get(curProgram):null;
	let prims, bufs=null, ibuf=null;
	if(baked)
	{
		if(!baked.bufs)
		{
			baked.bufs=[];
			for(let loc=0;loc<6;loc++)
			{
				const a=attrs[loc];
				if(!a)continue;
				baked.bufs[loc]=gl.createBuffer();
				gl.bindBuffer(gl.ARRAY_BUFFER, baked.bufs[loc]);
				gl.bufferData(gl.ARRAY_BUFFER, a.d, gl.STATIC_DRAW);
			}
			baked.prims=new Map();
		}
		const key=isPoly(mode)?ff.polyFront:GL_FILL;
		prims=baked.prims.get(key);
		if(!prims)
		{
			prims=Prims(mode, n, idx);
			if(prims.idx)
			{
				prims.buf=gl.createBuffer();
				gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, prims.buf);
				gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, prims.idx, gl.STATIC_DRAW);
			}
			baked.prims.set(key, prims);
		}
		bufs=baked.bufs;
		ibuf=prims.buf||null;
	}
	else
		prims=Prims(mode, n, idx);
	let lw=0;
	if(!user&&isLine(prims.mode))
	{
		const w=Math.max(1, Math.round(ff.lineWidth));
		if(w>1)
		{
			const wl=WideLines(prims.mode, n, attrs, prims.idx);
			n=wl.n;attrs=wl.attrs;prims={mode:GL_TRIANGLES, idx:wl.idx};
			bufs=null;ibuf=null;
			lw=w;
		}
	}
	const pr=user||FFProgram();
	if(!pr||!pr.p)return;
	gl.useProgram(pr.p);
	if(user)SetupUser(pr);
	else SetupFF(pr, lw);
	for(let loc=0;loc<6;loc++)
	{
		const a=attrs[loc];
		if(a)
		{
			gl.enableVertexAttribArray(loc);
			if(bufs&&bufs[loc])gl.bindBuffer(gl.ARRAY_BUFFER, bufs[loc]);
			else
			{
				gl.bindBuffer(gl.ARRAY_BUFFER, StreamBuf(loc));
				gl.bufferData(gl.ARRAY_BUFFER, a.d, gl.STREAM_DRAW);
			}
			gl.vertexAttribPointer(loc, a.s, gl.FLOAT, false, 0, 0);
		}
		else
		{
			gl.disableVertexAttribArray(loc);
			gl.vertexAttrib4fv(loc, CurAttr(loc));
		}
	}
	if(prims.idx)
	{
		if(ibuf)gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, ibuf);
		else
		{
			if(!streamIdx)streamIdx=gl.createBuffer();
			gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, streamIdx);
			gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, prims.idx, gl.STREAM_DRAW);
		}
		// wide lines are triangles here, but lines are never culled
		if(lw&&ff.cull)gl.disable(gl.CULL_FACE);
		if(prims.idx.length)gl.drawElements(prims.mode, prims.idx.length, gl.UNSIGNED_INT, 0);
		if(lw&&ff.cull)gl.enable(gl.CULL_FACE);
	}
	else
		gl.drawArrays(prims.mode, 0, n);
}

// ---- glBegin .. glEnd ----

let imm=null; // {mode, n, v, nn, c, t} while between glBegin and glEnd

function Grow(a, need)
{
	if(need<=a.length)return a;
	const b=new Float32Array(Math.max(need, a.length*2));
	b.set(a);
	return b;
}

function XBegin(mode)
{
	imm={mode:mode, n:0, v:new Float32Array(256), nn:new Float32Array(192), c:new Float32Array(256), t:new Float32Array(256)};
}

function XVertex(x, y, z, w)
{
	const m=imm;
	if(!m)return;
	const i=m.n++;
	if(m.n*4>m.v.length){m.v=Grow(m.v, m.n*4);m.nn=Grow(m.nn, m.n*3);m.c=Grow(m.c, m.n*4);m.t=Grow(m.t, m.n*4);}
	m.v[i*4]=x;m.v[i*4+1]=y;m.v[i*4+2]=z;m.v[i*4+3]=w;
	const n=cur.n, c=cur.c, t=cur.t;
	m.nn[i*3]=n[0];m.nn[i*3+1]=n[1];m.nn[i*3+2]=n[2];
	m.c[i*4]=c[0];m.c[i*4+1]=c[1];m.c[i*4+2]=c[2];m.c[i*4+3]=c[3];
	m.t[i*4]=t[0];m.t[i*4+1]=t[1];m.t[i*4+2]=t[2];m.t[i*4+3]=t[3];
}

function XEnd()
{
	const m=imm;
	imm=null;
	if(!m)return;
	const n=m.n;
	const attrs=[{d:m.v.subarray(0, n*4), s:4}, {d:m.nn.subarray(0, n*3), s:3}, {d:m.c.subarray(0, n*4), s:4}, {d:m.t.subarray(0, n*4), s:4}, null, null];
	if(rec)
	{
		// in a list, a colour, normal or texture coordinate the list never
		// set is the one current when the list runs
		const own=[true, recSet.n, recSet.c, recSet.t];
		const b=Bake(m.mode, n, attrs.map((a, i)=>(i<4)&&!own[i]?null:a), null);
		b.end={c:recSet.c?cur.c:null, n:recSet.n?cur.n:null, t:recSet.t?cur.t:null};
		rec.push([DrawBaked, [b]]);
		if(!recExec)return;
	}
	if(ff.colorMaterial)ColorToMaterial(cur.c);
	Draw(m.mode, n, attrs, null, null);
}

// ---- display lists ----

let lists=new Map();  // id -> [[function, args]...]
let nextList=1;
let rec=null;         // the list being compiled
let recId=0, recExec=false;
let recSaved=null;    // the current values when GL_COMPILE started
let recSet={c:false, n:false, t:false}; // set by the list so far

// a draw kept in a display list: the data copied; buffers are made at the
// first draw. Attributes it has no array for take the current value then.
function Bake(mode, n, attrs, idx)
{
	const copy=attrs.map(a=>a?{d:new Float32Array(a.d), s:a.s}:null);
	return {mode:mode, n:n, attrs:copy, idx:idx?new Uint32Array(idx):null, bufs:null, prims:null, end:null};
}

function DrawBaked(b)
{
	if(b.end&&b.end.c&&ff.colorMaterial)ColorToMaterial(b.end.c);
	Draw(b.mode, b.n, b.attrs, b.idx, b);
	if(b.end)
	{
		if(b.end.c)cur.c=b.end.c;
		if(b.end.n)cur.n=b.end.n;
		if(b.end.t)cur.t=b.end.t;
	}
}

function XCallList(id)
{
	const l=lists.get(id);
	if(!l)return;
	for(const op of l)op[0].apply(null, op[1]);
}

// records a call while a list is compiled; true when it must not run now
function Rec(f, args)
{
	if(!rec)return false;
	rec.push([f, args]);
	return !recExec;
}

// ---- vertex arrays ----

let arrays=[null, null, null, null]; // by location: {addr, s}

function ReadDoubles(addr, count)
{
	const out=new Float32Array(count);
	if((addr&7)===0)
		out.set(new Float64Array(membuf, addr, count));
	else
		for(let i=0;i<count;i++)out[i]=memdv.getFloat64(addr+i*8, true);
	return out;
}

function ArrayAttrs(first, count)
{
	const attrs=[];
	for(let loc=0;loc<4;loc++)
	{
		const a=arrays[loc];
		attrs.push(a?{d:ReadDoubles(a.addr+first*a.s*8, count*a.s), s:a.s}:null);
	}
	attrs.push(null, null);
	return attrs;
}

function XDrawArrays(mode, first, count)
{
	if(!arrays[0]||(count<=0))return;
	const attrs=ArrayAttrs(first, count);
	if(rec)
	{
		rec.push([DrawBaked, [Bake(mode, count, attrs, null)]]);
		if(!recExec)return;
	}
	Draw(mode, count, attrs, null, null);
}

function XDrawElements(mode, count, addr)
{
	if(!arrays[0]||(count<=0))return;
	const idx=new Uint32Array(memint32.buffer, addr, count).slice();
	let max=0;
	for(let i=0;i<count;i++)if(idx[i]>max)max=idx[i];
	const attrs=ArrayAttrs(0, max+1);
	if(rec)
	{
		rec.push([DrawBaked, [Bake(mode, max+1, attrs, idx)]]);
		if(!recExec)return;
	}
	Draw(mode, max+1, attrs, idx, null);
}

// ======================================================================
// textures and framebuffers
// ======================================================================

function BoundTex(){return textures.get(units[activeUnit].tex);}

function AfterImage(t)
{
	t.image=true;
	if(t.mip)gl.generateMipmap(gl.TEXTURE_2D);
}

function ARGBToRGBA(addr, count)
{
	const d=new Uint8Array(count*4);
	for(let i=0;i<count;i++)
	{
		const a=addr+i*4, o=i*4;
		d[o]=mem8[a+2];d[o+1]=mem8[a+1];d[o+2]=mem8[a];d[o+3]=mem8[a+3];
	}
	return d;
}

function XBindTexture(target, id)
{
	units[activeUnit].tex=id;
	const t=textures.get(id);
	gl.bindTexture(gl.TEXTURE_2D, t?t.t:null);
}

function XTexParameter(target, pname, v)
{
	const t=BoundTex();
	if(pname===0x8191){if(t)t.mip=!!v;return;}           // GL_GENERATE_MIPMAP
	if(pname===0x84FE)                                    // anisotropy
	{
		if(extAniso)gl.texParameterf(gl.TEXTURE_2D, 0x84FE, Math.max(1, Math.min(v, maxAniso)));
		return;
	}
	if(pname===0x2802||pname===0x2803)
	{
		if(v===0x2900)v=gl.CLAMP_TO_EDGE; // GL_CLAMP
	}
	gl.texParameteri(gl.TEXTURE_2D, pname, v);
}

function XTexEnv(target, pname, v){if(pname===0x2200)units[activeUnit].env=v;}

function XCopyTexImage2D(target, level, ifmt, x, y, w, h, border)
{
	const t=BoundTex();
	if(!t)return;
	// the window has no alpha: GL_RGBA from it is GL_RGB here
	if((curFbo===0)&&((ifmt===gl.RGBA)||(ifmt===4)))ifmt=gl.RGB;
	if(ifmt===3)ifmt=gl.RGB;
	gl.copyTexImage2D(gl.TEXTURE_2D, level, ifmt, x, y, w, h, 0);
	t.w=w;t.h=h;
	if(level===0)AfterImage(t);
}

function XCopyTexSubImage2D(target, level, xo, yo, x, y, w, h)
{
	const t=BoundTex();
	if(!t)return;
	gl.copyTexSubImage2D(gl.TEXTURE_2D, level, xo, yo, x, y, w, h);
	if((level===0)&&t.mip)gl.generateMipmap(gl.TEXTURE_2D);
}

function XTexImage2D(w, h, data)
{
	const t=BoundTex();
	if(!t)return;
	gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, w, h, 0, gl.RGBA, gl.UNSIGNED_BYTE, data);
	t.w=w;t.h=h;
	AfterImage(t);
}

function XTexSubImage2D(x, y, w, h, data)
{
	const t=BoundTex();
	if(!t)return;
	gl.texSubImage2D(gl.TEXTURE_2D, 0, x, y, w, h, gl.RGBA, gl.UNSIGNED_BYTE, data);
	if(t.mip)gl.generateMipmap(gl.TEXTURE_2D);
}

function XActiveTexture(unit)
{
	const u=unit-0x84C0;
	if((u<0)||(u>=SPARE_UNIT))return;
	activeUnit=u;
	gl.activeTexture(unit);
}

// ======================================================================
// the window
// ======================================================================

function Fit(full, W, H)
{
	if(!canvas)return false;
	if(full)
	{
		const dpr=window.devicePixelRatio||1;
		const w=Math.max(1, Math.round(W*dpr)), h=Math.max(1, Math.round(H*dpr));
		if((canvas.width!==w)||(canvas.height!==h)){canvas.width=w;canvas.height=h;resized=true;}
		canvas.style.width=W+'px';
		canvas.style.height=H+'px';
		canvas.classList.add('smooth');
		return true;
	}
	if((canvas.width!==baseW)||(canvas.height!==baseH)){canvas.width=baseW;canvas.height=baseH;resized=true;}
	canvas.classList.remove('smooth');
	return false;
}

function Init(w, h, title)
{
	if(gl)return 1;
	if(SC_isNode||(typeof document==='undefined'))
	{
		Log('glwInit: no OpenGL window under Node, open the page (Scinc -js writes it)\n');
		return 0;
	}
	baseW=Math.max(1, w);baseH=Math.max(1, h);
	canvas=document.createElement('canvas');
	canvas.width=baseW;
	canvas.height=baseH;
	canvas.tabIndex=0;
	gl=canvas.getContext('webgl2', {antialias:samples>1, depth:true, stencil:true, alpha:false,
		premultipliedAlpha:false, preserveDrawingBuffer:true});
	if(!gl)
	{
		Log('glwInit: this browser has no WebGL 2\n');
		canvas=null;
		return 0;
	}
	if(samples>1)
	{
		const got=gl.getContextAttributes().antialias;
		if(!got)Log('glwInit: '+samples+'-sample anti-aliasing unavailable, continuing without\n');
	}
	extAniso=gl.getExtension('EXT_texture_filter_anisotropic');
	if(extAniso)maxAniso=gl.getParameter(extAniso.MAX_TEXTURE_MAX_ANISOTROPY_EXT);
	extFloat=gl.getExtension('EXT_color_buffer_float');
	gl.getExtension('OES_texture_float_linear');
	gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
	gl.pixelStorei(gl.PACK_ALIGNMENT, 1);
	ff.vp=[0, 0, baseW, baseH];
	winId=SC_nextWin++;
	canvas.dataset.win=winId;
	SC_screensEl.appendChild(canvas);
	document.body.classList.add('graphics');
	SC_fullEl.style.display=(document.fullscreenEnabled||document.webkitFullscreenEnabled)?'inline-block':'none';
	SC_zoomEl.style.display='inline-flex';
	SC_windows.set(winId, {rt:-1, canvas:canvas, sx:1, sy:1, onKey:OnKey, fit:Fit});
	SC_FitWindows();
	AttachInput(canvas);
	if(document.activeElement===SC_inEl)SC_inEl.blur();
	canvas.focus({preventScroll:true});
	if(title)document.title=SC_ReadStr(title);
	resized=true;
	t0=performance.now();
	return 1;
}

// GL rows (bottom-up) as a 24-bit BMP file
function BMP(w, h, rgba)
{
	const row=(w*3+3)&~3, size=54+row*h;
	const b=new Uint8Array(size), dv=new DataView(b.buffer);
	b[0]=66;b[1]=77;
	dv.setUint32(2, size, true);dv.setUint32(10, 54, true);dv.setUint32(14, 40, true);
	dv.setInt32(18, w, true);dv.setInt32(22, h, true);dv.setUint16(26, 1, true);dv.setUint16(28, 24, true);
	dv.setUint32(34, row*h, true);dv.setInt32(38, 2835, true);dv.setInt32(42, 2835, true);
	for(let y=0;y<h;y++)
		for(let x=0;x<w;x++)
		{
			const s=(y*w+x)*4, d=54+y*row+x*3;
			b[d]=rgba[s+2];b[d+1]=rgba[s+1];b[d+2]=rgba[s];
		}
	return b;
}

function Download(name, bytes, type)
{
	const a=document.createElement('a');
	a.href=URL.createObjectURL(new Blob([bytes], {type:type}));
	a.download=name;
	document.body.appendChild(a);
	a.click();
	a.remove();
	setTimeout(function(){URL.revokeObjectURL(a.href);}, 60000);
}

function F4(addr){return Array.from(ReadDoubles(addr, 4));}

// ======================================================================
// the functions of scgl.h
// ======================================================================

// ---- window / input ----
function glwMultisample_wrapper(n){samples=n;}
function glwInit_wrapper(w, h, title){return Init(w, h, title);}
function glwPoll_wrapper()
{
	const p=pending;
	pending=[];
	for(const f of p)f();
	return quitAsked?0:1;
}
function glwSwap_wrapper()
{
	if(SC_resumed){SC_resumed=false;return;}
	if(!gl)return;
	gl.flush();
	SC_Suspend('frame');
}
function glwDone_wrapper(){} // the page keeps the last frame
function glwTime_wrapper(){return (performance.now()-t0)/1000;}
function glwRandomSeed_wrapper(){return (Math.random()*0x7fffffff)|0;}
function glwSetTitle_wrapper(title){if(typeof document!=='undefined')document.title=SC_ReadStr(title);}
function glwSwapInterval_wrapper(n){swapInterval=n;}
function glwWidth_wrapper(){return canvas?canvas.width:0;}
function glwHeight_wrapper(){return canvas?canvas.height:0;}
function glwResized_wrapper(){const r=resized?1:0;resized=false;return r;}
function glwGetKey_wrapper(){return keys.length?keys.shift():0;}
function glwKeyDown_wrapper(key)
{
	if((key>=65)&&(key<=90))key+=32;
	for(const k of held.values())if(k===key)return 1;
	return 0;
}
function glwNextEvent_wrapper(e)
{
	if(!evq.length)return 0;
	const v=evq.shift();
	for(let i=0;i<5;i++)PutInt(e+i*4, v[i]);
	return 1;
}
function glwEventCount_wrapper(){return evq.length;}
function glwWaitEvent_wrapper(ms)
{
	if(SC_resumed){SC_resumed=false;return pending.length?1:0;}
	if(pending.length||!canvas)return pending.length?1:0;
	SC_Suspend('event', ms);
}
function glwCancelQuit_wrapper(){quitAsked=false;}
function glwMouseX_wrapper(){return mouseX;}
function glwMouseY_wrapper(){return mouseY;}
function glwMouseButtons_wrapper(){return mouseButtons;}
function glwMouseWheel_wrapper(){const w=mouseWheel;mouseWheel=0;return w;}
function glwSetFullscreen_wrapper(on)
{
	if(!canvas)return;
	const el=SC_screensEl;
	if(on&&(document.fullscreenElement!==el))
	{
		if(el.requestFullscreen)el.requestFullscreen().catch(function(){});
		else if(el.webkitRequestFullscreen)el.webkitRequestFullscreen();
	}
	else if(!on&&document.fullscreenElement)
		document.exitFullscreen().catch(function(){});
}
function glwRelativeMouse_wrapper(on)
{
	if(!canvas)return;
	if(on){if(canvas.requestPointerLock)try{const r=canvas.requestPointerLock();if(r&&r.catch)r.catch(function(){});}catch(e){}}
	else if(document.pointerLockElement)document.exitPointerLock();
}
function glwMouseDelta_wrapper(d){PutInt(d, mouseDX);PutInt(d+4, mouseDY);mouseDX=0;mouseDY=0;}
function glwSaveBMP_wrapper(path)
{
	if(!gl)return 0;
	const w=gl.drawingBufferWidth, h=gl.drawingBufferHeight;
	const px=new Uint8Array(w*h*4);
	gl.bindFramebuffer(gl.FRAMEBUFFER, null);
	gl.readPixels(0, 0, w, h, gl.RGBA, gl.UNSIGNED_BYTE, px);
	const f=fbos.get(curFbo);
	if(f)gl.bindFramebuffer(gl.FRAMEBUFFER, f);
	Download(SC_ReadStr(path).replace(/^.*[\/\\]/, ''), BMP(w, h, px), 'image/bmp');
	return 1;
}

// ---- state ----
function glEnable_wrapper(cap){if(Rec(Cap, [cap, true]))return;Cap(cap, true);}
function glDisable_wrapper(cap){if(Rec(Cap, [cap, false]))return;Cap(cap, false);}
function XClear(mask){gl.clear(mask&(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT|gl.STENCIL_BUFFER_BIT));}
function glClear_wrapper(mask){if(Rec(XClear, [mask]))return;XClear(mask);}
function XClearColor(r, g, b, a){gl.clearColor(r, g, b, a);}
function glClearColor_wrapper(r, g, b, a){if(Rec(XClearColor, [r, g, b, a]))return;XClearColor(r, g, b, a);}
function XClearDepth(d){gl.clearDepth(d);}
function glClearDepth_wrapper(d){if(Rec(XClearDepth, [d]))return;XClearDepth(d);}
function XViewport(x, y, w, h){ff.vp=[x, y, w, h];gl.viewport(x, y, w, h);}
function glViewport_wrapper(x, y, w, h){if(Rec(XViewport, [x, y, w, h]))return;XViewport(x, y, w, h);}
function XShadeModel(m){ff.shade=m;}
function glShadeModel_wrapper(m){if(Rec(XShadeModel, [m]))return;XShadeModel(m);}
function XCullFace(m){gl.cullFace(m);}
function glCullFace_wrapper(m){if(Rec(XCullFace, [m]))return;XCullFace(m);}
function XFrontFace(m){gl.frontFace(m);}
function glFrontFace_wrapper(m){if(Rec(XFrontFace, [m]))return;XFrontFace(m);}
function XPolygonMode(face, mode)
{
	if(face!==GL_BACK)ff.polyFront=mode;
	if(face!==GL_FRONT)ff.polyBack=mode;
}
function glPolygonMode_wrapper(face, mode){if(Rec(XPolygonMode, [face, mode]))return;XPolygonMode(face, mode);}
function XDepthFunc(f){gl.depthFunc(f);}
function glDepthFunc_wrapper(f){if(Rec(XDepthFunc, [f]))return;XDepthFunc(f);}
function XDepthMask(f){gl.depthMask(!!f);}
function glDepthMask_wrapper(f){if(Rec(XDepthMask, [f]))return;XDepthMask(f);}
function XBlendFunc(s, d){gl.blendFunc(s, d);}
function glBlendFunc_wrapper(s, d){if(Rec(XBlendFunc, [s, d]))return;XBlendFunc(s, d);}
function XBlendEquation(m){gl.blendEquation(m);}
function glBlendEquation_wrapper(m){if(Rec(XBlendEquation, [m]))return;XBlendEquation(m);}
function XColorMask(r, g, b, a){gl.colorMask(!!r, !!g, !!b, !!a);}
function glColorMask_wrapper(r, g, b, a){if(Rec(XColorMask, [r, g, b, a]))return;XColorMask(r, g, b, a);}
function XStencilFunc(f, r, m){gl.stencilFunc(f, r, m);}
function glStencilFunc_wrapper(f, r, m){if(Rec(XStencilFunc, [f, r, m]))return;XStencilFunc(f, r, m);}
function XStencilOp(a, b, c){gl.stencilOp(a, b, c);}
function glStencilOp_wrapper(a, b, c){if(Rec(XStencilOp, [a, b, c]))return;XStencilOp(a, b, c);}
function XStencilMask(m){gl.stencilMask(m);}
function glStencilMask_wrapper(m){if(Rec(XStencilMask, [m]))return;XStencilMask(m);}
function XClearStencil(s){gl.clearStencil(s);}
function glClearStencil_wrapper(s){if(Rec(XClearStencil, [s]))return;XClearStencil(s);}
function glHint_wrapper(target, mode){} // WebGL has only the mipmap hint
function XPolygonOffset(f, u){gl.polygonOffset(f, u);}
function glPolygonOffset_wrapper(f, u){if(Rec(XPolygonOffset, [f, u]))return;XPolygonOffset(f, u);}
function XLineWidth(w){ff.lineWidth=w;}
function glLineWidth_wrapper(w){if(Rec(XLineWidth, [w]))return;XLineWidth(w);}
function XPointSize(s){ff.pointSize=s;miscVer++;}
function glPointSize_wrapper(s){if(Rec(XPointSize, [s]))return;XPointSize(s);}
function glFlush_wrapper(){if(gl)gl.flush();}
function glFinish_wrapper(){if(gl)gl.finish();}
function glGetError_wrapper(){return gl?gl.getError():0;}
function glwGetString_wrapper(name, buf, len)
{
	if(!gl||(len<=0))return 0;
	let s='';
	const dbg=gl.getExtension('WEBGL_debug_renderer_info');
	if(name===0x1F00)s=dbg?gl.getParameter(dbg.UNMASKED_VENDOR_WEBGL):gl.getParameter(gl.VENDOR);
	else if(name===0x1F01)s=dbg?gl.getParameter(dbg.UNMASKED_RENDERER_WEBGL):gl.getParameter(gl.RENDERER);
	else if(name===0x1F02)s=gl.getParameter(gl.VERSION);
	else if(name===0x1F03)s=(gl.getSupportedExtensions()||[]).join(' ');
	else if(name===0x8B8C)s=gl.getParameter(gl.SHADING_LANGUAGE_VERSION);
	else return 0;
	const bytes=SC_utf8enc.encode(s);
	SC_WriteBytes(buf, bytes, len);
	return Math.min(bytes.length, len-1);
}

// ---- matrices ----
function glMatrixMode_wrapper(m){if(Rec(XMatrixMode, [m]))return;XMatrixMode(m);}
function glLoadIdentity_wrapper(){if(Rec(XLoadIdentity, []))return;XLoadIdentity();}
function glPushMatrix_wrapper(){if(Rec(XPushMatrix, []))return;XPushMatrix();}
function glPopMatrix_wrapper(){if(Rec(XPopMatrix, []))return;XPopMatrix();}
function glTranslatef_wrapper(x, y, z){if(Rec(XTranslate, [x, y, z]))return;XTranslate(x, y, z);}
function glRotatef_wrapper(a, x, y, z){if(Rec(XRotate, [a, x, y, z]))return;XRotate(a, x, y, z);}
function glScalef_wrapper(x, y, z){if(Rec(XScale, [x, y, z]))return;XScale(x, y, z);}
function glFrustum_wrapper(l, r, b, t, n, f){if(Rec(XFrustum, [l, r, b, t, n, f]))return;XFrustum(l, r, b, t, n, f);}
function glOrtho_wrapper(l, r, b, t, n, f){if(Rec(XOrtho, [l, r, b, t, n, f]))return;XOrtho(l, r, b, t, n, f);}
function gluPerspective_wrapper(fovy, aspect, n, f){if(Rec(XPerspective, [fovy, aspect, n, f]))return;XPerspective(fovy, aspect, n, f);}
function gluLookAt_wrapper(ex, ey, ez, cx, cy, cz, ux, uy, uz)
{
	const a=[ex, ey, ez, cx, cy, cz, ux, uy, uz];
	if(Rec(XLookAt, a))return;
	XLookAt.apply(null, a);
}
function glLoadMatrixf_wrapper(m){const a=Array.from(ReadDoubles(m, 16));if(Rec(XLoadMatrix, [a]))return;XLoadMatrix(a);}
function glMultMatrixf_wrapper(m){const a=Array.from(ReadDoubles(m, 16));if(Rec(XMultMatrix, [a]))return;XMultMatrix(a);}

// ---- immediate mode (glBegin..glEnd go into a display list as one draw) ----
function glBegin_wrapper(mode){XBegin(mode);}
function glEnd_wrapper(){XEnd();}
function glVertex2f_wrapper(x, y){XVertex(x, y, 0, 1);}
function glVertex3f_wrapper(x, y, z){XVertex(x, y, z, 1);}
// While a list is compiled, these set the current values even when the
// list is not run (GL_COMPILE): the vertices of its glBegin..glEnd take
// them (glEndList puts the values back).
function glNormal3f_wrapper(x, y, z){if(rec)recSet.n=true;if(!imm)Rec(XNormal, [x, y, z]);XNormal(x, y, z);}
function glColor3f_wrapper(r, g, b){if(rec)recSet.c=true;if(!imm)Rec(XColor, [r, g, b, 1]);XColor(r, g, b, 1);}
function glColor4f_wrapper(r, g, b, a){if(rec)recSet.c=true;if(!imm)Rec(XColor, [r, g, b, a]);XColor(r, g, b, a);}
function glTexCoord2f_wrapper(s, t){if(rec)recSet.t=true;if(!imm)Rec(XTexCoord, [s, t]);XTexCoord(s, t);}

// ---- lighting & materials ----
function glLightf_wrapper(l, p, v){if(Rec(XLight, [l, p, [v, 0, 0, 0]]))return;XLight(l, p, [v, 0, 0, 0]);}
function glLightfv_wrapper(l, p, v){const a=F4(v);if(Rec(XLight, [l, p, a]))return;XLight(l, p, a);}
function glMaterialf_wrapper(f, p, v){if(Rec(XMaterial, [f, p, [v, 0, 0, 0]]))return;XMaterial(f, p, [v, 0, 0, 0]);}
function glMaterialfv_wrapper(f, p, v){const a=F4(v);if(Rec(XMaterial, [f, p, a]))return;XMaterial(f, p, a);}
function glLightModelfv_wrapper(p, v){const a=F4(v);if(Rec(XLightModel, [p, a]))return;XLightModel(p, a);}
function glLightModeli_wrapper(p, v){if(Rec(XLightModel, [p, [v, 0, 0, 0]]))return;XLightModel(p, [v, 0, 0, 0]);}
function glColorMaterial_wrapper(f, m){if(Rec(XColorMaterial, [f, m]))return;XColorMaterial(f, m);}
function glFogf_wrapper(p, v){if(Rec(XFog, [p, [v, 0, 0, 0]]))return;XFog(p, [v, 0, 0, 0]);}
function glFogi_wrapper(p, v){if(Rec(XFog, [p, [v, 0, 0, 0]]))return;XFog(p, [v, 0, 0, 0]);}
function glFogfv_wrapper(p, v){const a=F4(v);if(Rec(XFog, [p, a]))return;XFog(p, a);}

// ---- display lists ----
function glGenLists_wrapper(range)
{
	const base=nextList;
	nextList+=Math.max(1, range);
	for(let i=0;i<range;i++)lists.set(base+i, []);
	return base;
}
function glNewList_wrapper(id, mode)
{
	rec=[];
	recSet={c:false, n:false, t:false};
	recId=id;
	recExec=(mode===GL_COMPILE_AND_EXECUTE);
	recSaved=recExec?null:{c:cur.c, n:cur.n, t:cur.t};
}
function glEndList_wrapper()
{
	if(!rec)return;
	lists.set(recId, rec);
	rec=null;
	if(recSaved){cur.c=recSaved.c;cur.n=recSaved.n;cur.t=recSaved.t;recSaved=null;}
}
function glCallList_wrapper(id){if(Rec(XCallList, [id]))return;XCallList(id);}
function glDeleteLists_wrapper(id, range){for(let i=0;i<range;i++)lists.delete(id+i);}

// ---- vertex arrays ----
function glwVertexArray_wrapper(size, v){arrays[0]={addr:v, s:size};}
function glwNormalArray_wrapper(v){arrays[1]={addr:v, s:3};}
function glwColorArray_wrapper(size, v){arrays[2]={addr:v, s:size};}
function glwTexCoordArray_wrapper(size, v){arrays[3]={addr:v, s:size};}
function glwDisableArrays_wrapper(){arrays=[null, null, null, null];}
function glDrawArrays_wrapper(mode, first, count){XDrawArrays(mode, first, count);}
function glDrawElements_wrapper(mode, count, indices){XDrawElements(mode, count, indices);}

// ---- textures ----
function glwGenTexture_wrapper()
{
	const id=nextTexture++;
	textures.set(id, {t:gl.createTexture(), w:0, h:0, mip:false, image:false});
	return id;
}
function glwDeleteTexture_wrapper(id)
{
	const t=textures.get(id);
	if(!t)return;
	gl.deleteTexture(t.t);
	textures.delete(id);
	for(const u of units)if(u.tex===id)u.tex=0;
}
function glBindTexture_wrapper(target, id){if(Rec(XBindTexture, [target, id]))return;XBindTexture(target, id);}
function glTexParameteri_wrapper(target, p, v){if(Rec(XTexParameter, [target, p, v]))return;XTexParameter(target, p, v);}
function glTexEnvi_wrapper(target, p, v){if(Rec(XTexEnv, [target, p, v]))return;XTexEnv(target, p, v);}
function glCopyTexImage2D_wrapper(target, level, ifmt, x, y, w, h, border){XCopyTexImage2D(target, level, ifmt, x, y, w, h, border);}
function glCopyTexSubImage2D_wrapper(target, level, xo, yo, x, y, w, h){XCopyTexSubImage2D(target, level, xo, yo, x, y, w, h);}
function glwTexImage2D_wrapper(w, h, pixels){XTexImage2D(w, h, ARGBToRGBA(pixels, w*h));}
function glwTexSubImage2D_wrapper(x, y, w, h, pixels, offset){XTexSubImage2D(x, y, w, h, ARGBToRGBA(pixels+offset*4, w*h));}
function glActiveTexture_wrapper(unit){if(Rec(XActiveTexture, [unit]))return;XActiveTexture(unit);}

// ---- render to texture ----
function glwFloatTexture_wrapper(w, h, filter)
{
	const id=glwGenTexture_wrapper();
	const t=textures.get(id);
	units[activeUnit].tex=id;
	gl.bindTexture(gl.TEXTURE_2D, t.t);
	gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA32F, w, h, 0, gl.RGBA, gl.FLOAT, null);
	gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, filter);
	gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, filter);
	gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
	gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
	t.w=w;t.h=h;t.image=true;t.float=true;
	return id;
}
function glwTextureFramebuffer_wrapper(tex)
{
	const t=textures.get(tex);
	if(!t){Log('glwTextureFramebuffer: no such texture\n');return 0;}
	const fb=gl.createFramebuffer();
	gl.bindFramebuffer(gl.FRAMEBUFFER, fb);
	gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, t.t, 0);
	const st=gl.checkFramebufferStatus(gl.FRAMEBUFFER);
	gl.bindFramebuffer(gl.FRAMEBUFFER, null);
	curFbo=0;
	if(st!==gl.FRAMEBUFFER_COMPLETE)
	{
		Log('glwTextureFramebuffer: incomplete framebuffer (0x'+st.toString(16)+')\n');
		gl.deleteFramebuffer(fb);
		return 0;
	}
	const id=nextFbo++;
	fbos.set(id, fb);
	return id;
}
function glwBindFramebuffer_wrapper(id)
{
	const f=fbos.get(id);
	gl.bindFramebuffer(gl.FRAMEBUFFER, f||null);
	curFbo=f?id:0;
}
function glwDeleteFramebuffer_wrapper(id)
{
	const f=fbos.get(id);
	if(!f)return;
	if(curFbo===id){gl.bindFramebuffer(gl.FRAMEBUFFER, null);curFbo=0;}
	gl.deleteFramebuffer(f);
	fbos.delete(id);
}
function glwReadPixelsF_wrapper(x, y, w, h, out)
{
	const n=w*h*4, tmp=new Float32Array(n);
	gl.readPixels(x, y, w, h, gl.RGBA, gl.FLOAT, tmp);
	for(let i=0;i<n;i++)memdv.setFloat64(out+i*8, tmp[i], true);
}

// ---- shaders ----
function glwCreateProgram_wrapper(vs, fs){return gl?CreateProgram(GetString(vs), GetString(fs), 'vs', 'fs'):0;}
function glwLoadProgram_wrapper(vsPath, fsPath)
{
	if(!gl)return 0;
	const vp=GetString(vsPath), fp=GetString(fsPath);
	const v=SC_FileLoad(vp), f=SC_FileLoad(fp);
	if(!v)Log("cannot open shader file '"+vp+"'\n");
	if(!f)Log("cannot open shader file '"+fp+"'\n");
	if(!v||!f)return 0;
	return CreateProgram(SC_BytesToLatin1(v), SC_BytesToLatin1(f), vp, fp);
}
function XUseProgram(id){curProgram=programs.has(id)?id:0;}
function glUseProgram_wrapper(id){if(Rec(XUseProgram, [id]))return;XUseProgram(id);}
function glDeleteProgram_wrapper(id)
{
	const pr=programs.get(id);
	if(!pr)return;
	gl.deleteProgram(pr.p);
	programs.delete(id);
	if(curProgram===id)curProgram=0;
}
function glGetUniformLocation_wrapper(id, name)
{
	const pr=programs.get(id);
	if(!pr)return -1;
	let n=GetString(name);
	const m=/^([A-Za-z_]\w*)(.*)$/.exec(n);
	if(m&&pr.rename&&pr.rename.has(m[1]))n=pr.rename.get(m[1])+m[2];
	if(pr.unames.has(n))return pr.unames.get(n);
	const l=gl.getUniformLocation(pr.p, n);
	if(!l)return -1;
	pr.ulocs.push(l);
	const i=pr.ulocs.length-1;
	pr.unames.set(n, i);
	return i;
}
function UserLoc(loc)
{
	const pr=programs.get(curProgram);
	if(!pr||(loc<0))return null;
	gl.useProgram(pr.p);
	return pr.ulocs[loc]||null;
}
function ReadFV(v, n){return ReadDoubles(v, n);}
function XUniform(kind, loc, a)
{
	const l=UserLoc(loc);
	if(!l)return;
	switch(kind)
	{
		case 'i': gl.uniform1i(l, a[0]); break;
		case '1': gl.uniform1f(l, a[0]); break;
		case '2': gl.uniform2f(l, a[0], a[1]); break;
		case '3': gl.uniform3f(l, a[0], a[1], a[2]); break;
		case '4': gl.uniform4f(l, a[0], a[1], a[2], a[3]); break;
		case '1v': gl.uniform1fv(l, a); break;
		case '3v': gl.uniform3fv(l, a); break;
		case '4v': gl.uniform4fv(l, a); break;
		case 'm4': gl.uniformMatrix4fv(l, false, a); break;
	}
}
function glUniform1i_wrapper(loc, v){if(Rec(XUniform, ['i', loc, [v]]))return;XUniform('i', loc, [v]);}
function glUniform1f_wrapper(loc, x){if(Rec(XUniform, ['1', loc, [x]]))return;XUniform('1', loc, [x]);}
function glUniform2f_wrapper(loc, x, y){if(Rec(XUniform, ['2', loc, [x, y]]))return;XUniform('2', loc, [x, y]);}
function glUniform3f_wrapper(loc, x, y, z){if(Rec(XUniform, ['3', loc, [x, y, z]]))return;XUniform('3', loc, [x, y, z]);}
function glUniform4f_wrapper(loc, x, y, z, w){if(Rec(XUniform, ['4', loc, [x, y, z, w]]))return;XUniform('4', loc, [x, y, z, w]);}
function glUniform1fv_wrapper(loc, count, v){const a=ReadFV(v, count);if(Rec(XUniform, ['1v', loc, a]))return;XUniform('1v', loc, a);}
function glUniform3fv_wrapper(loc, count, v){const a=ReadFV(v, count*3);if(Rec(XUniform, ['3v', loc, a]))return;XUniform('3v', loc, a);}
function glUniform4fv_wrapper(loc, count, v){const a=ReadFV(v, count*4);if(Rec(XUniform, ['4v', loc, a]))return;XUniform('4v', loc, a);}
function glUniformMatrix4fv_wrapper(loc, m){const a=ReadFV(m, 16);if(Rec(XUniform, ['m4', loc, a]))return;XUniform('m4', loc, a);}
