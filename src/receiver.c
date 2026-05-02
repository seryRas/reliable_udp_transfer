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


int waitForHandshake(int *controlNumber, int *lastPacket, data *data, int sock) {
    struct pollfd pfd = {.fd = sock, .events = POLLIN};

    struct sockaddr_storage senderAddress;
    socklen_t addrLen = sizeof(senderAddress);

    unsigned char recBuf[sizeof(checkHeader) + HANDHSAKE_MESSAGE_LEN];
    checkHeader *receivedHeader = (checkHeader *)recBuf;
    char *message =(char *) recBuf + sizeof(checkHeader);


    int res;
    unsigned int readAmount;

    struct timespec handshakeBeginning;
    if(clock_gettime(CLOCK_MONOTONIC, &handshakeBeginning)) {
        fprintf(stderr, "failed to get time of handshake beginning | %s\n", strerror(errno));
        close(sock);
        return EXIT_FAIL;
    }
    int passed;

    while(true) {
        passed = computePassedTime(&handshakeBeginning);

        if(passed > data->timeout) {
            fprintf(stderr, "handshake timedout\n");
            close(sock);
            return EXIT_FAIL;
        }

        if((res = poll(&pfd, 1, data->timeout - passed)) == -1) {
            fprintf(stderr, "poll failed | %s\n", strerror(errno));
            close(sock);
            return EXIT_FAIL;
        }

        if(res == 0) continue;
        addrLen = sizeof(senderAddress);
        readAmount = recvfrom(sock, recBuf, sizeof(checkHeader) + HANDHSAKE_MESSAGE_LEN, 0, (struct sockaddr *)&senderAddress, &addrLen);

        if(readAmount < sizeof(checkHeader) + HANDHSAKE_MESSAGE_LEN) continue;

        if(strcmp("ahoj", message)) continue;

        if(checksum((unsigned short*)message, readAmount - sizeof(checkHeader)) != receivedHeader->dataChecksum) continue;

        break;
    }

    (*controlNumber) = receivedHeader->controlNumber;
    (*lastPacket) = receivedHeader->packetNumber;

    if(connect(sock, (struct sockaddr *)&senderAddress, sizeof(struct sockaddr_storage))) {
        fprintf(stderr, "Failed connect | %s\n", strerror(errno));
        close(sock);
        return EXIT_FAIL;
    }



    checkHeader returnMessage = {.controlNumber = *controlNumber, .packetNumber = *lastPacket};
    returnMessage.dataChecksum = 0;
    returnMessage.last = 0;
    returnMessage.dataChecksum = checksum((unsigned short *)&returnMessage, sizeof(returnMessage));

    send(sock, &returnMessage, sizeof(checkHeader), 0);

    return SUCCESS;
}

    
int buildSendResponse(int sock, int controlNumber, checkHeader* receivedHeader, checkHeader *returnPacket) {
    returnPacket->packetNumber = receivedHeader->packetNumber;
    returnPacket->controlNumber = controlNumber;
    returnPacket->last = 0;
    returnPacket->dataChecksum = 0;
    returnPacket->dataChecksum = checksum((unsigned short*)returnPacket, sizeof(checkHeader));

    if(send(sock, returnPacket, sizeof(checkHeader), 0) == EXIT_FAIL) {
        fprintf(stderr, "send failed | %s\n", strerror(errno));
        close(sock);
        return EXIT_FAIL;
    }
    return SUCCESS;
}

