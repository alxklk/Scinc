// http_dl.js - JS side of http.h for 'Scinc -js': the same functions as
// http_dl.cpp (asynchronous HTTP GET, JSON path lookup, text cleanup), for
// Node.js and for the page. 'Scinc -js' embeds this file in place of
// http_dl.so; see the dynlink notes in ScincCRT0.js.
//
// In a page a request runs with fetch() while the program goes on: poll
// HttpStatus once a frame, or with Wait() between polls (a loop that never
// gives the page back never sees the answer). The site has to allow
// cross-origin requests (Access-Control-Allow-Origin), as dictionaryapi.dev
// and Wiktionary's REST API do; otherwise the request fails with status -1.
// The browser sends its own User-Agent.
//
// The console runtime runs the program without returning to Node's event
// loop, so there HttpGet fetches at once in a child Node process and returns
// with the request already done (Node 18 or newer, for fetch).
//
// The body is kept as bytes, and all text functions work on UTF-8 bytes like
// the native ones, so results match http_dl.so byte for byte.

const USER_AGENT='ScincHttp/1.0 (Scinc example program)';

// id -> {body: Uint8Array, error: string, status: 0 running, -1 failed, else HTTP code}
const requests=new Map();
let nextId=1;

// Node: run the request in a child process and wait for it
const FETCH_CHILD=`
const url=process.argv[1];
const out=(head, body)=>{process.stdout.write(JSON.stringify(head)+'\\n'); if(body)process.stdout.write(body);};
if(typeof fetch!=='function')
	out({status:-1, error:'fetch is not available (Node 18 or newer is needed)'});
else
	fetch(url, {headers:{'User-Agent':${JSON.stringify(USER_AGENT)}}, redirect:'follow', signal:AbortSignal.timeout(20000)})
	.then(async r=>out({status:r.status}, Buffer.from(await r.arrayBuffer())))
	.catch(e=>out({status:-1, error:String((e.cause&&e.cause.message)||e.message)}));
`;

function FetchNode(r)
{
	const res=require('child_process').spawnSync(process.execPath, ['-e', FETCH_CHILD, r.url],
		{maxBuffer:256*1024*1024});
	const out=res.stdout||Buffer.alloc(0);
	const nl=out.indexOf(10);
	if(nl<0)
	{
		r.error=res.error?String(res.error.message):'request process failed';
		r.status=-1;
		return;
	}
	const head=JSON.parse(out.subarray(0, nl).toString());
	r.body=new Uint8Array(out.subarray(nl+1));
	r.error=head.error||'';
	r.status=head.status>0?head.status:-1;
}

function FetchPage(r)
{
	fetch(r.url, {redirect:'follow'})
	.then(function(res)
	{
		return res.arrayBuffer().then(function(b)
		{
			r.body=new Uint8Array(b);
			r.status=res.status>0?res.status:-1;
		});
	})
	.catch(function(e)
	{
		r.error=String((e&&e.message)||e);
		r.status=-1;
	});
}

// ---------------------------------------------------------------- requests

// int HttpGet(const char* url)
function HttpGet_wrapper(url)
{
	const r={url:SC_ReadStr(url), body:new Uint8Array(0), error:'', status:0};
	const id=nextId++;
	requests.set(id, r);
	if(SC_isNode)
		FetchNode(r);
	else
		FetchPage(r);
	return id;
}

// int HttpStatus(int id)
function HttpStatus_wrapper(id)
{
	const r=requests.get(id);
	return r?r.status:-1;
}

// int HttpBodySize(int id): 0 while running
function HttpBodySize_wrapper(id)
{
	const r=requests.get(id);
	return (r&&r.status)?r.body.length:0;
}

// int HttpRead(int id, char* buf, int size)
function HttpRead_wrapper(id, buf, size)
{
	const r=requests.get(id);
	return SC_WriteBytes(buf, (r&&r.status)?r.body:[], size);
}

// int HttpError(int id, char* buf, int size)
function HttpError_wrapper(id, buf, size)
{
	const r=requests.get(id);
	return SC_WriteStr(buf, r?r.error:'no such request', size);
}

