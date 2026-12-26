/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: httptest.c
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-5-24     XuHaiChun      the first version
 */
#include "../netService/NetCommon.h"
#include "src/infrastructure/http_client.h"
#include "httptest.h"

int HttpTest(void) {
	CULog("HTTP:1.1 >>> Test");
#ifndef __WIN__
    http_response_t *http = NULL;
    http = http_get(DOWNLOAD_OTAA_URL, NULL, 2000);
	
	if (http) {
    
        CULog("http resultLen<%d>!\n", http->len);
       
        FILE *fp;
        fp = fopen(DOWNLOAD_SAVA_FILENAME, "w");

        if (fp) {

            if (http->savebuf) {
                
                fwrite(http->savebuf, http->len, 1, fp);
                fflush(fp);
            }
            
            fclose(fp);
            printf("write sucess.\n");
        }

        http_request_destroy(http);
		
	    return 1;
    }
	
	
#endif

	return 0;
}
/************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
