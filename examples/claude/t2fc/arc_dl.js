// arc_dl.js - JS side of arc_dl for 'Scinc -js', embedded in place of arc_dl.so
// (see the dynlink notes in ScincCRT0.js). It does not read archives: an
// archive is a file like any other here, so t2fc lists every directory with
// term_dl (arc_list answers -2) and copies with fs_job. What is there is the
// temporary directory (arc_tempdir, arc_tmpname, arc_tmpdrop), which t2fc
// also uses for the output of the commands it runs: under Node in $TMPDIR or
// /tmp, removed when the program ends, as with arc_dl.so.

const nfs=SC_isNode?require('fs'):null;
let lastError='';

function GetPath(addr){return SC_BytesToLatin1(SC_ReadBytes(addr));}
function PutStr(addr, s, max){SC_WriteBytes(addr, SC_Latin1ToBytes(s), max);}
function Real(p){return Buffer.from(p, 'latin1').toString();}
function Bytes(name){return Buffer.from(name).toString('latin1');}

const NO='Archives cannot be read here';

// An absolute path with "." and ".." taken out by the letters, not by the disk.
function Lexical(p)
{
	if(!p.startsWith('/'))p=(SC_isNode?Bytes(process.cwd()):'')+'/'+p;
	const parts=[];
	for(const s of p.split('/'))
	{
		if(s==='..')parts.pop();
		else if(s&&(s!=='.'))parts.push(s);
	}
	return '/'+parts.join('/');
}

// ---- what a path is: never in an archive ----

function arc_where_wrapper(path, file, fmax, inner, imax){PutStr(file, '', fmax);PutStr(inner, '', imax);return 0;}
function arc_is_wrapper(path){return 0;}
function arc_isdir_wrapper(path){return 0;}
function arc_size_wrapper(path){lastError=NO;return -1;}
function arc_load_wrapper(path, buf, max){lastError=NO;return -1;}
function arc_stamp_wrapper(path){return -1;}
function arc_error_wrapper(out, max){PutStr(out, lastError, max);}

// ---- the temporary directory ----

let tmpDir='';
let tmpN=0;

function TmpEnsure()
{
	if(tmpDir)return true;
	if(!SC_isNode){lastError='No temporary directory here';return false;}
	const t=process.env.TMPDIR||'/tmp';
	try{tmpDir=Bytes(nfs.mkdtempSync(t+'/t2fc-arc-'));}
	catch(x){lastError='Cannot make a temporary directory: '+x.message;return false;}
	process.on('exit', function(){try{nfs.rmSync(Real(tmpDir), {recursive:true, force:true});}catch(x){}});
	return true;
}

function arc_temp_wrapper(path, out, max){PutStr(out, '', max);lastError=NO;return 0;}
function arc_tempdir_wrapper(out, max){PutStr(out, tmpDir, max);}

// a path for a new temporary file called name, in a directory of its own
// inside the temporary directory; the file itself is not made
function arc_tmpname_wrapper(name, out, max)
{
	PutStr(out, '', max);
	if(!TmpEnsure())return 0;
	const dir=tmpDir+'/'+(++tmpN);
	try{nfs.mkdirSync(Real(dir), 0o700);}
	catch(x){lastError='Cannot make a temporary directory: '+x.message;return 0;}
	PutStr(out, dir+'/'+GetPath(name), max);
	return 1;
}

// removes a file arc_tmpname named, and its directory; nothing outside the
// temporary directory
function arc_tmpdrop_wrapper(path)
{
	const p=GetPath(path);
	if(!tmpDir||!p.startsWith(tmpDir+'/')||(p.indexOf('/../')>=0))return;
	try{nfs.unlinkSync(Real(p));}catch(x){}
	const s=p.lastIndexOf('/');
	if(s>tmpDir.length)try{nfs.rmdirSync(Real(p.slice(0, s)));}catch(x){}
}

// ---- listings: none of their own ----

let slot=0;
function arc_slot_wrapper(k){const old=slot;if((k>=0)&&(k<16))slot=k;return old;}
function arc_sort_wrapper(mode){}
// -2: not in an archive, the caller lists it as a directory
function arc_list_wrapper(path, resolved, max, showHidden){PutStr(resolved, Lexical(GetPath(path)), max);return -2;}
function arc_name_wrapper(i, out, max){PutStr(out, '', max);return 0;}
function arc_index_wrapper(name){return -1;}
function arc_find_wrapper(letter, start){return -1;}
function arc_field_wrapper(i, k, out, max){PutStr(out, '', max);}
function arc_mark_wrapper(i, v){return 0;}
function arc_marked_wrapper(i){return 0;}
function arc_mark_match_wrapper(v, pattern, dirsToo){return 0;}
function arc_mark_info_wrapper(out, max){PutStr(out, '0 B in 0 entries', max);return 0;}
function arc_prepare_wrapper(path){return 1;}
function arc_progress_wrapper(out, max){PutStr(out, '', max);return -1;}
function arc_cancel_wrapper(path){}
function arc_tree_wrapper(id, path){lastError=NO;return -1;}
function arc_row_wrapper(id, i, k, out, max){PutStr(out, '', max);return 0;}
function arc_summary_wrapper(id, out, max){PutStr(out, '', max);}

// ---- copying out of an archive: never started ----

function arc_job_clear_wrapper(){}
function arc_job_add_wrapper(path){}
function arc_job_start_wrapper(dst){lastError=NO;return 0;}
function arc_job_step_wrapper(ms){return 0;}
function arc_job_answer_wrapper(k){}
function arc_job_info_wrapper(k){return 0;}
function arc_job_name_wrapper(k, out, max){PutStr(out, '', max);}