// void HttpFree(int id): a running request is dropped when it ends
function HttpFree_wrapper(id)
{
	requests.delete(id);
}

// ---------------------------------------------------------------- JSON
// d is the body (bytes), p and e positions in it, as in http_dl.cpp

function Ws(d, p, e)
{
	while((p<e)&&((d[p]===32)||(d[p]===9)||(d[p]===10)||(d[p]===13)))p++;
	return p;
}

// end of the string starting at the opening quote p
function SkipString(d, p, e)
{
	for(p++;p<e;p++)
	{
		if(d[p]===92)p++;
		else if(d[p]===34)return p+1;
	}
	return e;
}

// end of the value starting at p (p is past any whitespace)
function SkipValue(d, p, e)
{
	if(p>=e)return e;
	if(d[p]===34)return SkipString(d, p, e);
	if((d[p]===123)||(d[p]===91))
	{
		let depth=0;
		while(p<e)
		{
			if(d[p]===34){p=SkipString(d, p, e);continue;}
			if((d[p]===123)||(d[p]===91))depth++;
			else if((d[p]===125)||(d[p]===93)){if(--depth===0)return p+1;}
			p++;
		}
		return e;
	}
	while((p<e)&&(d[p]!==44)&&(d[p]!==125)&&(d[p]!==93)&&(d[p]!==32)&&(d[p]!==10)&&(d[p]!==13)&&(d[p]!==9))p++;
	return p;
}

function AppendUtf8(out, cp)
{
	if(cp<0x80)out.push(cp);
	else if(cp<0x800)out.push(0xC0|(cp>>6), 0x80|(cp&63));
	else if(cp<0x10000)out.push(0xE0|(cp>>12), 0x80|((cp>>6)&63), 0x80|(cp&63));
	else out.push(0xF0|((cp>>18)&7), 0x80|((cp>>12)&63), 0x80|((cp>>6)&63), 0x80|(cp&63));
}

function Hex4(d, p)
{
	let v=0;
	for(let i=0;i<4;i++)
	{
		const c=d[p+i];
		v<<=4;
		if((c>=48)&&(c<=57))v|=c-48;
		else if((c>=97)&&(c<=102))v|=c-97+10;
		else if((c>=65)&&(c<=70))v|=c-65+10;
	}
	return v;
}

// bytes of the string between p (after the opening quote) and e (at the closing one)
function Unescape(d, p, e)
{
	const out=[];
	while(p<e)
	{
		if(d[p]!==92){out.push(d[p++]);continue;}
		p++;
		if(p>=e)break;
		const c=d[p++];
		switch(c)
		{
			case 110:out.push(10);break; // n
			case 116:out.push(9);break;  // t
			case 114:out.push(13);break; // r
			case 98:out.push(8);break;   // b
			case 102:out.push(12);break; // f
			case 117: // u
			{
				if(e-p<4){p=e;break;}
				let cp=Hex4(d, p);p+=4;
				if((cp>=0xD800)&&(cp<0xDC00)&&(e-p>=6)&&(d[p]===92)&&(d[p+1]===117))
				{
					const lo=Hex4(d, p+2);
					if((lo>=0xDC00)&&(lo<0xE000)){cp=0x10000+((cp-0xD800)<<10)+(lo-0xDC00);p+=6;}
				}
				AppendUtf8(out, cp);
			}break;
			default:out.push(c);
		}
	}
	return out;
}

function SameBytes(a, b)
{
	if(a.length!==b.length)return false;
	for(let i=0;i<a.length;i++)if(a[i]!==b[i])return false;
	return true;
}

