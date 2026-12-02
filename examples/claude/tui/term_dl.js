// term_dl.js - JS side of term.h for 'Scinc -js', embedded in place of
// term_dl.so (see the dynlink notes in ScincCRT0.js).
// - Under Node it does what term_dl.so does, without native code: the real
//   terminal (raw mode through stty, see "the terminal under Node"), files,
//   t2fc's copy, move, delete and trash jobs, running programs
//   (child_process), the desktop's clipboard (wl-copy, xclip or xsel) and
//   counting what a directory holds (on a worker thread). So tvdemo and t2fc
//   run with 'node prog.cpp.js' in a terminal.
// - In a page the terminal is an emulator on a canvas (see the terminal
//   section below), files are kept in the browser, and the clipboard is the
//   browser's. tvdemo runs there, the terminal build as well as the window
//   builds (tvdemo_gfx, _raster, _small, _gl, _gl_small); t2fc too, on the
//   browser's files, without file jobs or programs to run.
//
// Files. Paths are byte strings (each char one byte of the UTF-8 path).
// - Under Node they are real files, as with term_dl.so.
// - In a page they are the files of the runtime's store (the files section
//   of ScincCRT0.js), so fs_load("x") and fopen("x") see the same file:
//   - The program's folder is the directory HOME, "/home/<program>", the
//     current and the home directory. A file in it, given as "x" or as
//     HOME+"/x", is the program's own stored file ('scinc:<program>:x') or,
//     if none is stored, a file embedded in the page.
//   - A file elsewhere ("/tmp/x") is a shared one ('scinc:/tmp/x'), which
//     all programs of this browser see.
//   - Directories are those holding a file, HOME and its parents; fs_mkdir
//     makes one that lasts while the page is open.
//   - Files have no times, so fs_info shows only the size.
//   - Copy, move and delete jobs, running programs and directory scans (used
//     by t2fc) are not there: they report failure.
//
// The clipboard in a page: clip_set puts the text on the browser's clipboard
// as well as it can (the page needs focus); clip_get reads it if the browser
// allows that (it may ask the user), and otherwise returns -1, so the program
// uses what it copied itself.

const t0=(typeof performance!=='undefined')?performance.now():Date.now();
const nfs=SC_isNode?require('fs'):null;
const npath=SC_isNode?require('path'):null;

let lastError='';

// strerror's text for a Node error ("No such file or directory")
const nutil=SC_isNode?require('util'):null;
function Strerror(x)
{
	if(nutil&&nutil.getSystemErrorMap&&(typeof x.errno==='number'))
	{
		const m=nutil.getSystemErrorMap().get(x.errno);
		if(m)return m[1][0].toUpperCase()+m[1].slice(1);
	}
	return x.code||x.message||String(x);
}

// ---- strings ----

function GetPath(addr){return SC_BytesToLatin1(SC_ReadBytes(addr));}
function PutStr(addr, s, max){SC_WriteBytes(addr, SC_Latin1ToBytes(s), max);}
function Real(p){return Buffer.from(p, 'latin1').toString();}     // Node: a byte string as a file name
function Bytes(name){return Buffer.from(name).toString('latin1');} // and back

// ---- the clock ----

function term_time_wrapper(what)
{
	const t=new Date();
	if(what===0)return t.getHours();
	if(what===1)return t.getMinutes();
	if(what===2)return t.getSeconds();
	if(what===3)return t.getFullYear();
	if(what===4)return t.getMonth()+1;
	return t.getDate();
}
function term_ms_wrapper()
{
	const now=(typeof performance!=='undefined')?performance.now():Date.now();
	return Math.floor(now-t0)|0;
}

// ---- the terminal: an emulator on a canvas in a page ----
//
// term_open puts a terminal on the page: a grid of cells on a canvas, as a
// window of SC_windows (the zoom buttons change its font, full screen gives
// it the whole screen; the grid takes the space it has, and term_cols and
// term_rows follow it). While it is open, stdout and stderr go to it instead
// of the text area; term_close takes it away again. It understands what an
// xterm-like terminal is sent by tv.h and similar programs:
// - UTF-8 text, CR, LF, BS, TAB; autowrap (?7);
// - cursor moves (CSI H f A B C D E F G d, ESC 7 8, CSI s u), erasing
//   (CSI J K X), inserting and deleting (CSI @ P L M), scrolling (CSI S T r,
//   ESC D M E);
// - SGR: bold, italic, underline, inverse, the 16 colours (as VGA), 256
//   colours and 24-bit colours;
// - the cursor's shape (CSI n SP q, DECSCUSR): 1 and 2 a block, 3 and 4
//   an underline, 5 and 6 a bar, the odd ones blinking; 0, and at first,
//   a blinking underline;
// - modes: the cursor (?25), the alternate screen (?1049, ?47, ?1047), mouse
//   reports (?1000 ?1002 ?1003, in SGR form with ?1006), bracketed paste
//   (?2004); others are taken and ignored;
// - answers to CSI c (DA1), CSI 5n and CSI 6n (the cursor's place);
// - OSC 0 and 2 set the page's title; other OSC and DCS strings are skipped.
// Keys come in as xterm sends them (ESC [ A, ESC O P, ESC [ 15 ~, with
// ;mod for Shift, Alt, Ctrl; Alt+x as ESC x; Ctrl+x as a control byte), the
// mouse as reports when the program asks for them, and paste (Ctrl+Shift+V
// or the browser's menu) as typed text, or bracketed with ?2004. Ctrl+V is
// the byte 22, as in a terminal: tv.h then reads the clipboard itself.
// The box drawing characters (U+2500..257F) and block elements
// (U+2580..259F) are drawn as lines and blocks, so they join from cell to
// cell; the rest with the browser's monospace font.
// Under Node the terminal is the real one (see the next section).

const TERM_PX=15;              // the font's size in CSS pixels at zoom 1
const TERM_FONT='"DejaVu Sans Mono", "Cascadia Mono", Consolas, Menlo, "Liberation Mono", monospace';
const VGA=[0x000000, 0xaa0000, 0x00aa00, 0xaa5500, 0x0000aa, 0xaa00aa, 0x00aaaa, 0xaaaaaa,
	0x555555, 0xff5555, 0x55ff55, 0xffff55, 0x5555ff, 0xff55ff, 0x55ffff, 0xffffff];
const DEF_FG=0xaaaaaa, DEF_BG=0x000000;
// attribute bits
const A_BOLD=1, A_ITALIC=2, A_UNDER=4, A_INVERSE=8, A_DIM=16;

function Pal256(n)
{
	if(n<16)return VGA[n];
	if(n<232)
	{
		n-=16;
		const s=[0, 95, 135, 175, 215, 255];
		return (s[(n/36)|0]<<16)|(s[((n/6)|0)%6]<<8)|s[n%6];
	}
	return (8+(n-232)*10)*0x10101;
}

// box drawing: the arms up, right, down, left; 1 light, 2 heavy, 3 double
const BOX=(function()
{
	const m=new Map();
	const light=['0101','0202','1010','2020','','','','','','','','',
		'0110','0210','0120','0220','0011','0012','0021','0022','1100','1200','2100','2200',
		'1001','1002','2001','2002','1110','1210','2110','1120','2120','2210','1220','2220',
		'1011','1012','2011','1021','2021','2012','1022','2022','0111','0112','0211','0212',
		'0121','0122','0221','0222','1101','1102','1201','1202','2101','2102','2201','2202',
		'1111','1112','1211','1212','2111','1121','2121','2112','2211','1122','1221','2212',
		'1222','2122','2221','2222'];
	light.forEach(function(s, i){if(s)m.set(0x2500+i, s);});
	const dbl=['0303','3030','0310','0130','0330','0013','0031','0033','1300','3100','3300',
		'1003','3001','3003','1310','3130','3330','1013','3031','3033','0313','0131','0333',
		'1303','3101','3303','1313','3131','3333','0110','0011','1001','1100'];
	dbl.forEach(function(s, i){m.set(0x2550+i, s);});
	const ends=['0001','1000','0100','0010','0002','2000','0200','0020','0201','1020','0102','2010'];
	ends.forEach(function(s, i){m.set(0x2574+i, s);});
	for(const [k, s] of m)m.set(k, [+s[0], +s[1], +s[2], +s[3]]);
	return m;
})();

let T=null;                    // the terminal while it is open
const inQ=[];                  // bytes for term_read
let lastYield=0;

function Now(){return (typeof performance!=='undefined')?performance.now():Date.now();}

function Wake(){if(typeof SC_waitingEvent==='function')SC_waitingEvent();}

function Send(s)
{
	if(!T)return;
	const b=SC_utf8enc.encode(s);
	for(let i=0;i<b.length;i++)inQ.push(b[i]);
	Wake();
}

function NewScreen(cols, rows)
{
	const n=cols*rows;
	return {ch:new Int32Array(n).fill(32), fg:new Int32Array(n).fill(-1), bg:new Int32Array(n).fill(-1), at:new Uint8Array(n)};
}

function CopyScreen(old, oc, or, cols, rows)
{
	const s=NewScreen(cols, rows);
	for(let y=0;y<Math.min(or, rows);y++)
		for(let x=0;x<Math.min(oc, cols);x++)
		{
			const i=y*oc+x, j=y*cols+x;
			s.ch[j]=old.ch[i];s.fg[j]=old.fg[i];s.bg[j]=old.bg[i];s.at[j]=old.at[i];
		}
	return s;
}

// ---- the emulator: what the program writes ----

function Reset(t)
{
	t.cx=0;t.cy=0;t.wrap=false;
	t.fg=-1;t.bg=-1;t.at=0;
	t.saved={cx:0, cy:0, fg:-1, bg:-1, at:0};
	t.top=0;t.bot=t.rows-1;
	t.autowrap=true;t.curShown=true;
	t.mouse=0;t.sgrMouse=false;t.paste=false;
	t.curStyle=0;t.curSet=false;
}

function Dirty(i){T.dirty[i]=1;}
function AllDirty(){T.dirty.fill(1);Schedule();}

function Clear(x0, y0, x1, y1)  // cells x0..x1-1 on rows y0..y1-1, with the current background
{
	const s=T.scr, c=T.cols;
	for(let y=y0;y<y1;y++)
		for(let x=x0;x<x1;x++)
		{
			const i=y*c+x;
			s.ch[i]=32;s.fg[i]=T.fg;s.bg[i]=T.bg;s.at[i]=0;
			T.dirty[i]=1;
		}
}

function MoveRows(from, to, n) // n rows from row 'from' to row 'to'
{
	const s=T.scr, c=T.cols;
	const a=from*c, b=to*c, len=n*c;
	for(const k of ['ch', 'fg', 'bg', 'at'])s[k].copyWithin(b, a, a+len);
	T.dirty.fill(1, Math.min(a, b), Math.max(a, b)+len);
}

function ScrollUp(n)
{
	const h=T.bot-T.top+1;
	n=Math.min(n, h);
	if(n<h)MoveRows(T.top+n, T.top, h-n);
	Clear(0, T.bot-n+1, T.cols, T.bot+1);
}

function ScrollDown(n)
{
	const h=T.bot-T.top+1;
	n=Math.min(n, h);
	if(n<h)MoveRows(T.top, T.top+n, h-n);
	Clear(0, T.top, T.cols, T.top+n);
}

function LineFeed()
{
	if(T.cy===T.bot)ScrollUp(1);
	else if(T.cy<T.rows-1)T.cy++;
}

function Print(cp)
{
	if(T.wrap)
	{
		T.wrap=false;
		T.cx=0;
		LineFeed();
	}
	const s=T.scr, i=T.cy*T.cols+T.cx;
	if((s.ch[i]!==cp)||(s.fg[i]!==T.fg)||(s.bg[i]!==T.bg)||(s.at[i]!==T.at))
	{
		s.ch[i]=cp;s.fg[i]=T.fg;s.bg[i]=T.bg;s.at[i]=T.at;
		T.dirty[i]=1;
	}
	if(T.cx<T.cols-1)T.cx++;
	else if(T.autowrap)T.wrap=true;
}

function Clamp(){T.cx=Math.max(0, Math.min(T.cols-1, T.cx));T.cy=Math.max(0, Math.min(T.rows-1, T.cy));T.wrap=false;}

function SGR(p)
{
	if(!p.length)p=[0];
	for(let k=0;k<p.length;k++)
	{
		const v=p[k];
		if(v===0){T.fg=-1;T.bg=-1;T.at=0;}
		else if(v===1)T.at|=A_BOLD;
		else if(v===2)T.at|=A_DIM;
		else if(v===3)T.at|=A_ITALIC;
		else if(v===4)T.at|=A_UNDER;
		else if(v===7)T.at|=A_INVERSE;
		else if(v===22)T.at&=~(A_BOLD|A_DIM);
		else if(v===23)T.at&=~A_ITALIC;
		else if(v===24)T.at&=~A_UNDER;
		else if(v===27)T.at&=~A_INVERSE;
		else if((v>=30)&&(v<=37))T.fg=VGA[v-30];
		else if(v===39)T.fg=-1;
		else if((v>=40)&&(v<=47))T.bg=VGA[v-40];
		else if(v===49)T.bg=-1;
		else if((v>=90)&&(v<=97))T.fg=VGA[v-90+8];
		else if((v>=100)&&(v<=107))T.bg=VGA[v-100+8];
		else if((v===38)||(v===48))
		{
			let c=-1;
			if(p[k+1]===5){c=Pal256((p[k+2]|0)&255);k+=2;}
			else if(p[k+1]===2){c=(((p[k+2]|0)&255)<<16)|(((p[k+3]|0)&255)<<8)|((p[k+4]|0)&255);k+=4;}
			else break;
			if(v===38)T.fg=c;
			else T.bg=c;
		}
	}
}

