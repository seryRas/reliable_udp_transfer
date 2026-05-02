## Implemented features

- **UDP-based reliable transfer** — custom protocol on top of UDP providing reliability
- **handshake** — sender initiates a connection with a handshake
- **sliding window** — unacknowledged packets are kept in memory and retransmitted on timeout
- **data integrity check** — each packet carries a checksum

---
## Known limitations

- **platform:** works on Linux only. Not expected to work on macOS or Windows.
---