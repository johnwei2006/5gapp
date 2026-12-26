/**************************************************************************************************
**                                                                                               **
**  FileNmes:  rqiniops.C                                                                        **
**  Copyright Reserved:                                                                          **
**  CreateDate:  XuHaiChun -- 2021.12.2                                                          **
**  FileDescribe:                                                                                **
**  ===========================================================================================  **
**  ChangeInformation:  Click add....                                                            **
**************************************************************************************************/

#include "./Common.h"
#include "./Util/iniparser.h"
#include "./Util/dictionary.h"

#define		 DEF_ERR	"error"
#define		 BUF_SIZE_MAX				 128

static char  s_buf[BUF_SIZE_MAX];

int hisini_getObjectValue(const char *section, const char *key, const char *type) {
	
    dictionary *config_file = NULL;
    int InsertQueueFlag = -1;
	
 	config_file = iniparser_load(section);
	
    if(config_file == NULL){
		
		printf("func %s : can not open %s file!\n",__func__, section);
		exit(EXIT_FAILURE);
	}
	
    if(strcmp(type, "bool") == 0) {
        
        InsertQueueFlag = iniparser_getboolean(config_file, key, 0xffff);    
    }
    else if(strcmp(type, "int") == 0) {

	     InsertQueueFlag = iniparser_getint(config_file, key, 0xffff);
    
    }
	
    iniparser_freedict(config_file);

    return InsertQueueFlag;
}

char *hisini_getStrObjectValue(const char *section, const char *key) {

	dictionary *config_file = NULL;

	memset(s_buf, '\0', BUF_SIZE_MAX);

    if(section == NULL || key == NULL) {
    
        return NULL;
    }
	
    config_file = iniparser_load(section);
	
    if(config_file == NULL){

        printf("func(%s): can not open %s file!\n", __func__, section);
        goto ERR;
    }
	
	int len = strlen(iniparser_getstring(config_file, key, DEF_ERR));

	if (len < BUF_SIZE_MAX) {
	
		strncpy(s_buf, iniparser_getstring(config_file, key, DEF_ERR), len + 1);
	}

    iniparser_freedict(config_file);

    return s_buf;
	
ERR:
	 printf("func(%s):err file!\n", __func__);

	 if(config_file != NULL) {

		iniparser_freedict(config_file);
	 }
	 
	  exit(EXIT_FAILURE);
	  
	  return NULL;
}

int hisini_setObjectValue(const char *section, const char *key, const char *value) {

    int ret = -1;
 	
   dictionary *config_file = iniparser_load(section);
	
	if(config_file == NULL) {

		goto ERR;
	}

    ret = iniparser_set(config_file, key, value);
	
    if(ret == 0) {
     
        FILE *file = fopen(section, "w");
		
        if(file != NULL) {
        
            iniparser_dump_ini(config_file, file);
			
            fclose(file);
			
            iniparser_freedict(config_file);
			
			return ret;
        }
    }
   
ERR:
	
	if(config_file) {

		iniparser_freedict(config_file);
	}
	
	 exit(EXIT_FAILURE);
}

/************************* (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD ******************END OF FILE******/
