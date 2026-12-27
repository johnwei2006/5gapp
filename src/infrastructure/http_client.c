/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: NetHttpMethod.c
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-5-24     XuHaiChun      the first version
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "src/infrastructure/http_client.h"

#ifndef __WIN__

void http_request_destroy(void *arg);
void *http_get(const char *url, const char *params, int timeout);
int http_download(const char *url, const char *saveFileName);

int http_download(const char *url, const char *saveFileName) {
    if (url == NULL || saveFileName == NULL)
        return -1;

    FILE *fp = fopen(saveFileName, "w");
    if (fp == NULL)
        return -2;

    ghttp_request *request = NULL;
    ghttp_status status;


    if ((request = ghttp_request_new()) == NULL)
        goto exit_error;


    if (ghttp_set_uri(request, (char *)url) == -1)
        goto exit_error;

    if (ghttp_set_type(request, ghttp_type_get) == -1)
        goto exit_error;

    ghttp_prepare(request);

    if ((status = ghttp_process(request)) == ghttp_error)
        goto exit_error;

    char *buf = ghttp_get_body(request);
    int bLen = ghttp_get_body_len(request);

    fwrite(buf, bLen, 1, fp);
    fflush(fp);
    fclose(fp);

    ghttp_clean(request);
    ghttp_request_destroy(request);
    return bLen;


exit_error:
    fclose(fp);
    if (request) {
        ghttp_clean(request);
        ghttp_request_destroy(request);
    }
    return -3;
}

void *http_get(const char *url, const char *params, int timeout) {
    if (url == NULL)
        return NULL;

    http_response_t *httparam = malloc(sizeof(http_response_t));
    if (!httparam) {
        return NULL;
    }
    memset(httparam, 0 ,sizeof(http_response_t));

    if ((httparam->request = ghttp_request_new()) == NULL) {

        goto exit_error;
    }

    /* The deployed request uses the URL as supplied. */
    (void)params;
    if (ghttp_set_uri(httparam->request, (char *)url) == -1) {
        goto exit_error;
    }

    if (ghttp_set_type(httparam->request, ghttp_type_get) == -1) {

        goto exit_error;
    }

    ghttp_set_header(httparam->request, http_hdr_Connection, "close");

    char timeoutStr[10];
    snprintf(timeoutStr, 10, "%d", timeout);
    ghttp_set_header(httparam->request, http_hdr_Timeout, timeoutStr);
    ghttp_prepare(httparam->request);

    if (ghttp_process(httparam->request) == ghttp_error) {

        goto exit_error;
    }

    httparam->savebuf = ghttp_get_body(httparam->request);
    if (httparam->savebuf == NULL)
       goto exit_error;

    httparam->len = ghttp_get_body_len(httparam->request);

    return httparam;
exit_error:
    printf("http get err.\n");
    http_request_destroy(httparam);
    return NULL;
}

void http_request_destroy(void *arg) {

    http_response_t *http = (http_response_t *)arg;

    if (http) {

        if (http->request) {
            ghttp_clean(http->request);
            ghttp_request_destroy(http->request);
        }

        free(http);
        http = NULL;

    }
}
#endif //!@HTTP_METHOD
/************************* (C) COPYRIGHT 2019 SHANDONGKEBAI.LTD ******************END OF FILE**************/
