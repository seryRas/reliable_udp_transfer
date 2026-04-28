#include "parser.h"

int getSockInAddress(data *inputData) {
    if(inputData->address[0] == '\0'){
        fprintf(stderr, "for client type of the app you must define host\n");
        return EXIT_FAILURE;
    }
    struct addrinfo hints = {.ai_socktype = SOCK_DGRAM, .ai_protocol = IPPROTO_UDP};
    struct addrinfo *res;
    int result = getaddrinfo(inputData->address, NULL, &hints, &res);
    if(result) {
        fprintf(stderr, "failed to get address from hostname | %s\n", gai_strerror(result));
        return EXIT_FAILURE;
    }
    if(res->ai_family == AF_INET) {
        memcpy(&(inputData->ip4Host), res->ai_addr, res->ai_addrlen);
        inputData->ipType = AF_INET;
        inputData->ip4Host.sin_port = htons(inputData->port);
    }
    else {
        memcpy(&(inputData->ip6Host), res->ai_addr, res->ai_addrlen);
        inputData->ipType = AF_INET6;
        inputData->ip6Host.sin6_port = htons(inputData->port);
    }
    freeaddrinfo(res);

    return EXIT_SUCCESS;
}

int parseInputs(char *inputs[], int inputAmount, data *inputData) {
    char *fail = NULL;
    for(int i = 1; i < inputAmount; i++){
        if(inputs[i][0] == '-'){
            if(strcmp(inputs[i], "--help") && strlen(inputs[i]) != 2){
                fprintf(stderr, "unknown option: %s\n", inputs[i]);
                return EXIT_FAILURE;
            }

            switch (inputs[i][1]) {
                case 's':
                    if(inputData->appType != UNDEF){
                        fprintf(stderr, "there must be only one app type definition\n");
                    }
                    inputData->appType = RECEIVER;
                    continue;
                case 'c':
                    if(inputData->appType != UNDEF){
                        fprintf(stderr, "there must be only one app type definition\n");
                    }
                    inputData->appType = SENDER;
                    continue;

                case 'p':
                    if(inputData->port != 0){
                        fprintf(stderr, "you can specify only single port\n");
                        return EXIT_FAILURE;
                    }
                    fail = NULL;
                    inputData->port = strtol(inputs[++i], &fail, 10);
                    if(*fail != '\0' || inputData->port > MAX_PORT_VALUE   || inputData->port < 0){
                        fprintf(stderr, "wrong port specification\n");
                        return EXIT_FAILURE;
                    }

                    continue;
                
                case 'a':
                    if(inputData->address[0] != '\0'){
                        fprintf(stderr, "you can specify only single address\n");
                        return EXIT_FAILURE;
                    }

                    strncpy(inputData->address, inputs[++i], MAX_HOST_LEN);
                    continue;
                
                case 'o':
                    if(inputData->appType != RECEIVER) {
                        fprintf(stderr, "Cant use '-o' with '-c' app type option\n");
                        return EXIT_FAILURE;
                    }
                    if(inputData->file != NULL) {
                        fprintf(stderr, "you can specify only single file\n");
                        return EXIT_FAILURE;
                    }

                    inputData->file = fopen(inputs[++i], "w");
                    if(inputData->file == NULL){
                        fprintf(stderr, "Failed to open file: %s\n", inputs[i]);
                        return EXIT_FAILURE;
                    }
                    continue;

                case 'i':
                    if(inputData->appType != SENDER) {
                        fprintf(stderr, "cant use '-i' with '-s' app type option");
                        return EXIT_FAILURE;
                    }
                    if(inputData->file != NULL){
                        fprintf(stderr, "you can specify only single file\n");
                        return EXIT_FAILURE;
                    }

                    inputData->file = fopen(inputs[++i], "r");
                    if(inputData->file == NULL){
                        fprintf(stderr, "Failed to open file: %s\n", inputs[i]);
                        return EXIT_FAILURE;
                    }

                    continue;
                
                case 'w':
                    if(inputData->timeout != 0) {
                        fprintf(stderr, "you can specify only one timeout\n");
                        return EXIT_FAILURE;
                    }
                    fail = NULL;
                    inputData->timeout = strtol(inputs[++i], &fail, 10) * MS_IN_SEC;
                    if(*fail != '\0' || inputData->timeout <= 0) {
                        fprintf(stderr, "wrong timeout value\n");
                        return EXIT_FAILURE;
                    }
                    continue;
                case '-':
                case 'h':
                    inputData->help = true;
            }

        }
    }

    if(inputData->port == 0){
        fprintf(stderr, "you must define a port\n");
        return EXIT_FAILURE;
    }

    if(inputData->appType == SENDER) {
        int funRes = getSockInAddress(inputData);
        if(funRes == EXIT_FAILURE) return EXIT_FAILURE;
        if(inputData->file == NULL)inputData->file = stdin;
    }

    if(inputData->appType == RECEIVER) {
        if(inputData->file == NULL)inputData->file = stdout;
        if(inputData->address[0] == '\0') strncpy(inputData->address, "::", MAX_HOST_LEN);
        else {
            int len = strlen(inputData->address);
            for(int k = 0; k < len; k++){
                if(inputData->address[k] == '.'){
                    char temp[strlen(inputData->address) + 1];
                    strcpy(temp, inputData->address);
                    sprintf(inputData->address, "::ffff:%s", temp);
                    break;
                }
                if(inputData->address[k] == ':') break;
            }
        } 



    } 

    if(inputData->timeout == 0) inputData->timeout = MS_IN_SEC;
    
    return EXIT_SUCCESS;
}