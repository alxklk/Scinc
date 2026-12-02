// fileio_wrap.js - JS side of fileio_wrap.cpp for 'Scinc -js'.
//
// The program declares Fopen, Fwrite and Fclose with
// [[scinc::dynlink("fileio_wrap", "<name>_wrapper")]]; the VM takes them from
// fileio_wrap.so, 'Scinc -js' embeds this file instead (no .so needed) and
// calls the functions below. See the dynlink notes in ScincCRT0.js.
//
//   Scinc -js fileio_wrap.cpp
//   node fileio_wrap.cpp.js        # writes result.txt
//   open fileio_wrap.cpp.html      # result.txt is kept in the browser
//
// They use the runtime's own files (the files section of ScincCRT0.js), as
// fopen, fwrite and fclose do: real files under Node; in a page the file is
// kept in the browser, and the page's Files button downloads it.

// FILE_ptr Fopen(const char* fname, const char* mode): FILE_ptr is a
// __native__<8>, so the result is written to ret (the handle, then 4 zero
// bytes; 0 is NULL)
function Fopen_wrapper(fname, mode, ret)
{
	PutInt(ret, SC_FileOpen(GetString(fname), GetString(mode)));
	PutInt(ret+4, 0);
}

// int Fwrite(void* ptr, int size, int n, FILE_ptr f): f is the address of
// the struct, the handle is its first 4 bytes
function Fwrite_wrapper(ptr, size, n, f)
{
	return SC_lib['fwrite'](ptr, size, n, GetInt(f));
}

// int Fclose(FILE_ptr f)
function Fclose_wrapper(f)
{
	return SC_lib['fclose'](GetInt(f));
}
