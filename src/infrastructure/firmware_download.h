#pragma once
#include "src/interface/firmware_request.h"

typedef void (*firmware_completion_t)(bool success);
bool firmware_download_start(const firmware_request_t *request, firmware_completion_t complete);