function AltScreen(on, saveCursor)
{
	if(on===(T.scr===T.alt))return;
	if(on)
	{
		if(saveCursor)T.altSaved={cx:T.cx, cy:T.cy};
		T.alt=NewScreen(T.cols, T.rows);
		T.scr=T.alt;
	}
	else
	{
		T.scr=T.main;
		if(saveCursor&&T.altSaved){T.cx=T.altSaved.cx;T.cy=T.altSaved.cy;Clamp();}
	}
	AllDirty();
}

function Mode(priv, p, on)
{
	if(priv!=='?')return;
	for(const v of p)
	{
		if(v===7)T.autowrap=on;
		else if(v===25)T.curShown=on;
		else if((v===1049)||(v===1047)||(v===47))AltScreen(on, v===1049);
		else if((v===1000)||(v===1002)||(v===1003))T.mouse=on?v:0;
		else if(v===1006)T.sgrMouse=on;
		else if(v===2004)T.paste=on;
	}
}

function CSI(priv, p, inter, f)
{
	const n=Math.max(1, p[0]|0);
	if((f==='h')||(f==='l')){Mode(priv, p, f==='h');return;}
	if((inter===' ')&&(f==='q')&&!priv)
	{
		// 0 is the terminal's own shape, as most terminals take it
		T.curStyle=p[0]|0;
		T.curSet=(T.curStyle>0);
		if(T.drawnCur>=0)T.dirty[T.drawnCur]=1;
		return;
	}
	if(priv||inter)return; // XTVERSION, DA2, DECRQSS and the like: not answered
	switch(f)
	{
	case 'H': case 'f': T.cy=(p[0]||1)-1;T.cx=(p[1]||1)-1;Clamp();break;
	case 'A': T.cy-=n;Clamp();break;
	case 'B': case 'e': T.cy+=n;Clamp();break;
	case 'C': case 'a': T.cx+=n;Clamp();break;
	case 'D': T.cx-=n;Clamp();break;
	case 'E': T.cy+=n;T.cx=0;Clamp();break;
	case 'F': T.cy-=n;T.cx=0;Clamp();break;
	case 'G': case '`': T.cx=n-1;Clamp();break;
	case 'd': T.cy=n-1;Clamp();break;
	case 'J':
		if(p[0]===1){Clear(0, 0, T.cols, T.cy);Clear(0, T.cy, T.cx+1, T.cy+1);}
		else if((p[0]===2)||(p[0]===3))Clear(0, 0, T.cols, T.rows);
		else{Clear(T.cx, T.cy, T.cols, T.cy+1);Clear(0, T.cy+1, T.cols, T.rows);}
		break;
	case 'K':
		if(p[0]===1)Clear(0, T.cy, T.cx+1, T.cy+1);
		else if(p[0]===2)Clear(0, T.cy, T.cols, T.cy+1);
		else Clear(T.cx, T.cy, T.cols, T.cy+1);
		T.wrap=false;
		break;
	case 'X': Clear(T.cx, T.cy, Math.min(T.cols, T.cx+n), T.cy+1);break;
	case '@': case 'P':
	{
		const s=T.scr, row=T.cy*T.cols, k=Math.min(n, T.cols-T.cx);
		for(const a of ['ch', 'fg', 'bg', 'at'])
			if(f==='@')s[a].copyWithin(row+T.cx+k, row+T.cx, row+T.cols-k);
			else s[a].copyWithin(row+T.cx, row+T.cx+k, row+T.cols);
		T.dirty.fill(1, row+T.cx, row+T.cols);
		if(f==='@')Clear(T.cx, T.cy, T.cx+k, T.cy+1);
		else Clear(T.cols-k, T.cy, T.cols, T.cy+1);
		break;
	}
	case 'L': case 'M':
		if((T.cy>=T.top)&&(T.cy<=T.bot))
		{
			const top=T.top;
			T.top=T.cy;
			if(f==='L')ScrollDown(n);
			else ScrollUp(n);
			T.top=top;
		}
		break;
	case 'S': ScrollUp(n);break;
	case 'T': ScrollDown(n);break;
	case 'r':
		T.top=Math.max(0, (p[0]||1)-1);
		T.bot=Math.min(T.rows-1, (p[1]||T.rows)-1);
		if(T.top>=T.bot){T.top=0;T.bot=T.rows-1;}
		T.cx=0;T.cy=0;T.wrap=false;
		break;
	case 's': T.saved={cx:T.cx, cy:T.cy, fg:T.fg, bg:T.bg, at:T.at};break;
	case 'u': Object.assign(T, {cx:T.saved.cx, cy:T.saved.cy});Clamp();break;
	case 'm': SGR(p);break;
	case 'n':
		if(p[0]===5)Send('\x1b[0n');
		else if(p[0]===6)Send('\x1b['+(T.cy+1)+';'+(T.cx+1)+'R');
		break;
	case 'c': if(!p[0])Send('\x1b[?62;22c');break; // a VT220 with colours
	}
}

function Esc(c)
{
	switch(c)
	{
	case '7': T.saved={cx:T.cx, cy:T.cy, fg:T.fg, bg:T.bg, at:T.at};break;
	case '8': T.cx=T.saved.cx;T.cy=T.saved.cy;T.fg=T.saved.fg;T.bg=T.saved.bg;T.at=T.saved.at;Clamp();break;
	case 'D': LineFeed();break;
	case 'E': T.cx=0;T.wrap=false;LineFeed();break;
	case 'M': if(T.cy===T.top)ScrollDown(1);else if(T.cy>0)T.cy--;break;
	case 'c': T.main=NewScreen(T.cols, T.rows);T.scr=T.main;Reset(T);AllDirty();break;
	}
}

// s holds the bytes, one char each
function Write(s)
{
	const t=T;
	for(let k=0;k<s.length;k++)
	{
		const b=s.charCodeAt(k)&255;
		switch(t.ps)
		{
		case 0: // text
			if(t.need)
			{
				if((b&0xC0)===0x80)
				{
					t.cp=(t.cp<<6)|(b&63);
					if(--t.need===0)Print(t.cp);
					continue;
				}
				t.need=0;
				Print(0xFFFD);
			}
			if(b===27)t.ps=1;
			else if(b>=0xF0){t.cp=b&7;t.need=3;}
			else if(b>=0xE0){t.cp=b&15;t.need=2;}
			else if(b>=0xC0){t.cp=b&31;t.need=1;}
			else if(b>=0x80)Print(0xFFFD);
			else if(b>=32){if(b!==127)Print(b);}
			else if(b===13){t.cx=0;t.wrap=false;}
			else if((b===10)||(b===11)||(b===12)){t.wrap=false;LineFeed();}
			else if(b===8){if(t.cx>0)t.cx--;t.wrap=false;}
			else if(b===9){t.cx=Math.min(t.cols-1, (t.cx+8)&~7);t.wrap=false;}
			break;
		case 1: // after ESC
		{
			const c=String.fromCharCode(b);
			t.ps=0;
			if(c==='['){t.ps=2;t.priv='';t.params='';t.inter='';}
			else if(c===']'){t.ps=3;t.str='';}
			else if((c==='P')||(c==='X')||(c==='^')||(c==='_')){t.ps=4;}
			else if('()*+#%-./ '.indexOf(c)>=0)t.ps=5;
			else Esc(c);
			break;
		}
		case 2: // CSI: parameters, then a final byte
			if((b>=0x30)&&(b<=0x3F))
			{
				if((b>=0x3C)&&!t.params)t.priv+=String.fromCharCode(b);
				else t.params+=String.fromCharCode(b);
			}
			else if((b>=0x20)&&(b<=0x2F))t.inter+=String.fromCharCode(b);
			else if((b>=0x40)&&(b<=0x7E))
			{
				t.ps=0;
				const p=t.params?t.params.split(/[;:]/).map(function(v){return v?parseInt(v, 10):0;}):[];
				CSI(t.priv, p, t.inter, String.fromCharCode(b));
			}
			else if(b===27)t.ps=1;
			else if(b<0x20){} // a control inside: xterm runs it, it is just dropped here
			else t.ps=0;
			break;
		case 3: // OSC: up to BEL or ESC \
			if((b===7)||(b===27))
			{
				const m=/^(0|2);(.*)$/.exec(t.str);
				if(m&&(typeof document!=='undefined'))document.title=SC_utf8dec.decode(SC_Latin1ToBytes(m[2]));
				t.ps=(b===27)?6:0;
			}
			else if(t.str.length<4096)t.str+=String.fromCharCode(b);
			break;
		case 4: // DCS and the like: skipped up to ESC \ or BEL
			if(b===27)t.ps=6;
			else if(b===7)t.ps=0;
			break;
		case 5: // the one byte after ESC ( and the like
			t.ps=0;
			break;
		case 6: // ESC of a string's ESC \
			t.ps=(b===27)?6:0;
			if((b!==0x5C)&&(b!==27))t.ps=0;
			break;
		}
	}
	Schedule();
}

// ---- the emulator: drawing ----

function Schedule()
{
	if(T&&!T.raf)T.raf=requestAnimationFrame(Draw);
}

function Css(c){return 'rgb('+((c>>16)&255)+','+((c>>8)&255)+','+(c&255)+')';}

function Mix(a, b, k)
{
	const m=function(sh){return Math.round(((a>>sh)&255)*k+((b>>sh)&255)*(1-k))<<sh;};
	return m(16)|m(8)|m(0);
}

function DrawBox(ctx, x, y, w, h, arms)
{
	const t=Math.max(1, Math.round(w/9));
	const g=Math.max(t+1, Math.round(w/5));
	const cx=x+(w>>1), cy=y+(h>>1);
	const edge=[cy-y, x+w-1-cx, y+h-1-cy, cx-x];
	// a line along direction d, at perpendicular offset off, from a0 to a1
	// from the centre (a0 < a1, negative: beyond the centre)
	const seg=function(d, off, a0, a1, th)
	{
		const o=off-(th>>1);
		if(d===0)ctx.fillRect(cx+o, cy-a1, th, a1-a0+1);
		else if(d===2)ctx.fillRect(cx+o, cy+a0, th, a1-a0+1);
		else if(d===1)ctx.fillRect(cx+a0, cy+o, a1-a0+1, th);
		else ctx.fillRect(cx-a1, cy+o, a1-a0+1, th);
	};
	let hubW=0, hubH=0;
	for(let d=0;d<4;d++)
	{
		const a=arms[d];
		if(!a)continue;
		const p1=arms[(d+1)&3], p2=arms[(d+3)&3], o=arms[(d+2)&3];
		if(a===3)
		{
			for(const side of [(d+1)&3, (d+3)&3])
			{
				const off=((side===0)||(side===3))?-g:g;
				const P=arms[side], Q=arms[(side+2)&3];
				let a0=0;
				if(P===3)a0=g;
				else if(o)a0=-g;
				else if(Q===3)a0=-g;
				seg(d, off, a0, edge[d], t);
			}
			continue;
		}
		const th=(a===2)?2*t:t;
		let a0=0;
		if(!o&&(p1===3)&&(p2===3))a0=g;
		else if(!o&&((p1===3)||(p2===3)))a0=-g;
		else if((d===0)||(d===2))hubW=Math.max(hubW, th);
		else hubH=Math.max(hubH, th);
		seg(d, 0, a0, edge[d], th);
	}
	if(hubW&&hubH)ctx.fillRect(cx-(hubW>>1), cy-(hubH>>1), hubW, hubH);
}

// the shades ░ ▒ ▓ (k 1..3) as a dither pattern of fg on bg, in dots of
// px pixels, as a VGA font draws them
const shades=new Map();
function Shade(ctx, k, fg, bg, px)
{
	const key=k+':'+fg+':'+bg+':'+px;
	let p=shades.get(key);
	if(p)return p;
	if(shades.size>256)shades.clear();
	const c=document.createElement('canvas');
	c.width=c.height=4*px;
	const g=c.getContext('2d');
	g.fillStyle=Css(bg);
	g.fillRect(0, 0, c.width, c.height);
	g.fillStyle=Css(fg);
	for(let y=0;y<4;y++)
		for(let x=0;x<4;x++)
		{
			const on=(k===1)?((x+2*y)%4===0):(k===2)?((x+y)%2===0):((x+2*y)%4!==2);
			if(on)g.fillRect(x*px, y*px, px, px);
		}
	p=ctx.createPattern(c, 'repeat');
	shades.set(key, p);
	return p;
}

// a block element (U+2580..259F); false for one it does not know
function DrawBlock(ctx, cp, x, y, w, h, fg, bg)
{
	const e=function(n, d){return Math.round(n*d/8);};
	if(cp===0x2580){ctx.fillRect(x, y, w, h>>1);return true;}
	if((cp>=0x2581)&&(cp<=0x2588)){const k=e(h, cp-0x2580);ctx.fillRect(x, y+h-k, w, k);return true;}
	if((cp>=0x2589)&&(cp<=0x258F)){ctx.fillRect(x, y, e(w, 0x2590-cp), h);return true;}
	if(cp===0x2590){const k=w>>1;ctx.fillRect(x+k, y, w-k, h);return true;}
	if((cp>=0x2591)&&(cp<=0x2593))
	{
		ctx.fillStyle=Shade(ctx, cp-0x2590, fg, bg, Math.max(1, Math.round(w/9)));
		ctx.fillRect(x, y, w, h);
		return true;
	}
	if(cp===0x2594){ctx.fillRect(x, y, w, e(h, 1));return true;}
	if(cp===0x2595){const k=e(w, 1);ctx.fillRect(x+w-k, y, k, h);return true;}
	const quads={0x2596:4, 0x2597:8, 0x2598:1, 0x2599:13, 0x259A:9, 0x259B:7, 0x259C:11, 0x259D:2, 0x259E:6, 0x259F:14};
	const q=quads[cp];
	if(!q)return false;
	const hw=w>>1, hh=h>>1;
	if(q&1)ctx.fillRect(x, y, hw, hh);
	if(q&2)ctx.fillRect(x+hw, y, w-hw, hh);
	if(q&4)ctx.fillRect(x, y+hh, hw, h-hh);
	if(q&8)ctx.fillRect(x+hw, y+hh, w-hw, h-hh);
	return true;
}

