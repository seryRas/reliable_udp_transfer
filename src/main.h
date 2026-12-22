#ifndef MAIN_H
#define MAIN_H

#define _POSIX_C_SOURCE 200112L
#define _GNU_SOURCE

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <ctype.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <poll.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>

#define MS_IN_SEC 1000
#define US_IN_MS 1000
#define MAX_HOST_LEN 64
#define MAX_FILENAME_LEN 64
#define MAX_PORT_VALUE 65535
#define MAX_MESSAGE_LEN (1200 - sizeof(checkHeader))
#define AMOUNT_OF_SAVED_PACKETS 30
#define HANDHSAKE_MESSAGE_LEN 5 // sizeof("ahoj") including null terminator
#define ENDING_MESSAGE_LEN 4 // sizeof("end") including null terminator
#define FACTOR_BETWEEN_SENDS 100 // divide timeout by this factor for sleep interval between retransmissions (e.g. 1s timeout -> 10ms)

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