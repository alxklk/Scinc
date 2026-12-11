// Terminal services from term_dl.so. Build it first with ./build_so.sh
// Scinc looks for it next to this header first, so a program in another folder
// needs nothing more; TERM_DL can still name another library.
// 'Scinc -js' embeds term_dl.js instead: under Node the same services on the real
// terminal and files, in a page a terminal emulator on a canvas and files kept in
// the browser.
#ifndef TERM_H
#define TERM_H

#ifndef TERM_DL
#define TERM_DL "term_dl"
#endif

[[scinc::dynlink(TERM_DL,"term_open_wrapper")]]int term_open();
[[scinc::dynlink(TERM_DL,"term_close_wrapper")]]int term_close();
[[scinc::dynlink(TERM_DL,"term_read_wrapper")]]int term_read(int timeoutMs);
[[scinc::dynlink(TERM_DL,"term_pending_wrapper")]]int term_pending();
[[scinc::dynlink(TERM_DL,"term_cols_wrapper")]]int term_cols();
[[scinc::dynlink(TERM_DL,"term_rows_wrapper")]]int term_rows();
[[scinc::dynlink(TERM_DL,"term_time_wrapper")]]int term_time(int what);
[[scinc::dynlink(TERM_DL,"term_ms_wrapper")]]int term_ms();
[[scinc::dynlink(TERM_DL,"term_truecolor_wrapper")]]int term_truecolor();

[[scinc::dynlink(TERM_DL,"fs_list_wrapper")]]int fs_list(char* path, char* resolved, int max, int showHidden);
[[scinc::dynlink(TERM_DL,"fs_name_wrapper")]]int fs_name(int i, char* out, int max);
[[scinc::dynlink(TERM_DL,"fs_info_wrapper")]]void fs_info(int i, char* out, int max);
[[scinc::dynlink(TERM_DL,"fs_index_wrapper")]]int fs_index(char* name);
[[scinc::dynlink(TERM_DL,"fs_find_wrapper")]]int fs_find(int letter, int start);
[[scinc::dynlink(TERM_DL,"fs_home_wrapper")]]void fs_home(char* out, int max);
[[scinc::dynlink(TERM_DL,"fs_subdirs_wrapper")]]int fs_subdirs(char* path, char* out, int max, int showHidden);

[[scinc::dynlink(TERM_DL,"fs_error_wrapper")]]void fs_error(char* out, int max);
[[scinc::dynlink(TERM_DL,"fs_abspath_wrapper")]]int fs_abspath(char* path, char* out, int max);
[[scinc::dynlink(TERM_DL,"fs_size_wrapper")]]int fs_size(char* path);
[[scinc::dynlink(TERM_DL,"fs_load_wrapper")]]int fs_load(char* path, char* buf, int max);
[[scinc::dynlink(TERM_DL,"fs_stamp_wrapper")]]int fs_stamp(char* path);
[[scinc::dynlink(TERM_DL,"fs_isdir_wrapper")]]int fs_isdir(char* path);
[[scinc::dynlink(TERM_DL,"fs_save_begin_wrapper")]]int fs_save_begin(char* path);
[[scinc::dynlink(TERM_DL,"fs_save_write_wrapper")]]int fs_save_write(char* data, int n);
[[scinc::dynlink(TERM_DL,"fs_save_end_wrapper")]]int fs_save_end(int commit);

