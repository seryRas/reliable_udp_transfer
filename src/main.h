#ifndef MAIN_H
#define MAIN_H

#define _POSIX_C_SOURCE 200112L
#define _GNU_SOURCE

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <ctype.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <errno.h>
#include <sys/time.h>
#include <netinet/tcp.h>
#include <netinet/ip.h>
#include <netinet/ip6.h>
#include <time.h>
#include <linux/errqueue.h>
#include <netinet/icmp6.h>
#include <netinet/udp.h>
#include <netinet/ip_icmp.h>
#include <pcap/pcap.h>
#include <sys/socket.h>
#include <net/if.h>
#include <unistd.h>

#define MS_IN_SEC 1000
#define MAX_HOST_LEN 64
#define MAX_FILENAME_LEN 64
#define MAX_PORT_VALUE 65535
#define MAX_MESSAGE_LEN (1200 - sizeof(checkHeader))
#define AMOUNT_OF_SAVED_PACKETS 15
#define FACTOR_TO_GET_RESEND_TIME 5
#define HANDHSAKE_MESSAGE_LEN 5 //strlen("ahoj")
#define SLEEP_TIME 50000 //sleep when only waiting for response in us

typedef enum {
    UNDEF,
    RECEIVER,
    SENDER,
    UNREC,
    UNSEN
} type;

typedef enum {
    SUCCESS,
    END,
    EXIT_FAIL = -1
} returnType;

typedef struct {
    int packetNumber;
    int controlNumber;
    int dataChecksum;
    bool last;
} checkHeader;


typedef struct {
    int port;

    int timeout;
    FILE *file;

    struct sockaddr_in ip4Host;
    struct sockaddr_in6 ip6Host;
    int ipType;

    char address[MAX_HOST_LEN + 1];
    
    type appType;
    bool help;
} data;

typedef struct {
    int size;
    unsigned char *packet;
} packetData;

unsigned short checksum(unsigned short *ptr, int nbytes);
int computePassedTime(struct timespec *start);
#endif