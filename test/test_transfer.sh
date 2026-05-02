#!/usr/bin/env bash

# Configuration
PORT=12345
HOST="127.0.0.1"
CMD="../ipk-rdt"
TIMEOUT=5

# Colors for output
GREEN='\033[0;32m'
RED='\033[0;31m'
NC='\033[0m' # No Color

echo "======================================"
echo "    IPK_RDT Transfer Tests            "
echo "======================================"

# Ensure we are in test directory and ipk-rdt is built
cd "$(dirname "$0")"
make -C .. > /dev/null

if [ ! -f "$CMD" ]; then
    echo -e "${RED}Error: ipk-rdt executable not found at $CMD${NC}"
    exit 1
fi

# Utility function to run a single test case
# args: test_name input_file output_file use_stdin_stdout data_generator_cmd
run_test() {
    local test_name=$1
    local in_file=$2
    local out_file=$3
    local use_stdio=$4
    local gen_cmd=$5

    echo -n "Test: $test_name ... "

    # Generate test data
    eval "$gen_cmd"

    # Verify input file was actually created
    if [ ! -f "$in_file" ]; then
        echo -e "${RED}FAILED${NC} (input file not created by generator)"
        return
    fi

    local in_size
    in_size=$(wc -c < "$in_file")

    local start_time
    start_time=$(date +%s%N | cut -b1-13)

    if [ "$use_stdio" = "yes" ]; then
        $CMD -s -p $PORT -o - -w $TIMEOUT > "$out_file" 2>/dev/null &
        local RCV_PID=$!
        sleep 0.5
        $CMD -c -p $PORT -a $HOST -i - -w $TIMEOUT < "$in_file" > /dev/null 2>&1
    else
        $CMD -s -p $PORT -o "$out_file" -w $TIMEOUT > /dev/null 2>&1 &
        local RCV_PID=$!
        sleep 0.5
        $CMD -c -p $PORT -a $HOST -i "$in_file" -w $TIMEOUT > /dev/null 2>&1
    fi

    local SENDER_EXIT=$?

    local end_time
    end_time=$(date +%s%N | cut -b1-13)
    local elapsed=$((end_time - start_time))

    # Wait for receiver with a hard timeout — kill it if it hangs
    local waited=0
    while kill -0 $RCV_PID 2>/dev/null; do
        if [ $waited -ge $((TIMEOUT + 2)) ]; then
            kill $RCV_PID 2>/dev/null
            break
        fi
        sleep 1
        waited=$((waited + 1))
    done
    wait $RCV_PID 2>/dev/null
    local RCV_EXIT=$?

    # Check exit codes first
    if [ $SENDER_EXIT -ne 0 ] || [ $RCV_EXIT -ne 0 ]; then
        echo -e "${RED}FAILED${NC} (exit codes: sender=$SENDER_EXIT receiver=$RCV_EXIT, elapsed=${elapsed}ms)"
        rm -f "$in_file" "$out_file"
        return
    fi

    # Check output file exists
    if [ ! -f "$out_file" ]; then
        echo -e "${RED}FAILED${NC} (output file not created, elapsed=${elapsed}ms)"
        rm -f "$in_file" "$out_file"
        return
    fi

    local out_size
    out_size=$(wc -c < "$out_file")

    # Explicitly catch the case where both files are empty but input shouldn't be
    if [ "$in_size" -gt 0 ] && [ "$out_size" -eq 0 ]; then
        echo -e "${RED}FAILED${NC} (output file is empty, input was ${in_size}B, elapsed=${elapsed}ms)"
        rm -f "$in_file" "$out_file"
        return
    fi

    # Compare files
    if cmp -s "$in_file" "$out_file"; then
        echo -e "${GREEN}PASSED${NC} (${in_size}B transferred, elapsed=${elapsed}ms)"
    else
        echo -e "${RED}FAILED${NC} (files differ: input=${in_size}B output=${out_size}B, elapsed=${elapsed}ms)"
    fi

    # Cleanup
    rm -f "$in_file" "$out_file"
}

# 1. Very small data (few bytes) - Using files
run_test "Small Data (Files)" "in.bin" "out.bin" "no" "echo 'Hello IPK RDT!' > in.bin"

# 2. Medium data (100 KB) - Using files
run_test "Medium Data (100KB, Files)" "in.bin" "out.bin" "no" "dd if=/dev/urandom of=in.bin bs=1K count=100 2>/dev/null"

# 3. Large data (1 MB) - Using files
run_test "Large Data (1MB, Files)" "in.bin" "out.bin" "no" "dd if=/dev/urandom of=in.bin bs=1K count=1000 2>/dev/null"

# 4. Small data - Using stdin / stdout
run_test "Small Data (STDIN/STDOUT)" "in.bin" "out.bin" "yes" "echo 'Testing STDIN and STDOUT transfer' > in.bin"

# 5. Medium data (50 KB) - Using stdin / stdout
run_test "Medium Data (50KB, STDIN/STDOUT)" "in.bin" "out.bin" "yes" "dd if=/dev/urandom of=in.bin bs=1K count=50 2>/dev/null"

# 6. Exact MTU size boundary (assuming ~1400-1500 bytes payload)
run_test "MTU Boundary (1460 bytes)" "in.bin" "out.bin" "no" "dd if=/dev/urandom of=in.bin bs=1460 count=1 2>/dev/null"

# 7. Empty file
run_test "Empty File" "in.bin" "out.bin" "no" "touch in.bin"

echo "======================================"
echo "    Tests Finished                    "
echo "======================================"