// alsa_mic_in_dl.js - JS side of alsa_mic_in_dl for 'Scinc -js', embedded in
// place of alsa_mic_in_dl.so (mic_in.h names it on Linux, where the page is
// made). The browser's microphone (getUserMedia) at 48 kHz, mono, as the
// ALSA library sets it up.
//
// MIC_In_Init asks for the microphone and returns 1; the browser asks the
// user, and the samples come once they allow it and the page has been
// clicked (browsers start audio only after a user gesture). MIC_In_Record
// gives a block of bufLen samples as doubles (Scinc's float is 8 bytes)
// when one is there, and -1 when not, as the VM; at most 3 blocks wait, the
// older ones are dropped. Browsers give the microphone only to pages from
// https:// or from localhost; elsewhere MIC_In_Init says so and returns -1.

let frames=0;
let ctx=null, stream=null, node=null, src=null;
let accum=[];          // Float32Array chunks
let accumN=0;

function Say(s){SC_Write(1, s+'\n');}

function Resume()
{
	if(ctx&&(ctx.state==='suspended'))ctx.resume();
}

function MIC_In_Init_Wrapper(bufLen)
{
	frames=bufLen;
	if(SC_isNode||(typeof navigator==='undefined')||!navigator.mediaDevices||!navigator.mediaDevices.getUserMedia)
	{
		Say('MIC_In_Init: the browser gives no microphone here (only to pages from https:// or localhost)');
		return -1;
	}
	try{ctx=new AudioContext({sampleRate:48000});}
	catch(e){Say('MIC_In_Init: '+e.message);return -1;}
	document.addEventListener('pointerdown', Resume, true);
	document.addEventListener('keydown', Resume, true);
	navigator.mediaDevices.getUserMedia({audio:{channelCount:1, echoCancellation:false, noiseSuppression:false, autoGainControl:false}})
	.then(function(s)
	{
		if(!ctx){s.getTracks().forEach(function(t){t.stop();});return;}
		stream=s;
		src=ctx.createMediaStreamSource(s);
		node=ctx.createScriptProcessor(1024, 1, 1);
		node.onaudioprocess=function(ev)
		{
			const d=ev.inputBuffer.getChannelData(0);
			accum.push(new Float32Array(d));
			accumN+=d.length;
			ev.outputBuffer.getChannelData(0).fill(0);
		};
		src.connect(node);
		// the node runs only when connected on; it puts out silence
		node.connect(ctx.destination);
		Resume();
		if(ctx.state==='suspended')Say('Microphone: click the page to start it');
	}, function(e)
	{
		Say('MIC_In_Init: no microphone ('+e.message+')');
	});
	return 1;
}

function MIC_In_Record_Wrapper(buf)
{
	if(!frames)return -1;
	// at most 3 blocks wait
	while(accum.length&&(accumN-accum[0].length>=frames*3))
	{
		accumN-=accum[0].length;
		accum.shift();
	}
	if(accumN<frames)return -1;
	let k=0;
	while(k<frames)
	{
		const c=accum[0];
		const n=Math.min(c.length, frames-k);
		for(let i=0;i<n;i++, k++)
			PutFloat(buf+k*8, c[i]);
		if(n===c.length)accum.shift();
		else accum[0]=c.subarray(n);
		accumN-=n;
	}
	return frames;
}

function MIC_In_Done_Wrapper()
{
	if(node){node.disconnect();node=null;}
	if(src){src.disconnect();src=null;}
	if(stream){stream.getTracks().forEach(function(t){t.stop();});stream=null;}
	if(ctx){ctx.close();ctx=null;}
	accum=[];accumN=0;frames=0;
	return 0;
}
