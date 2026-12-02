// img_dl.js - JS side of img_dl for 'Scinc -js', embedded in place of img_dl.so
// (see the dynlink notes in ScincCRT0.js). It decodes no pictures: img_is,
// img_ext and img_sniff say no file is one, so t2fc shows every file as
// text or hex, and a picture opened anyway fails with a message.

const NO='Pictures cannot be shown here';
const opened=new Set();

function PutStr(addr, s, max){SC_WriteBytes(addr, SC_Latin1ToBytes(s), max);}

function img_is_wrapper(path){return 0;}
function img_sniff_wrapper(head, n, name){return 0;}
function img_ext_wrapper(name){return 0;}
function img_open_wrapper(s, path){opened.add(s);return 0;}
function img_free_wrapper(s){opened.delete(s);}
// 0 nothing, -1 failed
function img_state_wrapper(s){return opened.has(s)?-1:0;}
function img_error_wrapper(s, buf, max){PutStr(buf, opened.has(s)?NO:'', max);}
function img_format_wrapper(s, buf, max){PutStr(buf, '', max);}
function img_info_wrapper(s, k){return 0;}
function img_delay_wrapper(s, f){return 0;}
function img_rotate_wrapper(s){}
function img_page_wrapper(s, page){return 0;}
function img_pixels_wrapper(s, f, cx, cy, scale, fullW, fullH, ox, oy, w, h, bg, out){return 0;}
function img_video_opts_wrapper(s, maxW, maxH, fps, loop){}
function img_video_ctl_wrapper(s, op, arg){}
function img_filter_wrapper(mode){}
function img_draw_wrapper(s, f, cx, cy, scale, aspect, x0, y0, cw, ch, cells, attrs, stride, clx0, cly0, clx1, cly1, uphalf, bg){return 0;}
