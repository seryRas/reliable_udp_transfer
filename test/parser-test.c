#include "main.h"
#include "parser.c"

static int tests_run = 0;
static int tests_failed = 0;

#define EXPECT(expr) do { \
    tests_run++; \
    if (!(expr)) { \
        fprintf(stderr, "FAIL: %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        tests_failed++; \
    } \
} while (0)

#define ASSERT_RET(expr) do { \
    tests_run++; \
    if (!(expr)) { \
        fprintf(stderr, "FAIL: %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        tests_failed++; \
        return; \
    } \
} while (0)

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
    int timeoutInt = 500000;
    bool isHelp = true;

    char *input[] = {"program", appT, "-p", port, "-a", address, "-o", filename, "-w", timeout, "-h"};
    data inputData = {0};

    int result = parseInputs(input, sizeof(input)/sizeof(input[0]), &inputData);

    ASSERT_RET(result == 0);
    ASSERT_RET(inputData.appType == appType);
    ASSERT_RET(inputData.port == portInt);
    ASSERT_RET(!strcmp(inputData.address, address));
    ASSERT_RET(inputData.file != NULL);
    ASSERT_RET(inputData.timeout == timeoutInt);
    ASSERT_RET(inputData.help == isHelp);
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
    int timeoutInt = 500000;
    bool isHelp = false;

    char *input[] = {"program", appT, "-p", port, "-a", address, "-i", filename, "-w", timeout};
    data inputData = {0};

    int result = parseInputs(input, sizeof(input)/sizeof(input[0]), &inputData);

    ASSERT_RET(result == 0);
    ASSERT_RET(inputData.appType == appType);
    ASSERT_RET(inputData.port == portInt);
    ASSERT_RET(inputData.file != NULL);
    ASSERT_RET(inputData.timeout == timeoutInt);
    ASSERT_RET(inputData.help == isHelp);
    struct in_addr expected4;
    inet_pton(AF_INET, address, &expected4);
    if(inputData.ipType == AF_INET) {
        ASSERT_RET(memcmp(&inputData.ip4Host.sin_addr, &expected4, sizeof(struct in_addr)) == 0);
    } else {
        struct in6_addr mapped6;
        inet_pton(AF_INET6, "::ffff:127.0.0.1", &mapped6);
        ASSERT_RET(IN6_ARE_ADDR_EQUAL(&mapped6, &inputData.ip6Host.sin6_addr));
    }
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

    ASSERT_RET(result == 0);
    ASSERT_RET(IN6_ARE_ADDR_EQUAL(&ip6address, &inputData.ip6Host.sin6_addr));
    ASSERT_RET(inputData.ipType  == AF_INET6);
    fprintf(stdout, "Test PASSED\n");
}

void testHelpOnly() {
    fprintf(stdout, "Testing help only\n");
    char *input[] = {"program", "--help"};
    data inputData = {0};

    int result = parseInputs(input, sizeof(input)/sizeof(input[0]), &inputData);
    ASSERT_RET(result == 0);
    ASSERT_RET(inputData.help == true);
    fprintf(stdout, "Test PASSED\n");
}

void testMissingPort() {
    fprintf(stdout, "Testing missing port (should fail)\n");
    char *input[] = {"program", "-c", "-i", "-"};
    data inputData = {0};

    int result = parseInputs(input, sizeof(input)/sizeof(input[0]), &inputData);
    ASSERT_RET(result == EXIT_FAIL);
    fprintf(stdout, "Test PASSED\n");
}

void testDuplicatePort() {
    fprintf(stdout, "Testing duplicate port (should fail)\n");
    char *input[] = {"program", "-p", "123", "-p", "456"};
    data inputData = {0};

    int result = parseInputs(input, sizeof(input)/sizeof(input[0]), &inputData);
    ASSERT_RET(result == EXIT_FAIL);
    fprintf(stdout, "Test PASSED\n");
}

void testInvalidPortValues() {
    fprintf(stdout, "Testing invalid port values (too large / negative)\n");
    char *input1[] = {"program", "-p", "70000", "-s", "-o", "-"};
    char *input2[] = {"program", "-p", "-1", "-s", "-o", "-"};
    data inputData = {0};

    ASSERT_RET(parseInputs(input1, sizeof(input1)/sizeof(input1[0]), &inputData) == EXIT_FAIL);
    ASSERT_RET(parseInputs(input2, sizeof(input2)/sizeof(input2[0]), &inputData) == EXIT_FAIL);
    fprintf(stdout, "Test PASSED\n");
}

void testDuplicateTimeoutAndInvalidZero() {
    fprintf(stdout, "Testing duplicate timeout and zero timeout (should fail)\n");
    char *input1[] = {"program", "-p", "123", "-w", "1", "-w", "2", "-s", "-o", "-"};
    char *input2[] = {"program", "-p", "123", "-w", "0", "-s", "-o", "-"};
    data inputData = {0};

    ASSERT_RET(parseInputs(input1, sizeof(input1)/sizeof(input1[0]), &inputData) == EXIT_FAIL);
    ASSERT_RET(parseInputs(input2, sizeof(input2)/sizeof(input2[0]), &inputData) == EXIT_FAIL);
    fprintf(stdout, "Test PASSED\n");
}

void testUnknownOption() {
    fprintf(stdout, "Testing unknown option (should fail)\n");
    char *input[] = {"program", "-x"};
    data inputData = {0};

    int result = parseInputs(input, sizeof(input)/sizeof(input[0]), &inputData);
    ASSERT_RET(result == EXIT_FAIL);
    fprintf(stdout, "Test PASSED\n");
}

void testWrongPairings() {
    fprintf(stdout, "Testing wrong option pairings (should fail)\n");
    char *input1[] = {"program", "-c", "-o", "out", "-p", "123"};
    char *input2[] = {"program", "-s", "-i", "in", "-p", "123"};
    data inputData = {0};

    ASSERT_RET(parseInputs(input1, sizeof(input1)/sizeof(input1[0]), &inputData) == EXIT_FAIL);
    ASSERT_RET(parseInputs(input2, sizeof(input2)/sizeof(input2[0]), &inputData) == EXIT_FAIL);
    fprintf(stdout, "Test PASSED\n");
}

void testStdinStdoutFlagsAndDefaultTimeout() {
    fprintf(stdout, "Testing -i - and -o - flags and default timeout\n");
    char *input1[] = {"program", "-c", "-p", "123", "-a", "127.0.0.1", "-i", "-"};
    char *input2[] = {"program", "-s", "-p", "123", "-o", "-"};
    char *input3[] = {"program", "-s", "-p", "123", "-o", "./test/tmp_output"};
    data inputData = {0};

    ASSERT_RET(parseInputs(input1, sizeof(input1)/sizeof(input1[0]), &inputData) == 0);
    ASSERT_RET(inputData.file == stdin);
    if(inputData.file && inputData.file != stdin && inputData.file != stdout) fclose(inputData.file);

    memset(&inputData, 0, sizeof(data));
    ASSERT_RET(parseInputs(input2, sizeof(input2)/sizeof(input2[0]), &inputData) == 0);
    ASSERT_RET(inputData.file == stdout);
    if(inputData.file && inputData.file != stdin && inputData.file != stdout) fclose(inputData.file);

    memset(&inputData, 0, sizeof(data));
    ASSERT_RET(parseInputs(input3, sizeof(input3)/sizeof(input3[0]), &inputData) == 0);
    ASSERT_RET(inputData.timeout == MS_IN_SEC);
    if(inputData.file && inputData.file != stdin && inputData.file != stdout) {
        fclose(inputData.file);
        remove("./test/tmp_output");
    }

    fprintf(stdout, "Test PASSED\n");
}

void testDuplicateFileFlag() {
    fprintf(stdout, "Testing duplicate file flag (should fail)\n");
    char *input[] = {"program", "-s", "-o", "out1", "-o", "out2", "-p", "123"};
    data inputData = {0};

    int result = parseInputs(input, sizeof(input)/sizeof(input[0]), &inputData);
    ASSERT_RET(result == EXIT_FAIL);
    fprintf(stdout, "Test PASSED\n");
}

int main() {
    testAllInputsServer();
    testAllInputsClient();
    testIP6sockinaddr();
    testHelpOnly();
    testDuplicatePort();
    testMissingPort();
    testInvalidPortValues();
    testDuplicateTimeoutAndInvalidZero();
    testUnknownOption();
    testWrongPairings();
    testStdinStdoutFlagsAndDefaultTimeout();
    testDuplicateFileFlag();
    
    if (tests_failed == 0) fprintf(stdout, "All tests passed (assertions run=%d)\n", tests_run);
    else fprintf(stderr, "Tests finished: failures=%d, assertions run=%d\n", tests_failed, tests_run);
    return tests_failed != 0;
}