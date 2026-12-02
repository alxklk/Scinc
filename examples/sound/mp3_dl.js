// mp3_dl.js - JS side of mp3_dl for 'Scinc -js', embedded in place of
// mp3_dl.so (see the dynlink notes in ScincCRT0.js). The browser decodes the
// MP3 (decodeAudioData), at the file's own rate and channels, as minimp3
// does; the samples are 16-bit, interleaved. The files come from the page:
// 'Scinc -js' embeds the ones the program names (samples/music.mp3 ...).
//
// Decoding takes a moment and can't stop the program, so open returns 1 as
// soon as the file is there and looks like an MP3, and reads give silence
// until the samples are ready. Under Node there is no decoder: open returns 0.

// slot -> {pcm (Int16Array, interleaved), pos (in samples), failed}; 'dec' is open_dec's
const slots=new Map();
const MP3_SLOTS=4;

// sample rate and channels of the first frame, or null: not an MP3
function FirstFrame(d)
{
	let p=0;
	// ID3v2 tag: its size is 4 bytes of 7 bits
	if((d.length>10)&&(d[0]===0x49)&&(d[1]===0x44)&&(d[2]===0x33))
		p=10+((d[6]&127)<<21)+((d[7]&127)<<14)+((d[8]&127)<<7)+(d[9]&127);
	const rates=[[11025, 12000, 8000], null, [22050, 24000, 16000], [44100, 48000, 32000]];
	for(const end=Math.min(d.length-4, p+65536);p<end;p++)
	{
		if((d[p]!==0xff)||((d[p+1]&0xe0)!==0xe0))continue;
		const ver=(d[p+1]>>3)&3, layer=(d[p+1]>>1)&3, ri=(d[p+2]>>2)&3, br=d[p+2]>>4;
		if((ver===1)||(layer===0)||(ri===3)||(br===15)||(br===0))continue;
		return {rate:rates[ver][ri], channels:((d[p+3]>>6)===3)?1:2};
	}
	return null;
}

function Open(key, path)
{
	slots.delete(key);
	if(SC_isNode)return 0;
	const d=SC_FileLoad(path);
	if(!d)return 0;
	const ff=FirstFrame(d);
	if(!ff)return 0;
	const s={pcm:null, pos:0, failed:false};
	slots.set(key, s);
	let ctx;
	try{ctx=new OfflineAudioContext(ff.channels, 1, ff.rate);}
	catch(e){s.failed=true;return 0;}
	ctx.decodeAudioData(d.buffer.slice(d.byteOffset, d.byteOffset+d.length)).then(function(ab)
	{
		const n=ab.length, ch=ab.numberOfChannels;
		const pcm=new Int16Array(n*ch);
		for(let c=0;c<ch;c++)
		{
			const src=ab.getChannelData(c);
			for(let i=0, o=c;i<n;i++, o+=ch)
			{
				let v=Math.round(src[i]*32768);
				pcm[o]=(v>32767)?32767:(v<-32768)?-32768:v;
			}
		}
		s.pcm=pcm;
	}, function(){s.failed=true;});
	return 1;
}

// bytes of samples into buf, from the slot; loop: back to the start at the end
function Read(key, buf, bytes, loop)
{
	mem8.fill(0, buf, buf+bytes);
	const s=slots.get(key);
	if(!s||!s.pcm||!s.pcm.length)return;
	const want=bytes>>1;
	for(let i=0;i<want;i++)
	{
		if(s.pos>=s.pcm.length)
		{
			if(!loop)return;
			s.pos=0;
		}
		const v=s.pcm[s.pos++];
		mem8[buf+i*2]=v&255;
		mem8[buf+i*2+1]=(v>>8)&255;
	}
}

function open_dec_wrapper(name){return name?Open('dec', GetString(name)):0;}
function decode_samples_wrapper(buf, bytes){Read('dec', buf, bytes, false);}
function close_dec_wrapper(){slots.delete('dec');return 0;}
function mp3_open_wrapper(slot, name)
{
	if((slot<0)||(slot>=MP3_SLOTS)||!name)return 0;
	return Open(slot, GetString(name));
}
function mp3_read_wrapper(slot, buf, bytes){Read(slot, buf, bytes, true);}