function DrawCell(i, cursor)
{
	const t=T, s=t.scr, ctx=t.ctx, cw=t.cw, ch=t.ch;
	const x=(i%t.cols)*cw, y=((i/t.cols)|0)*ch;
	let fg=(s.fg[i]<0)?DEF_FG:s.fg[i];
	let bg=(s.bg[i]<0)?DEF_BG:s.bg[i];
	const at=s.at[i];
	if(at&A_INVERSE){const k=fg;fg=bg;bg=k;}
	// a block cursor shows the cell the other way round
	const shape=CursorShape(t);
	if(cursor&&(shape===0)){const k=fg;fg=bg;bg=k;}
	if((at&A_BOLD)&&(s.fg[i]>=0))
		for(let k=0;k<8;k++)if(fg===VGA[k]){fg=VGA[k+8];break;}
	if(at&A_DIM)fg=Mix(fg, bg, .6);
	ctx.fillStyle=Css(bg);
	ctx.fillRect(x, y, cw, ch);
	const cp=s.ch[i];
	ctx.fillStyle=Css(fg);
	if(cp!==32)
	{
		const box=BOX.get(cp);
		if(box)DrawBox(ctx, x, y, cw, ch, box);
		else if(!((cp>=0x2580)&&(cp<=0x259F)&&DrawBlock(ctx, cp, x, y, cw, ch, fg, bg)))
		{
			const font=((at&A_ITALIC)?'italic ':'')+((at&A_BOLD)?'bold ':'')+t.fontPx+'px '+TERM_FONT;
			if(t.curFont!==font){ctx.font=font;t.curFont=font;}
			ctx.fillStyle=Css(fg);
			ctx.save();
			ctx.beginPath();
			ctx.rect(x, y, cw, ch);
			ctx.clip();
			ctx.fillText(String.fromCodePoint(cp), x, y+t.base);
			ctx.restore();
		}
	}
	ctx.fillStyle=Css(fg);
	if(at&A_UNDER)ctx.fillRect(x, y+t.base+Math.max(1, t.fontPx>>3), cw, Math.max(1, t.fontPx>>4));
	if(cursor&&(shape===1))
	{
		const k=Math.max(2, Math.round(ch/7));
		ctx.fillRect(x, y+ch-k-Math.max(0, ch>>4), cw, k);
	}
	if(cursor&&(shape===2))ctx.fillRect(x, y, Math.max(2, Math.round(cw/6)), ch);
}

// The cursor as DrawCell draws it: 0 a block, 1 an underline, 2 a bar.
function CursorShape(t)
{
	const st=t.curStyle;
	if(!t.curSet)return 1;
	if(st<=2)return 0;   // 1, 2
	if(st<=4)return 1;
	return 2;
}

// The steady shapes (2, 4, 6) do not blink.
function CursorBlinks(t)
{
	return !t.curSet||(t.curStyle<=1)||(t.curStyle&1);
}

function Draw()
{
	const t=T;
	if(!t)return;
	t.raf=0;
	const cur=(t.curShown&&(t.blinkOn||!CursorBlinks(t))&&(document.activeElement===t.canvas))?t.cy*t.cols+Math.min(t.cx, t.cols-1):-1;
	if(t.drawnCur>=0)t.dirty[t.drawnCur]=1;
	if(cur>=0)t.dirty[cur]=1;
	const n=t.cols*t.rows, d=t.dirty;
	for(let i=0;i<n;i++)
		if(d[i])
		{
			d[i]=0;
			DrawCell(i, i===cur);
		}
	t.drawnCur=cur;
}

// the font's cell, in device pixels
function Metrics(t, px)
{
	const ctx=t.ctx;
	ctx.font=px+'px '+TERM_FONT;
	t.curFont=ctx.font;
	const m=ctx.measureText('M');
	t.fontPx=px;
	t.cw=Math.max(1, Math.round(m.width));
	t.ch=Math.max(2, Math.round(px*1.2));
	const g=ctx.measureText('Mg');
	const asc=g.fontBoundingBoxAscent||px*.8, desc=g.fontBoundingBoxDescent||px*.2;
	t.base=Math.round((t.ch-(asc+desc))/2+asc);
	ctx.textBaseline='alphabetic';
}

// SC_FitWindows asks the terminal to take W x H CSS pixels
function Fit(full, W, H)
{
	const t=T;
	if(!t)return true;
	const dpr=window.devicePixelRatio||1;
	const zoom=(SC_zoom===null)?1:SC_zoom;
	const px=Math.max(6, Math.round(TERM_PX*zoom*dpr));
	if((px!==t.fontPx)||(dpr!==t.dpr)){Metrics(t, px);t.dpr=dpr;}
	const cols=Math.max(20, Math.min(500, Math.floor(W*dpr/t.cw)));
	const rows=Math.max(5, Math.min(200, Math.floor(H*dpr/t.ch)));
	if((cols!==t.cols)||(rows!==t.rows))
	{
		t.main=CopyScreen(t.main, t.cols, t.rows, cols, rows);
		t.alt=CopyScreen(t.alt, t.cols, t.rows, cols, rows);
		t.scr=t.altOn()?t.alt:t.main;
		t.cols=cols;t.rows=rows;
		t.top=0;t.bot=rows-1;
		t.dirty=new Uint8Array(cols*rows);
		Clamp();
		Wake(); // the program sees the new size on its next look
	}
	const w=t.cols*t.cw, h=t.rows*t.ch;
	if((t.canvas.width!==w)||(t.canvas.height!==h)){t.canvas.width=w;t.canvas.height=h;}
	t.ctx.textBaseline='alphabetic';
	t.ctx.font=t.curFont;
	t.canvas.style.width=(w/dpr)+'px';
	t.canvas.style.height=(h/dpr)+'px';
	t.drawnCur=-1;
	AllDirty();
	SC_shownScale=zoom;
	return true;
}

// ---- the emulator: keys, the mouse and paste ----

function KeyBytes(ev)
{
	if(ev.metaKey||ev.isComposing)return null;
	const mod=(ev.shiftKey?1:0)|(ev.altKey?2:0)|(ev.ctrlKey?4:0);
	const M=mod?';'+(mod+1):'';
	const csi=function(f){return mod?'\x1b[1'+M+f:'\x1b['+f;};
	const tilde=function(n){return '\x1b['+n+M+'~';};
	const alt=ev.altKey?'\x1b':'';
	switch(ev.key)
	{
	case 'ArrowUp': return csi('A');
	case 'ArrowDown': return csi('B');
	case 'ArrowRight': return csi('C');
	case 'ArrowLeft': return csi('D');
	case 'Home': return csi('H');
	case 'End': return csi('F');
	case 'Insert': return tilde(2);
	case 'Delete': return tilde(3);
	case 'PageUp': return tilde(5);
	case 'PageDown': return tilde(6);
	case 'ContextMenu': return tilde(29);
	case 'F1': case 'F2': case 'F3': case 'F4':
	{
		const f='PQRS'[ev.key.charCodeAt(1)-49];
		return mod?'\x1b[1'+M+f:'\x1bO'+f;
	}
	case 'F5': return tilde(15);
	case 'F6': return tilde(17);
	case 'F7': return tilde(18);
	case 'F8': return tilde(19);
	case 'F9': return tilde(20);
	case 'F10': return tilde(21);
	case 'F11': return tilde(23);
	case 'F12': return tilde(24);
	case 'Enter': return alt+'\r';
	case 'Tab': return ev.shiftKey?'\x1b[Z':alt+'\t';
	case 'Backspace': return alt+(ev.ctrlKey?'\x08':'\x7f');
	case 'Escape': return '\x1b';
	}
	// the keypad's + - * with a modifier, as keys of their own
	const kp={NumpadAdd:'k', NumpadSubtract:'m', NumpadMultiply:'j'}[ev.code];
	if(kp&&(mod&6))return '\x1bO'+(mod+1)+kp;
	if([...ev.key].length!==1)return null;
	let k=ev.key;
	if(ev.ctrlKey&&!ev.altKey||(ev.ctrlKey&&ev.altKey&&/^[a-zA-Z]$/.test(k)))
	{
		// Ctrl+Shift+V and Ctrl+Shift+C stay the browser's: paste and copy
		if(ev.shiftKey&&/^[vVcC]$/.test(k))return null;
		const c=k.toUpperCase().charCodeAt(0);
		if((c>=64)&&(c<=95))k=String.fromCharCode(c&31);
		else if((k===' ')||(k==='2'))k='\x00';
		else if((k==='-')||(k==='/')||(k==='7'))k='\x1f';
		else if(k==='?'||(k==='8'))k='\x7f';
		else if(k==='3')k='\x1b';
		else if(k==='4')k='\x1c';
		else if(k==='5')k='\x1d';
		else if(k==='6')k='\x1e';
		else return null;
	}
	return alt+k;
}

function OnKey(ev, down)
{
	if(!down||!T)return;
	const s=KeyBytes(ev);
	if(s===null)return;
	ev.preventDefault();
	BlinkAgain(T);
	Send(s);
}

// The cursor shows from now and blinks from here, as after a key in most terminals
// (and so in step with what tv.h blinks itself, TvBlinkOn).
function BlinkAgain(t)
{
	t.blinkOn=true;
	clearInterval(t.blink);
	t.blink=setInterval(function(){t.blinkOn=!t.blinkOn;Schedule();}, 530);
	Schedule();
}

function MouseReport(b, x, y, release)
{
	if(T.sgrMouse)Send('\x1b[<'+b+';'+(x+1)+';'+(y+1)+(release?'m':'M'));
	else if((x<223)&&(y<223))Send('\x1b[M'+String.fromCharCode(32+(release?3:b), 33+x, 33+y));
}

function AttachInput(t)
{
	const c=t.canvas;
	let pressed=-1, lastX=-1, lastY=-1, wheel=0, wheelAt=-1e9;
	const cell=function(ev)
	{
		const r=c.getBoundingClientRect();
		const x=Math.floor((ev.clientX-r.left)*t.cols/r.width);
		const y=Math.floor((ev.clientY-r.top)*t.rows/r.height);
		return [Math.max(0, Math.min(t.cols-1, x)), Math.max(0, Math.min(t.rows-1, y))];
	};
	const mods=function(ev){return (ev.shiftKey?4:0)|(ev.altKey?8:0)|(ev.ctrlKey?16:0);};
	c.addEventListener('pointerdown', function(ev)
	{
		c.focus({preventScroll:true});
		if(!t.mouse)return;
		ev.preventDefault();
		const b=[0, 1, 2][ev.button];
		if(b===undefined)return;
		c.setPointerCapture(ev.pointerId);
		const p=cell(ev);
		pressed=b;lastX=p[0];lastY=p[1];
		BlinkAgain(t);
		MouseReport(b|mods(ev), p[0], p[1], false);
	});
	c.addEventListener('pointerup', function(ev)
	{
		if(!t.mouse||(pressed<0))return;
		const p=cell(ev);
		MouseReport(pressed|mods(ev), p[0], p[1], true);
		pressed=-1;
	});
	c.addEventListener('pointermove', function(ev)
	{
		if(!t.mouse)return;
		const p=cell(ev);
		if((p[0]===lastX)&&(p[1]===lastY))return;
		lastX=p[0];lastY=p[1];
		if((pressed>=0)&&(t.mouse>=1002))MouseReport(32+pressed|mods(ev), p[0], p[1], false);
		else if((pressed<0)&&(t.mouse===1003))MouseReport(35|mods(ev), p[0], p[1], false);
	});
	c.addEventListener('wheel', function(ev)
	{
		if(!t.mouse)return;
		ev.preventDefault();
		const now=Now();
		if(now-wheelAt>300)wheel=0;
		wheel+=ev.deltaY*((ev.deltaMode===1)?40:(ev.deltaMode===2)?400:1);
		// the first step of a turn at once; a touchpad's many small ones add up
		if((now-wheelAt>300)&&(Math.abs(wheel)<40))wheel=(ev.deltaY<0)?-40:40;
		wheelAt=now;
		const p=cell(ev);
		while(Math.abs(wheel)>=40)
		{
			MouseReport(((wheel<0)?64:65)|mods(ev), p[0], p[1], false);
			wheel-=(wheel<0)?-40:40;
		}
	}, {passive:false});
	c.addEventListener('contextmenu', function(ev){if(t.mouse)ev.preventDefault();});
	c.addEventListener('focus', function(){t.blinkOn=true;Schedule();});
	c.addEventListener('blur', function(){Schedule();});
	t.onPaste=function(ev)
	{
		if(!T||(document.activeElement===SC_inEl))return;
		const text=(ev.clipboardData||window.clipboardData).getData('text');
		ev.preventDefault();
		if(!text)return;
		if(t.paste)Send('\x1b[200~'+text+'\x1b[201~');
		else Send(text.replace(/\r?\n/g, '\r'));
	};
	document.addEventListener('paste', t.onPaste);
}

