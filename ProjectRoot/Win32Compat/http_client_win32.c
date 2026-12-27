#include "src/infrastructure/http_client.h"

#ifdef __WIN__

#include <winsock2.h>
#include <ws2tcpip.h>
#include <winhttp.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static bool parse_http_url(const char *url, bool *secure, wchar_t *host, size_t host_capacity,
                           INTERNET_PORT *port, wchar_t *resource, size_t resource_capacity)
{
    const char *cursor = url;
    *secure = false;
    if (strncmp(url, "https://", 8) == 0) {
        *secure = true;
        cursor = url + 8;
    } else if (strncmp(url, "http://", 7) == 0) {
        cursor = url + 7;
    } else {
        return false;
    }

    const char *slash = strchr(cursor, '/');
    size_t authority_length = slash ? (size_t)(slash - cursor) : strlen(cursor);
    if (!authority_length || authority_length >= 256) {
        return false;
    }
    char authority[257];
    memcpy(authority, cursor, authority_length);
    authority[authority_length] = '\0';

    char *colon = strrchr(authority, ':');
    *port = *secure ? 443 : 80;
    if (colon) {
        int value = atoi(colon + 1);
        if (value <= 0 || value > 65535) {
            return false;
        }
        *port = (INTERNET_PORT)value;
        *colon = '\0';
    }
    if (!*authority) {
        return false;
    }
    if (MultiByteToWideChar(CP_UTF8, 0, authority, -1, host, (int)host_capacity) <= 0 ||
        MultiByteToWideChar(CP_UTF8, 0, slash ? slash : "/", -1, resource, (int)resource_capacity) <= 0) {
        return false;
    }
    return true;
}

static char *http_fetch_body(const char *url, int *length)
{
    bool secure;
    wchar_t host[256], resource[2048];
    INTERNET_PORT port;
    if (!parse_http_url(url, &secure, host, sizeof(host) / sizeof(host[0]), &port,
                        resource, sizeof(resource) / sizeof(resource[0]))) {
        return NULL;
    }

    HINTERNET session = WinHttpOpen(L"5GApp-Gateway/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) {
        return NULL;
    }
    HINTERNET connection = WinHttpConnect(session, host, port, 0);
    HINTERNET request = connection ? WinHttpOpenRequest(connection, L"GET", resource, NULL,
                                                         WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                         secure ? WINHTTP_FLAG_SECURE : 0) : NULL;
    char *body = NULL;
    size_t used = 0, capacity = 0;
    if (request && WinHttpSendRequest(request, L"Connection: close\r\n", 0,
                                      WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(request, NULL)) {
        for (;;) {
            char chunk[4096];
            DWORD received = 0;
            if (!WinHttpReadData(request, chunk, sizeof(chunk), &received) || received == 0) {
                break;
            }
            if (used + received + 1 > capacity) {
                size_t next = capacity ? capacity * 2 : 8192;
                while (next < used + received + 1) {
                    next *= 2;
                }
                char *expanded = realloc(body, next);
                if (!expanded) {
                    free(body);
                    body = NULL;
                    break;
                }
                body = expanded;
                capacity = next;
            }
            memcpy(body + used, chunk, received);
            used += received;
        }
    }
    if (request) {
        WinHttpCloseHandle(request);
    }
    if (connection) {
        WinHttpCloseHandle(connection);
    }
    WinHttpCloseHandle(session);
    if (!body) {
        return NULL;
    }
    body[used] = '\0';
    *length = (int)used;
    return body;
}

void *http_get(const char *url, const char *params, int timeout)
{
    (void)params;
    (void)timeout;
    if (!url) {
        return NULL;
    }
    int length = 0;
    char *body = http_fetch_body(url, &length);
    if (!body) {
        return NULL;
    }
    http_response_t *response = calloc(1, sizeof(*response));
    if (!response) {
        free(body);
        return NULL;
    }
    response->savebuf = body;
    response->len = length;
    return response;
}

void http_request_destroy(void *arg)
{
    http_response_t *response = arg;
    if (response) {
        free(response->savebuf);
        free(response);
    }
}

int http_download(const char *url, const char *save_file_name)
{
    if (!url || !save_file_name) {
        return -1;
    }
    int length = 0;
    char *body = http_fetch_body(url, &length);
    if (!body) {
        return -3;
    }
    FILE *file = fopen(save_file_name, "wb");
    if (!file) {
        free(body);
        return -2;
    }
    int written = fwrite(body, 1, (size_t)length, file) == (size_t)length ? length : -3;
    fclose(file);
    free(body);
    return written;
}

#endif /* __WIN__ */
