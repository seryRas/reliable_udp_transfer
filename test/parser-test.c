#include "main.h"
#include "parser.c"

#include <assert.h>
#define OPTION_LEN 3
#define STRING_LEN 128
void testAllInputsServer() {
    fprintf(stdout, "Testing all inputs server\n");
    char appT[] = "-s";
    type appType = RECEIVER;
    
    char port[] = "123";
    int portInt = 123;

    char address[] = "127.0.0.1";

    char filename[] = "./test/file.test";
    char timeout[] = "500";
    int timeoutInt = 500;
    bool isHelp = true;

    char *input[] = {"program", appT, "-p", port, "-a", address, "-o", filename, "-w", timeout, "-h"};
    data inputData = {0};

    int result = parseInputs(input, sizeof(input)/sizeof(input[0]), &inputData);

    assert(result == 0);
    assert(inputData.appType == appType);
    assert(inputData.port == portInt);
    assert(!strcmp(inputData.address, address));
    assert(inputData.file != NULL);
    assert(inputData.timeout == timeoutInt);
    assert(inputData.help == isHelp);
    fprintf(stdout, "Test PASSED\n");

}


void testAllInputsClient() {
    fprintf(stdout, "Testing all inputs client\n");
    char appT[] = "-c";
    type appType = SENDER;
    
    char port[] = "123";
    int portInt = 123;

    char address[] = "127.0.0.1";

    char filename[] = "./test/file.test";
    char timeout[] = "500";
    int timeoutInt = 500;
    bool isHelp = true;

    char *input[] = {"program", appT, "-p", port, "-a", address, "-i", filename, "-w", timeout, "--help"};
    data inputData = {0};

    int result = parseInputs(input, sizeof(input)/sizeof(input[0]), &inputData);

    assert(result == 0);
    assert(inputData.appType == appType);
    assert(inputData.port == portInt);
    assert(inputData.ip4Host.sin_addr.s_addr == inet_addr(address));
    assert(inputData.file != NULL);
    assert(inputData.timeout == timeoutInt);
    assert(inputData.help == isHelp);
    assert(inputData.ipType  == AF_INET);
    fprintf(stdout, "Test PASSED\n");
}

void testIP6sockinaddr() {
    fprintf(stdout, "Testing all inputs client\n");
    char appT[] = "-c";
    
    char port[] = "123";

    char address[] = "::1";

    struct in6_addr ip6address;

    inet_pton(AF_INET6, address, &ip6address);



    char *input[] = {"program", appT, "-p", port, "-a", address};
    data inputData = {0};

    int result = parseInputs(input, sizeof(input)/sizeof(input[0]), &inputData);

    assert(result == 0);
    assert(IN6_ARE_ADDR_EQUAL(&ip6address, &inputData.ip6Host.sin6_addr));
    assert(inputData.ipType  == AF_INET6);
    fprintf(stdout, "Test PASSED\n");
}

int main() {
    testAllInputsServer();
    testAllInputsClient();
    testIP6sockinaddr();
}