function Open()
{
	const c=document.createElement('canvas');
	c.tabIndex=0;
	c.className='term';
	const t={canvas:c, ctx:c.getContext('2d', {alpha:false}), cols:80, rows:25, ps:0, need:0, cp:0,
		raf:0, drawnCur:-1, blinkOn:true, fontPx:0, dpr:0};
	t.main=NewScreen(80, 25);
	t.alt=NewScreen(80, 25);
	t.scr=t.main;
	t.altOn=function(){return t.scr===t.alt;};
	t.dirty=new Uint8Array(80*25);
	Reset(t);
	T=t;
	t.win=SC_nextWin++;
	c.dataset.win=t.win;
	SC_screensEl.appendChild(c);
	document.body.classList.add('graphics');
	SC_fullEl.style.display=(document.fullscreenEnabled||document.webkitFullscreenEnabled)?'inline-block':'none';
	SC_zoomEl.style.display='inline-flex';
	SC_windows.set(t.win, {rt:-1, canvas:c, sx:1, sy:1, onKey:OnKey, fit:Fit});
	SC_FitWindows();
	AttachInput(t);
	t.blink=setInterval(function(){t.blinkOn=!t.blinkOn;Schedule();}, 530);
	// stdout and stderr go to the terminal now
	t.hostWrite=SC_HostWrite;
	SC_HostWrite=function(fd, s)
	{
		if(T&&((fd===1)||(fd===2)))Write(s);
		else t.hostWrite(fd, s);
	};
	if(document.activeElement===SC_inEl)SC_inEl.blur();
	c.focus({preventScroll:true});
}

function Close()
{
	const t=T;
	SC_Flush();
	T=null;
	inQ.length=0;
	SC_HostWrite=t.hostWrite;
	clearInterval(t.blink);
	if(t.raf)cancelAnimationFrame(t.raf);
	document.removeEventListener('paste', t.onPaste);
	t.canvas.remove();
	SC_windows.delete(t.win);
	if(!SC_windows.size)document.body.classList.remove('graphics');
	SC_FitWindows();
}

function term_open_wrapper()
{
	if(SC_isNode)return NodeOpen();
	if(typeof document==='undefined')return 0;
	if(!T)Open();
	return 1;
}

function term_close_wrapper()
{
	if(SC_isNode)NodeRestore();
	else if(T)Close();
	return 0;
}

// The next byte typed, or -1 when none comes within timeoutMs. The page
// gets control while it waits; with a timeout of 0 it gets it now and then
// too, so that keys can come and the screen be shown.
function term_read_wrapper(timeoutMs)
{
	if(SC_isNode)return NodeRead(timeoutMs);
	if(!T)return -1;
	if(SC_resumed)
	{
		SC_resumed=false;
		lastYield=Now();
		return inQ.length?inQ.shift():-1;
	}
	if(inQ.length)return inQ.shift();
	if(timeoutMs===0)
	{
		if(Now()-lastYield<20)return -1;
		SC_Suspend('time', 0);
	}
	SC_Suspend('event', (timeoutMs<0)?-1:timeoutMs);
}

function term_pending_wrapper()
{
	if(SC_isNode){NodeFill();return nQ.length?1:0;}
	return (T&&inQ.length)?1:0;
}
function term_cols_wrapper(){return SC_isNode?NodeSize()[0]:T?T.cols:80;}
function term_rows_wrapper(){return SC_isNode?NodeSize()[1]:T?T.rows:25;}
function term_truecolor_wrapper(){return SC_isNode?NodeTrueColor():1;}

// ---- the terminal under Node: the real one ----
//
// As term_dl.cpp, without native code: raw mode through stty (saved with
// stty -g and given back on term_close and at exit, with the sequences that
// leave the alternate screen and the mouse modes); keys are read from a
// descriptor of /dev/tty opened non-blocking, so that a read can wait with a
// timeout (in short sleeps) and programs started on the terminal keep a
// blocking stdin; the size from the terminal at each call.

const ntty=SC_isNode?require('tty'):null;
const ncp=SC_isNode?require('child_process'):null;
const nos=SC_isNode?require('os'):null;
let nRaw=false;           // the terminal is in raw mode
let nSaved=null;          // stty -g from before
let nFd=-1;               // /dev/tty, non-blocking
let nHooked=false;
const nQ=[];              // bytes read, not taken yet
const sleepCell=(typeof SharedArrayBuffer!=='undefined')?new Int32Array(new SharedArrayBuffer(4)):null;
const LEAVE='\x1b>\x1b[?2004l\x1b[?1006l\x1b[?1002l\x1b[?1000l\x1b[?7h\x1b[?25h\x1b[0m\x1b[?1049l';

function Sleep(ms){if(ms>0)Atomics.wait(sleepCell, 0, 0, ms);}

function Stty(args, wantOut)
{
	const r=ncp.spawnSync('stty', args, {stdio:['inherit', wantOut?'pipe':'ignore', 'ignore']});
	if(r.status!==0)return null;
	return wantOut?r.stdout.toString().trim():'';
}

// all of s (bytes as chars) to fd, waiting when the terminal is busy
function WriteAll(fd, s)
{
	const b=Buffer.from(s, 'latin1');
	let at=0;
	while(at<b.length)
	{
		try{at+=nfs.writeSync(fd, b, at, b.length-at);}
		catch(x)
		{
			if(x.code==='EAGAIN'){Sleep(2);continue;}
			return;
		}
	}
}

function NodeRestore()
{
	if(!nRaw)return;
	nRaw=false;
	try{SC_Flush();}catch(x){}
	WriteAll(1, LEAVE);
	if(nSaved)Stty([nSaved]);
}

function NodeTty()
{
	if(nFd>=0)return true;
	try{nFd=nfs.openSync('/dev/tty', nfs.constants.O_RDONLY|nfs.constants.O_NONBLOCK);}
	catch(x){return false;}
	return true;
}

function NodeOpen()
{
	if(!ntty.isatty(0)||!ntty.isatty(1))return 0;
	if(nRaw)return 1;
	if(!NodeTty())return 0;
	const saved=Stty(['-g'], true);
	if(!saved||(Stty(['raw', '-echo'])===null))return 0;
	nSaved=saved;
	nRaw=true;
	if(!nHooked)
	{
		// a crash ends the program through 'exit' too
		process.on('exit', NodeRestore);
		nHooked=true;
	}
	return 1;
}

// what has been typed, into nQ; a terminal that is gone ends the program,
// as term_dl.cpp does
function NodeFill()
{
	if(nFd<0)return;
	const b=Buffer.alloc(4096);
	let n=0;
	try{n=nfs.readSync(nFd, b, 0, b.length, null);}
	catch(x)
	{
		if((x.code==='EAGAIN')||(x.code==='EWOULDBLOCK')||(x.code==='EINTR'))return;
		n=0;
	}
	if(n===0)
	{
		NodeRestore();
		process.exit(1);
	}
	for(let i=0;i<n;i++)nQ.push(b[i]);
}

function NodeRead(ms)
{
	if(nFd<0)return -1;
	if(!nQ.length)NodeFill();
	const t0=Now();
	let k=0;
	while(!nQ.length)
	{
		const left=(ms<0)?1e9:ms-(Now()-t0);
		if(left<=0)return -1;
		// soon after a key the next one often follows (a sequence, typing)
		Sleep(Math.min(left, (k<10)?2:10));
		k++;
		NodeFill();
	}
	return nQ.shift();
}

function NodeSize()
{
	const s=process.stdout;
	if(s.isTTY&&s._handle&&s._handle.getWindowSize)
	{
		const a=[0, 0];
		if(!s._handle.getWindowSize(a)&&(a[0]>0)&&(a[1]>0))return a;
	}
	return [s.columns||80, s.rows||25];
}

// as term_truecolor in term_dl.cpp: TV_COLORS, tmux, COLORTERM, else the
// terminal is asked
let tcKnown=-1;
function NodeTrueColor()
{
	if(tcKnown>=0)return tcKnown;
	const env=process.env;
	if(env.TV_COLORS==='24')return tcKnown=1;
	if(env.TV_COLORS==='256')return tcKnown=0;
	if(env.TMUX)
	{
		const r=ncp.spawnSync('tmux', ['display-message', '-p', '#{client_termfeatures}'], {stdio:['ignore', 'pipe', 'ignore']});
		const out=r.stdout?r.stdout.toString():'';
		return tcKnown=out.split(/[,\n]/).includes('RGB')?1:0;
	}
	const c=(env.COLORTERM||'').toLowerCase();
	if((c==='truecolor')||(c==='24bit')||(c==='kmscon'))return tcKnown=1;
	if(!ntty.isatty(0)||!ntty.isatty(1))return tcKnown=0;
	return tcKnown=ProbeTrueColor();
}