// Walks path ("key.0.key", bytes) from the document root; returns the value
// start or -1 if some step is missing.
function Lookup(d, path)
{
	const e=d.length;
	let p=Ws(d, 0, e);
	let i=0;
	while(i<path.length)
	{
		let dot=path.indexOf(46, i);
		const step=path.slice(i, (dot>=0)?dot:path.length);
		i=(dot>=0)?dot+1:path.length;
		if(p>=e)return -1;
		if(d[p]===91)
		{
			const s=SC_utf8dec.decode(step);
			if(!/^\s*[+-]?\d+$/.test(s))return -1;
			const idx=parseInt(s, 10);
			p=Ws(d, p+1, e);
			for(let k=0;;k++)
			{
				if((p>=e)||(d[p]===93))return -1;
				if(k===idx)break;
				p=Ws(d, SkipValue(d, p, e), e);
				if((p<e)&&(d[p]===44))p=Ws(d, p+1, e);
			}
		}
		else if(d[p]===123)
		{
			p=Ws(d, p+1, e);
			for(;;)
			{
				if((p>=e)||(d[p]!==34))return -1;
				const k=p;
				p=SkipString(d, p, e);
				const match=SameBytes(Unescape(d, k+1, p-1), step);
				p=Ws(d, p, e);
				if((p<e)&&(d[p]===58))p=Ws(d, p+1, e);
				if(match)break;
				p=Ws(d, SkipValue(d, p, e), e);
				if((p<e)&&(d[p]===44))p=Ws(d, p+1, e);
			}
		}
		else
			return -1;
	}
	return (p<e)?p:-1;
}

// int HttpJson(int id, const char* path, char* out, int size)
function HttpJson_wrapper(id, path, out, size)
{
	const r=requests.get(id);
	const d=r?r.body:null;
	const p=d?Lookup(d, SC_ReadBytes(path)):-1;
	if(p<0)
	{
		SC_WriteBytes(out, [], size);
		return -1;
	}
	const end=SkipValue(d, p, d.length);
	if(d[p]===34)
		return SC_WriteBytes(out, Unescape(d, p+1, end-1), size);
	return SC_WriteBytes(out, d.subarray(p, end), size);
}

// int HttpJsonCount(int id, const char* path)
function HttpJsonCount_wrapper(id, path)
{
	const r=requests.get(id);
	if(!r)return -1;
	const d=r.body;
	const e=d.length;
	let p=Lookup(d, SC_ReadBytes(path));
	if((p<0)||((d[p]!==91)&&(d[p]!==123)))return -1;
	const isObj=d[p]===123;
	p=Ws(d, p+1, e);
	let n=0;
	while((p<e)&&(d[p]!==93)&&(d[p]!==125))
	{
		if(isObj) // key and colon
		{
			p=Ws(d, SkipString(d, p, e), e);
			if((p<e)&&(d[p]===58))p=Ws(d, p+1, e);
		}
		p=Ws(d, SkipValue(d, p, e), e);
		n++;
		if((p<e)&&(d[p]===44))p=Ws(d, p+1, e);
	}
	return n;
}

// ---------------------------------------------------------------- text
// All three rewrite the string in place; the output is never longer.

function Lower(c){return ((c>=65)&&(c<=90))?c+32:c;}

// position of byte c in s from p, or -1
function Chr(s, p, c)
{
	for(;p<s.length;p++)if(s[p]===c)return p;
	return -1;
}

// s at p starts with the ASCII text t, ignoring case
function StartsNoCase(s, p, t)
{
	if(p+t.length>s.length)return false;
	for(let i=0;i<t.length;i++)if(Lower(s[p+i])!==Lower(t.charCodeAt(i)))return false;
	return true;
}

function FindNoCase(s, p, t)
{
	for(;p+t.length<=s.length;p++)if(StartsNoCase(s, p, t))return p;
	return -1;
}

const ENTITIES={amp:38, lt:60, gt:62, quot:34, apos:39, nbsp:32, ndash:0x2013, mdash:0x2014,
	hellip:0x2026, lsquo:0x2018, rsquo:0x2019, ldquo:0x201C, rdquo:0x201D};

// numeric value of the leading digits (as strtoul), 0 if none
function LeadingNumber(text, base)
{
	const m=((base===16)?/^\s*([0-9a-fA-F]+)/:/^\s*([0-9]+)/).exec(text);
	return m?parseInt(m[1], base):0;
}

