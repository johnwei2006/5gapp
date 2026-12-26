#ifndef _HTTPMETHOD_H
#define _HTTPMETHOD_H
#include "../libhttp/inc/ghttp.h"
#include "../libhttp/inc/ghttp_constants.h"

typedef struct {
    int len;
    char *savebuf;
    ghttp_request *request;
}HTTPParam_T;
#ifndef __WIN__
int http_download(const char *uri, const char *saveFileName);
void *http_get(const char *url, const char *params, int timeout);
void HttpRequest_Destory(void *arg);
#endif
#endif//!@ _HTTPMETHOD_H