// The terminal is asked three questions, then DA1, which every terminal
// answers (see probeTrueColor in term_dl.cpp). Keys typed meanwhile are kept.
function ProbeTrueColor()
{
	const term=process.env.TERM||'';
	if((term==='linux')||(term==='dumb'))return 0;
	if(!NodeTty())return 0;
	let saved=null;
	if(!nRaw)
	{
		saved=Stty(['-g'], true);
		if(!saved||(Stty(['raw', '-echo'])===null))return 0;
	}
	const kept=nQ.splice(0, nQ.length);
	WriteAll(1, '\x1b[0m\x1b[48;2;1;2;3m\x1bP$qm\x1b\\\x1b[0m\x1b[>0q\x1b[>c\x1b[c');
	const t0=Now();
	let got='';
	while(Now()-t0<1500)
	{
		NodeFill();
		while(nQ.length)got+=String.fromCharCode(nQ.shift());
		const d=got.indexOf('\x1b[?');
		if((d>=0)&&(got.indexOf('c', d)>=0))break;
		Sleep(5);
	}
	if(saved)Stty([saved]);
	let yes=0;
	let rest='';
	let i=0;
	while(i<got.length)
	{
		if(got[i]!=='\x1b'){rest+=got[i];i++;continue;}
		if(got[i+1]==='P')
		{
			let e=got.indexOf('\x1b\\', i+2);
			if(e<0)e=got.length;
			const body=got.slice(i+2, e);
			if(body.startsWith('1$r')&&((body.indexOf('48:2')>=0)||(body.indexOf('48;2')>=0)))yes=1;
			if(body.startsWith('>|'))
				for(const nm of ['VTE', 'kitty', 'WezTerm', 'foot', 'iTerm2', 'XTerm', 'Konsole', 'contour', 'ghostty', 'mintty', 'alacritty', 'Alacritty'])
					if(body.indexOf(nm)>=0)yes=1;
			i=e+2;
			continue;
		}
		const m=/^\x1b\[([>?])([0-9;]*)c/.exec(got.slice(i));
		if(m)
		{
			if(m[1]==='>')
			{
				const v=m[2].split(';').map(Number);
				if(((v[0]===1)||(v[0]===61)||(v[0]===65))&&(v[1]>=4000))yes=1;
			}
			i+=m[0].length;
			continue;
		}
		rest+=got[i];
		i++;
	}
	// what was typed meanwhile goes back in front of the input
	const back=[];
	for(let k=0;k<rest.length;k++)back.push(rest.charCodeAt(k));
	nQ.unshift(...back, ...kept);
	return yes;
}

// ---- the page's files ----

// the program's folder: "/home/<program without .cpp>" (SC_progName is set
// after this file runs, so it is asked on the first use)
let homeDir='';
function Home()
{
	if(!homeDir)
	{
		const n=SC_ProgName().replace(/\.[^.]*$/, '').replace(/[\/\\]/g, '_');
		homeDir='/home/'+(n||'scinc');
	}
	return homeDir;
}
const madeDirs=new Set();

// absolute and normalized
function Abs(p)
{
	if(!p.startsWith('/'))p=Home()+'/'+p;
	return SC_NormPath(p)||'/';
}

// the part inside Home(), or null
function InHome(abs)
{
	if(abs===Home())return '';
	if(abs.startsWith(Home()+'/'))return abs.slice(Home().length+1);
	return null;
}

function KeyOf(abs)
{
	const rel=InHome(abs);
	if(rel!==null)return 'scinc:'+SC_ProgName()+':'+rel;
	return 'scinc:'+abs;
}

// the contents of a page file, or null
function PageLoad(abs)
{
	const got=SC_StoreGet(KeyOf(abs));
	if(got)return got;
	const rel=InHome(abs);
	return (rel!==null)?SC_Embedded(rel):null;
}

// every file of the page: absolute path -> size
function PageFiles()
{
	const files=new Map();
	if(typeof SC_Files!=='undefined')
		for(const name in SC_Files)
		{
			const p=Abs(SC_BytesToLatin1(SC_utf8enc.encode(name)));
			files.set(p, Math.floor(SC_Files[name].length*3/4)-
				(SC_Files[name].endsWith('==')?2:SC_Files[name].endsWith('=')?1:0));
		}
	for(const f of SC_StoreList())
		files.set(Abs(f.name), f.size);
	return files;
}

function PageIsDir(abs)
{
	if((abs==='/')||(abs===Home())||Home().startsWith(abs+'/')||madeDirs.has(abs))return true;
	for(const p of PageFiles().keys())
		if(p.startsWith(abs+'/'))return true;
	for(const d of madeDirs)
		if(d.startsWith(abs+'/'))return true;
	return false;
}

// [{name, isDir, size}] of a directory
function PageList(abs)
{
	const pre=(abs==='/')?'/':abs+'/';
	const seen=new Map();
	const add=function(path, size)
	{
		if(!path.startsWith(pre)||(path.length===pre.length))return;
		const rest=path.slice(pre.length);
		const slash=rest.indexOf('/');
		if(slash<0)
		{
			if(!seen.has(rest))seen.set(rest, {name:rest, isDir:0, size:size});
		}
		else seen.set(rest.slice(0, slash), {name:rest.slice(0, slash), isDir:1, size:0});
	};
	for(const [p, size] of PageFiles())add(p, size);
	for(const d of madeDirs)add(d+'/', 0);
	add(Home()+'/', 0);
	return Array.from(seen.values());
}

// ---- listings (16 slots, as term_dl.cpp) ----

const listings=[];
const listedDir=[];
const sortModes=[];
for(let i=0;i<16;i++){listings.push([]);listedDir.push('');sortModes.push(0);}
let slot=0;

function Lower(s){return s.replace(/[A-Z]/g, function(c){return c.toLowerCase();});}
function ExtOf(name)
{
	const dot=name.lastIndexOf('.');
	return (dot<=0)?'':name.slice(dot+1);
}
function Cmp(a, b){return (a<b)?-1:(a>b)?1:0;}

function SortListing()
{
	const mode=sortModes[slot];
	const key=mode&3;
	listings[slot].sort(function(a, b)
	{
		if(a.name==='..')return (b.name==='..')?0:-1;
		if(b.name==='..')return 1;
		if(a.isDir!==b.isDir)return b.isDir-a.isDir;
		let c=0;
		if(key===1)c=Cmp(Lower(ExtOf(a.name)), Lower(ExtOf(b.name)));
		else if((key===2)&&(a.size!==b.size))c=(a.size>b.size)?-1:1;
		else if((key===3)&&(a.mtime!==b.mtime))c=(a.mtime>b.mtime)?-1:1;
		if(!c)c=Cmp(Lower(a.name), Lower(b.name));
		if(!c)c=Cmp(a.name, b.name);
		if(mode&4)c=-c;
		return c;
	});
}

function Two(n){return (n<10)?'0'+n:''+n;}
function Describe(isDir, size, mtime)
{
	let when='';
	if(mtime)
	{
		const t=new Date(mtime);
		when='  '+t.getFullYear()+'-'+Two(t.getMonth()+1)+'-'+Two(t.getDate())+' '+Two(t.getHours())+':'+Two(t.getMinutes());
	}
	if(isDir)return '<DIR>'+when;
	return size+' bytes'+when;
}

function NodeEntries(full, showHidden)
{
	const res=[];
	for(const nb of nfs.readdirSync(Real(full), {encoding:'buffer'}))
	{
		const name=nb.toString('latin1');
		if((name[0]==='.')&&!showHidden)continue;
		const e={name:name, isDir:0, size:0, mtime:0, mode:0, info:'unreadable', marked:0};
		const target=Real(full==='/'?'/'+name:full+'/'+name);
		try{const l=nfs.lstatSync(target);e.size=l.size;e.mtime=l.mtimeMs;e.mode=l.mode;}catch(x){}
		try
		{
			const st=nfs.statSync(target);
			e.isDir=st.isDirectory()?1:0;
			e.size=st.size;
			e.info=Describe(e.isDir, st.size, st.mtimeMs);
		}
		catch(x){}
		res.push(e);
	}
	return res;
}

function fs_list_wrapper(path, resolved, max, showHidden)
{
	const p=GetPath(path);
	let full;
	let entries;
	if(SC_isNode)
	{
		try{full=Bytes(nfs.realpathSync(Real(p)));entries=NodeEntries(full, showHidden);}
		catch(x){return -1;}
	}
	else
	{
		full=Abs(p);
		if(!PageIsDir(full))return -1;
		entries=[];
		for(const e of PageList(full))
		{
			if((e.name[0]==='.')&&!showHidden)continue;
			entries.push({name:e.name, isDir:e.isDir, size:e.size, mtime:0, mode:e.isDir?0o40755:0o100644,
				info:Describe(e.isDir, e.size, 0), marked:0});
		}
	}
	if(full!=='/')
	{
		const up={name:'..', isDir:1, size:0, mtime:0, mode:0o40755, info:'<DIR>', marked:0};
		if(SC_isNode)
			try{const st=nfs.statSync(Real(full+'/..'));up.mtime=st.mtimeMs;up.mode=st.mode;up.size=st.size;up.info=Describe(1, 0, st.mtimeMs);}catch(x){}
		entries.push(up);
	}
	if(listedDir[slot]===full)
	{
		const keep=new Set();
		for(const e of listings[slot])if(e.marked)keep.add(e.name);
		for(const e of entries)if(keep.has(e.name))e.marked=1;
	}
	listings[slot]=entries;
	listedDir[slot]=full;
	SortListing();
	PutStr(resolved, full, max);
	return entries.length;
}

function fs_slot_wrapper(k)
{
	const old=slot;
	if((k>=0)&&(k<16))slot=k;
	return old;
}
function fs_sort_wrapper(mode){sortModes[slot]=mode&7;SortListing();}

function Entry(i){return ((i>=0)&&(i<listings[slot].length))?listings[slot][i]:null;}

function fs_name_wrapper(i, out, max)
{
	const e=Entry(i);
	PutStr(out, e?e.name:'', max);
	return e?e.isDir:0;
}
function fs_info_wrapper(i, out, max)
{
	const e=Entry(i);
	PutStr(out, e?e.info:'', max);
}
function fs_index_wrapper(name)
{
	const n=GetPath(name);
	const l=listings[slot];
	for(let i=0;i<l.length;i++)if(l[i].name===n)return i;
	return -1;
}
function fs_find_wrapper(letter, start)
{
	const l=listings[slot];
	const n=l.length;
	const want=Lower(String.fromCharCode(letter&0xff));
	for(let k=1;k<=n;k++)
	{
		const i=(start+k)%n;
		const c=l[i].name.charCodeAt(0);
		if((c<128)&&(Lower(l[i].name[0])===want))return i;
	}
	return -1;
}
// marks: v 1 sets, 0 clears, -1 toggles; ".." is never marked; returns the mark
function fs_mark_wrapper(i, v)
{
	const e=Entry(i);
	if(!e||(e.name==='..'))return 0;
	if(v<0)v=e.marked?0:1;
	e.marked=v?1:0;
	return e.marked;
}
function fs_marked_wrapper(i){const e=Entry(i);return e?e.marked:0;}

const S_IFMT=0o170000, S_IFDIR=0o040000, S_IFLNK=0o120000, S_IFIFO=0o010000, S_IFSOCK=0o140000,
	S_IFCHR=0o020000, S_IFBLK=0o060000, S_IFREG=0o100000;
const MONTHS=['Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec'];

// one column of an entry, as term_dl.cpp: 0 its size (7 columns at most),
// 1 its time as ls shows it, 2 its permissions, 3 its type mark
function fs_field_wrapper(i, k, out, max)
{
	const e=Entry(i);
	let s='';
	if(e)
	{
		const m=e.mode, t=m&S_IFMT;
		if(k===0)
		{
			const v=e.size;
			if(e.name==='..')s='UP--DIR';
			else if(e.isDir)s='<DIR>';
			else if(v<10000000)s=String(v);
			else if(v<10000000*1024)s=Math.floor((v+1023)/1024)+'K';
			else if(v<10000000*1024*1024)s=Math.floor((v+1048575)/1048576)+'M';
			else s=Math.floor(v/1073741824)+'G';
		}
		else if((k===1)&&e.mtime)
		{
			const d=new Date(e.mtime), now=Date.now();
			const day=(d.getDate()<10?' ':'')+d.getDate();
			if((e.mtime<now-183*86400000)||(e.mtime>now+3600000))
				s=MONTHS[d.getMonth()]+' '+day+'  '+d.getFullYear();
			else
				s=MONTHS[d.getMonth()]+' '+day+' '+Two(d.getHours())+':'+Two(d.getMinutes());
		}
		else if(k===2)
		{
			s=(t===S_IFDIR)?'d':(t===S_IFLNK)?'l':(t===S_IFIFO)?'p':(t===S_IFSOCK)?'s':(t===S_IFCHR)?'c':(t===S_IFBLK)?'b':'-';
			const r='rwxrwxrwx';
			for(let b=0;b<9;b++)s+=(m&(0o400>>b))?r[b]:'-';
		}
		else if(k===3)
		{
			let c=' ';
			if(t===S_IFLNK)c=e.isDir?'~':'@';
			else if(e.isDir)c='/';
			else if(t===S_IFIFO)c='|';
			else if(t===S_IFSOCK)c='=';
			else if((t===S_IFCHR)||(t===S_IFBLK))c='#';
			else if(m&0o111)c='*';
			s=c;
		}
	}
	PutStr(out, s, max);
}

// a shell pattern (fnmatch with FNM_PERIOD) as a regular expression
function GlobRe(p)
{
	let r='';
	for(let i=0;i<p.length;i++)
	{
		const c=p[i];
		if(c==='*')r+='[^]*';
		else if(c==='?')r+='[^]';
		else if((c==='\\')&&(i+1<p.length)){i++;r+=p[i].replace(/[\\^$.*+?()[\]{}|\/-]/g, '\\$&');}
		else if(c==='[')
		{
			let j=i+1;
			if((p[j]==='!')||(p[j]==='^'))j++;
			if(p[j]===']')j++;
			while((j<p.length)&&(p[j]!==']'))j++;
			if(j>=p.length){r+='\\[';continue;}
			let body=p.slice(i+1, j);
			let neg=false;
			if((body[0]==='!')||(body[0]==='^')){neg=true;body=body.slice(1);}
			r+='['+(neg?'^':'')+body.replace(/\\/g, '\\\\').replace(/\]/g, '\\]')+']';
			i=j;
		}
		else r+=c.replace(/[\\^$.*+?()[\]{}|\/-]/g, '\\$&');
	}
	return new RegExp('^'+r+'$');
}

// marks (v 1), unmarks (0) or inverts (2) the entries whose names match a
// shell pattern; files only unless dirsToo; returns how many changed
function fs_mark_match_wrapper(v, pattern, dirsToo)
{
	const pat=GetPath(pattern);
	let re=null;
	try{re=pat?GlobRe(pat):null;}catch(x){return 0;}
	let n=0;
	for(const e of listings[slot])
	{
		if(e.name==='..')continue;
		if(e.isDir&&!dirsToo)continue;
		// a leading dot must be matched by a dot (FNM_PERIOD)
		if(re&&(!re.test(e.name)||((e.name[0]==='.')&&(pat[0]!=='.'))))continue;
		const m=(v===2)?(e.marked?0:1):(v?1:0);
		if(m!==e.marked)n++;
		e.marked=m;
	}
	return n;
}

function BytesText(v)
{
	if(v<1000000)return v+' B';
	if(v<1000*1048576)return (v/1048576).toFixed(1)+' MiB';
	return (v/1073741824).toFixed(2)+' GiB';
}

// "12.5 MiB in 3 entries" for the marked ones; returns how many are marked
function fs_mark_info_wrapper(out, max)
{
	let n=0;
	let bytes=0;
	for(const e of listings[slot])
		if(e.marked)
		{
			n++;
			if(!e.isDir)bytes+=e.size;
		}
	PutStr(out, BytesText(bytes)+' in '+n+((n===1)?' entry':' entries'), max);
	return n;
}

// the free and total space where path is, as "12G/50G (24%)"
function fs_disk_wrapper(path, out, max)
{
	PutStr(out, '', max);
	if(!SC_isNode||!nfs.statfsSync)return 0;
	let v;
	try{v=nfs.statfsSync(Real(GetPath(path)));}catch(x){return 0;}
	const total=v.blocks*v.bsize, avail=v.bavail*v.bsize;
	if(total<=0)return 0;
	const unit=['', 'K', 'M', 'G', 'T'];
	let t=total, a=avail, u=0;
	while((t>=10000)&&(u<4)){t/=1024;a/=1024;u++;}
	PutStr(out, Math.round(a)+unit[u]+'/'+Math.round(t)+unit[u]+' ('+Math.floor(avail*100/total)+'%)', max);
	return 1;
}

function fs_home_wrapper(out, max)
{
	let h=Home();
	if(SC_isNode)h=Bytes(process.env.HOME||'/');
	PutStr(out, h, max);
}

// a directory's directory names, without . and .., hidden ones only with
// showHidden; null if it can't be read
function DirNames(full, showHidden)
{
	if(SC_isNode)
	{
		let list;
		try{list=nfs.readdirSync(Real(full), {encoding:'buffer', withFileTypes:true});}
		catch(x){lastError=Bytes(full)+': '+Strerror(x);return null;}
		const names=[];
		for(const d of list)
		{
			const n=d.name.toString('latin1');
			if((n[0]==='.')&&!showHidden)continue;
			let isDir=d.isDirectory();
			if(d.isSymbolicLink())
				try{isDir=nfs.statSync(Real((full==='/'?'':full)+'/'+n)).isDirectory();}catch(x){}
			if(isDir)names.push(n);
		}
		return names;
	}
	const a=Abs(full);
	if(!PageIsDir(a))return null;
	return PageList(a).filter(e=>e.isDir&&(showHidden||(e.name[0]!=='.'))).map(e=>e.name);
}

// The directories in path, for a folder tree: one line each, sorted by name,
// "+name" if it holds directories itself, " name" if not (with more than 2000
// of them all are "+", unprobed). Returns their count, -1 if path cannot be
// read, -2 if they do not fit in max.
function fs_subdirs_wrapper(path, out, max, showHidden)
{
	PutStr(out, '', max);
	let full=GetPath(path);
	if(!SC_isNode)full=Abs(full);
	const names=DirNames(full, showHidden);
	if(names===null)return -1;
	names.sort(function(a, b){return Cmp(Lower(a), Lower(b))||Cmp(a, b);});
	const probe=names.length<=2000;
	const dir=full.endsWith('/')?full:full+'/';
	let all='';
	for(const n of names)
	{
		let sub=!probe;
		if(probe){const d=DirNames(dir+n, showHidden);sub=!!(d&&d.length);}
		all+=(sub?'+':' ')+n+'\n';
	}
	if(all.length>=max)return -2;
	PutStr(out, all, max);
	return names.length;
}

// ---- reading and saving ----

function fs_error_wrapper(out, max){PutStr(out, lastError, max);}

