# Custom Communication Protocol for Raspberry Pi Pico

This project implements a custom binary communication protocol for the Raspberry Pi Pico, enabling bidirectional data exchange with a PC over USB Serial. The protocol features a packet-based structure with XOR checksums for error detection, designed for simplicity and educational use. The implementation includes C firmware for the Pico (`protocol.c`, `protocol.h`), a Python client (`custom_protocol.py`), and a test suite (`custom_protocol_test.py`) to validate functionality.

---

## Table of Contents
1. [Project Overview](#project-overview)
2. [Protocol Specification](#protocol-specification)
3. [Implementation Details](#implementation-details)
4. [Code Snippets and Explanations](#code-snippets-and-explanations)
5. [Usage Guide](#usage-guide)
6. [Testing Methodology](#testing-methodology)
7. [Design Choices and Rationale](#design-choices-and-rationale)
8. [Challenges and Solutions](#challenges-and-solutions)
9. [Dependencies and Resources](#dependencies-and-resources)
10. [Setup Instructions](#setup-instructions)
11. [Output Screenshots](#output-screenshots)
12. [Future Improvements](#future-improvements)
13. [Conclusion](#conclusion)

---

## Project Overview

This project fulfills Worksheet 2’s requirements to design and implement a custom communication protocol for the Raspberry Pi Pico. It supports communication with a PC via USB Serial, using PySerial on the Python side. The protocol handles payloads up to 256 bytes, with a practical limit of 64 bytes in the main loop, and includes error checking. The Pico acts as an echo server, while the PC client sends messages and receives responses.

---

## Protocol Specification

### Purpose
The protocol enables reliable data transfer between a Pico and a PC, focusing on simplicity, error detection, and bidirectional communication for educational demonstration.

### Packet Structure
#### Data Packet
| Field       | Size (Bytes) | Description                              |
|-------------|--------------|------------------------------------------|
| Header      | 1            | `0xAA` marks the packet start            |
| Length      | 1            | Payload size (0–256 bytes)               |
| Payload     | 0–256        | Variable-length data                     |
| Checksum    | 1            | XOR of header, length, and payload bytes |

- **Header:** A fixed byte (`0xAA`) for synchronization.
- **Length:** A single byte, limiting payload to 256 bytes.
- **Payload:** Flexible content (e.g., text or binary).
- **Checksum:** Ensures data integrity via XOR.

### Transmission Method
- **Medium:** USB Serial (CDC).
- **Baud Rate:** 9600 bps, adjustable in Python.
- **Flow:** Bidirectional; Pico echoes with "Pico got: " prefix.

### Inspirations
- **UART:** Header-length-payload-checksum mimics UART framing.
- **Minimalism:** Avoids complex features like ACKs for simplicity.

---

## Implementation Details

### Pico Firmware
- **Files:** `protocol.c`, `protocol.h`
- **Language:** C with Pico SDK.
- **Structure:** Initializes USB Serial, runs a test suite, then enters an echo loop.

### PC Client
- **File:** `custom_protocol.py`
- **Language:** Python 3 with PySerial.
- **Structure:** `CustomProtocol` class for connection, sending, and receiving.

### Test Suite
- **File:** `custom_protocol_test.py`
- **Purpose:** Validates protocol behavior with automated tests.

---

## Code Snippets and Explanations

### 1. Pico: Packet Sending (`protocol_send`)
```c
int protocol_send(int connectionHandle, const void* data, int dataSize) {
    if (dataSize > MAX_PACKET_SIZE || dataSize <= 0) {
        return -1;
    }

    Packet packet;
    packet.header = HEADER_BYTE;
    packet.length = (uint8_t)dataSize;
    memcpy(packet.data, data, dataSize);
    packet.checksum = calculate_checksum(&packet);

    uint8_t buffer[MAX_PACKET_SIZE + 3];
    buffer[0] = packet.header;
    buffer[1] = packet.length;
    memcpy(buffer + 2, packet.data, packet.length);
    buffer[2 + packet.length] = packet.checksum;

    for (int i = 0; i < packet.length + 3; i++) {
        putchar_raw(buffer[i]);
    }

    return dataSize;
}
```
- **Purpose:** Constructs and sends a packet over USB Serial.
- **Details:**
      - Checks payload size against ``MAX_PACKET_SIZE`` (256).
      - Builds a packet with header (``0xAA``), length, data, and checksum.
      - Uses a buffer for efficiency, though sent byte-by-byte due to Pico SDK limitations.
- **Significance:** Core to the protocol’s transmission, ensuring data is formatted correctly.

### 2. Pico: Packet Receiving (`protocol_receive`)
```c
int protocol_receive(int connectionHandle, void* buffer, int bufferSize) {
    if (bufferSize <= 0) {
        return -1;
    }

    Packet packet;
    packet.header = getchar_timeout_us(5000000);
    if (packet.header != HEADER_BYTE) {
        return -1;
    }

    packet.length = getchar_timeout_us(5000000);
    if (packet.length > MAX_PACKET_SIZE || packet.length > bufferSize) {
        return -1;
    }

    for (int i = 0; i < packet.length; i++) {
        packet.data[i] = getchar_timeout_us(5000000);
    }
    packet.checksum = getchar_timeout_us(5000000);

    if (calculate_checksum(&packet) != packet.checksum) {
        return -1;
    }

    memcpy(buffer, packet.data, packet.length);
    return packet.length;
}
```
- **Purpose:** Receives and validates incoming packets.
- **Details:**
      - Uses 5-second timeouts to avoid hangs.
      - Validates header (`0xAA`), length, and checksum.
      - Copies payload to the provided buffer if valid.
- **Significance:** Ensures reliable data reception with error detection.

### 3.Python: Sending Data (`send`)
```c
def send(self, data):
    print(f"Sending data: {data}")
    if not self.serial or not self.serial.is_open:
        print("Serial port not open!")
        return False
    
    packet = bytearray([self.HEADER_BYTE, len(data)]) + data
    checksum = self._calculate_checksum(data, len(data))
    packet.append(checksum)
    
    self.serial.write(packet)
    print("Data sent successfully")
    return True
```
- **Purpose:** Sends a packet to the Pico.
- **Details:**
      - Constructs a packet with header (`0xAA`), length, payload, and checksum.
      - Writes the entire packet at once using PySerial’s `write()`.
- **Significance:** Efficiently transmits data, leveraging Python’s buffered I/O.

### 4. Python: Receiving Data (`receive`)
```c
def receive(self, buffer_size):
    print("Attempting to receive data...")
    if not self.serial or not self.serial.is_open:
        print("Serial port not open!")
        return None
    
    packet = self.serial.read(2)
    if len(packet) != 2 or packet[0] != self.HEADER_BYTE:
        print("Invalid or no header received")
        return None
    
    length = packet[1]
    if length > buffer_size:
        print(f"Length {length} exceeds buffer size {buffer_size}")
        return None
    
    data = self.serial.read(length)
    checksum = self.serial.read(1)[0]
    
    if self._calculate_checksum(data, length) != checksum:
        print("Checksum mismatch!")
        return None
    
    print(f"Received data: {data}")
    return data
```
- **Purpose:** Receives and validates packets from the Pico.
- **Details:**
      - Reads header and length together, then payload and checksum.
      - Returns `None` on errors (e.g., invalid header, checksum mismatch).
- **Significance:** Robustly handles incoming data with error checking.

### 5. Pico: Echo Loop (`main`)
```c
while (1) {
    bytes_received = protocol_receive(conn, buffer, sizeof(buffer));
    if (bytes_received > 0) {
        if (bytes_received < sizeof(buffer)) {
            buffer[bytes_received] = '\0';
        } else {
            buffer[sizeof(buffer) - 1] = '\0';
        }
        char response[64];
        snprintf(response, sizeof(response), "Pico got: %s", buffer);
        protocol_send(conn, response, strlen(response) + 1);
    }
}
```
- **Purpose:** Implements the echo server behavior.
- **Details:**
      - Uses a 64-byte buffer, null-terminates for safety.
      - Prepends "Pico got: " to the received data and sends it back.
- **Significance:** Demonstrates bidirectional communication.

## Usage Guide
### Prerequisites
- Raspberry Pi Pico with USB cable.
- PC with Python 3 and PySerial (`pip install pyserial`)
- Pico SDK and GCC for ARM

### Running the Pico Firmware
1. Compile and flash:
```text
mkdir build && cd build
cmake .. && make
```
2. Copy the `.uf2` file to the Pico

### Running the PC Client 
1. Connect the Pico.
2. Identify the COM port (e.g., `COM7`)
3. Run:
```text
python custom_protocol.py
```
4. Enter messages to send and view responses

### Running the Test Suite 
1. Start the Pico firmware
2. Run:
```text
python custom_protocol_test.py
```

## Testing Methodology
#### Test 1, Connection Test (Passed)
Establish USB Serial connection
![Test Case 1](Test1.png)

#### Test 2, Small Payload (Passed)
Send "Hello Pico" and receive echo
![Test Case 2](Test2.png)

#### Test 3, Maximum Payload (Passed)
Send 64-byte payload and receive echo
![Test Case 3](Test3.png)

#### Test 4, Empty Payload (Failed)
Send 0-byte payload and receive echo
![Test Case 4](Test4.png)

#### Test 5, Buffer Overflow (Passed)
Send 65-byte payload (exceeds buffer)
![Test Case 5](Test5.png)

### Methodology 
- **Pico Tests:** Run on startup in `main()`, output via USB Serial.
- **PC Tests:** Automated in `custom_protocol_test.py` with 0.5s delays.
- **Manual Tests:** Verified checksum rejection and timouts with a terminal

## Design Choices and Rationale
### Transmission Method
- **Choice:** USB Serial
- **Rationale:** Build-in Pico support, no extra hardware, easy PySerial integration

### Packet Structure
- **Header:** `0xAA` for synchronization; single byte keeps it lightweight
- **Length:** 1 byte (max 256 bytes) balances for simplicity and capacity
- **Checksum:** XOR is fast and sufficient for basic error detection

### Buffer Size
- **Pico:** 64 bytes in `main()` for practicality; `MAX_PACKET_SIZE` at 256 for flexibility
- **Python:** 64-byte default in tests, adjustable via `buffer_size`

## Setup Instructions
### Pico Setup
1. Install Pico SDK per the official guide
2. Clone repo: 
```text 
git clone https://gitlab.uwe.ac.uk/f2-sara/w2.git
```
3. Build and flash

### PC Setup
1. Install Python 3 and PySerial
```text
pip install pyserial
```
2. Connect Pico, note COM port and run client/test suite
```text
python custom_protocol.py
python custom_protocol_test.py
```

## Output

### Output of the Communication
![Output](Output.png)

## Conclusion
This project successfully meets Worksheet 2’s objectives by delivering a functional, well-documented protocol. It demonstrates bidirectional communication, error detection, and thorough testing, with room for future enhancements like ACKs or bulk I/O.