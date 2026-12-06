// http.h (../../net) for the native build: http_dl.cpp linked in as it is,
// and http.h's functions as plain ones. With __SCINC__ defined, the http.h
// that http_dl.cpp includes at its end only declares them (no Scinc
// wrappers); the definitions below are http.h's own bodies.
#define __SCINC__ 1
#include "../../net/http_dl.cpp"

int HttpGet(const char* url){return http_get(url);}
int HttpStatus(int id){return http_status(id);}
int HttpBodySize(int id){return http_body_size(id);}
int HttpRead(int id, char* buf, int size){return http_read(id, buf, size);}
void HttpFree(int id){http_free(id);}
int HttpError(int id, char* buf, int size){return http_error(id, buf, size);}
int HttpJson(int id, const char* path, char* out, int size){return http_json(id, path, out, size);}
int HttpJsonCount(int id, const char* path){return http_json_count(id, path);}
void HtmlToText(char* s){html_to_text(s);}
void Utf8ToAscii(char* s){utf8_to_ascii(s);}
int UrlEncode(const char* s, char* out, int size){return url_encode(s, out, size);}
