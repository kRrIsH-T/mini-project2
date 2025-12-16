#!/bin/bash

# Test script for C-Shark
# This will test cshark with localhost interface and generate traffic

echo "=== C-Shark Test Script ==="
echo ""

# Check if running as root
if [ "$EUID" -ne 0 ]; then 
    echo "ERROR: This script needs sudo to capture packets"
    echo "Please run: sudo bash test_cshark.sh"
    exit 1
fi

# Find the loopback interface number
echo "Step 1: Finding loopback interface..."
INTERFACE_LIST=$(mktemp)
./cshark <<EOF > "$INTERFACE_LIST" 2>&1 &
EOF
sleep 1
pkill -9 cshark 2>/dev/null

# We'll use interface 7 (lo) based on your system
LO_INTERFACE=7

echo "Step 2: Starting C-Shark in background to capture on loopback (lo)..."
# Create a named pipe for input
FIFO=$(mktemp -u)
mkfifo "$FIFO"

# Start cshark with automated input (select lo interface, start sniffing all packets)
(
    echo "$LO_INTERFACE"  # Select lo interface
    sleep 2
    echo "1"              # Start sniffing all packets
    sleep 10             # Capture for 10 seconds
    echo ""              # This will be interrupted by Ctrl+C
) > "$FIFO" &
INPUT_PID=$!

sudo ./cshark < "$FIFO" > test_output.txt 2>&1 &
CSHARK_PID=$!

sleep 3

echo "Step 3: Generating test traffic on loopback interface..."

# Generate various types of traffic
echo "  - Generating TCP traffic (HTTP simulation)..."
python3 -c "
import socket
import time
# Create a simple HTTP server simulation
s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
s.bind(('127.0.0.1', 8888))
s.listen(1)
" &
SERVER_PID=$!
sleep 1

# Connect to it
python3 -c "
import socket
try:
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.connect(('127.0.0.1', 8888))
    s.send(b'GET / HTTP/1.1\r\nHost: localhost\r\n\r\n')
    s.close()
except:
    pass
" 2>/dev/null

echo "  - Generating UDP traffic (DNS simulation)..."
python3 -c "
import socket
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.sendto(b'DNS QUERY TEST', ('127.0.0.1', 5353))
s.close()
" 2>/dev/null

echo "  - Generating ICMP traffic (ping)..."
ping -c 3 127.0.0.1 >/dev/null 2>&1 &

sleep 5

echo "Step 4: Stopping capture (sending Ctrl+C to cshark)..."
kill -INT $CSHARK_PID 2>/dev/null
sleep 2

# Try to gracefully exit
kill $CSHARK_PID 2>/dev/null
kill $INPUT_PID 2>/dev/null
kill $SERVER_PID 2>/dev/null
sleep 1
pkill -9 cshark 2>/dev/null

rm -f "$FIFO"

echo ""
echo "=== Test Results ==="
echo ""

if [ -f test_output.txt ]; then
    echo "Captured output:"
    echo "----------------"
    cat test_output.txt
    echo "----------------"
    echo ""
    
    # Check for key features
    echo "Verification:"
    echo ""
    
    if grep -q "C-Shark" test_output.txt; then
        echo "✅ Program started successfully"
    else
        echo "❌ Program did not start"
    fi
    
    if grep -q "Packet #" test_output.txt; then
        echo "✅ Packets were captured"
        PACKET_COUNT=$(grep -c "Packet #" test_output.txt)
        echo "   Captured $PACKET_COUNT packets"
    else
        echo "❌ No packets captured"
    fi
    
    if grep -q "L2 (Ethernet)" test_output.txt; then
        echo "✅ Layer 2 (Ethernet) parsing working"
    else
        echo "⚠️  No Layer 2 parsing detected"
    fi
    
    if grep -q "L3 (IPv4)" test_output.txt || grep -q "L3 (IPv6)" test_output.txt; then
        echo "✅ Layer 3 (IP) parsing working"
    else
        echo "⚠️  No Layer 3 parsing detected"
    fi
    
    if grep -q "L4 (TCP)" test_output.txt || grep -q "L4 (UDP)" test_output.txt; then
        echo "✅ Layer 4 (TCP/UDP) parsing working"
    else
        echo "⚠️  No Layer 4 parsing detected"
    fi
    
    if grep -q "L7 (Payload)" test_output.txt; then
        echo "✅ Layer 7 (Payload) parsing working"
    else
        echo "⚠️  No Layer 7 parsing detected"
    fi
    
    echo ""
    echo "Test output saved to: test_output.txt"
else
    echo "❌ No output file generated"
fi

echo ""
echo "=== Test Complete ==="