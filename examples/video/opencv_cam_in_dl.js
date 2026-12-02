// opencv_cam_in_dl.js - JS side of opencv_cam_in_dl for 'Scinc -js', embedded
// in place of opencv_cam_in_dl.so. The browser's camera (getUserMedia):
// CAM_In_Init(width, height, device) asks for it, CAM_In_Capture puts the
// newest frame, stretched to width x height as cv::resize does, into an int
// a pixel, 0xAARRGGBB, and returns the number of pixels.
//
// The browser asks the user first and the camera takes a moment to start, so
// CAM_In_Capture gives black frames until then; if the camera is refused or
// missing, it returns -1 with a message, as the VM does when it can't read a
// frame. device is the index among the browser's cameras (0 its default).
// Browsers give the camera only to pages from https:// or from localhost;
// elsewhere CAM_In_Init says so and returns -1.

let W=0, H=0;
let video=null, stream=null, canvas=null, cctx=null;
let failed='';

function Say(s){SC_Write(1, s+'\n');}

function Stop()
{
	if(stream){stream.getTracks().forEach(function(t){t.stop();});stream=null;}
	if(video){video.srcObject=null;video=null;}
}

function Start(device)
{
	const want={width:{ideal:W}, height:{ideal:H}};
	const open=function(id)
	{
		const v=Object.assign({}, want);
		if(id)v.deviceId={exact:id};
		return navigator.mediaDevices.getUserMedia({video:v, audio:false});
	};
	let p=open(null);
	// another camera: its id is known once the browser lets the page see them
	if(device>0)
		p=p.then(function(s)
		{
			return navigator.mediaDevices.enumerateDevices().then(function(list)
			{
				const cams=list.filter(function(d){return d.kind==='videoinput';});
				if(device>=cams.length)
				{
					s.getTracks().forEach(function(t){t.stop();});
					throw new Error('there is no camera '+device+' ('+cams.length+' found)');
				}
				s.getTracks().forEach(function(t){t.stop();});
				return open(cams[device].deviceId);
			});
		});
	p.then(function(s)
	{
		if(!W){s.getTracks().forEach(function(t){t.stop();});return;}
		stream=s;
		video=document.createElement('video');
		video.muted=true;
		video.playsInline=true;
		video.srcObject=s;
		video.play().catch(function(){});
	}, function(e)
	{
		failed='camera init failed: '+e.message;
		Say(failed);
	});
}

function CAM_In_Init_Wrapper(width, height, deviceIndex)
{
	if((width<=0)||(height<=0))
	{
		Say('camera init failed: width and height must be positive');
		return -1;
	}
	if(SC_isNode||(typeof navigator==='undefined')||!navigator.mediaDevices||!navigator.mediaDevices.getUserMedia)
	{
		Say('camera init failed: the browser gives no camera here (only to pages from https:// or localhost)');
		return -1;
	}
	Stop();
	W=width;H=height;failed='';
	canvas=document.createElement('canvas');
	canvas.width=W;canvas.height=H;
	cctx=canvas.getContext('2d', {willReadFrequently:true});
	Start(deviceIndex);
	return 1;
}

function CAM_In_Capture_Wrapper(buf)
{
	if(!buf){Say('camera capture failed: output buffer is null');return -1;}
	if(failed)return -1;
	if(!W){Say('camera capture failed: camera is not initialized');return -1;}
	const n=W*H;
	if(!video||(video.readyState<2))
	{
		// not started yet: black
		for(let i=0;i<n;i++)PutInt(buf+i*4, 0xff000000|0);
		return n;
	}
	cctx.drawImage(video, 0, 0, W, H);
	const d=cctx.getImageData(0, 0, W, H).data;
	for(let i=0, k=0;i<n;i++, k+=4)
	{
		mem8[buf+k  ]=d[k+2]; // b
		mem8[buf+k+1]=d[k+1]; // g
		mem8[buf+k+2]=d[k  ]; // r
		mem8[buf+k+3]=255;
	}
	return n;
}

function CAM_In_Done_Wrapper()
{
	Stop();
	W=H=0;canvas=cctx=null;failed='';
	return 0;
}