// two file panels (t2fc): listing slots, columns, marks, and step-by-step file jobs
[[scinc::dynlink(TERM_DL,"fs_slot_wrapper")]]int fs_slot(int k);
[[scinc::dynlink(TERM_DL,"fs_sort_wrapper")]]void fs_sort(int mode);
[[scinc::dynlink(TERM_DL,"fs_field_wrapper")]]void fs_field(int i, int k, char* out, int max);
[[scinc::dynlink(TERM_DL,"fs_mark_wrapper")]]int fs_mark(int i, int v);
[[scinc::dynlink(TERM_DL,"fs_marked_wrapper")]]int fs_marked(int i);
[[scinc::dynlink(TERM_DL,"fs_mark_match_wrapper")]]int fs_mark_match(int v, char* pattern, int dirsToo);
[[scinc::dynlink(TERM_DL,"fs_mark_info_wrapper")]]int fs_mark_info(char* out, int max);
[[scinc::dynlink(TERM_DL,"fs_disk_wrapper")]]int fs_disk(char* path, char* out, int max);
[[scinc::dynlink(TERM_DL,"fs_mkdir_wrapper")]]int fs_mkdir(char* path);
[[scinc::dynlink(TERM_DL,"fs_job_clear_wrapper")]]void fs_job_clear();
[[scinc::dynlink(TERM_DL,"fs_job_add_wrapper")]]void fs_job_add(char* path);
[[scinc::dynlink(TERM_DL,"fs_job_start_wrapper")]]int fs_job_start(int op, char* dst);
[[scinc::dynlink(TERM_DL,"fs_job_step_wrapper")]]int fs_job_step(int ms);
[[scinc::dynlink(TERM_DL,"fs_job_answer_wrapper")]]void fs_job_answer(int k);
[[scinc::dynlink(TERM_DL,"fs_job_info_wrapper")]]int fs_job_info(int k);
[[scinc::dynlink(TERM_DL,"fs_job_name_wrapper")]]void fs_job_name(int k, char* out, int max);

// running programs: on this terminal (after TvSuspend), or detached from it
[[scinc::dynlink(TERM_DL,"run_here_wrapper")]]int run_here(char* cmd, char* dir);
[[scinc::dynlink(TERM_DL,"run_pause_wrapper")]]void run_pause(int on);
[[scinc::dynlink(TERM_DL,"run_detached_wrapper")]]int run_detached(char* cmd, char* dir);
[[scinc::dynlink(TERM_DL,"run_has_display_wrapper")]]int run_has_display();
[[scinc::dynlink(TERM_DL,"run_terminal_wrapper")]]int run_terminal(char* out, int max);
[[scinc::dynlink(TERM_DL,"run_quote_wrapper")]]void run_quote(char* s, char* out, int max);
[[scinc::dynlink(TERM_DL,"run_which_wrapper")]]int run_which(char* prog);
[[scinc::dynlink(TERM_DL,"run_env_wrapper")]]int run_env(char* name, char* out, int max);
[[scinc::dynlink(TERM_DL,"run_capture_wrapper")]]int run_capture(char* cmd, char* dir, char* dest, int ms);

// The desktop's clipboard, through wl-copy/wl-paste, xclip or xsel. clip_set returns
// 1 if a clipboard program took the text, 2 if it was sent to the terminal (OSC 52,
// for ssh and tmux), 0 if neither; clip_get returns the length read, -1 if there is
// no clipboard to read, -2 if the text was longer than max.
[[scinc::dynlink(TERM_DL,"clip_set_wrapper")]]int clip_set(char* s, int n);
[[scinc::dynlink(TERM_DL,"clip_get_wrapper")]]int clip_get(char* out, int max);

// Counting what a directory holds, on a thread: dir_scan starts it in slot 0..15 for
// at most limitMs; dir_scan_info(slot,k) reads k 0 state (0 none, 1 running, 2 done,
// 3 stopped at the limit, 4 unreadable), 1 files, 2 dirs, 3 other, 4 KiB, 5 ms,
// 6 unreadable dirs, 7 8 9 direct files, dirs, other, 10 those complete.
[[scinc::dynlink(TERM_DL,"dir_scan_wrapper")]]int dir_scan(int slot, char* path, int limitMs);
[[scinc::dynlink(TERM_DL,"dir_scan_stop_wrapper")]]void dir_scan_stop(int slot);
[[scinc::dynlink(TERM_DL,"dir_scan_info_wrapper")]]int dir_scan_info(int slot, int k);
[[scinc::dynlink(TERM_DL,"dir_scan_bytes_wrapper")]]void dir_scan_bytes(int slot, char* out, int max);

#endif // TERM_H
