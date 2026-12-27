/*
 * Copyright (c) 2020-2021, Kebai Development Team
 * Describe: NetNtpService.c
 * License-Identifier: KebaiGateway_1.0
 * Change Logs:
 * Date          Author         Notes
 * 2021-5-6      XuHaiChun      the first version
 * 2021-5-14     XuZhenXing     Update Initial NTP server
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "Util/CULog.h"
#include "src/infrastructure/network_options.h"
#include "src/infrastructure/ntp_service.h"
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
#define     NTP_PACKET_LENGTH            48
#define     NTP_TIME_PORT          37

//#define     NTP_SERVER_IP         "114.118.7.163"
//#define     NTP_SERVER_IP         "192.168.244.1"
#define     NTP_SERVER_IP        "ntp.aliyun.com"
#define     NTP_SERVICE_PORT        "123"
#define     NTP_PROTOCOL_VERSION_1              "NTP/V1"
#define     NTP_PROTOCOL_VERSION_2              "NTP/V2"
#define     NTP_PROTOCOL_VERSION_3              "NTP/V3"
#define     NTP_PROTOCOL_VERSION_4              "NTP/V4"
#define     NTP_TIME_PROTOCOL               "TIME/UDP"
#define     NTP_SYNC_INTERVAL_MS (60000) /*Default ntp sync cyce 1min*/

#define     NTP_LEAP_INDICATOR           0
#define     NTP_VERSION_NUMBER           3
#define     NTP_MODE         3
#define     NTP_STRATUM      0
#define     NTP_POLL         4
#define     NTP_PRECISION        -6
#define     JAN_1970    0x83aa7e80  /* 1900Äê¡«1970 Sec */

#define NTP_FRACTION(x)     (4294 * (x) + ((1981 * (x)) >> 11))
#define NTP_MICROSECONDS(x)        (((x) >> 12) - 759 * ((((x) >> 10) + 32768) >> 16))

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

static struct addrinfo *s_addrinfo = NULL;

/*create ntp*/
static int construct_packet(char* packet)
{
    char version = 1;

    long tmp_wrd;
    int port;
    time_t timer;
    strcpy(s_protocol, NTP_PROTOCOL_VERSION_2);

    /*protocal version*/

    if (!strcmp(s_protocol, NTP_PROTOCOL_VERSION_1) || !strcmp(s_protocol, NTP_PROTOCOL_VERSION_2)
        || !strcmp(s_protocol, NTP_PROTOCOL_VERSION_3) || !strcmp(s_protocol, NTP_PROTOCOL_VERSION_4))
    {
        memset(packet, 0, NTP_PACKET_LENGTH);
        port = NTP_PORT;

        version = s_protocol[6] - 0x30;
        tmp_wrd = htonl((NTP_LEAP_INDICATOR << 30) | (version << 27)

            | (NTP_MODE << 24) | (NTP_STRATUM << 16) | (NTP_POLL << 8) | (NTP_PRECISION & 0xff));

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
        tmp_wrd = htonl((long)NTP_FRACTION(timer));
        memcpy(&packet[44], &tmp_wrd, sizeof(tmp_wrd));

        return NTP_PACKET_LENGTH;
    }
    else if (!strcmp(s_protocol, NTP_TIME_PROTOCOL))/* "TIME/UDP" */
    {
        port = NTP_TIME_PORT;
        memset(packet, 0, 4);
        return 4;
    }

    return 0;
}

static int set_local_time(struct ntp_packet* pnew_time_packet)
{
    struct timeval tv;

    tv.tv_sec = pnew_time_packet->transmit_timestamp.coarse - JAN_1970;
    tv.tv_usec = NTP_MICROSECONDS(pnew_time_packet->transmit_timestamp.fine);

#if __WIN__
    (void)tv;
#else
    {
        char time_str[128];
        const char *time_out = get_local_time(time_str, sizeof(time_str) - 1, &tv);
#if ENABLE_NTP_LOG
        CULog("ntp sync localtime %s", time_out);
#else
        (void)time_out;
#endif
    }
    return settimeofday(&tv, NULL);
#endif
    return 1;
}

static int get_ntp_time(int sockfd, struct addrinfo* addr, struct ntp_packet* ret_time) {

    fd_set pending_data;

    struct timeval block_time;
    unsigned char data[NTP_PACKET_LENGTH * 8];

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
        if ((count = recvfrom(sockfd, data, NTP_PACKET_LENGTH * 8, 0, addr->ai_addr, &data_len)) < 0)
        {
            perror("recvfrom");
            return 0;
        }
        if (s_protocol == NTP_TIME_PROTOCOL)
        {
            memcpy(&ret_time->transmit_timestamp, data, 4);
            return 1;
        }
        else if (count < NTP_PACKET_LENGTH)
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

    if (s_addrinfo) {
        freeaddrinfo(s_addrinfo);
        s_addrinfo = NULL;
    }
    if (s_sockfd >= 0) {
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

    rc = getaddrinfo(NTP_SERVER_IP, NTP_SERVICE_PORT, &hints, &s_addrinfo);

    if (rc != 0) {
        CULog("NTP lookup failed: %d", rc);
        s_addrinfo = NULL;
        return;
    }

    if (s_addrinfo) {

        s_sockfd = socket(s_addrinfo->ai_family, s_addrinfo->ai_socktype, s_addrinfo->ai_protocol);

        if (s_sockfd < 0)
        {

            CULog("Ntp socket create fail!!!");

            ntp_socket_closed();
        }
    }

    return;

}

static void synchronize_clock(void)
{
    struct ntp_packet packet;
    ntp_socket_create();
    if (s_sockfd >= 0 && s_addrinfo && get_ntp_time(s_sockfd, s_addrinfo, &packet)) {
        if (set_local_time(&packet)) {
            CULog("NTP clock update failed");
        }
    }
    ntp_socket_closed();
}

/* DNS and the UDP timeout must not block scheduled radio downlinks.
 * A single worker also owns the socket and resolver state. */
static void *synchronize_periodically(void *unused)
{
    (void)unused;
    for (;;) {
        CUSleepMS(NTP_SYNC_INTERVAL_MS);
        synchronize_clock();
    }
    return NULL;
}

bool ntp_service_initialize(void)
{
#ifdef __WIN__
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data)) {
        return false;
    }
#endif
    synchronize_clock();
    pthread_t worker;
    if (pthread_create(&worker, NULL, synchronize_periodically, NULL)) {
        return false;
    }
    return pthread_detach(worker) == 0;
}
