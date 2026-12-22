CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -pedantic -I./src

APP := ipk-rdt
TEST_BIN := test/parser-test
SRC := src/main.c src/parser.c src/sender.c src/receiver.c
HDR := src/main.h src/parser.h src/sender.h src/receiver.h

.PHONY: all clean test

all: $(APP)

$(APP): $(SRC) $(HDR)
	$(CC) $(CFLAGS) $(SRC) -o $@ $(LDLIBS)

$(TEST_BIN): test/parser-test.c src/main.h src/parser.h src/parser.c
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

test: $(APP) $(TEST_BIN)
	./$(TEST_BIN)
	bash ./test/test_transfer.sh
	$(MAKE) clean

clean:
	rm -f $(APP) $(TEST_BIN) test/file.test test/tmp_output out1