// void HtmlToText(char* s)
function HtmlToText_wrapper(addr)
{
	const s=SC_ReadBytes(addr);
	const out=[];
	let p=0;
	while(p<s.length)
	{
		if(s[p]===60) // <
		{
			let q=Chr(s, p, 62);
			if(q<0)break;
			// <style> and <script> hide their contents too
			let close=null;
			if(StartsNoCase(s, p, '<style'))close='</style';
			else if(StartsNoCase(s, p, '<script'))close='</script';
			if(close)
			{
				const c=FindNoCase(s, q, close);
				if(c>=0)q=Chr(s, c, 62);
				if(q<0)break;
			}
			p=q+1;
			out.push(32); // a tag separates words; extra spaces are collapsed below
			continue;
		}
		if(s[p]===38) // &
		{
			const q=Chr(s, p, 59);
			if((q>=0)&&(q-p<=10))
			{
				const name=String.fromCharCode.apply(null, s.subarray(p+1, q));
				let cp=0;
				if(name[0]==='#')
				{
					const hex=(name[1]==='x')||(name[1]==='X');
					cp=LeadingNumber(name.slice(hex?2:1), hex?16:10);
				}
				else if(Object.prototype.hasOwnProperty.call(ENTITIES, name))
					cp=ENTITIES[name];
				if(cp){AppendUtf8(out, cp);p=q+1;continue;}
			}
		}
		out.push(s[p++]);
	}
	// collapse whitespace, and drop the space a tag left before punctuation
	const t=[];
	for(const c of out)
	{
		if((c===32)||(c===10)||(c===9)||(c===13))
		{
			if(t.length&&(t[t.length-1]!==32))t.push(32);
			continue;
		}
		if(((c===44)||(c===46)||(c===59)||(c===58)||(c===41))&&t.length&&(t[t.length-1]===32))
			t.pop();
		t.push(c);
	}
	while(t.length&&(t[t.length-1]===32))t.pop();
	SC_WriteBytes(addr, t, t.length+1);
}

// stand-ins for U+00C0..U+00FF
const LATIN1='AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty';

// void Utf8ToAscii(char* s)
function Utf8ToAscii_wrapper(addr)
{
	const s=SC_ReadBytes(addr);
	const o=[];
	let p=0;
	const put=function(ch){o.push(ch.charCodeAt(0));};
	while(p<s.length)
	{
		let cp=s[p];
		let len=1;
		if(cp>=0xF0){cp&=7;len=4;}
		else if(cp>=0xE0){cp&=15;len=3;}
		else if(cp>=0xC0){cp&=31;len=2;}
		else if(cp>=0x80){put('?');p++;continue;}
		let i=1;
		for(;(i<len)&&(p+i<s.length)&&((s[p+i]&0xC0)===0x80);i++)cp=(cp<<6)|(s[p+i]&63);
		if(i<len){put('?');p+=i;continue;}
		p+=len;
		if(cp<0x80)o.push(cp);
		else if((cp>=0xC0)&&(cp<=0xFF))put(LATIN1[cp-0xC0]);
		else if((cp===0xA0)||(cp===0x2002)||(cp===0x2003)||(cp===0x2009))put(' ');
		else if((cp===0x2018)||(cp===0x2019)||(cp===0x201B)||(cp===0x2032)||(cp===0xB4))put('\'');
		else if((cp===0x201C)||(cp===0x201D)||(cp===0x2033)||(cp===0xAB)||(cp===0xBB))put('"');
		else if((cp>=0x2010)&&(cp<=0x2015))put('-');
		else if(cp===0x2212)put('-');
		else if(cp===0x2026){put('.');put('.');put('.');} // 3 bytes in, 3 out
		else if((cp===0xB7)||(cp===0x2022))put('*');
		else put('?');
	}
	SC_WriteBytes(addr, o, o.length+1);
}

// int UrlEncode(const char* s, char* out, int size)
function UrlEncode_wrapper(s, out, size)
{
	const b=SC_ReadBytes(s);
	const t=[];
	for(const c of b)
	{
		const alnum=((c>=48)&&(c<=57))||((c>=65)&&(c<=90))||((c>=97)&&(c<=122));
		if(alnum||(c===45)||(c===95)||(c===46)||(c===126))t.push(c);
		else
		{
			const h=c.toString(16).toUpperCase().padStart(2, '0');
			t.push(37, h.charCodeAt(0), h.charCodeAt(1));
		}
	}
	return SC_WriteBytes(out, t, size);
}
