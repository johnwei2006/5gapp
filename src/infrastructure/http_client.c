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
int http_download(const char *url, const char *save_file_name);

int http_download(const char *url, const char *save_file_name)
{
    if (url == NULL || save_file_name == NULL) {
        return -1;
    }

    FILE *file = fopen(save_file_name, "w");
    if (file == NULL) {
        return -2;
    }

    ghttp_request *request = NULL;
    ghttp_status status;

    if ((request = ghttp_request_new()) == NULL) {
        goto exit_error;
    }
    if (ghttp_set_uri(request, (char *)url) == -1) {
        goto exit_error;
    }
    if (ghttp_set_type(request, ghttp_type_get) == -1) {
        goto exit_error;
    }
    ghttp_prepare(request);

    if ((status = ghttp_process(request)) == ghttp_error) {
        goto exit_error;
    }

    char *body = ghttp_get_body(request);
    int body_length = ghttp_get_body_len(request);

    fwrite(body, body_length, 1, file);
    fflush(file);
    fclose(file);

    ghttp_clean(request);
    ghttp_request_destroy(request);
    return body_length;

exit_error:
    fclose(file);
    if (request) {
        ghttp_clean(request);
        ghttp_request_destroy(request);
    }
    return -3;
}

void *http_get(const char *url, const char *params, int timeout)
{
    if (url == NULL) {
        return NULL;
    }

    http_response_t *response = malloc(sizeof(http_response_t));
    if (!response) {
        return NULL;
    }
    memset(response, 0, sizeof(http_response_t));

    if ((response->request = ghttp_request_new()) == NULL) {
        goto exit_error;
    }

    /* The deployed request uses the URL as supplied. */
    (void)params;
    if (ghttp_set_uri(response->request, (char *)url) == -1) {
        goto exit_error;
    }
    if (ghttp_set_type(response->request, ghttp_type_get) == -1) {
        goto exit_error;
    }
    ghttp_set_header(response->request, http_hdr_Connection, "close");

    char timeout_text[10];
    snprintf(timeout_text, sizeof(timeout_text), "%d", timeout);
    ghttp_set_header(response->request, http_hdr_Timeout, timeout_text);
    ghttp_prepare(response->request);

    if (ghttp_process(response->request) == ghttp_error) {
        goto exit_error;
    }

    response->savebuf = ghttp_get_body(response->request);
    if (response->savebuf == NULL) {
        goto exit_error;
    }
    response->len = ghttp_get_body_len(response->request);

    return response;

exit_error:
    printf("http get err.\n");
    http_request_destroy(response);
    return NULL;
}

void http_request_destroy(void *arg)
{
    http_response_t *response = (http_response_t *)arg;
    if (response) {
        if (response->request) {
            ghttp_clean(response->request);
            ghttp_request_destroy(response->request);
        }
        free(response);
    }
}
#endif //!@HTTP_METHOD
/************************* (C) COPYRIGHT 2019 SHANDONGKEBAI.LTD ******************END OF FILE**************/
