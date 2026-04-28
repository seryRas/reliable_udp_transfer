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
    hdr.last = read < MAX_MESSAGE_LEN ? true : false;
    hdr.dataChecksum = checksum((unsigned short*)buf, read);
    memcpy((*sendData), &hdr, sizeof(checkHeader));
    memcpy((*sendData) + sizeof(checkHeader), buf, read);

    return read + sizeof(checkHeader);
}


//tuna potom este pridat ze to skusi potom neskor znova
int setupConnection(int timeout,int startingPacket, int checkNumber, int socket) {
    unsigned char controlMessage[] = "ahoj";
    unsigned char message[sizeof(checkHeader) + sizeof(controlMessage)];
    unsigned char receiveBuf[sizeof(checkHeader)];
    checkHeader hdr = {0};
    
    hdr.packetNumber = startingPacket;
    hdr.controlNumber = checkNumber;
    hdr.dataChecksum = checksum((unsigned short*)controlMessage, sizeof(controlMessage));
    
    memcpy(message, &hdr, sizeof(hdr));
    memcpy(message + sizeof(checkHeader), controlMessage, sizeof(controlMessage));

    if(send(socket, message, sizeof(message), 0) == -1) {
        fprintf(stderr, "failed to send setup message | %s\n", strerror(errno));
        close(socket);
        return EXIT_FAIL;
    }
    struct pollfd pollFd = {.fd = socket, .events = POLLIN};
    int res;
    if((res = poll(&pollFd, 1, timeout)) == -1) {
        fprintf(stderr, "poll failed | %s\n", strerror(errno));
        close(socket);
        return EXIT_FAIL;
    }

    if(res == 0){
        fprintf(stderr, "failed to handshake, timed out\n");
        close(socket);
        return EXIT_FAIL;
    }

    int read = recv(socket, receiveBuf, sizeof(checkHeader), 0);
//tuna prvu podmienku potom zrusit lebo cakame na timeout, a pridat kontrolu checksumu
    if((unsigned long)read < sizeof(checkHeader) || ((checkHeader *) receiveBuf)->controlNumber != checkNumber 
                                  || ((checkHeader *) receiveBuf)->packetNumber != startingPacket) {
        fprintf(stderr, "failed to setup connection | %s\n", strerror(errno));
        close(socket);
        return EXIT_FAIL;
    }

    return SUCCESS;
}

void freePacketArray(packetData *array) {
    for (int i = 0; i < AMOUNT_OF_SAVED_PACKETS; i++)if(array[i].packet) free(array[i].packet);
}

void printSavedPackets(packetData *array) { //DEBUG function
    for(int i = 0; i < AMOUNT_OF_SAVED_PACKETS; i++) {
        if(array[i].packet) {
            fprintf(stderr, "%i, %i aa\n", i, ((checkHeader*)(array[i].packet))->packetNumber);
        }
    }
}

void freeConfirmedPackets(int currentIndex, int receivedPacket, int currentPacket, packetData *packetArray, int *numberOfSaved) {
    int index = currentIndex - (currentPacket - receivedPacket);
    while(true) {
        if(index < 0) index += AMOUNT_OF_SAVED_PACKETS;
        if(packetArray[index].packet) {
            (*numberOfSaved)--;
            free(packetArray[index].packet);
            packetArray[index--].packet = NULL;
        }
        else return;
    }
}


int sendPackets(data *data){
    int socket = openConnection(data, data->ipType == AF_INET ? (struct sockaddr *)&data->ip4Host : (struct sockaddr *)&data->ip6Host);
    if(socket == EXIT_FAIL) return EXIT_FAIL;
    checkHeader* helper;
    int packetNumber = rand() / 2; //divide by 2 so we dont have to care about overflowing might change later
    int checkNumber = rand();
    packetData packetArray[AMOUNT_OF_SAVED_PACKETS] = {{0, NULL}};
    unsigned char receivedBuf[sizeof(checkHeader)];
    if(setupConnection(data->timeout, packetNumber, checkNumber, socket) == EXIT_FAIL) return EXIT_FAIL;
    short index = 0;
    int lastConfirmed = packetNumber;
    int packetSize;
    int receivedSize;
    int amountOfSavedPackets = 0;
    struct timespec lastConfirmedTime;
    int passed;
    int resendTimes = 0;
    int minTimeToResend = data->timeout / FACTOR_TO_GET_RESEND_TIME;
    int resendIndex;
    int lastPacket = -1;

    if(clock_gettime(CLOCK_MONOTONIC, &lastConfirmedTime) == -1) {
        fprintf(stderr, "failed to get time | %s\n", strerror(errno));
        close(socket);
        return EXIT_FAIL;
    }
    while(lastConfirmed != lastPacket) {
        if(amountOfSavedPackets < AMOUNT_OF_SAVED_PACKETS - 1 && lastPacket == -1){
            index++;
            index %= AMOUNT_OF_SAVED_PACKETS;
            packetNumber++;
            if((packetSize = buildPacket(data, &((packetArray[index]).packet), packetNumber, checkNumber)) == EXIT_FAIL) {
                freePacketArray(packetArray);
                close(socket);
                return EXIT_FAIL;
            }
            packetArray[index].size = packetSize;

            if((unsigned long)packetSize < MAX_MESSAGE_LEN) {
                lastPacket = packetNumber;
            }


            if(send(socket, packetArray[index].packet, packetSize, 0) == -1) {
                freePacketArray(packetArray);
                close(socket);
                fprintf(stderr, "send failed | %s\n", strerror(errno));
                return EXIT_FAIL;
            }
            amountOfSavedPackets++;

        }

        receivedSize = recv(socket, receivedBuf, sizeof(checkHeader), MSG_DONTWAIT);
        if(receivedSize == -1) {
            if(errno != EAGAIN && errno != EWOULDBLOCK){
                fprintf(stderr, "recv failed | %s\n", strerror(errno));
                close(socket);
                freePacketArray(packetArray);
                return EXIT_FAIL;
            }
        }
        else if(receivedSize == sizeof(checkHeader)) {
            helper = (checkHeader *)receivedBuf;
            if(helper->controlNumber == checkNumber && helper->packetNumber > lastConfirmed) {
                lastConfirmed = helper->packetNumber;
                freeConfirmedPackets(index, lastConfirmed, packetNumber, packetArray, &amountOfSavedPackets);
                if(clock_gettime(CLOCK_MONOTONIC, &lastConfirmedTime) == -1) {
                    fprintf(stderr, "failed to get time | %s\n", strerror(errno));
                    close(socket);
                    freePacketArray(packetArray);
                    return EXIT_FAIL;
                }
                resendTimes = 0;
            }
        }

        if((passed = computePassedTime(&lastConfirmedTime)) == -1){
            close(socket);
            freePacketArray(packetArray);
            return EXIT_FAIL;
        }

        if(passed > minTimeToResend * resendTimes + 1) {
            resendTimes++;
            resendIndex = index - (packetNumber - (lastConfirmed + 1));
            if(resendIndex < 0) resendIndex += AMOUNT_OF_SAVED_PACKETS;
            while(true) {
                resendIndex %= AMOUNT_OF_SAVED_PACKETS;
                send(socket, packetArray[resendIndex].packet, packetArray[resendIndex].size, 0);
                if((resendIndex++) == index) break;
            }

        }

        if(passed > data->timeout) {
            fprintf(stderr, "connection timedout\n");
            close(socket);
            freePacketArray(packetArray);
            return EXIT_FAIL;
        }
    }
    close(socket);
    freePacketArray(packetArray);
    return SUCCESS;
}

