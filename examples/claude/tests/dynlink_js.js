// dynlink_js.js - the library of dynlink_js.cpp for 'Scinc -js'.
// See the dynlink notes in ScincCRT0.js for the calling convention.

// private state: not seen by the runtime or by other libraries
let counter=0;
let initDone=0;
const handles=[null];

// runs once after memory is set up, before main
function init()
{
	initDone=1;
	counter=100;
}

function Add(a, b){return a+b;}
function Mix(a, b, t){return a+(b-a)*t;}
function Upper(c){return String.fromCharCode(c).toUpperCase().charCodeAt(0);}

// string in (address), string out (address and size)
function Greet(name, out, size)
{
	return SC_WriteStr(out, 'Hello, '+SC_ReadStr(name)+'!', size);
}

function Fill(a, n, v)
{
	for(let i=0;i<n;i++)PutInt(a+4*i, v);
}

// struct Vec{int tag; float x; float y;}: tag at 0, x at 4, y at 12
// (floats are 8 bytes, 4-aligned); v is its address, ret where to put the result
function ReadVec(addr){return {tag:GetInt(addr), x:GetFloat(addr+4), y:GetFloat(addr+12)};}
function WriteVec(addr, v){PutInt(addr, v.tag);PutFloat(addr+4, v.x);PutFloat(addr+12, v.y);}
function Scale(v, k, ret)
{
	const a=ReadVec(v);
	WriteVec(ret, {tag:a.tag+1, x:a.x*k, y:a.y*k});
}

// Handle is a __native__<8>: an index in handles, then 4 zero bytes
function Open(value, ret)
{
	handles.push({value:value});
	PutInt(ret, handles.length-1);
	PutInt(ret+4, 0);
}
function Get(h){return handles[GetInt(h)].value;}

function Counter(){return counter++;}
function InitDone(){return initDone;}

// Waits ms in a page: suspends the program, which calls this again when
// it resumes (SC_resumed is then set). Node can't wait here and returns 0.
function Sleep(ms)
{
	if(SC_isNode)
		return 0;
	if(SC_resumed)
	{
		SC_resumed=false;
		return 1;
	}
	SC_Suspend('time', ms);
}
