/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: NetNtpService.c
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-5-6      XuHaiChun      the first version
 * 2021-5-14     XuZhenXing     Update Initial NTP server
 */

#include "NetCtxPri.h"
#include "NetNtpService.h"
#if __WIN__
#include <winsock2.h>
#include <WS2tcpip.h>
#else
#include <sys/un.h>
#include <sys/time.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <netinet/in.h>
#include <netdb.h>
#endif
#include <time.h>

#define     NTP_PORT               123
#define     NTP_PCK_LEN            48
#define     NTP_TIME_PORT          37

//#define     NTP_SERVER_IP         "114.118.7.163"
//#define     NTP_SERVER_IP         "192.168.244.1"
#define     NTP_SERVER_IP        "ntp.aliyun.com"
#define     NTP_PORT_STRING        "123"
#define     NTP_NTPV1              "NTP/V1"  
#define     NTP_NTPV2              "NTP/V2"
#define     NTP_NTPV3              "NTP/V3"
#define     NTP_NTPV4              "NTP/V4"
#define     NTP_TIME               "TIME/UDP"
#define     NTP_SYNC_DEFAULT_CYCLE (60000) /*Default ntp sync cyce 1min*/

#define     LI           0
#define     VN           3
#define     MODE         3
#define     STRATUM      0
#define     POLL         4 
#define     PREC        -6
#define     JAN_1970    0x83aa7e80  /* 1900Äê¡«1970 Sec */

#define NTPFRAC(x)     (4294 * (x) + ((1981 * (x)) >> 11))
#define USEC(x)        (((x) >> 12) - 759 * ((((x) >> 10) + 32768) >> 16))

typedef struct _ntp_time
{
    unsigned int coarse;
    unsigned int fine;
} ntp_time;

struct ntp_packet
{
    unsigned char leap_ver_mode;
    unsigned char startum;
    char poll;
    char precision;
    int  root_delay;
    int  root_dispersion;
    int  reference_identifier;
    ntp_time reference_timestamp;
    ntp_time originage_timestamp;
    ntp_time receive_timestamp;
    ntp_time transmit_timestamp;
};

static char     s_protocol[32];
static int      s_sockfd = -1;
static netCtx_t *s_ntpctx = NULL;
static struct addrinfo *s_addrinfo = NULL;

/*create ntp*/
static int construct_packet(char* packet)
{
    char version = 1;

    long tmp_wrd;
    int port;
    time_t timer;
    strcpy(s_protocol, NTP_NTPV2);

    /*protocal version*/

    if (!strcmp(s_protocol, NTP_NTPV1) || !strcmp(s_protocol, NTP_NTPV2)
        || !strcmp(s_protocol, NTP_NTPV3) || !strcmp(s_protocol, NTP_NTPV4))
    {
        memset(packet, 0, NTP_PCK_LEN);
        port = NTP_PORT;
       
        version = s_protocol[6] - 0x30;
        tmp_wrd = htonl((LI << 30) | (version << 27)

            | (MODE << 24) | (STRATUM << 16) | (POLL << 8) | (PREC & 0xff));

        memcpy(packet, &tmp_wrd, sizeof(tmp_wrd));

        tmp_wrd = htonl(1 << 16);

        memcpy(&packet[4], &tmp_wrd, sizeof(tmp_wrd));
        memcpy(&packet[8], &tmp_wrd, sizeof(tmp_wrd));
        /*set Timestamp*/
        time(&timer);
        /*set Transmit Timestamp coarse*/
        tmp_wrd = htonl(JAN_1970 + (long)timer);
        memcpy(&packet[40], &tmp_wrd, sizeof(tmp_wrd));
        /*set Transmit Timestamp fine*/
        tmp_wrd = htonl((long)NTPFRAC(timer));
        memcpy(&packet[44], &tmp_wrd, sizeof(tmp_wrd));

        return NTP_PCK_LEN;
    }
    else if (!strcmp(s_protocol, NTP_TIME))/* "TIME/UDP" */
    {
        port = NTP_TIME_PORT;
        memset(packet, 0, 4);
        return 4;
    }

    return 0;
}

static int set_local_time(struct ntp_packet* pnew_time_packet)
{
    char   time_str[128];
    char*  time_out;
    struct timeval tv;

    tv.tv_sec = pnew_time_packet->transmit_timestamp.coarse - JAN_1970;
    tv.tv_usec = USEC(pnew_time_packet->transmit_timestamp.fine);

#if __WIN__

#else 
    time_out = get_local_time(time_str, sizeof(time_str) - 1, &tv);
#if GW_NET_ENABLE_LOG > 1
    CULog("ntp sync localtime %s", time_out);
#endif
    return settimeofday(&tv, NULL);
#endif
    return 1;
}

