#ifndef __NETSYSTIME_H
#define __NETSYSTIME_H

#define NetTimeDiff(new, old) ((new) - (old))
#define NetTimeDiffCurrent(oldTime) NetTimeDiff(NetSysTime(), (oldTime))
#define NetTimeHasPast(oldTime, pastTime) (NetTimeDiffCurrent((oldTime)) > (pastTime))

typedef unsigned int mtime_t;
void NetSysTimePass(mtime_t ms);
mtime_t NetSysTime(void);
#endif//!@__NETSYSTIME_H