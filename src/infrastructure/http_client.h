#ifndef HTTP_CLIENT_H
#define HTTP_CLIENT_H
#include "libhttp/inc/ghttp.h"
#include "libhttp/inc/ghttp_constants.h"

typedef struct {
    int len;
    char *savebuf;
    ghttp_request *request;
}http_response_t;
int http_download(const char *uri, const char *save_file_name);
void *http_get(const char *url, const char *params, int timeout);
void http_request_destroy(void *arg);
#endif//!@ HTTP_CLIENT_H
