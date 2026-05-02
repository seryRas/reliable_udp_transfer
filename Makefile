CC := gcc
CFLAGS := -std=c11 -Wall -Wextra -pedantic -I./src

APP := ipk-rdt
TEST_BIN := test/parser-test
TEST_FILE := test/file.test
SRC := src/main.c src/parser.c src/sender.c src/receiver.c

.PHONY: all clean test

all: $(APP)

$(APP): $(SRC)
	$(CC) $(CFLAGS) $^ -o $@ $(LDLIBS)

test: $(TEST_BIN)

$(TEST_BIN): test/parser-test.c src/main.h src/parser.h src/parser.c
	$(CC) $(CFLAGS) $< -o $@ $(LDLIBS)

	./test/parser-test
	bash ./test/test_transfer.sh
	make clean

clean:
	rm -f $(APP) $(TEST_BIN) $(TEST_FILE)