function fs_abspath_wrapper(path, out, max)
{
	const p=GetPath(path);
	if(!SC_isNode)
	{
		const a=Abs(p);
		const slash=a.lastIndexOf('/');
		const dir=slash?a.slice(0, slash):'/';
		PutStr(out, a, max);
		if(PageLoad(a)||PageIsDir(a))return 1;
		if(a.endsWith('/')||!PageIsDir(dir))return -1;
		return 0;
	}
	try{PutStr(out, Bytes(nfs.realpathSync(Real(p))), max);return 1;}catch(x){}
	const slash=p.lastIndexOf('/');
	let dir='.';
	let base=p;
	if(slash>=0){dir=slash?p.slice(0, slash):'/';base=p.slice(slash+1);}
	if(!base)return -1;
	let full;
	try{full=Bytes(nfs.realpathSync(Real(dir)));}catch(x){return -1;}
	PutStr(out, (full==='/'?'/':full+'/')+base, max);
	return 0;
}

// a file's bytes, or null with lastError set
function Load(p)
{
	if(SC_isNode)
	{
		let st;
		try{st=nfs.statSync(Real(p));}
		catch(x){lastError='Cannot read the file: '+x.message;return null;}
		if(!st.isFile()){lastError='Not a regular file: Invalid argument';return null;}
		try{return new Uint8Array(nfs.readFileSync(Real(p)));}
		catch(x){lastError='Cannot read the file: '+x.message;return null;}
	}
	const a=Abs(p);
	const b=PageLoad(a);
	if(!b)
	{
		lastError=PageIsDir(a)?'Not a regular file: Invalid argument':'Cannot read the file: No such file or directory';
		return null;
	}
	return b;
}

function fs_size_wrapper(path)
{
	const p=GetPath(path);
	if(SC_isNode)
	{
		try
		{
			const st=nfs.statSync(Real(p));
			if(!st.isFile()){lastError='Not a regular file: Invalid argument';return -1;}
			return Math.min(st.size, 0x7fffffff);
		}
		catch(x){lastError='Cannot read the file: '+x.message;return -1;}
	}
	const b=Load(p);
	return b?b.length:-1;
}

function fs_load_wrapper(path, buf, max)
{
	const b=Load(GetPath(path));
	if(!b)return -1;
	const n=Math.max(0, Math.min(b.length, max));
	mem8.set(b.subarray(0, n), buf);
	return n;
}

// changes when the file does: its time and size under Node, a hash of its
// bytes in a page
function fs_stamp_wrapper(path)
{
	const p=GetPath(path);
	if(SC_isNode)
	{
		try
		{
			const st=nfs.statSync(Real(p));
			return ((Math.floor(st.mtimeMs)+st.size*31)&0x7fffffff)|0;
		}
		catch(x){return -1;}
	}
	const b=PageLoad(Abs(p));
	if(!b)return -1;
	let h=0x811c9dc5;
	for(let i=0;i<b.length;i++)h=Math.imul(h^b[i], 0x01000193);
	return ((h^b.length)&0x7fffffff)|0;
}

function fs_isdir_wrapper(path)
{
	const p=GetPath(path);
	if(SC_isNode)
	{
		try{return nfs.statSync(Real(p)).isDirectory()?1:0;}catch(x){return 0;}
	}
	return PageIsDir(Abs(p))?1:0;
}

// a save collects the bytes and writes the file at fs_save_end, so a failed
// save leaves the old file as it was
let saveTarget=null;
let saveParts=[];

function fs_save_begin_wrapper(path)
{
	const p=GetPath(path);
	saveParts=[];
	saveTarget=null;
	if(SC_isNode)
	{
		let t=p;
		try{t=Bytes(nfs.realpathSync(Real(p)));}catch(x){}
		try{if(nfs.statSync(Real(t)).isDirectory()){lastError='Cannot write the file: Is a directory';return 0;}}catch(x){}
		saveTarget=t;
		return 1;
	}
	const a=Abs(p);
	if(PageIsDir(a)){lastError='Cannot write the file: Is a directory';return 0;}
	saveTarget=a;
	return 1;
}

function fs_save_write_wrapper(data, n)
{
	if(saveTarget===null){lastError='Cannot write the file: no save was begun';return 0;}
	if(n>0)saveParts.push(mem8.slice(data, data+n));
	return 1;
}

function fs_save_end_wrapper(commit)
{
	const target=saveTarget;
	saveTarget=null;
	if(!commit||(target===null)){saveParts=[];return 0;}
	let total=0;
	for(const b of saveParts)total+=b.length;
	const all=new Uint8Array(total);
	let at=0;
	for(const b of saveParts){all.set(b, at);at+=b.length;}
	saveParts=[];
	if(SC_isNode)
	{
		const real=Real(target);
		const slash=real.lastIndexOf('/');
		const tmp=real.slice(0, slash+1)+'.'+real.slice(slash+1)+'.'+process.pid+'.tmp';
		try
		{
			let mode=null;
			try{mode=nfs.statSync(real).mode&0o7777;}catch(x){}
			nfs.writeFileSync(tmp, all);
			if(mode!==null)nfs.chmodSync(tmp, mode);
			nfs.renameSync(tmp, real);
			return 1;
		}
		catch(x)
		{
			try{nfs.unlinkSync(tmp);}catch(y){}
			lastError='Cannot write the file: '+x.message;
			return 0;
		}
	}
	SC_StorePut(KeyOf(target), all);
	return 1;
}

function fs_mkdir_wrapper(path)
{
	const p=GetPath(path);
	if(SC_isNode)
	{
		try{nfs.mkdirSync(Real(p));return 1;}
		catch(x){lastError='Cannot make the directory: '+x.message;return 0;}
	}
	const a=Abs(p);
	if(PageIsDir(a)||PageLoad(a)){lastError='Cannot make the directory: File exists';return 0;}
	madeDirs.add(a);
	return 1;
}

// ---- file jobs (t2fc) ----
//
// As term_dl.cpp: fs_job_add names the sources, fs_job_start plans the work as
// a list of actions, and fs_job_step does some of it each call; a step stops
// to ask when an action fails or its target exists, and fs_job_answer says
// what to do. Under Node only: in a page they report failure.

const A_MKDIR=0, A_COPY=1, A_LINK=2, A_UNLINK=3, A_RMDIR=4, A_CHMOD=5, A_RENAME=6, A_UNLINKOK=7, A_RMDIRQ=8, A_TRASH=9;
const job={src:[], acts:[], at:0, op:0, state:0, overAll:0, skipErrs:0, force:0, fin:-1, fout:-1,
	copied:0, bytes:0, total:0, files:0, filesDone:0};
const jobBuf=SC_isNode?Buffer.alloc(1<<20):null;

function Lstat(p){try{return nfs.lstatSync(Real(p));}catch(x){return null;}}
function Stat(p){try{return nfs.statSync(Real(p));}catch(x){return null;}}

function JobAct(kind, src, dst, size, mode, mtime, into)
{
	(into||job.acts).push({kind:kind, src:src, dst:dst, size:size, mode:mode, mtime:mtime, ok:0});
	if(kind===A_COPY){job.total+=size;job.files++;}
	else if((kind!==A_CHMOD)&&(kind!==A_RMDIRQ)&&(kind!==A_UNLINKOK))job.files++;
}

function BaseOf(p)
{
	while((p.length>1)&&p.endsWith('/'))p=p.slice(0, -1);
	const k=p.lastIndexOf('/');
	return (k<0)?p:p.slice(k+1);
}

function DirEntries(p)
{
	let names=[];
	try{names=nfs.readdirSync(Real(p), {encoding:'buffer'}).map(b=>b.toString('latin1'));}catch(x){}
	return names.sort(Cmp);
}

// the actions that copy src to dst, deleting each source once it is copied if del
function PlanCopy(src, dst, del, into)
{
	const st=Lstat(src);
	if(!st)JobAct(A_COPY, src, dst, 0, 0o644, 0, into);   // fails when run, with the reason
	else if(st.isDirectory())
	{
		JobAct(A_MKDIR, src, dst, 0, st.mode&0o7777, st.mtimeMs, into);
		for(const n of DirEntries(src))PlanCopy(src+'/'+n, dst+'/'+n, del, into);
		JobAct(A_CHMOD, src, dst, 0, st.mode&0o7777, st.mtimeMs, into);
		if(del)JobAct(A_RMDIRQ, src, dst, 0, 0, 0, into);
	}
	else
	{
		if(st.isSymbolicLink())JobAct(A_LINK, src, dst, 0, 0, 0, into);
		else JobAct(A_COPY, src, dst, st.size, st.mode&0o7777, st.mtimeMs, into);
		if(del)JobAct(A_UNLINKOK, src, dst, 0, 0, 0, into);
	}
}

function PlanDelete(p)
{
	const st=Lstat(p);
	if(st&&st.isDirectory())
	{
		for(const n of DirEntries(p))PlanDelete(p+'/'+n);
		JobAct(A_RMDIR, p, '', 0, 0, 0);
	}
	else JobAct(A_UNLINK, p, '', 0, 0, 0);
}

function RealPath(p){try{return Bytes(nfs.realpathSync(Real(p)));}catch(x){return null;}}

// dst lies inside src, or is src
function Inside(src, dst)
{
	const a=RealPath(src);
	if(a===null)return false;
	let dir=dst, rest='', b;
	// the target need not exist yet: its nearest existing parent is resolved
	while((b=RealPath(dir))===null)
	{
		const k=dir.lastIndexOf('/');
		if(k<=0)return false;
		rest=dir.slice(k)+rest;
		dir=dir.slice(0, k);
	}
	const full=b+rest;
	return (full===a)||full.startsWith(a+'/');
}

function JobCloseFiles()
{
	if(job.fin>=0)try{nfs.closeSync(job.fin);}catch(x){}
	if(job.fout>=0)try{nfs.closeSync(job.fout);}catch(x){}
	job.fin=job.fout=-1;
}

function fs_job_clear_wrapper()
{
	if(SC_isNode)JobCloseFiles();
	Object.assign(job, {src:[], acts:[], at:0, state:0, overAll:0, skipErrs:0, force:0,
		copied:0, bytes:0, total:0, files:0, filesDone:0});
}
function fs_job_add_wrapper(path){job.src.push(GetPath(path));}

// ---- the trash, as freedesktop.org describes it (see term_dl.cpp) ----

function MkdirAll(p, mode)
{
	const st=Stat(p);
	if(st)return st.isDirectory();
	const k=p.lastIndexOf('/');
	if((k>0)&&!MkdirAll(p.slice(0, k), mode))return false;
	try{nfs.mkdirSync(Real(p), mode);}catch(x){if(x.code!=='EEXIST')return false;}
	return true;
}
function TrashReady(dir){return MkdirAll(dir+'/files', 0o700)&&MkdirAll(dir+'/info', 0o700);}

// the top of the file system that p is on
function MountTop(p)
{
	const st=Stat(p);
	if(!st)return '';
	let at=p;
	while(at!=='/')
	{
		const k=at.lastIndexOf('/');
		const up=(k===0)?'/':at.slice(0, k);
		const su=Stat(up);
		if(!su||(su.dev!==st.dev))break;
		at=up;
	}
	return at;
}

// {dir, top} of the trash for src, or null
function TrashFor(src, dev)
{
	const env=process.env;
	let data;
	if(env.XDG_DATA_HOME&&env.XDG_DATA_HOME[0]==='/')data=Bytes(env.XDG_DATA_HOME);
	else if(env.HOME)data=Bytes(env.HOME)+'/.local/share';
	else return null;
	const ds=Stat(data);
	if(ds&&(ds.dev===dev))return TrashReady(data+'/Trash')?{dir:data+'/Trash', top:''}:null;
	const k=src.lastIndexOf('/');
	const parent=RealPath((k===0)?'/':src.slice(0, k));
	if(parent===null)return null;
	const top=MountTop(parent);
	if(!top)return null;
	const uid=String(process.getuid());
	const base=(top==='/')?'':top;
	const shared=Lstat(base+'/.Trash');
	if(shared&&shared.isDirectory()&&(shared.mode&0o1000))
		if(TrashReady(base+'/.Trash/'+uid))return {dir:base+'/.Trash/'+uid, top:top};
	const dir=base+'/.Trash-'+uid;
	try{nfs.mkdirSync(Real(dir), 0o700);}catch(x){if(x.code!=='EEXIST')return null;}
	const st=Lstat(dir);
	if(!st||!st.isDirectory()||(st.uid!==process.getuid()))return null;
	return TrashReady(dir)?{dir:dir, top:top}:null;
}

function UrlPath(p)
{
	let out='';
	for(let i=0;i<p.length;i++)
	{
		const c=p.charCodeAt(i);
		if(/[A-Za-z0-9\/\-_.~]/.test(p[i]))out+=p[i];
		else out+='%'+(c<16?'0':'')+c.toString(16).toUpperCase();
	}
	return out;
}

// moves p (absolute) to the trash; throws an Error with code ENOTSUP or EXDEV
// when there is no trash for it there
function TrashOne(p)
{
	let src=p;
	while((src.length>1)&&src.endsWith('/'))src=src.slice(0, -1);
	const st=nfs.lstatSync(Real(src));
	const t=TrashFor(src, st.dev);
	const fail=function(code){const e=new Error(code);e.code=code;throw e;};
	if(!t)fail('ENOTSUP');
	const fs2=Stat(t.dir+'/files');
	if(!fs2||(fs2.dev!==st.dev))fail('EXDEV');
	const name=BaseOf(src);
	let where=src;
	if(t.top&&(t.top!=='/')&&where.startsWith(t.top+'/'))where=where.slice(t.top.length+1);
	else if(t.top==='/')where=where.slice(1);
	const d=new Date();
	const when=d.getFullYear()+'-'+Two(d.getMonth()+1)+'-'+Two(d.getDate())+'T'+Two(d.getHours())+':'+Two(d.getMinutes())+':'+Two(d.getSeconds());
	const text='[Trash Info]\nPath='+UrlPath(where)+'\nDeletionDate='+when+'\n';
	for(let k=1;k<10000;k++)
	{
		const as=(k>1)?name+'.'+k:name;
		const info=t.dir+'/info/'+as+'.trashinfo';
		const to=t.dir+'/files/'+as;
		if(Lstat(to))continue;
		let fd;
		try{fd=nfs.openSync(Real(info), 'wx', 0o600);}
		catch(x){if(x.code==='EEXIST')continue;throw x;}
		try{nfs.writeSync(fd, Buffer.from(text, 'latin1'));}
		catch(x){nfs.closeSync(fd);nfs.unlinkSync(Real(info));throw x;}
		nfs.closeSync(fd);
		try{nfs.renameSync(Real(src), Real(to));}
		catch(x){try{nfs.unlinkSync(Real(info));}catch(y){}throw x;}
		return;
	}
	fail('EEXIST');
}

