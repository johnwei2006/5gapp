#ifndef _HSIINIOPS_H
#define _HISINIOPS_H

#define DEF_TYOEBOOL_HISTYRYINI    "bool"
#define DEF_TYOEINT_HISTYRYINI     "int"

#ifndef __WIN__
#define DEF_HISTORYCONFIG_FILE     "/home/gateway/Historyconfig.ini"
#else 
#define DEF_HISTORYCONFIG_FILE     "Historyconfig.ini"
#endif

#define DEF_HIS_DATA_VERSION       "DataWaveVersion:dversion"
#define DEF_HIS_DATA_AMOUNT        "DataWaveAmount:dAmount"

#define DEF_HIS_ACT_VERSION        "ActVersion:aversion"
#define DEF_HIS_ACT_AMOUNT         "ActAmount:aamount"

#define DEF_HIS_IRR_VERSION        "IrrVersion:iversion"
#define DEF_HIS_IRR_AMOUNT 	       "IrrAmount:iamount"


int hisini_setObjectValue(const char *section, const char *key, const char *value);
int hisini_getObjectValue(const char *section, const char *key, const char *type);
char *hisini_getStrObjectValue(const char *section, const char *key);


#endif //!@ end  _RQINIOPS_H