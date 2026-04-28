#!/bin/python
import socket
import struct
import sys
import random
import argparse

def main():
    parser = argparse.ArgumentParser(description="Mock UDP Receiver")
    parser.add_argument("-p", "--port", type=int, default=12345, help="Port to listen on")
    parser.add_argument("-d", "--drop", type=float, default=0.0, help="Probability to drop a packet (0.0 to 1.0)")
    parser.add_argument("-a", "--ack-freq", type=int, default=1, help="Respond to every N-th packet in order (based on sequence number)")
    parser.add_argument("-s", "--strict-order", action="store_true", help="Wait strictly for expected sequence number. Discard out of order.")
    parser.add_argument("-f", "--file", type=str, default=None, help="File to verify the received data against")
    args = parser.parse_args()
    
    port = args.port
    
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.bind(('0.0.0.0', port))
    
    # Prvý packet budeme čakať neobmedzene
    sock.settimeout(None)
    
    print(f"Mock receiver listening on UDP port {port}...", file=sys.stderr)
    print(f"Drop probability: {args.drop * 100}%", file=sys.stderr)
    print(f"ACK frequency: every {args.ack_freq} packet(s)", file=sys.stderr)
    if args.file:
        print(f"Will verify against file: {args.file}", file=sys.stderr)
    else:
        print("Will output received data to STDOUT", file=sys.stderr)
    if args.strict_order:
        print("Mode: Strict Order (Go-Back-N style, discarding out-of-order packets)", file=sys.stderr)
        
    print("Waiting for packets...", file=sys.stderr)
    
    initial_packet = None
    expected_packet = None
    saved_packets = {}
    
    while True:
        try:
            data, addr = sock.recvfrom(2048)
        except socket.timeout:
            print("\n[Timeout] No packets received for 2 seconds. Assuming end of transmission.", file=sys.stderr)
            break
            
        # Po prijatí prvého packetu zmeníme timeout na 2 sekundy (tým spoznáme koniec prenosu)
        if initial_packet is None:
            sock.settimeout(3.0)
            
        if len(data) >= 16: # sizeof(checkHeader) expecting 3 ints and a bool (often heavily padded)
            header = data[:16]
            # Dekódujeme 3 inty (i) a 1 int (i) pre premennú bool (v C má stdbool `bool` občas 1 bajt a padding,
            # no keď v C spravíš pridanú `bool` na koniec štruktúry k 3 intom, často ju kvôli paddingu v pamäti zarovná
            # na plný int, aby celá štruktúra mala 16 bajtov. Budeme čítať radšej s formátom 'iiii')
            # Ak si explicitne určil veľkosť, formát môže byť iný, ale 'iiii' je pre štruktúru u teba bezpečný predpoklad
            packet_number, control_number, data_checksum, is_last_packet = struct.unpack('iiii', header)
            payload = data[16:]
            
            # Bool v C sa prejaví vo väčšine prekladačov ako int (1/0), aj s paddingom
            is_last_packet = bool(is_last_packet)
            
            if initial_packet is None:
                initial_packet = packet_number
                expected_packet = initial_packet + 1
                
            try:
                text_content = payload.decode('utf-8').rstrip('\x00')
            except UnicodeDecodeError:
                text_content = f"<binárne dáta: {len(payload)} bajtov>"
            
            packet_order = packet_number - initial_packet
            
            # Strict mode checking
            if args.strict_order and packet_number != initial_packet:
                if packet_number > expected_packet:
                    print(f"[OUT OF ORDER] packet={packet_number}, expected={expected_packet} (discarded)", file=sys.stderr)
                    continue
                elif packet_number < expected_packet:
                    print(f"[DUPLICATE] packet={packet_number} (already have up to {expected_packet-1}, re-ACKing)", file=sys.stderr)
                    sock.sendto(header, addr)
                    if is_last_packet:
                        print("\n[Finished] Duplicate last packet received and ACKed. Ending transmission.", file=sys.stderr)
                        break
                    continue
            
            # Drop check AFTER strict mode deduplication so we don't 'drop' old packets
            if not is_last_packet and random.random() < args.drop:
                print(f"[DROPPED] packet={packet_number}, total_len={len(data)}, len={len(payload)} (NOT saved, waiting for retransmission)", file=sys.stderr)
                continue
                
            if packet_number != initial_packet:
                saved_packets[packet_number] = payload
                if args.strict_order and packet_number == expected_packet:
                    expected_packet += 1
            else:
                print(f"[Setup]   packet={packet_number}, total_len={len(data)}, text='{text_content}'", file=sys.stderr)
            
            # Potvrdíme, ak je to posledný paket, handshake (packet_order == 0), alebo frekvencia súhlasí
            if is_last_packet or packet_order % args.ack_freq == 0 or packet_order == 0:
                if packet_number != initial_packet:
                    print(f"[ACKing]  packet={packet_number}, control={control_number}, total_len={len(data)}, len={len(payload)}{' [LAST]' if is_last_packet else ''}", file=sys.stderr)
                sock.sendto(header, addr)
                if is_last_packet:
                    print("\n[Finished] Last packet received and ACKed. Ending transmission.", file=sys.stderr)
                    break
            else:
                print(f"[Saved]   packet={packet_number}, control={control_number}, total_len={len(data)}, len={len(payload)} (no ACK sent)", file=sys.stderr)
                
        else:
            print(f"Received malformed packet ({len(data)} bytes) from {addr}", file=sys.stderr)

    # Poskladanie a spracovanie na konci (po opustení while cyklu)
    if not saved_packets:
        print("No valid data packets to assemble.", file=sys.stderr)
        return
        
    print(f"\nAssembling {len(saved_packets)} packets...", file=sys.stderr)
    
    # Zoradíme prijaté časti podľa sekvenčného čísla
    sorted_keys = sorted(saved_packets.keys())
    full_data = b"".join(saved_packets[k] for k in sorted_keys)
    
    if args.file:
        try:
            with open(args.file, 'rb') as f:
                target_data = f.read()
            if full_data == target_data:
                print(f"SUCCESS: Assembled file matches '{args.file}' perfectly! (Size: {len(full_data)} bytes)", file=sys.stderr)
            else:
                print(f"FAIL: Assembled data does NOT match '{args.file}'!", file=sys.stderr)
                print(f"Received size: {len(full_data)} | Expected size: {len(target_data)}", file=sys.stderr)
        except Exception as e:
            print(f"Failed to read file '{args.file}': {e}", file=sys.stderr)
    else:
        # Vypíš len prijaté binárne dáta priamo na STDOUT (bez oddeľovačov)
        sys.stdout.buffer.write(full_data)
        sys.stdout.flush()

if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nExiting...", file=sys.stderr)
        sys.exit(0)