// op 0 copies, 1 moves, 2 deletes, 3 moves to the trash the sources added. A
// copy or move into an existing directory puts each source in it under its
// own name; one source can also go to a new name. Returns 0, with fs_error
// saying why, if the job cannot start.
function fs_job_start_wrapper(op, dstPath)
{
	if(!SC_isNode){lastError='File operations are not available here';return 0;}
	job.op=op;
	job.acts=[];
	job.at=0;
	job.state=0;
	if(op===2)
	{
		for(const p of job.src)PlanDelete(p);
		return 1;
	}
	if(op===3)
	{
		for(const p of job.src)JobAct(A_TRASH, p, '', 0, 0, 0);
		return 1;
	}
	const dst=GetPath(dstPath);
	const ds=Stat(dst);
	const intoDir=!!(ds&&ds.isDirectory());
	if(!intoDir&&(job.src.length!==1))
	{
		lastError='The target must be an existing directory for more than one source.';
		return 0;
	}
	const verb=op?'move':'copy';
	for(const p of job.src)
	{
		const to=intoDir?dst+'/'+BaseOf(p):dst;
		const a=Lstat(p), b=Lstat(to);
		if(a&&b&&(a.dev===b.dev)&&(a.ino===b.ino))
		{
			lastError='Cannot '+verb+' "'+BaseOf(p)+'" onto itself.';
			return 0;
		}
		if(a&&a.isDirectory()&&Inside(p, to))
		{
			lastError='Cannot '+verb+' the directory "'+BaseOf(p)+'" into itself.';
			return 0;
		}
		if(op===1)
		{
			JobAct(A_RENAME, p, to, 0, 0, 0);
			// a move within one file system is a rename; its size is not copied
			if(a&&!a.isDirectory())
			{
				job.acts[job.acts.length-1].size=a.size;
				job.total+=a.size;
			}
		}
		else PlanCopy(p, to, 0, null);
	}
	return 1;
}

function JobFail(what, x)
{
	lastError=what+': '+Strerror(x);
	JobCloseFiles();
	job.state=-1;
	return -1;
}

function JobNext()
{
	const a=job.acts[job.at];
	if((a.kind!==A_CHMOD)&&(a.kind!==A_RMDIRQ)&&(a.kind!==A_UNLINKOK))job.filesDone++;
	if(a.kind===A_COPY)job.bytes+=a.size;
	job.copied=0;
	job.force=0;
	job.at++;
}

// the target exists: 1 to go on and overwrite, 0 to skip, -2 to ask
function JobExists(dst)
{
	if(!Lstat(dst))return 1;
	if(job.force||(job.overAll===1))return 1;
	if(job.overAll===2)return 0;
	job.state=-2;
	return -2;
}

// skips a directory's actions, its own and those of everything in it
function JobSkipDir()
{
	const top=job.acts[job.at].src, pre=top+'/';
	let end=job.at+1;
	while((end<job.acts.length)&&((job.acts[end].src===top)||job.acts[end].src.startsWith(pre)))end++;
	while(job.at<end)JobNext();
}

function SetTimes(p, mtimeMs)
{
	try{nfs.utimesSync(Real(p), mtimeMs/1000, mtimeMs/1000);}catch(x){}
}

// does one action, or part of a file copy; 1 when it may go on
function JobRun(until)
{
	const a=job.acts[job.at];
	let st;
	switch(a.kind)
	{
	case A_MKDIR:
		st=Lstat(a.dst);
		if(st)
		{
			if(st.isDirectory()){a.ok=1;JobNext();return 1;}   // merge into the directory there
			const r=JobExists(a.dst);
			if(r<0)return r;
			if(!r){JobSkipDir();return 1;}
			try{nfs.unlinkSync(Real(a.dst));}catch(x){return JobFail('Cannot replace', x);}
		}
		try{nfs.mkdirSync(Real(a.dst), a.mode|0o700);}catch(x){return JobFail('Cannot make the directory', x);}
		a.ok=1;
		JobNext();
		return 1;
	case A_CHMOD:
		try{nfs.chmodSync(Real(a.dst), a.mode);}catch(x){}
		SetTimes(a.dst, a.mtime);
		a.ok=1;
		JobNext();
		return 1;
	case A_LINK:
	{
		let target;
		try{target=nfs.readlinkSync(Real(a.src), {encoding:'buffer'});}catch(x){return JobFail('Cannot read the link', x);}
		const r=JobExists(a.dst);
		if(r<0)return r;
		if(!r){JobNext();return 1;}
		st=Lstat(a.dst);
		if(st)
		{
			if(st.isDirectory())return JobFail('A directory is in the way', {code:'EISDIR', errno:-21});
			try{nfs.unlinkSync(Real(a.dst));}catch(x){return JobFail('Cannot replace', x);}
		}
		try{nfs.symlinkSync(target, Real(a.dst));}catch(x){return JobFail('Cannot make the link', x);}
		a.ok=1;
		JobNext();
		return 1;
	}
	case A_COPY:
		if(job.fin<0)
		{
			st=Lstat(a.dst);
			if(st&&st.isDirectory())return JobFail('A directory is in the way', {code:'EISDIR', errno:-21});
			const r=JobExists(a.dst);
			if(r<0)return r;
			if(!r){JobNext();return 1;}
			try{st=nfs.lstatSync(Real(a.src));}catch(x){return JobFail('Cannot read', x);}
			if(!st.isFile())return JobFail('Not a regular file', {code:'EINVAL', errno:-22});
			try{job.fin=nfs.openSync(Real(a.src), 'r');}catch(x){return JobFail('Cannot open', x);}
			try{job.fout=nfs.openSync(Real(a.dst), 'w', a.mode|0o600);}catch(x){return JobFail('Cannot create', x);}
			job.copied=0;
		}
		while(Now()<until)
		{
			let n;
			try{n=nfs.readSync(job.fin, jobBuf, 0, jobBuf.length, null);}
			catch(x)
			{
				if(x.code==='EINTR')continue;
				JobCloseFiles();
				try{nfs.unlinkSync(Real(a.dst));}catch(y){}
				return JobFail('Cannot read', x);
			}
			if(n===0)
			{
				JobCloseFiles();
				try{nfs.chmodSync(Real(a.dst), a.mode);}catch(x){}
				SetTimes(a.dst, a.mtime);
				a.ok=1;
				JobNext();
				return 1;
			}
			let at=0;
			while(at<n)
			{
				try{at+=nfs.writeSync(job.fout, jobBuf, at, n-at);}
				catch(x)
				{
					if(x.code==='EINTR')continue;
					JobCloseFiles();
					try{nfs.unlinkSync(Real(a.dst));}catch(y){}
					return JobFail('Cannot write', x);
				}
			}
			job.copied+=n;
		}
		return 1;
	case A_UNLINKOK:
		// the source goes only if its copy was made
		if((job.at>0)&&job.acts[job.at-1].ok)
			try{nfs.unlinkSync(Real(a.src));}catch(x){return JobFail('Cannot delete', x);}
		JobNext();
		return 1;
	case A_RMDIRQ:
		try{nfs.rmdirSync(Real(a.src));}catch(x){}   // stays if something in it was skipped
		JobNext();
		return 1;
	case A_UNLINK:
		try{nfs.unlinkSync(Real(a.src));}catch(x){if(x.code!=='ENOENT')return JobFail('Cannot delete', x);}
		JobNext();
		return 1;
	case A_TRASH:
		try{TrashOne(a.src);}
		catch(x)
		{
			if((x.code==='ENOTSUP')||(x.code==='EXDEV'))
			{
				lastError='No trash for "'+BaseOf(a.src)+'" on its file system; Shift+F8 deletes it.';
				JobCloseFiles();
				job.state=-1;
				return -1;
			}
			return JobFail('Cannot move to the trash', x);
		}
		a.ok=1;
		JobNext();
		return 1;
	case A_RMDIR:
		try{nfs.rmdirSync(Real(a.src));}catch(x){if(x.code!=='ENOENT')return JobFail('Cannot delete the directory', x);}
		JobNext();
		return 1;
	case A_RENAME:
	{
		let s1;
		try{s1=nfs.lstatSync(Real(a.src));}catch(x){return JobFail('Cannot read', x);}
		const srcDir=s1.isDirectory();
		let expand=false;
		st=Lstat(a.dst);
		if(st)
		{
			if(srcDir&&st.isDirectory())expand=true;    // merge into the directory there, a file at a time
			else if(st.isDirectory())return JobFail('A directory is in the way', {code:'EISDIR', errno:-21});
			else
			{
				const r=JobExists(a.dst);
				if(r<0)return r;
				if(!r){JobNext();return 1;}
				if(srcDir)try{nfs.unlinkSync(Real(a.dst));}catch(x){return JobFail('Cannot replace', x);}
			}
		}
		if(!expand)
		{
			try
			{
				nfs.renameSync(Real(a.src), Real(a.dst));
				a.ok=1;
				job.filesDone++;
				job.bytes+=a.size;
				job.at++;
				job.force=0;
				return 1;
			}
			catch(x){if(x.code!=='EXDEV')return JobFail('Cannot move', x);}
		}
		// another file system, or a merge: copy, then delete what was copied
		const more=[];
		PlanCopy(a.src, a.dst, 1, more);
		job.total-=a.size;
		job.files--;
		job.acts.splice(job.at, 1, ...more);
		job.force=job.force&&!srcDir;
		return 1;
	}
	}
	JobNext();
	return 1;
}

// works for about ms milliseconds: 1 while there is more to do, 0 when the
// job is done, -1 when an action failed (fs_error says why), -2 when a
// target exists; both wait for fs_job_answer
function fs_job_step_wrapper(ms)
{
	if(!SC_isNode)return 0;
	if(job.state<0)return job.state;
	const until=Now()+ms;
	while(job.at<job.acts.length)
	{
		const r=JobRun(until);
		if(r<0)
		{
			if((r===-1)&&job.skipErrs){job.state=0;JobNext();continue;}
			return r;
		}
		if(Now()>=until)return (job.at<job.acts.length)?1:0;
	}
	return 0;
}

// the answer to a question: 0 retry or overwrite, 1 skip, 2 overwrite all or
// skip all errors, 3 skip all existing targets, 4 abort
function fs_job_answer_wrapper(k)
{
	if(!SC_isNode)return;
	const was=job.state;
	job.state=0;
	if(k===4)
	{
		// a file left half copied goes
		if((job.fout>=0)&&(job.at<job.acts.length))
		{
			JobCloseFiles();
			try{nfs.unlinkSync(Real(job.acts[job.at].dst));}catch(x){}
		}
		JobCloseFiles();
		job.at=job.acts.length;
		return;
	}
	if(was===-2)
	{
		if(k===0)job.force=1;
		else if(k===2)job.overAll=1;
		else if((k===1)||(k===3))
		{
			if(k===3)job.overAll=2;
			// skipping a directory skips its contents
			if(job.acts[job.at].kind===A_MKDIR)JobSkipDir();
			else JobNext();
		}
		return;
	}
	if((k===1)||(k===2))
	{
		if(k===2)job.skipErrs=1;
		JobNext();
	}
}

// progress: 0 per mille of the whole job, 1 entries done, 2 entries in all,
// 3 per mille of the file being copied
function fs_job_info_wrapper(k)
{
	if(k===1)return job.filesDone;
	if(k===2)return job.files;
	if(k===3)
	{
		const a=job.acts[job.at];
		return (a&&(a.size>0))?Math.floor(job.copied*1000/a.size):0;
	}
	const whole=job.total+job.files*4096;
	if(whole<=0)return 1000;
	const v=Math.floor((job.bytes+job.copied+job.filesDone*4096)*1000/whole);
	return Math.min(v, 1000);
}

// the current action's source (k 0) or target (k 1)
function fs_job_name_wrapper(k, out, max)
{
	const a=job.acts[job.at];
	PutStr(out, a?(k?a.dst:a.src):'', max);
}

// ---- running programs ----
//
// Under Node as term_dl.cpp: through /bin/sh -c, with child_process. In a
// page there are none: they report failure.

// 1 if there is a graphic desktop to open windows on; a page draws its
// windows itself
function run_has_display_wrapper()
{
	if(!SC_isNode)return 1;
	return (process.env.DISPLAY||process.env.WAYLAND_DISPLAY)?1:0;
}

let runPause=1;
function run_pause_wrapper(on){runPause=on;}

// The exit status of a spawnSync result: 128+n for signal n, -1 if it did
// not start (lastError says why).
function SpawnStatus(r, what)
{
	if(r.error&&(r.status===null)&&!r.signal)
	{
		lastError=what+': '+Strerror(r.error);
		return -1;
	}
	if(r.status!==null)return r.status;
	const n=nos.constants.signals[r.signal];
	return n?128+n:-1;
}

// The directory to run in: a missing one makes sh exit with 126, as
// term_dl.cpp's chdir failing does.
function RunDir(dir){const d=Real(dir);return Stat(dir)?d:null;}