static int get_ntp_time(int sockfd, struct addrinfo* addr, struct ntp_packet* ret_time) {
   
    fd_set pending_data;

    struct timeval block_time;
    unsigned char data[NTP_PCK_LEN * 8];

    int  packet_len, data_len = addr->ai_addrlen, count = 0, result;

    if (!(packet_len = construct_packet(data)))
    {
        return 0;
    }

    data[0] = 0x1b;
#if 0
    {
        printf("ntp data[%d]: ", packet_len);
        int  i = 0;
        for (i = 0; i < packet_len; i++)
        {
            printf("%02x ", data[i]);
        }
        printf("\r\n");
    }
#endif
    if ((result = sendto(sockfd, data, packet_len, 0, addr->ai_addr, data_len)) < 0)
    {
        perror("sendto");
        return 0;
    }

    FD_ZERO(&pending_data);
    FD_SET(sockfd, &pending_data);

    block_time.tv_sec = 5;
    block_time.tv_usec = 0;

    if (select(sockfd + 1, &pending_data, NULL, NULL, &block_time) > 0)
    {
        if ((count = recvfrom(sockfd, data, NTP_PCK_LEN * 8, 0, addr->ai_addr, &data_len)) < 0)
        {
            perror("recvfrom");
            return 0;
        }
        if (s_protocol == NTP_TIME)
        {
            memcpy(&ret_time->transmit_timestamp, data, 4);
            return 1;
        }
        else if (count < NTP_PCK_LEN)
        {
            return 0;
        }
  
        ret_time->leap_ver_mode = ntohl(data[0]);
        ret_time->startum = ntohl(data[1]);
        ret_time->poll = ntohl(data[2]);
        ret_time->precision = ntohl(data[3]);
        ret_time->root_delay = ntohl(*(int*)&(data[4]));
        ret_time->root_dispersion = ntohl(*(int*)&(data[8]));
        ret_time->reference_identifier = ntohl(*(int*)&(data[12]));
        ret_time->reference_timestamp.coarse = ntohl(*(int*)&(data[16]));
        ret_time->reference_timestamp.fine = ntohl(*(int*)&(data[20]));
        ret_time->originage_timestamp.coarse = ntohl(*(int*)&(data[24]));
        ret_time->originage_timestamp.fine = ntohl(*(int*)&(data[28]));
        ret_time->receive_timestamp.coarse = ntohl(*(int*)&(data[32]));
        ret_time->receive_timestamp.fine = ntohl(*(int*)&(data[36]));
        ret_time->transmit_timestamp.coarse = ntohl(*(int*)&(data[40]));
        ret_time->transmit_timestamp.fine = ntohl(*(int*)&(data[44]));

        return 1;
    }

    return 0;
}

static void ntp_socket_closed(void) {

    if (s_sockfd > 0) {

        freeaddrinfo(s_addrinfo);
        s_addrinfo = NULL;
#ifdef __WIN__
        closesocket(s_sockfd);
#else 

        close(s_sockfd);
#endif
        s_sockfd = -1;
    }
}

static void ntp_socket_create(void) {

    int  rc;
    struct addrinfo hints;
    //  struct ntp_packet new_time_packet;

    memset(&hints, 0, sizeof(hints));

    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_flags = AI_PASSIVE;
    hints.ai_protocol = IPPROTO_UDP;

    rc = getaddrinfo(NTP_SERVER_IP, NTP_PORT_STRING, &hints, &s_addrinfo);

    if (rc == -1)
    {
        LOGERR("Ntp getaddrinfo fail!!!");;
        freeaddrinfo(s_addrinfo);
        s_addrinfo = NULL;
        return;
    }

    if (s_addrinfo) {
    
        s_sockfd = socket(s_addrinfo->ai_family, s_addrinfo->ai_socktype, s_addrinfo->ai_protocol);
        
        if (s_sockfd < 0)
        {

            LOGERR("Ntp socket create fail!!!");

            ntp_socket_closed();
        }
    }
 
    return;

}

void ntp_service(void *ctx) {

    /* TODO: checking if arg is NULL */

#if GW_NET_ENABLE_LOG > 0
    CULog("ntp sync begin.");
#endif

    struct ntp_packet new_time_packet;

     ntp_socket_create();
     
     if (s_sockfd >= 0 && s_addrinfo != NULL) {
          
         int rc = get_ntp_time(s_sockfd, s_addrinfo, &new_time_packet);

         if (rc) {
            
             if (!set_local_time(&new_time_packet))
             {
#if GW_NET_ENABLE_LOG > 0                 
                 CULog("ntp sync success!\n");
#endif 
             }
         }


         ntp_socket_closed();
     }

}

void NetNtpServiceInitialize(void *ctx) {
	
    int ret = -1;
    s_ntpctx = (netCtx_t*)ctx;
   
    if (!s_ntpctx) {
        perror("s_ntpCtx");
        goto out_err;
    }

#ifdef __WIN__
    WSADATA ws;
    ret = WSAStartup(MAKEWORD(2, 2), &ws);
#endif
    
    CUTask_t* task = CUTaskCreate(ntp_service, NTP_SYNC_DEFAULT_CYCLE, 1, NULL,CU_PRIORITYLOW);
    if (task == NULL) {
        perror("ntp_service");
        goto out_err;
    }

    CUTaskSchdule(task);

    /* Run NTP server in time */
    ntp_service(ctx);

    return;

out_err:
    exit(EXIT_FAILURE);
}
 /************************ (C) COPYRIGHT 2021 SHANDONG KEBAI.LTD *******************END OF FILE******/
