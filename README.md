# Mini Project 2 Collection

This repository contains three independent system programming projects, each demonstrating different aspects of operating systems, networking, and concurrent programming.

---

## 📁 Project Structure

```
├── A/          # xv6 Operating System - Virtual Memory & Demand Paging
├── B/          # C-Shark - Network Packet Sniffer
├── C/          # Office Bakery - Multithreading Simulation
└── README.md   # This file
```

---

## 🖥️ Project A: xv6 Virtual Memory with Demand Paging

### Overview
An extended implementation of the xv6 operating system (MIT's educational OS based on Unix Version 6) with **demand paging**, **page swapping**, and **FIFO page replacement** capabilities. This project demonstrates low-level memory management in an operating system kernel.

### Key Features
- **Demand Paging**: Pages are loaded into memory only when accessed (lazy loading)
- **Page Swapping**: Memory pages can be swapped to disk when physical memory is exhausted
- **FIFO Page Replacement**: First-In-First-Out algorithm for page eviction
- **Memory Statistics System Call**: `memstat()` syscall to inspect process memory state
- **Page Fault Handling**: Custom page fault handler for various memory access scenarios

### Technical Implementation
- **Virtual Memory Management**: Modified `vm.c` with swap-in/swap-out mechanisms
- **Process Memory Tracking**: Extended `proc.h` with page state tracking structures
- **Memory Statistics**: New `memstat` user program for debugging memory usage
- **Test Programs**: `lazytest` and `swaptest` for validation

### Building and Running

#### Prerequisites
- RISC-V "newlib" toolchain: https://github.com/riscv/riscv-gnu-toolchain
- QEMU compiled for `riscv64-softmmu`

#### Build Commands
```bash
cd A
make qemu          # Build and run xv6 in QEMU
```

#### Testing
```bash
# Inside xv6 shell
$ lazytest         # Test demand paging
$ swaptest         # Test page swapping
$ memstat          # Display memory statistics
```

### Key Files Modified
- [kernel/vm.c](A/kernel/vm.c) - Virtual memory management with demand paging
- [kernel/proc.h](A/kernel/proc.h) - Process structure with memory tracking
- [kernel/memstat.h](A/kernel/memstat.h) - Memory statistics structures
- [user/memstat.c](A/user/memstat.c) - User program to display memory info
- [user/lazytest.c](A/user/lazytest.c) - Demand paging test
- [user/swaptest.c](A/user/swaptest.c) - Page swapping test

### Learning Outcomes
- Understanding virtual memory implementation
- Page table management and manipulation
- OS kernel-level programming
- Memory allocation and deallocation strategies
- Page fault handling mechanisms

---

## 🦈 Project B: C-Shark - Network Packet Sniffer

### Overview
**C-Shark** is a command-line network packet sniffer and analyzer built in C using the libpcap library. It captures, stores, and analyzes network packets in real-time with support for multiple protocols and filtering options.

### Key Features
- **Live Packet Capture**: Capture packets from network interfaces in real-time
- **Protocol Analysis**: Deep packet inspection for:
  - Ethernet (MAC addresses)
  - IPv4 and IPv6
  - TCP and UDP
  - HTTP, HTTPS, DNS, FTP, SSH
  - ARP
  - ICMP
- **Packet Filtering**: Apply BPF (Berkeley Packet Filter) filters
  - Filter by protocol (HTTP, HTTPS, DNS, FTP, SSH, etc.)
  - Custom filter expressions
- **Session Management**: Store captured packets for later inspection
- **Packet Inspection**: View detailed packet information and hex dumps
- **Interactive Menu**: User-friendly CLI interface

### Architecture
The project is modularly organized:
- **main.c** - Entry point and main menu loop
- **interface.c** - Network interface enumeration and selection
- **ui.c** - User interface and menu display
- **capture.c** - Packet capture logic using libpcap
- **session.c** - Session and packet storage management
- **analyzer.c** - Protocol dissection and analysis
- **inspect.c** - Detailed packet inspection
- **utils.c** - Utility functions (hex dump, formatting)
- **cshark.h** - Header with all declarations

### Building and Running

#### Prerequisites
- GCC compiler
- libpcap development library
  ```bash
  # Ubuntu/Debian
  sudo apt-get install libpcap-dev
  
  # Fedora/RHEL
  sudo dnf install libpcap-devel
  
  # macOS
  brew install libpcap
  ```

#### Build Commands
```bash
cd B
make              # Build C-Shark
make run          # Build and run with sudo
make clean        # Clean build artifacts
```

#### Usage
```bash
sudo ./cshark     # Requires root privileges for packet capture
```

**Menu Options:**
1. Start sniffing all packets
2. Start sniffing with protocol filters
3. Inspect captured session
4. Clear session
5. Exit

### Example Output
```
╔════════════════════════════════════════════════════════════╗
║                    🦈 C-SHARK 🦈                          ║
║            Network Packet Sniffer & Analyzer              ║
╚════════════════════════════════════════════════════════════╝

[Packet #1]
├─ Ethernet: 00:11:22:33:44:55 → aa:bb:cc:dd:ee:ff (Type: IPv4)
├─ IPv4: 192.168.1.100 → 93.184.216.34 (Protocol: TCP)
├─ TCP: 54321 → 80 [SYN] (HTTP)
└─ Payload: GET / HTTP/1.1...
```

### Learning Outcomes
- Network protocol understanding (OSI/TCP-IP model)
- libpcap API and packet capture
- Binary data parsing
- Network security fundamentals
- C programming with external libraries

---

## 🥐 Project C: Office Bakery - Multithreading Simulation

### Overview
A **multithreaded simulation** of an office bakery using POSIX threads (pthreads). This project demonstrates complex synchronization between customers and chefs using mutexes, semaphores, and condition variables to handle resource constraints and prevent race conditions.

### Scenario
An office bakery operates with:
- **Maximum 25 customers** in the shop simultaneously
- **4 seats on a sofa** for waiting customers
- **4 chefs** to serve customers
- **4 ovens** for baking cakes
- **1 cash register** for payments

### Key Features
- **Thread Synchronization**: Proper use of:
  - Mutexes (for critical sections)
  - Semaphores (for resource counting)
  - Condition variables (for thread coordination)
- **Resource Management**: Limited resources (shop capacity, sofas, ovens, cash register)
- **Concurrency Control**: Prevents race conditions and deadlocks
- **Real-time Simulation**: Time-based customer arrivals
- **Detailed Logging**: Timestamped action logs for debugging

### Customer Flow
1. **Enter Shop** - Wait if shop is at capacity (25 customers)
2. **Sit on Sofa** - Wait for available sofa seat (4 seats)
3. **Get Cake** - Chef bakes cake using oven (4 ovens)
4. **Pay** - Use cash register (1 register, handled by chef)
5. **Leave** - Exit the bakery

### Technical Implementation
- **Customer Threads**: Each customer runs in a separate thread
- **Chef Threads**: 4 chef threads continuously serve customers
- **Synchronization Primitives**:
  - `sem_t shop_capacity` - Limits customers to 25
  - `sem_t sofa_seats` - Limits sofa to 4 customers
  - `sem_t ovens` - Limits baking to 4 concurrent operations
  - `sem_t cash_register` - Ensures only 1 payment at a time
  - Mutexes for protecting shared state
  - Condition variables for chef-customer coordination

### Building and Running

#### Prerequisites
- GCC with pthread support (included on most Linux systems)

#### Build Commands
```bash
cd C
make              # Build the simulation
make test         # Run with example input 1
make test2        # Run with example input 2
make clean        # Clean build artifacts
```

#### Input Format
```
<timestamp> Customer <customer_id>
<timestamp> Customer <customer_id>
...
<EOF>
```

**Example:**
```
10 Customer 1
11 Customer 2
12 Customer 3
<EOF>
```

#### Running Custom Input
```bash
./bakery < input.txt
```

### Example Output
```
10 Customer 1 entered the shop
11 Customer 2 entered the shop
12 Customer 3 entered the shop
10 Customer 1 sat on a sofa
11 Customer 2 sat on a sofa
12 Customer 3 sat on a sofa
10 Chef 1 started baking for Customer 1
11 Chef 2 started baking for Customer 2
...
```

### Key Files
- [bakery_complete.c](C/bakery_complete.c) - Full implementation
- [bakery.h](C/bakery.h) - Header with structures and declarations
- [main.c](C/main.c) - Entry point and thread creation
- [input.txt](C/input.txt) - Sample input file

### Learning Outcomes
- Multithreading with POSIX threads
- Synchronization mechanisms (mutexes, semaphores, condition variables)
- Producer-consumer problem patterns
- Resource allocation and deadlock prevention
- Concurrent programming best practices

---

## 🛠️ Development Environment

### Recommended Setup
- **OS**: Linux (Ubuntu/Debian recommended) or macOS
  - Windows users: Use WSL2 (Windows Subsystem for Linux)
- **Compiler**: GCC 9.0 or later
- **Build Tool**: GNU Make
- **Debugger**: GDB (for debugging)

### Installing Dependencies

#### Ubuntu/Debian
```bash
sudo apt-get update
sudo apt-get install build-essential libpcap-dev qemu-system-misc gcc-riscv64-unknown-elf
```

#### macOS
```bash
brew install gcc libpcap qemu riscv-gnu-toolchain
```

#### Windows (WSL2)
```bash
# First enable WSL2, then:
sudo apt-get update
sudo apt-get install build-essential libpcap-dev
```

---

## 📚 Learning Resources

### xv6 (Project A)
- [xv6 Book](https://pdos.csail.mit.edu/6.828/2020/xv6/book-riscv-rev1.pdf)
- [MIT 6.S081 Operating Systems Engineering](https://pdos.csail.mit.edu/6.828/)
- [RISC-V Specifications](https://riscv.org/technical/specifications/)

### Network Programming (Project B)
- [libpcap Programming Tutorial](https://www.tcpdump.org/pcap.html)
- [Beej's Guide to Network Programming](https://beej.us/guide/bgnet/)
- [TCP/IP Illustrated](https://en.wikipedia.org/wiki/TCP/IP_Illustrated)

### Concurrent Programming (Project C)
- [POSIX Threads Programming](https://hpc-tutorials.llnl.gov/posix/)
- [The Little Book of Semaphores](https://greenteapress.com/wp/semaphores/)
- [Operating System Concepts (Silberschatz)](https://www.os-book.com/)

---

## 🧪 Testing

### Project A (xv6)
```bash
cd A
./test_paging.sh      # Run automated tests
python3 test-xv6.py   # Python test suite
```

### Project B (C-Shark)
```bash
cd B
./test.sh             # Run basic functionality tests
```

### Project C (Bakery)
```bash
cd C
make test             # Test with 3 customers
make test2            # Test with 6 customers
```

---

## 🐛 Known Issues & Troubleshooting

### Project A
- **Issue**: QEMU fails to start
  - **Solution**: Ensure RISC-V QEMU is installed: `qemu-system-riscv64 --version`
- **Issue**: Toolchain not found
  - **Solution**: Add RISC-V toolchain to PATH

### Project B
- **Issue**: "libpcap not found"
  - **Solution**: Install libpcap-dev package
- **Issue**: "Permission denied" when capturing
  - **Solution**: Run with sudo: `sudo ./cshark`

### Project C
- **Issue**: Deadlock or hanging threads
  - **Solution**: Check input format, ensure `<EOF>` marker is present

---

## 📝 License

Individual licenses apply to each project:
- **Project A**: See [A/LICENSE](A/LICENSE) (xv6 license)
- **Project B**: MIT License (or specify your license)
- **Project C**: MIT License (or specify your license)

---

## 👥 Contributing

This is an educational project. If you find bugs or have suggestions:
1. Fork the repository
2. Create a feature branch
3. Submit a pull request with detailed description

---

## 🙏 Acknowledgments

### Project A (xv6)
- Original xv6 by MIT CSAIL PDOS Lab
- Inspired by Unix Version 6 by Dennis Ritchie and Ken Thompson
- Numerous contributors listed in [A/README](A/README)

### Project B (C-Shark)
- Built using libpcap library
- Inspired by tcpdump and Wireshark

### Project C (Bakery)
- Based on classic synchronization problems
- Inspired by Dijkstra's Dining Philosophers

---

## 📧 Contact

For questions or issues, please open a GitHub issue in this repository.

---

## 🔗 Quick Links

- [Project A README](A/README)
- [Project B Test Script](B/test.sh)
- [Project C Input Format](C/input.txt)

---

**Last Updated**: December 2025
