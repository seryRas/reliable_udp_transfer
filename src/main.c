#include "main.h"
#include "parser.h"
#include "sender.h"

unsigned short checksum(unsigned short *ptr, int nbytes) {
    long sum = 0;
    unsigned short oddbyte;
    short answer;

    while (nbytes > 1) {
        sum += *ptr++;
        nbytes -= 2;
    }
    if (nbytes == 1) {
        oddbyte = 0;
        *((unsigned char*)&oddbyte) = *(unsigned char*)ptr;
        sum += oddbyte;
    }
    sum = (sum >> 16) + (sum & 0xffff);
    sum += (sum >> 16);
    answer = (short)~sum;
    return answer;
}

int computePassedTime(struct timespec *start){
    struct timespec current;
    if(clock_gettime(CLOCK_MONOTONIC, &current) == -1){
        fprintf(stderr, "%s\n", strerror(errno));
        return -1;
    }

    long diffS = current.tv_sec - start->tv_sec;
    long diffN = current.tv_nsec - start->tv_nsec;

    if(diffN < 0){
        diffS--;
        diffN += 1000000000L;
    }

    if(diffS < 0) return -1;

    return diffS * 1000 + diffN / 1000000L;
}


int main(int argc, char *argv[]) {
    data inputs = {0};
    int result = parseInputs(argv, argc, &inputs);
    if(inputs.appType == SENDER) {
        int result = sendPackets(&inputs);
        fclose(inputs.file);
        return result;
    }
    
    return result;
}