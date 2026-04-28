#include "receiver.h"
int setupSocket(data *data) {
    int sock = socket(AF_INET6, SOCK_DGRAM, 0);
    if(sock < 0) {
        fprintf(stderr, "failed to open socket | %s\n", strerror(errno));
        return EXIT_FAIL;
    }

    struct sockaddr_in6 receivingAddress = {.sin6_family = AF_INET6, .sin6_port = htons(data->port),};

    if(inet_pton(AF_INET6, data->address, &(receivingAddress.sin6_addr)) != 1) {
        fprintf(stderr, "failed to convert address | %s\n", strerror(errno));
        close(sock);
        return EXIT_FAIL;
    }


    int off = 0;
    if(setsockopt(sock, IPPROTO_IPV6, IPV6_V6ONLY, &off, sizeof(off))) {
        fprintf(stderr, "failed to set socket option | %s\n", strerror(errno));
        close(sock);
        return EXIT_FAIL;
    }

    if(bind(sock, (struct sockaddr *)&receivingAddress, sizeof(struct sockaddr_in6)) != 0) {
        fprintf(stderr, "failed to bind socket to a address | %s\n", strerror(errno));
        close(sock);
        return EXIT_FAIL;
    }

    return sock;
}


int waitForHandshake(int *controlNumber, int *lastPacket, data *data, int socket) {
    struct pollfd pfd = {.fd = socket, .events = POLLIN};

    struct sockaddr_storage senderAddress;
    unsigned char recBuf[sizeof(checkHeader) + HANDHSAKE_MESSAGE_LEN];
    int res;
    if((res = poll(&pfd, 1, data->timeout)) == -1) {
        fprintf(stderr, "poll failed | %s\n", strerror(errno));
        close(socket);
        return EXIT_FAIL;
    }

    if(res == 0) {
        fprintf(stderr, "failed to make a handshake, timed out\n");
        close(socket);
        return EXIT_FAIL;
    }
    socklen_t addrLen = sizeof(senderAddress);
    int read = recvfrom(socket, recBuf, sizeof(checkHeader) + HANDHSAKE_MESSAGE_LEN, 0, (struct sockaddr *)&senderAddress, addrLen);

    if(read < sizeof(checkHeader) + HANDHSAKE_MESSAGE_LEN) { //toto asi skor riesit cez loop lebo vsak to moze byt len random sprava a skusat znovu do timeoutu
        fprintf(stderr, "wrong message\n");
        close(socket);
        return EXIT_FAIL;
    }

    checkHeader *receivedHeader = (checkHeader *)recBuf;
    char *message = recBuf + sizeof(checkHeader);
    
    //prerobit a cakat na novu spravu
    if(strcmp("ahoj", message)) {
        fprintf(stderr, "wrong control message\n");
        close(socket);
        return EXIT_FAIL;
    }

    //toto potom zrusit a potom cakat na novu spravu
    if(checksum((unsigned short*)message, read - sizeof(checkHeader)) != receivedHeader->dataChecksum) {
        fprintf(stderr, "wrong chceksum\n");
        close(socket);
        return EXIT_FAIL;
    }
    (*controlNumber) = receivedHeader->controlNumber;
    (*lastPacket) = receivedHeader->packetNumber;

    if(connect(socket, (struct sockaddr *)&senderAddress, sizeof(struct sockaddr_storage))) {
        fprintf(stderr, "Failed connect | %s\n", strerror(errno));
        close(socket);
        return EXIT_FAIL;
    }

    checkHeader returnMessage = {.controlNumber = *controlNumber, .packetNumber = *lastPacket, 0};
    returnMessage.dataChecksum = checksum((unsigned short *)&returnMessage, sizeof(returnMessage));

    send(socket, &returnMessage, sizeof(checkHeader), 0);

    return SUCCESS;
}

//spravit odpoved na packety a mozme ist testovat
int receive(data *data) {

    int sock = setupSocket(data);
    int controlNumber;
    int lastReceived;
    if(waitForHandshake(&controlNumber, &lastReceived, data, sock) == EXIT_FAIL) return EXIT_FAIL;

    struct timespec lastConfirmedTime;
    if(clock_gettime(CLOCK_MONOTONIC, &lastConfirmedTime)) {
        fprintf(stderr, "clock failed | %s\n", strerror(errno));
        close(sock);
        return EXIT_FAIL;
    }

    struct pollfd pfd = {.fd = sock, .events = POLLIN};
    int passedTime;
    int pollRes;
    int receivedSize;
    unsigned char receivedBuf[MAX_MESSAGE_LEN + sizeof(checkHeader)];
    checkHeader *receivedHeader = (checkHeader*)receivedBuf;
    unsigned char *receivedMessage = receivedBuf + sizeof(checkHeader);
    checkHeader returnPacket;
    while(true) {
        passedTime = computePassedTime(&lastConfirmedTime);
        pollRes = poll(&pfd, 1, data->timeout - passedTime);

        if(pollRes == -1) {
            fprintf(stderr, "poll failed | %s\n", strerror(errno));
            close(sock);
            return EXIT_FAIL;
        }
        
        if(pollRes == 0) {
            fprintf(stderr, "connection timed out\n");
            close(sock);
            return EXIT_FAIL;
        }

        receivedSize = recv(sock, receivedBuf, sizeof(receivedBuf), 0);

        if(receivedSize < sizeof(checkHeader)) continue;
        
        if(receivedHeader->controlNumber != controlNumber || receivedHeader->packetNumber != lastReceived + 1) continue;

        if(receivedHeader->dataChecksum != checksum((unsigned short*) receivedMessage, receivedSize - sizeof(checkHeader))) continue;
//posetrit aby ked sa mi strati posledna odpoved tak ju poslem znovu, asi by som vzdy na konci cakal do konca timeoutu pre istotu ci netreba este jednu odpoved poslat, alebo mozno len do polky timeoutu uvidim
        if(fwrite(receivedMessage, sizeof(unsigned char), receivedSize - sizeof(checkHeader), data->file) != receivedSize - sizeof(checkHeader)) {
            fprintf(stderr, "fwrite failed | %s\n", strerror(errno));
            close(sock);
            return EXIT_FAIL;
        }
        
        lastReceived = receivedHeader->packetNumber;
        
        if(clock_gettime(CLOCK_MONOTONIC, &lastConfirmedTime)) {
            fprintf(stderr, "clock failed | %s\n", strerror(errno));
            close(sock);
            return EXIT_FAIL;
        }

        if(receivedHeader->last) break;

    }

}

