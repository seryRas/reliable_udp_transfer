#include "sender.h"

int openConnection(data *data, struct sockaddr* host) {
    int sock = socket(data->ipType, SOCK_DGRAM, 0);
    if (sock < 0){
        fprintf(stderr, "failed creating socket | %s\n", strerror(errno));
        return EXIT_FAIL;
    }

    int hostLen = data->ipType == AF_INET ? sizeof(struct sockaddr_in) : sizeof(struct sockaddr_in6);

    if(connect(sock, host, hostLen) != 0) {
        fprintf(stderr, "failed connection | %s\n", strerror(errno));
        return EXIT_FAIL;
    }

    return sock;
}

int buildPacket(data *data, unsigned char **sendData, int packetNumber, int controlNumber) {
    unsigned char buf[MAX_MESSAGE_LEN + 1];
    int read = fread(buf, 1, MAX_MESSAGE_LEN, data->file);
    if(read < MAX_MESSAGE_LEN && ferror(data->file)){
        fprintf(stderr, "error while reading file | %s\n", strerror(errno));
        return EXIT_FAIL;
    }

    (*sendData) = calloc(read + sizeof(checkHeader) + 1, sizeof(unsigned char));
    if(!(*sendData)) {
        fprintf(stderr, "failed allocating space for data\n");
        return EXIT_FAIL;
    }
    
    checkHeader hdr = {0};
    hdr.packetNumber = packetNumber;
    hdr.controlNumber = controlNumber;
    hdr.dataChecksum = checksum(buf, read);
    memcpy((*sendData), &hdr, sizeof(checkHeader));
    memcpy((*sendData) + sizeof(checkHeader), buf, read);

    if(read < MAX_MESSAGE_LEN) return END;
    return SUCCESS;
}

int setupConnection(int startingPacket, int checkNumber, int socket) {
    unsigned char controlMessage[] = "ahoj\0";
    unsigned char message[sizeof(checkHeader) + sizeof(controlMessage)];
    unsigned char receiveBuf[sizeof(checkHeader)];
    checkHeader hdr = {0};
    
    hdr.packetNumber = startingPacket;
    hdr.controlNumber = checkNumber;
    hdr.dataChecksum = checksum(controlMessage, sizeof(controlMessage));
    
    memcpy(message, &hdr, sizeof(hdr));
    memcpy(message + sizeof(checkHeader), controlMessage, sizeof(controlMessage));

    if(send(socket, message, sizeof(message), 0) == -1) {
        fprintf(stderr, "failed to send setup message | %s\n", strerror(errno));
        return EXIT_FAIL;
    }
    struct pollfd pollFd = {.fd = socket, .events = POLLIN};
    int res;
    if((res = poll(&pollFd, 1, 1000)) == -1) {
        fprintf(stderr, "poll failed | %s\n", strerror(errno));
        return EXIT_FAIL;
    }

    if(res == 0){
        fprintf(stderr, "didnt get a reply\n");
        return EXIT_FAIL;
    }

    int read = recv(socket, receiveBuf, sizeof(checkHeader), 0);

    if(read < sizeof(checkHeader) || ((checkHeader *) receiveBuf)->controlNumber != checkNumber 
                                  || ((checkHeader *) receiveBuf)->packetNumber != startingPacket) {
        fprintf(stderr, "failed to setup connection\n");
        return EXIT_FAIL;
    }

    return SUCCESS;
}

int sendPackets(data *data){
    int socket = openConnection(data, data->ipType == AF_INET ? (struct sockaddr *)&data->ip4Host : (struct sockaddr *)&data->ip6Host);
    if(socket == EXIT_FAIL) return EXIT_FAIL;

    int packetNumber = rand() / 2; //divide by 2 so we dont have to care about overflowing might change later
    int checkNumber = rand();

    if(setupConnection(packetNumber, checkNumber, socket) == EXIT_FAIL) return EXIT_FAIL;

    bool somethingToSend = true;
    while(somethingToSend) {

    }
}

