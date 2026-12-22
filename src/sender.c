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
        close(sock);
        return EXIT_FAIL;
    }

    return sock;
}

int buildPacket(data *data, unsigned char **sendData, int packetNumber, int controlNumber) {
    unsigned char buf[MAX_MESSAGE_LEN + 1];
    unsigned int read = fread(buf, 1, MAX_MESSAGE_LEN, data->file);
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


int setupConnection(int timeout,int startingPacket, int checkNumber, int sock) {
    unsigned char controlMessage[] = "ahoj";
    unsigned char message[sizeof(checkHeader) + sizeof(controlMessage)];
    unsigned char receiveBuf[sizeof(checkHeader)];
    checkHeader hdr = {0};
    checkHeader checksumHeader;
    
    hdr.packetNumber = startingPacket;
    hdr.controlNumber = checkNumber;
    hdr.dataChecksum = checksum((unsigned short*)controlMessage, sizeof(controlMessage));
    
    memcpy(message, &hdr, sizeof(hdr));
    memcpy(message + sizeof(checkHeader), controlMessage, sizeof(controlMessage));

    if(send(sock, message, sizeof(message), 0) == -1) {
        fprintf(stderr, "failed to send setup message | %s\n", strerror(errno));
        close(sock);
        return EXIT_FAIL;
    }

    struct timespec handshakeBeginning;

    if(clock_gettime(CLOCK_MONOTONIC, &handshakeBeginning)) {
        fprintf(stderr, "failed to get time | %s\n", strerror(errno));
        close(sock);
        return EXIT_FAIL;
    }

    int passed;
    int sends = 1;
    int resendTimer = timeout / FACTOR_BETWEEN_SENDS;
    struct pollfd pollFd = {.fd = sock, .events = POLLIN};
    int res;
    int read;
    checkHeader *helper = (checkHeader*)receiveBuf;

    while(true){
    

        passed = computePassedTime(&handshakeBeginning);

        if(passed > timeout) {
            fprintf(stderr, "handshake timed out\n");
            close(sock);
            return EXIT_FAIL;
        }

        if(passed > resendTimer * sends) {
            sends++;
            send(sock, message, sizeof(message), 0);
        }


        if((res = poll(&pollFd, 1, timeout / 10)) == -1) {
            fprintf(stderr, "poll failed | %s\n", strerror(errno));
            close(sock);
            return EXIT_FAIL;
        }

        if(res == 0)continue;

        read = recv(sock, receiveBuf, sizeof(checkHeader), 0);
        if(read < (int)sizeof(checkHeader) || helper->controlNumber != checkNumber 
        || helper->packetNumber != startingPacket) continue;

        memcpy(&checksumHeader, helper, sizeof(checkHeader));
        checksumHeader.dataChecksum = 0;
        if(checksum((unsigned short*)&checksumHeader, sizeof(checkHeader)) != helper->dataChecksum) continue;
        
        break;

    }
    return SUCCESS;
}

void freePacketArray(packetData *array) {
    for (int i = 0; i < AMOUNT_OF_SAVED_PACKETS; i++)if(array[i].packet) free(array[i].packet);
}

void printSavedPackets(packetData *array) { // Debug helper for inspecting buffered packets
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

int buildAndSend(int index, packetData *packetArray, int *lastPacket, int packetNumber, int sock, data *data, int checkNumber){
    int packetSize;
    if((packetSize = buildPacket(data, &((packetArray[index]).packet), packetNumber, checkNumber)) == EXIT_FAIL) {
        freePacketArray(packetArray);
        close(sock);
        return EXIT_FAIL;
    }
    packetArray[index].size = packetSize;
    if((unsigned long)packetSize < MAX_MESSAGE_LEN + sizeof(checkHeader)) {
        *lastPacket = packetNumber;
    }
    if(send(sock, packetArray[index].packet, packetSize, 0) == -1) {
        freePacketArray(packetArray);
        close(sock);
        fprintf(stderr, "send failed | %s\n", strerror(errno));
        return EXIT_FAIL;
    }
    return SUCCESS;
}

int checkReturnPacket(int sock, checkHeader* helper, int checkNumber, int *lastConfirmed, int packetNumber, packetData *packetArray, 
                    int *amountOfSavedPackets, struct timespec *lastConfirmedTime, int *resendTimes, int index) {
    
    checkHeader checksumHelp;
    
    memcpy(&checksumHelp, helper, sizeof(checkHeader));
    checksumHelp.dataChecksum = 0;
    if(helper->controlNumber == checkNumber && helper->packetNumber > (*lastConfirmed) &&
    helper->dataChecksum == checksum((unsigned short*) &checksumHelp, sizeof(checkHeader))) {
    
        *lastConfirmed = helper->packetNumber;
        freeConfirmedPackets(index, *lastConfirmed, packetNumber, packetArray, amountOfSavedPackets);
        if(clock_gettime(CLOCK_MONOTONIC, lastConfirmedTime) == -1) {
            fprintf(stderr, "failed to get time | %s\n", strerror(errno));
            close(sock);
            freePacketArray(packetArray);
            return EXIT_FAIL;
        }
        *resendTimes = 0;
    }
    return SUCCESS;
}

int receiveAndCheck(int sock, packetData *packetArray, int checkNumber, int *lastConfirmed, int packetNumber, 
                            int *amountOfSavedPackets, struct timespec *lastConfirmedTime, int *resendTimes, int index) {
    
    unsigned char receivedBuf[sizeof(checkHeader)];
    int receivedSize = recv(sock, receivedBuf, sizeof(checkHeader), MSG_DONTWAIT);
    if(receivedSize == -1) {
        if(errno != EAGAIN && errno != EWOULDBLOCK){
            fprintf(stderr, "recv failed | %s\n", strerror(errno));
            close(sock);
            freePacketArray(packetArray);
            return EXIT_FAIL;
        }
    }
    else if(receivedSize == sizeof(checkHeader)) {
        if(checkReturnPacket(sock, (checkHeader*)receivedBuf, checkNumber, lastConfirmed, packetNumber, packetArray,
                amountOfSavedPackets, lastConfirmedTime, resendTimes, index) == EXIT_FAIL) return EXIT_FAIL;
    }
    return SUCCESS;
}

int sendData(data *data, int packetNumber, int checkNumber, int sock) {
    packetData packetArray[AMOUNT_OF_SAVED_PACKETS] = {{0, NULL}};
    short index = 0;
    int lastConfirmed = packetNumber;
    int amountOfSavedPackets = 0;
    struct timespec lastConfirmedTime;
    int passed;
    int resendTimes = 0;
    int resendIndex;
    int lastPacket = -1;

    int sleepTime = data->timeout * US_IN_MS / FACTOR_BETWEEN_SENDS;

    if(clock_gettime(CLOCK_MONOTONIC, &lastConfirmedTime) == -1) {
        fprintf(stderr, "failed to get time | %s\n", strerror(errno));
        close(sock);
        return EXIT_FAIL;
    }


    while(lastConfirmed != lastPacket) {
        if(amountOfSavedPackets < AMOUNT_OF_SAVED_PACKETS - 1 && lastPacket == -1){
            index++;
            index %= AMOUNT_OF_SAVED_PACKETS;
            packetNumber++;
            amountOfSavedPackets++;
            if(buildAndSend(index, packetArray, &lastPacket, packetNumber, sock, data, checkNumber) == EXIT_FAIL) return EXIT_FAIL;
        }

        if(receiveAndCheck(sock, packetArray, checkNumber, &lastConfirmed, packetNumber, &amountOfSavedPackets,
                                                        &lastConfirmedTime, &resendTimes, index) == EXIT_FAIL) return EXIT_FAIL;

        if((passed = computePassedTime(&lastConfirmedTime)) == -1){
            close(sock);
            freePacketArray(packetArray);
            return EXIT_FAIL;
        }        

        if(passed > data->timeout) {
            fprintf(stderr, "connection timedout\n");
            close(sock);
            freePacketArray(packetArray);
            return EXIT_FAIL;
        }

        if(!(amountOfSavedPackets < AMOUNT_OF_SAVED_PACKETS - 1 && lastPacket == -1) && (data->timeout - passed) * US_IN_MS > sleepTime) {
            resendIndex = index - (packetNumber - (lastConfirmed + 1));
            if(resendIndex < 0) resendIndex += AMOUNT_OF_SAVED_PACKETS;
            while(true) {
                resendIndex %= AMOUNT_OF_SAVED_PACKETS;
                if(packetArray[resendIndex].packet) send(sock, packetArray[resendIndex].packet, packetArray[resendIndex].size, 0);
                if((resendIndex++) == index) break;
            }
            usleep(sleepTime);
        }
    }
    freePacketArray(packetArray);
    unsigned char confirmEnd[] = "end";
    checkHeader lastHeader = {0};
    lastHeader.controlNumber = checkNumber;
    lastHeader.dataChecksum = checksum((unsigned short*) confirmEnd, sizeof(confirmEnd));
    unsigned char message[sizeof(checkHeader) + sizeof(confirmEnd)];
    memcpy(message, &lastHeader, sizeof(checkHeader));
    memcpy(message + sizeof(checkHeader), confirmEnd, sizeof(confirmEnd));
    for(int k = 0; k < 5; k++){
        send(sock, message, sizeof(message), 0);
        usleep(sleepTime);
    }
    close(sock);
    return SUCCESS;
}

int sendApp(data *data){
    int sock = openConnection(data, data->ipType == AF_INET ? (struct sockaddr *)&data->ip4Host : (struct sockaddr *)&data->ip6Host);
    if(sock == EXIT_FAIL) return EXIT_FAIL;
    srand(time(NULL));
    int packetNumber = rand() / 2; // halve rand() to leave headroom against signed int overflow
    int checkNumber = rand();
    if(setupConnection(data->timeout, packetNumber, checkNumber, sock) == EXIT_FAIL) return EXIT_FAIL;
    int res = sendData(data, packetNumber, checkNumber, sock);

    close(sock);
    return res;
}

