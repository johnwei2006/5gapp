#include "firmware_download.h"
#include "src/infrastructure/http_client.h"
#include "src/infrastructure/network_options.h"
#include "src/infrastructure/firmware_file.h"
#include "Util/CUTask.h"
#include <pthread.h>

/* No pointers into the MQTT payload survive submission. */
typedef struct {
    firmware_completion_t complete;
    unsigned type;
    bool success;
    char checksum[33];
    char url[];
} download_job_t;

static void deliver_result(void *argument)
{
    download_job_t *job = argument;
    job->complete(job->success);
    free(job);
}

static void *download(void *argument)
{
    download_job_t *job = argument;
    http_response_t *response = http_get(job->url, NULL, OTA_DOWNLOAD_TIMEOUT_MS);
    job->success = response && response->len > 0 &&
                   firmware_file_store(firmware_file_path(job->type), response->savebuf, (size_t)response->len,
                            job->checksum) == 0;
    http_request_destroy(response);
    CUTaskDelayDo(deliver_result, 0, job);
    return NULL;
}

bool firmware_download_start(const firmware_request_t *request, firmware_completion_t complete)
{
    size_t length = strlen(request->firmware.url) + 1;
    download_job_t *job = malloc(sizeof(*job) + length);
    if (!job) {
        return false;
    }
    job->complete = complete;
    job->type = request->type;
    memcpy(job->checksum, request->firmware.md5, sizeof(job->checksum));
    memcpy(job->url, request->firmware.url, length);
    pthread_t worker;
    if (pthread_create(&worker, NULL, download, job)) {
        free(job);
        return false;
    }
    pthread_detach(worker);
    return true;
}