// Runs a shell command in dir on this terminal (the program has given it
// back with TvSuspend) and waits for it, then for a key. Ctrl+C and Ctrl+\
// reach the command only. Returns its exit status, 128+n if signal n ended
// it, or -1 if it could not start.
function run_here_wrapper(cmd, dir)
{
	if(!SC_isNode){lastError='Programs cannot be run here';return -1;}
	const c=GetPath(cmd), d=GetPath(dir);
	SC_Flush();
	WriteAll(1, '\n'+d+'$ '+c+'\n');
	const ignore=function(){};
	for(const sig of ['SIGINT', 'SIGQUIT'])process.on(sig, ignore);
	let status;
	const cwd=RunDir(d);
	if(cwd===null)status=126;
	else status=SpawnStatus(ncp.spawnSync('/bin/sh', ['-c', Real(c)], {cwd:cwd, stdio:'inherit'}), 'Cannot start the command');
	for(const sig of ['SIGINT', 'SIGQUIT'])process.removeListener(sig, ignore);
	if(!runPause)
	{
		WriteAll(1, '\n');
		return status;
	}
	if(status>=0)WriteAll(1, '\n[exit code '+status+'] Press any key to return to t2fc');
	else WriteAll(1, '\n['+lastError+'] Press any key to return to t2fc');
	// one key, not echoed; what was typed before it is dropped
	const saved=Stty(['-g'], true);
	if(saved&&NodeTty()&&(Stty(['-icanon', '-echo', 'min', '1', 'time', '0'])!==null))
	{
		nQ.length=0;
		NodeFill();
		nQ.length=0;
		NodeRead(-1);
		nQ.length=0;
		Stty([saved]);
	}
	WriteAll(1, '\n');
	return status;
}

// Starts a shell command in dir and does not wait: it runs in a session of
// its own, with no terminal and its output thrown away, and outlives the
// program. Returns 1 if it was started.
function run_detached_wrapper(cmd, dir)
{
	if(!SC_isNode){lastError='Programs cannot be run here';return 0;}
	const cwd=RunDir(GetPath(dir));
	if(cwd===null)return 1;   // as term_dl.cpp: started, and it ends at once
	try
	{
		const ch=ncp.spawn('/bin/sh', ['-c', Real(GetPath(cmd))], {cwd:cwd, detached:true, stdio:'ignore'});
		ch.on('error', function(){});
		ch.unref();
		return 1;
	}
	catch(x){lastError='Cannot start the command: '+Strerror(x);return 0;}
}

function InPath(prog)
{
	if(prog.indexOf('/')>=0)
		try{nfs.accessSync(prog, nfs.constants.X_OK);return true;}catch(x){return false;}
	for(const d of (process.env.PATH||'').split(':'))
		try{nfs.accessSync((d||'.')+'/'+prog, nfs.constants.X_OK);return true;}catch(x){}
	return false;
}

// the start of a command that opens a terminal window and runs the rest of
// it, as "xterm -e"; 0, with out empty, if none is found
function run_terminal_wrapper(out, max)
{
	PutStr(out, '', max);
	if(!SC_isNode)return 0;
	const t=process.env.TERMINAL;
	if(t&&InPath(t)){PutStr(out, Bytes(t)+' -e', max);return 1;}
	const known=[['x-terminal-emulator', '-e'], ['gnome-terminal', '--'], ['konsole', '-e'],
		['xfce4-terminal', '-x'], ['mate-terminal', '-x'], ['kitty', ''], ['alacritty', '-e'],
		['foot', ''], ['wezterm', 'start --'], ['xterm', '-e']];
	for(const k of known)
		if(InPath(k[0]))
		{
			PutStr(out, k[0]+(k[1]?' '+k[1]:''), max);
			return 1;
		}
	return 0;
}

// s quoted for the shell, unless it is made of characters that need none
function run_quote_wrapper(s, out, max)
{
	const v=GetPath(s);
	if(v&&/^[A-Za-z0-9._\/+\-,:=@%]+$/.test(v))PutStr(out, v, max);
	else PutStr(out, "'"+v.replace(/'/g, "'\\''")+"'", max);
}

function run_which_wrapper(prog)
{
	const p=GetPath(prog);
	return (SC_isNode&&p&&InPath(Real(p)))?1:0;
}

function run_env_wrapper(name, out, max)
{
	let v='';
	if(SC_isNode)
	{
		const e=process.env[SC_ReadStr(name)];
		if(e)v=Bytes(e);
	}
	PutStr(out, v, max);
	return v?1:0;
}

// Runs a shell command in dir with no terminal: its output and errors go to
// the file dest, at most 16 MB of them. Waits for it at most ms
// milliseconds, then kills it. Returns its exit status, or -1 if it could
// not start or took too long.
function run_capture_wrapper(cmd, dir, dest, ms)
{
	if(!SC_isNode){lastError='Programs cannot be run here';return -1;}
	const d=GetPath(dest);
	let fd;
	try{fd=nfs.openSync(Real(d), 'w', 0o600);}
	catch(x){lastError='Cannot write '+d+': '+Strerror(x);return -1;}
	const cwd=RunDir(GetPath(dir));
	if(cwd===null){nfs.closeSync(fd);return 126;}
	// the size limit as RLIMIT_FSIZE (ulimit -f counts 512-byte blocks)
	const sh="trap '' XFSZ; ulimit -f 32768 2>/dev/null; "+Real(GetPath(cmd));
	const r=ncp.spawnSync('/bin/sh', ['-c', sh], {cwd:cwd, stdio:['ignore', fd, fd], timeout:Math.max(1, ms), killSignal:'SIGKILL'});
	nfs.closeSync(fd);
	if(r.error&&(r.error.code==='ETIMEDOUT')){lastError='The command took too long';return -1;}
	return SpawnStatus(r, 'Cannot start the command');
}

// ---- the clipboard ----

let clipRead=null; // the text read for the clip_get now waiting, as bytes

// Under Node: the desktop's clipboard program (wl-copy, xclip or xsel), as
// term_dl.cpp, or OSC 52 to the terminal.
function ClipTool()
{
	const env=process.env;
	if(env.WAYLAND_DISPLAY&&InPath('wl-copy')&&InPath('wl-paste'))return 1;
	if(env.DISPLAY)
	{
		if(InPath('xclip'))return 2;
		if(InPath('xsel'))return 3;
	}
	return 0;
}

function NodeClipSet(s, n)
{
	const data=Buffer.from(mem8.slice(s, s+Math.max(0, n)));
	const tool=ClipTool();
	const argv=[null, ['wl-copy'], ['xclip', '-selection', 'clipboard', '-i'], ['xsel', '-b', '-i']][tool];
	if(argv)
	{
		// the program that stays to serve the text gets no pipe to hold
		const r=ncp.spawnSync(argv[0], argv.slice(1), {input:data, stdio:['pipe', 'ignore', 'ignore'], timeout:3000});
		if(r.status===0)return 1;
	}
	if(!nRaw||(n>100000))
	{
		lastError='No clipboard program (wl-copy, xclip or xsel) could take the text';
		return 0;
	}
	SC_Flush();
	WriteAll(1, '\x1b]52;c;'+data.toString('base64')+'\x07');
	return 2;
}

function NodeClipGet(out, max)
{
	const tool=ClipTool();
	const argv=[null, ['wl-paste', '-n'], ['xclip', '-selection', 'clipboard', '-o'], ['xsel', '-b', '-o']][tool];
	const r=argv?ncp.spawnSync(argv[0], argv.slice(1), {stdio:['ignore', 'pipe', 'ignore'], timeout:3000, maxBuffer:1<<28}):null;
	if(!r||(r.status!==0))
	{
		lastError='The desktop\'s clipboard could not be read';
		return -1;
	}
	const got=r.stdout;
	let o=0;
	for(let i=0;i<got.length;i++)
	{
		if((got[i]===13)&&(i+1<got.length)&&(got[i+1]===10))continue;
		if(o>=max)return -2;
		mem8[out+o]=got[i];
		o++;
	}
	return o;
}

function clip_set_wrapper(s, n)
{
	if(SC_isNode)return NodeClipSet(s, n);
	if((typeof navigator==='undefined')||!navigator.clipboard)
	{
		lastError='No clipboard program (wl-copy, xclip or xsel) could take the text';
		return 0;
	}
	const text=SC_utf8dec.decode(mem8.slice(s, s+Math.max(0, n)));
	navigator.clipboard.writeText(text).catch(function(){});
	return 1;
}

function clip_get_wrapper(out, max)
{
	if(SC_isNode)return NodeClipGet(out, max);
	if(SC_resumed)
	{
		SC_resumed=false;
		const got=clipRead;
		clipRead=null;
		if(got===null)
		{
			lastError='The desktop\'s clipboard could not be read';
			return -1;
		}
		let o=0;
		for(let i=0;i<got.length;i++)
		{
			if((got[i]===13)&&(i+1<got.length)&&(got[i+1]===10))continue;
			if(o>=max)return -2;
			mem8[out+o]=got[i];
			o++;
		}
		return o;
	}
	if((typeof navigator==='undefined')||!navigator.clipboard||!navigator.clipboard.readText)
	{
		lastError='The desktop\'s clipboard could not be read';
		return -1;
	}
	clipRead=null;
	const wake=function(){if(typeof SC_waitingEvent==='function')SC_waitingEvent();};
	navigator.clipboard.readText().then(function(t){clipRead=SC_utf8enc.encode(t);wake();}, wake);
	// waits for the answer, or gives up after a while (the browser may be
	// asking the user for permission)
	SC_Suspend('event', 10000);
}

// ---- counting what a directory holds (t2fc) ----
//
// Under Node as term_dl.cpp: a scan walks the tree on a thread of its own (a
// worker), staying on the directory's file system and not following links,
// counting a file with several hard links once. Its numbers are in shared
// memory, so they can be read while it works. In a page there are none.

const SCAN_CODE=`
const {workerData}=require('worker_threads');
const fs=require('fs');
const n=new Float64Array(workerData.sab);   // see SCAN_ below
const cancel=new Int32Array(workerData.cancel);
const t0=Date.now();
function done(state){n[11]=Date.now()-t0;n[0]=state;}
let rs;
try{rs=fs.lstatSync(workerData.root);}catch(x){}
if(!rs||!rs.isDirectory())done(4);
else
{
	const dev=rs.dev, seen=new Set(), todo=[workerData.root];
	let top=true, count=0, stop=false;
	while(todo.length&&!stop)
	{
		const dir=todo.pop();
		let names;
		try{names=fs.readdirSync(dir, {encoding:'buffer'});}
		catch(x){if(top){done(4);stop=true;break;}n[6]++;continue;}
		const pre=Buffer.from(dir.endsWith('/')?dir:dir+'/');
		for(const nb of names)
		{
			if(Atomics.load(cancel, 0))break;
			const full=Buffer.concat([pre, nb]);
			let st;
			try{st=fs.lstatSync(full);}catch(x){continue;}
			if(st.isDirectory())
			{
				n[2]++;
				if(top)n[8]++;
				if(st.dev===dev)todo.push(full.toString());
			}
			else if(st.isFile())
			{
				n[1]++;
				if(top)n[7]++;
				let once=true;
				if(st.nlink>1)
				{
					const key=st.dev+':'+st.ino;
					if(seen.has(key))once=false;
					else seen.add(key);
				}
				if(once)n[4]+=st.size;
			}
			else
			{
				n[3]++;
				if(top)n[9]++;
			}
			if(((++count)&255)===0)
			{
				n[11]=Date.now()-t0;
				if(n[11]>workerData.limit)Atomics.store(cancel, 0, 2);
			}
		}
		if(top)n[10]=1;
		top=false;
		n[11]=Date.now()-t0;
		if(n[11]>workerData.limit)Atomics.store(cancel, 0, 2);
		if(Atomics.load(cancel, 0))break;
	}
	if(!stop)done(Atomics.load(cancel, 0)?3:2);
}
`;
// the numbers: 0 state, 1 files, 2 dirs, 3 other, 4 bytes, 6 unreadable
// dirs, 7 8 9 the direct files, dirs and other, 10 those complete, 11 ms
const scans=[];

function dir_scan_wrapper(k, path, limitMs)
{
	if(!SC_isNode||(k<0)||(k>=16))return 0;
	dir_scan_stop_wrapper(k);
	const sab=new SharedArrayBuffer(12*8), cancel=new SharedArrayBuffer(4);
	const n=new Float64Array(sab);
	n[0]=1;
	const sc={n:n, cancel:new Int32Array(cancel)};
	scans[k]=sc;
	try
	{
		const {Worker}=require('worker_threads');
		const w=new Worker(SCAN_CODE, {eval:true, workerData:{sab:sab, cancel:cancel, root:Real(GetPath(path)), limit:limitMs}});
		w.on('error', function(){if(n[0]===1)n[0]=4;});
		w.unref();
	}
	catch(x){n[0]=4;return 0;}
	return 1;
}

function dir_scan_stop_wrapper(k)
{
	const sc=scans[k];
	if(!sc)return;
	Atomics.store(sc.cancel, 0, 1);
	scans[k]=null;
}

function dir_scan_info_wrapper(k, what)
{
	const sc=scans[k];
	if(!sc)return 0;
	const map=[0, 1, 2, 3, -1, 11, 6, 7, 8, 9, 10];
	if(what===4)return Math.min(0x7fffffff, Math.ceil(sc.n[4]/1024));
	if((what<0)||(what>10))return 0;
	return Math.min(0x7fffffff, sc.n[map[what]]);
}

function dir_scan_bytes_wrapper(k, out, max)
{
	const sc=scans[k];
	PutStr(out, String(sc?sc.n[4]:0), max);
}
