// drop_dl.js - JS side of drop.h for 'Scinc -js': the same functions as
// drop_dl.cpp, for a page. 'Scinc -js' embeds this file in place of
// drop_dl.so; see the dynlink notes in ScincCRT0.js.
//
// In a page:
// - a file dropped on the page arrives as DROP_DATA: its name, and its bytes
//   through DropDataSize/DropData (a page never sees paths);
// - a link dragged from another page arrives as DROP_URL;
// - Ctrl+V (the page's paste event) gives the clipboard's text (or a copied
//   file, as DROP_DATA); DropPaste asks the browser for the clipboard, which
//   may ask the user for permission first;
// - DropPick opens the browser's file picker;
// - DropProxyUrl gives /fetch?url=... on the page's own server
//   (html_server.py), for downloads from sites that do not allow
//   cross-origin requests.
// Under Node there is nothing to drop: DropInit returns 0.

const DROP_FILE=1, DROP_URL=2, DROP_TEXT=3, DROP_DATA=4;

const items=[];           // {kind, text, bytes}
let lastData=new Uint8Array(0);
let started=false;
let picker=null;

function InPage()
{
	return (typeof document!=='undefined')&&(typeof window!=='undefined');
}

function AddBytes(name, buffer)
{
	items.push({kind:DROP_DATA, text:name, bytes:new Uint8Array(buffer)});
}

function AddFile(file)
{
	file.arrayBuffer().then(function(b){AddBytes(file.name, b);},
		function(){items.push({kind:DROP_TEXT, text:'cannot read '+file.name});});
}

// a dropped or pasted string: an http(s) or ftp URL is DROP_URL, anything
// else DROP_TEXT (a uri-list gives its first entry; '#' lines are comments)
function AddText(s, uriList)
{
	if(uriList)
	{
		const first=s.split(/\r?\n/).map(function(l){return l.trim();})
			.find(function(l){return l&&(l[0]!=='#');});
		s=first||'';
	}
	const t=s.trim();
	if(!t)
		return;
	if((t.indexOf('\n')<0)&&/^(https?|ftp):\/\//i.test(t))
		items.push({kind:DROP_URL, text:t});
	else
		items.push({kind:DROP_TEXT, text:s});
}

// is the user typing into a field of the page (the stdin line)?
function Typing()
{
	const a=document.activeElement;
	return a&&((a.tagName==='INPUT')||(a.tagName==='TEXTAREA')||a.isContentEditable);
}

function Start()
{
	if(started)
		return;
	started=true;
	document.addEventListener('dragover', function(e)
	{
		e.preventDefault();
		if(e.dataTransfer)
			e.dataTransfer.dropEffect='copy';
	});
	document.addEventListener('drop', function(e)
	{
		e.preventDefault();
		const dt=e.dataTransfer;
		if(!dt)
			return;
		if(dt.files&&dt.files.length)
		{
			for(const f of dt.files)
				AddFile(f);
			return;
		}
		const uris=dt.getData('text/uri-list');
		if(uris)
			AddText(uris, true);
		else
			AddText(dt.getData('text/plain')||'', false);
	});
	document.addEventListener('paste', function(e)
	{
		if(Typing())
			return;
		const cd=e.clipboardData;
		if(!cd)
			return;
		e.preventDefault();
		if(cd.files&&cd.files.length)
		{
			for(const f of cd.files)
				AddFile(f);
			return;
		}
		AddText(cd.getData('text/plain')||'', false);
	});
}

// int DropInit()
function DropInit_wrapper()
{
	if(!InPage())
		return 0;
	Start();
	return 1;
}

// int DropPoll(char* out, int size)
function DropPoll_wrapper(out, size)
{
	const it=items.shift();
	if(!it)
	{
		SC_WriteBytes(out, [], size);
		return 0;
	}
	if(it.kind===DROP_DATA)
		lastData=it.bytes;
	SC_WriteStr(out, it.text, size);
	return it.kind;
}

// int DropDataSize()
function DropDataSize_wrapper()
{
	return lastData.length;
}

// int DropData(char* buf, int size)
function DropData_wrapper(buf, size)
{
	return SC_WriteBytes(buf, lastData, size);
}

// int DropPaste(): the answer comes later, through DropPoll
function DropPaste_wrapper()
{
	if(!InPage()||!navigator.clipboard||!navigator.clipboard.readText)
		return 0;
	navigator.clipboard.readText().then(function(t){AddText(t, false);},
		function(){items.push({kind:DROP_TEXT, text:''});});
	return 1;
}

// int DropPick(): the browser lets a page open the picker only shortly
// after a key press or click, which the call that follows one is
function DropPick_wrapper()
{
	if(!InPage())
		return 0;
	if(!picker)
	{
		picker=document.createElement('input');
		picker.type='file';
		picker.style.display='none';
		picker.addEventListener('change', function()
		{
			for(const f of picker.files)
				AddFile(f);
			picker.value='';
		});
		document.body.appendChild(picker);
	}
	picker.click();
	return 1;
}

// int DropProxyUrl(const char* url, char* out, int size)
function DropProxyUrl_wrapper(url, out, size)
{
	if(!InPage()||!/^https?:$/.test(location.protocol))
	{
		SC_WriteBytes(out, [], size);
		return 0;
	}
	return SC_WriteStr(out, location.origin+'/fetch?url='+encodeURIComponent(SC_ReadStr(url)), size);
}
