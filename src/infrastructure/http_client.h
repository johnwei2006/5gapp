#ifndef _HTTPMETHOD_H
#define _HTTPMETHOD_H
#include "libhttp/inc/ghttp.h"
#include "libhttp/inc/ghttp_constants.h"

typedef struct {
    int len;
    char *savebuf;
    ghttp_request *request;
}http_response_t;
#ifndef __WIN__
int http_download(const char *uri, const char *saveFileName);
void *http_get(const char *url, const char *params, int timeout);
void http_request_destroy(void *arg);
#endif
#endif//!@ _HTTPMETHOD_H
