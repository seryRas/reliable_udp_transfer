#include "main.h"
#include "parser.h"
#include "sender.h"
#include "receiver.h"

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

void printHelp() {
    fprintf(stdout, "-h or --help writes usage instructions to stdout and terminates with exit code 0.\n\
                    -s starts the receiving side of the application.\n\
                    -c starts the sending side of the application\n.\
                    Exactly one of -c or -s MUST be specified.\n\
                    -p PORT specifies the UDP port number.\n\
                    -a ADDRESS in server mode specifies the local bind address. If omitted, the server listens on all suitable local addresses.\n\
                    -a HOST in client mode specifies the destination hostname or IPv4/IPv6 address. If a hostname resolves to multiple addresses, the implementation MUST attempt at least one of them.\n\
                    -i INPUT specifies the input file to send. If omitted or if INPUT is -, the client reads from stdin.\n\
                    -o OUTPUT specifies the output file to create or overwrite. If omitted or if OUTPUT is -, the server writes the received data to stdout.\n\
                    -w TIMEOUT specifies a positive timeout in whole seconds. If omitted, the value 1 is used.\n\
                    All arguments can be given in any order.\n");
}


int main(int argc, char *argv[]) {
    data inputs = {0};
    int result = parseInputs(argv, argc, &inputs);
    if (result == EXIT_FAIL) return EXIT_FAILURE;
    if(inputs.help) {
        printHelp();
        return SUCCESS;
    }
    if(inputs.appType == SENDER) {
        int result = sendApp(&inputs);
        fclose(inputs.file);
        if(result == EXIT_FAIL) return EXIT_FAILURE;

        return SUCCESS;
    }
    else {
        int result = receive(&inputs);
        fclose(inputs.file);
        if(result == EXIT_FAIL) return EXIT_FAILURE;

        return SUCCESS;
    }
}