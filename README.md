# ipk-rdt

A C11 implementation of a custom UDP-based reliable file transfer CLI (`ipk-rdt`), developed as a course project for IPK (Computer Communications and Networks) at FIT VUT.

It transfers arbitrary binary or text streams between a sender and receiver over UDP using a session handshake, Go-Back-N–style sliding window with retransmissions, 16-bit Internet checksum verification, and dual-stack IPv4/IPv6 support.

## How it works

### Packet format

Every UDP datagram starts with a `checkHeader` struct (`src/main.h`), followed by optional payload bytes up to a 1200-byte total datagram cap (`MAX_MESSAGE_LEN = 1200 - sizeof(checkHeader)`):

- `packetNumber`: sequence number initialized to a random non-negative value (`rand() / 2`) at handshake and incremented by 1 per data packet.
- `controlNumber`: random per-session identifier used to filter out stray datagrams.
- `dataChecksum`: 16-bit one's complement Internet checksum (RFC 1071) computed over the payload for data/control packets, or over the header (with `dataChecksum = 0`) for ACK packets.
- `last`: boolean flag marking the final data packet (set when fewer than `MAX_MESSAGE_LEN` bytes are read from the input stream).

### Protocol flow

1. **Handshake:** The sender sends `checkHeader` + `"ahoj\0"` with the initial `packetNumber` and `controlNumber`, retrying at intervals of `timeout / 100` until an ACK header arrives or `timeout` elapses. The receiver validates the handshake, connects its UDP socket to the sender's address, and replies with an ACK.
2. **Sliding window transfer:** The sender maintains a 30-slot ring buffer allowing up to 29 unacknowledged packets in flight. When the window is full or the final packet has been sent, unacknowledged packets from `lastConfirmed + 1` onward are retransmitted every `timeout / 100`. The receiver accepts packets strictly in order (`lastReceived + 1`), verifies `controlNumber` and `dataChecksum`, writes payload bytes directly to the output stream, and replies with an ACK (also re-ACKing duplicates of `lastReceived`).
3. **Teardown:** Once the final packet is acknowledged, the sender transmits a termination packet (`checkHeader` + `"end\0"`) 5 times spaced by `timeout / 100`. After receiving the final data packet, the receiver waits up to `timeout` for `"end"` (re-sending the final ACK if needed) before exiting.
4. **Dual-stack receiver:** Server mode opens a single `AF_INET6` UDP socket with `IPV6_V6ONLY` disabled (`0`). When `-a` is omitted, it binds to `::` (accepting both IPv4 and IPv6); IPv4 bind addresses are mapped to `::ffff:<addr>`.

## Prerequisites & build

- Linux
- `gcc` (C11) and `make`
- `bash`, `dd`, and `cmp` (for running the transfer test script)

Build the binary from the repository root:

```bash
make
```

This produces `./ipk-rdt`. Remove build artifacts with:

```bash
make clean
```

## Usage

```bash
./ipk-rdt (-s | -c) -p PORT [-a ADDRESS] [-i INPUT | -o OUTPUT] [-w TIMEOUT]
./ipk-rdt (-h | --help)
```

| Option | Description |
|---|---|
| `-h`, `--help` | Print usage instructions to stdout and exit with code 0 |
| `-s` | Run in receiver (server) mode |
| `-c` | Run in sender (client) mode |
| `-p PORT` | UDP port number (`1`–`65535`) |
| `-a ADDRESS` | Receiver: local IPv4/IPv6 bind address (default: all interfaces). Sender: required destination hostname or IPv4/IPv6 address |
| `-i INPUT` | Sender only: input file path (`-` or omitted reads from `stdin`) |
| `-o OUTPUT` | Receiver only: output file path (`-` or omitted writes to `stdout`) |
| `-w TIMEOUT` | Positive timeout in whole seconds (default: `1`) |

Exactly one of `-s` or `-c` must be given; options can be passed in any order.

### Examples

Transfer a file over IPv4 loopback:

```bash
# Terminal 1 (receiver)
./ipk-rdt -s -p 12345 -o received.bin -w 5

# Terminal 2 (sender)
./ipk-rdt -c -p 12345 -a 127.0.0.1 -i input.bin -w 5
```

Transfer via `stdin` / `stdout` over IPv6 loopback:

```bash
# Terminal 1 (receiver)
./ipk-rdt -s -p 12345 -a ::1 -o - -w 5 > received.txt

# Terminal 2 (sender)
echo "hello over udp" | ./ipk-rdt -c -p 12345 -a ::1 -i - -w 5
```

## Testing

Run both the C unit tests and the end-to-end transfer script:

```bash
make test
```

- `test/parser-test.c`: unit tests (35 assertions) covering CLI option parsing, IPv4/IPv6 address resolution, `stdin`/`stdout` flags, default timeout, and invalid or conflicting arguments.
- `test/test_transfer.sh`: end-to-end loopback tests checking exit codes and byte-for-byte identity (`cmp`) for small text, 100 KB and 1 MB binary files, `stdin`/`stdout` transfers (small and 50 KB), a 1460-byte payload, and an empty file.

## Design decisions & limitations

- **Linux-only:** Targets Linux (`_GNU_SOURCE`, `clock_gettime`, `poll`, `usleep`, and dual-stack `IPV6_V6ONLY` socket behavior); not intended for macOS or Windows.
- **Native struct wire format:** `checkHeader` is transmitted directly in host byte order and compiler struct layout, so sender and receiver are expected to share the same ABI/endianness.
- **No out-of-order receive buffer:** The receiver drops packets whose sequence number is not `lastReceived + 1`, relying on sender Go-Back-N retransmissions.
- **Loopback test coverage:** `test/test_transfer.sh` validates transfer correctness over `127.0.0.1` without simulated packet loss, delay, or reordering.

## References

- [RFC 1071 – Computing the Internet Checksum](https://www.rfc-editor.org/rfc/rfc1071)
- [RFC 768 – User Datagram Protocol](https://www.rfc-editor.org/rfc/rfc768)

## License

Licensed under the GNU General Public License v3.0. See [LICENSE](LICENSE).