int getProcessPacket(unsigned char *receivedBuf, checkHeader *receivedHeader, int controlNumber, 
                            int *lastReceived, int sock, checkHeader *returnPacket, data *data, int sizeBuf) {
    unsigned int receivedSize;
    unsigned char *receivedMessage = receivedBuf + sizeof(checkHeader);
    
    receivedSize = recv(sock, receivedBuf, sizeBuf, 0);
    if(receivedSize < sizeof(checkHeader)) return END;
    
    if(receivedHeader->controlNumber == controlNumber && receivedHeader->packetNumber == *lastReceived) {
        if(buildSendResponse(sock, controlNumber, receivedHeader, returnPacket) == EXIT_FAIL) return EXIT_FAIL;
        return END;
    }

    if(receivedHeader->controlNumber != controlNumber || receivedHeader->packetNumber != *lastReceived + 1) return END;
    if(receivedHeader->dataChecksum != checksum((unsigned short*) receivedMessage, receivedSize - sizeof(checkHeader))) return END;
    if(fwrite(receivedMessage, sizeof(unsigned char), receivedSize - sizeof(checkHeader), data->file) != receivedSize - sizeof(checkHeader)) {
        fprintf(stderr, "fwrite failed | %s\n", strerror(errno));
        close(sock);
        return EXIT_FAIL;
    }
    
    *lastReceived = receivedHeader->packetNumber;
    
    if(buildSendResponse(sock, controlNumber, receivedHeader, returnPacket) == EXIT_FAIL) return EXIT_FAIL;
    return SUCCESS;
}
// to poll na konci prerobit
int receivePackets(int sock, data *data, int controlNumber, int lastReceived) {
    struct timespec lastConfirmedTime;
    if(clock_gettime(CLOCK_MONOTONIC, &lastConfirmedTime)) {
        fprintf(stderr, "clock failed | %s\n", strerror(errno));
        close(sock);
        return EXIT_FAIL;
    }
    struct pollfd pfd = {.fd = sock, .events = POLLIN};
    int passedTime;
    int pollRes;
    int res;
    unsigned char receivedBuf[MAX_MESSAGE_LEN + sizeof(checkHeader)];
    checkHeader *receivedHeader = (checkHeader*)receivedBuf;
    checkHeader returnPacket = {0};

    while(true) {
        passedTime = computePassedTime(&lastConfirmedTime);
        if(passedTime > data->timeout) {
            fprintf(stderr, "connection timed out\n");
            close(sock);
            return EXIT_FAIL;
        }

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

        if((res = getProcessPacket(receivedBuf, receivedHeader, controlNumber, &lastReceived, sock, &returnPacket, data, sizeof(receivedBuf))) == END) continue;

        if(res == EXIT_FAIL) return EXIT_FAIL;


        if(clock_gettime(CLOCK_MONOTONIC, &lastConfirmedTime)) {
            fprintf(stderr, "clock failed | %s\n", strerror(errno));
            close(sock);
            return EXIT_FAIL;
        }

        if(receivedHeader->last) {
            unsigned char lastMessageBuffer[sizeof(checkHeader) + ENDING_MESSAGE_LEN];
            checkHeader *helper = (checkHeader*) lastMessageBuffer;
            unsigned char *message = lastMessageBuffer + sizeof(checkHeader);
            while(true) {
                passedTime = computePassedTime(&lastConfirmedTime);
                if(passedTime > data->timeout) {
                    break;
                }
                pollRes = poll(&pfd, 1, data->timeout - passedTime);


                if(pollRes > 0) {
                    res = recv(sock, lastMessageBuffer, sizeof(checkHeader) + ENDING_MESSAGE_LEN, 0);
                    if((unsigned)res > sizeof(checkHeader)) {
                        if(helper->controlNumber == controlNumber && helper->dataChecksum == checksum((unsigned short*)message, res - sizeof(checkHeader)) && !strcmp((char *)message, "end")) break;
                        else send(sock, &returnPacket, sizeof(checkHeader), 0); 
                    }

                }
            }
            break;
        }
    }
    close(sock);
    return SUCCESS;
}

int receive(data *data) {

    int sock = setupSocket(data);
    if(sock == EXIT_FAIL) return EXIT_FAIL;
    int controlNumber;
    int lastReceived;
    if(waitForHandshake(&controlNumber, &lastReceived, data, sock) == EXIT_FAIL) return EXIT_FAIL;

    int res = receivePackets(sock, data, controlNumber, lastReceived);
    close(sock);
    if(res == EXIT_FAIL) return EXIT_FAIL;


    return SUCCESS;
}

