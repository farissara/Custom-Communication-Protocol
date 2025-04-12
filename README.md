# Custom Communication Protocol for Raspberry Pi Pico

This project implements a custom binary communication protocol for the Raspberry Pi Pico, enabling bidirectional data exchange with a PC over USB Serial. The protocol features a packet-based structure with XOR checksums for error detection, designed for simplicity and educational use. The implementation includes C firmware for the Pico (`protocol.c`, `protocol.h`), and Python client (`custom_protocol.py`)

---

## Table of Contents
- [Project Overview](#project-overview)
- [Understanding Flash Memory on Pico](#understanding-flash-memory-on-pico)
- [Features](#features)
- [File Structure](#file-structure)
- [Usage Guide](#usage-guide)
- [Protocol Specification](#protocol-specification)
- [Implementation Details](#implementation-details)
- [Code Snippets and Explanations](#code-snippets-and-explanations)
- [Output](#output)
- [Conclusion](#conclusion)
- [Testing Methodology](#testing-methodology)
- [Design Choices and Rationale](#design-choices-and-rationale)

---

## Project Overview

This project fulfills Worksheet 2’s requirements to design and implement a custom communication protocol for the Raspberry Pi Pico. It supports communication with a PC via USB Serial, using PySerial on the Python side. The protocol handles payloads up to 256 bytes, with a practical limit of 64 bytes in the main loop, and includes error checking. Both the PC side and the Pico sends messages and receives responses.

The Pico supports two modes:
     - **Echo Mode**: Any message from Python is echoed back.
     - **Turn-Based Mode**: Communication alternates between Python and Tera Term. A test suite is run automatically before this mode begins.

## Understanding Flash Memory on Pico 
  - The Pico's 2MB flash memory is non-volatile, meaning data is retained even after power is lost
  - Flash memory is organised into sector and pages
  - Writing to flash requires erasing the entire sector first, as flash memory cannot overwrite existing data directly
  - Excessive writes to flash memory can cause wear, as each sector has limited number of write cycles


## Features
 1. Custom Binary Communication Protocol
 2. Dual Operating Modes (selected via Python):
     - **Echo Mode:** Pico echoes back any packet received from Python.
     - **Turn-Based Mode:** Python and Tera Term alternate sending messages.
 3. Turn-Based Test Suite (automatically triggered when turn-based mode is selected):
     - **Test 1:** Pico waits for a message from Python (sent automatically).
     - **Test 2:** Pico sends a test message to Python.
 4. Error Handling and Edge Case Management:
     - All packets are validated with a header and checksum.
     - Invalid or timed-out packets are rejected silently.
 5. Serial Bridge and Debug Logging:
     - Logs are printed through USB for easier debugging alongside binary communication.
 6. Scalability and Flexibility Features
     - The protocol supports payloads up to 256 bytes, allowing both text and binary data
     - Python client supports UTF-8 decoding with error handling, while Pico focuses on ASCII for simplicity.



## File Structure 
```
  Project Root for Pico Side
│-- CMakeLists.txt            # Configuration for building the project
│-- pico_sdk_import.cmake     # Raspberry Pi Pico SDK import
│-- protocol.c                # Main C file implementing the protocol and turn-based logic
│-- protocol.h                # Header file defining the packet structure and API
│-- README.md                 # Main documentation
```

```
  Project Root for Python Side
│-- custom_protocol.py        # Python client for sending/receiving messages to/from the Pico
│-- custom_protocol_test.py   # Test script for automation
│-- bridge.py                 # Script to forward data between Pico, Python client, and Tera Term

```

## Usage Guide
### Prerequisites
- Raspberry Pi Pico with USB cable.
- PC with Python and PySerial (`pip install pyserial`)
- Pico SDK

### Running the Pico Firmware
1. Clone repo: 
```text 
git clone https://gitlab.uwe.ac.uk/f2-sara/worksheettt2.git
```
2. Compile and flash:
```text
mkdir build && cd build
cmake .. && make
```
3. Copy the `.uf2` file to the Pico

### Running the PC Client 
1. After connecting the Pico and putting the `.uf2` file in it
2. Identify the COM port (e.g., `COM7`)
3. Run:
```text
python custom_protocol.py
```
4. Upon startup, you'll be prompted to select a mode:
     - 1 = Echo Mode: Pico echoes back anything you send.
     - 2 = Turn-Based Mode: Starts a test suite, then switches to alternate messaging with Tera Term.

### Running the Test Suite 
1. After connecting the Pico and putting the `.uf2` file in it
2. Identify the COM port (e.g., `COM7`)
2. Run:
```text
python custom_protocol_test.py
```

## Protocol Specification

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
- **Flow:** Bidirectional.


---

## Implementation Details

### Pico Firmware
- **Files:** `protocol.c`, `protocol.h`
- **Language:** C with Pico SDK.
- **Structure:** Initializes USB Serial, runs a test suite, then enters an echo loop.

### PC Client
- **File:** `custom_protocol.py`, `custom_protocol_test.py`
- **Language:** Python with PySerial.
- **Structure:** `CustomProtocol` class for connection, sending, and receiving.


---

## Code Snippets and Explanations

### 1. Pico: Packet Sending (`protocol_send`)
```c
// Sends a packet over USB Serial
// Returns the number of bytes sent, or -1 on error
int protocol_send(int connectionHandle, const void* data, int dataSize) {
    // Validate the data size against the maximum packet size and ensure it's not zero
    if (dataSize > MAX_PACKET_SIZE || dataSize < 1) {
        printf("Send failed: Invalid dataSize %d\n", dataSize);
        return -1;
    }

    // Construct the packet
    Packet packet;
    packet.header = HEADER_BYTE;  // Set header to 0xAA
    packet.length = (uint8_t)dataSize;  // Set length (cast to 1 byte)
    memcpy(packet.data, data, dataSize);  // Copy payload into packet
    packet.checksum = calculate_checksum(&packet);  // Calculate XOR checksum

    // Prepare the buffer for transmission (header + length + payload + checksum)
    uint8_t buffer[MAX_PACKET_SIZE + 3];
    buffer[0] = packet.header;
    buffer[1] = packet.length;
    memcpy(buffer + 2, packet.data, packet.length);
    buffer[2 + packet.length] = packet.checksum;

    // Send the packet byte-by-byte
    for (int i = 0; i < packet.length + 3; i++) {
        // Send each byte and check for errors
        int result = putchar_raw(buffer[i]);
        if (result == PICO_ERROR_TIMEOUT || result == PICO_ERROR_GENERIC) {
            printf("Transmission failed at byte %d\n", i);
            return -1;  // Return error if transmission fails
        }
    }

    // Log the sent packet for debugging
    printf("Sent packet: header=0x%02X, length=%d, checksum=0x%02X\n", packet.header, packet.length, packet.checksum);
    return dataSize;  // Return the number of payload bytes sent
}
```
- **Purpose:** To construct and transmit a custom protocol packet over USB Serial.
     It ensures the packet includes proper structure and integrity via a checksum, and logs the transmission for debugging.
- **Details:**
    - Checks payload size against ``MAX_PACKET_SIZE`` (256).
    - Builds a packet with header (``0xAA``), length, data, and checksum.
    - Uses a buffer for efficiency, though sent byte-by-byte due to Pico SDK limitations.
    - Sends each byte individually using `putchar_raw()` to ensure it directly writes to the USB serial without buffering delays.
- **Significance:** This function defines how all structured communication is sent from the Pico. It’s the foundation for echoing, turn-based messages, and testing.

### 2. Pico: Packet Receiving (`protocol_receive`)
```c
// Receives a packet over USB Serial and validates its integrity
// Returns the number of payload bytes received, or -1 on error
int protocol_receive(int connectionHandle, void* buffer, int bufferSize) {
    // Validate the buffer size
    if (bufferSize <= 0) {
        printf("Receive failed: Invalid bufferSize %d\n", bufferSize);
        return -1;
    }

    Packet packet;
    // Start a timer to enforce a total timeout for the packet
    uint32_t start_time = time_us_32();
    // Read the header byte with a 5-second timeout
    packet.header = getchar_timeout_us(5000000);
    // Check if the header matches the expected value (0xAA)
    if (packet.header != HEADER_BYTE) {
        return -1;  // Return error if header is invalid (silently fail to reduce noise)
    }

    // Read the length byte
    packet.length = getchar_timeout_us(5000000);
    // Validate the length against the maximum packet size and buffer size
    if (packet.length > MAX_PACKET_SIZE || packet.length > bufferSize) {
        printf("Invalid length: %d\n", packet.length);
        return -1;
    }

    // Read the payload bytes
    for (int i = 0; i < packet.length; i++) {
        // Check for total timeout (10 seconds) to avoid hanging
        if ((time_us_32() - start_time) / 1000000 > 10) {
            printf("Timeout receiving packet data\n");
            return -1;
        }
        packet.data[i] = getchar_timeout_us(5000000);
    }

    // Check for timeout while reading the checksum
    if ((time_us_32() - start_time) / 1000000 > 10) {
        printf("Timeout receiving checksum\n");
        return -1;
    }
    packet.checksum = getchar_timeout_us(5000000);

    // Validate the checksum
    if (calculate_checksum(&packet) != packet.checksum) {
        printf("Checksum mismatch\n");
        return -1;
    }

    // Copy the payload to the provided buffer
    memcpy(buffer, packet.data, packet.length);
    return packet.length;  // Return the number of payload bytes received
}
```
- **Purpose:** To receive and validate a binary packet sent to the Pico over USB Serial.
     It ensures that the packet:
         - Starts with a correct header (`0xAA`)
         - Has a valid length
         - Passes checksum verification
- **Details:**
    - Uses 5-second timeouts to avoid hangs.
    - Ensures the provided destination buffer is valid before proceeding.
    - Validates header (`0xAA`), length, and checksum.
    - Copies payload to the provided buffer if valid.
- **Significance:** Ensures reliable data reception with error detection.

### 3. Test Suite for Turn Based Communication
```c
// Executes two tests before starting interactive mode
void run_turn_based_tests(int conn) {
    char buffer[64];

    printf("Running Pico test suite...\n");

    // Test 1: Receive a packet from Python
    printf("Test 1: Please send a message from Python (20s timeout)...\n");
    int bytes_received = protocol_receive(conn, buffer, sizeof(buffer));
    if (bytes_received > 0) {
        buffer[bytes_received] = '\0';
        printf("Test 1 Passed: Received '%s'\n", buffer);
        protocol_send(conn, "Echo OK", 8);
    } else {
        printf("Test 1 Failed: No valid packet received.\n");
    }

    // Test 2: Send a message to Python
    const char* test_msg = "Test Pico";
    int sent = protocol_send(conn, test_msg, strlen(test_msg) + 1);
    if (sent > 0) {
        printf("Test 2 Passed: Sent '%s'\n", test_msg);
    } else {
        printf("Test 2 Failed: Could not send test message.\n");
    }

    printf("Test suite complete. Entering turn-based mode...\n");
    printf("Python client: Send a packet to start. Tera Term: Please wait for Python's message.\n");
    sleep_ms(2000);  // Give Python time to prepare
}
```
- **Purpose:** To validate basic communication between the Pico and Python client before entering turn-based mode.
- **Details:**
    - Waits up to 20 seconds for a message from Python.
    - The Python client should automatically send something like "Hello from Python (Test 1)".
    - A small delay ensures the Python side has time to parse the final message before regular interaction begins.
- **Significance:** Ensures both receiving and sending work before interactive mode.

### 3. Turn Based Communication
```c
void run_turn_based_mode(int conn) {
    char buffer[64], text_buffer[64], temp_text_buffer[64];
    int text_index = 0, temp_text_index = 0;
    bool text_mode = false, temp_text_mode = false;
    bool expect_packet = true;
    uint32_t last_packet_time = time_us_32();

    printf("Python client: Send a packet to start. Tera Term: Please wait...\n");

    while (1) {
        if (expect_packet) {
            // Expecting Python input
            int bytes_received = protocol_receive(conn, buffer, sizeof(buffer));
            if (bytes_received > 0) {
                buffer[bytes_received] = '\0';
                char response[64];
                snprintf(response, sizeof(response), "Pico got: %s", buffer);
                protocol_send(conn, response, strlen(response) + 1);
                printf("Python sent: %s. Tera Term: Please type your response and press Enter...\n", buffer);
                expect_packet = false;
                last_packet_time = time_us_32();

                 // Transfer buffered Tera Term input
                if (temp_text_index > 0 && temp_text_mode) {
                    memcpy(text_buffer, temp_text_buffer, temp_text_index);
                    text_index = temp_text_index;
                    text_mode = temp_text_mode;
                    temp_text_index = 0;
                    temp_text_mode = false;
                }
            } else {
                // Buffer Tera Term input if it arrives early
                int c = getchar_timeout_us(100000);
                if (c != PICO_ERROR_TIMEOUT && c != PICO_ERROR_GENERIC) {
                    if (c == '\r' || c == '\n') {
                        if (temp_text_mode && temp_text_index > 0) {
                            temp_text_mode = true;
                        }
                    } else if (c == '\x08') {
                        if (temp_text_index > 0) {
                            temp_text_index--;
                        }
                    } else if (c < 32 || c > 126) {
                        printf("Ignoring non-printable character: 0x%02X\n", c);
                    } else {
                        temp_text_mode = true;
                        if (temp_text_index < sizeof(temp_text_buffer) - 1) {
                            temp_text_buffer[temp_text_index++] = (char)c;
                        } else {
                            printf("Tera Term input too long, truncating\n");
                            temp_text_index = 0;
                            temp_text_mode = false;
                        }
                    }
                } else if ((time_us_32() - last_packet_time) / 1000000 > 30) {
                    printf("Timeout waiting for Python packet. Resetting...\n");
                    expect_packet = true;
                    temp_text_index = 0;
                    temp_text_mode = false;
                    last_packet_time = time_us_32();
                }
            }
        } else {
            // Expecting Tera Term input
            int c = getchar_timeout_us(100000);
            if (c != PICO_ERROR_TIMEOUT && c != PICO_ERROR_GENERIC) {
                if (c == '\r' || c == '\n') {
                    if (text_mode && text_index > 0) {
                        text_buffer[text_index] = '\0';
                        printf("Received text from Tera Term: %s\n", text_buffer);
                        protocol_send(conn, text_buffer, text_index + 1);
                        text_index = 0;
                        text_mode = false;
                        printf("Tera Term sent. Python client: Your turn.\n");
                        expect_packet = true;
                        last_packet_time = time_us_32();
                    }
                } else if (c == '\x08') {
                    if (text_index > 0) {
                        text_index--;
                    }
                } else if (c < 32 || c > 126) {
                    printf("Ignoring non-printable character: 0x%02X\n", c);
                } else {
                    text_mode = true;
                    if (text_index < sizeof(text_buffer) - 1) {
                        text_buffer[text_index++] = (char)c;
                    } else {
                        printf("Tera Term input too long, truncating\n");
                        text_index = 0;
                        text_mode = false;
                    }
                }
            } else if (text_mode && text_index > 0) {
                continue;
            } else if ((time_us_32() - last_packet_time) / 1000000 > 30) {
                printf("Timeout waiting for Tera Term text. Resetting...\n");
                expect_packet = true;
                text_index = 0;
                text_mode = false;
                last_packet_time = time_us_32();
            }
        }
    }
}
```
- **Purpose:** To enable turn-based communication between the Python client and Tera Term terminal by alternating input and output:
- **Details:**
     1. Initialization Phase
         - Three main text buffers are set up:
             - One to hold the current message from Tera Term.
             - One to temporarily store anything typed early by the user in Tera Term.
             - One to hold messages received from Python.
         - Flags are set to track whether the Pico is currently expecting a message from Python or from Tera Term.
     2. Python’s Turn (Expecting Packet)
         - The Pico waits for a properly structured message from Python using the custom protocol.
         - If a valid packet arrives:
             - The Pico replies with a confirmation message ("Pico got: ...").
             - Then it informs Tera Term that it’s their turn to respond.
             - If the Tera Term user typed anything before it was their turn, that message is retrieved and used immediately.
         - If no packet arrives within a short time:
             - The Pico checks whether any keys have been pressed in Tera Term and stores them in a temporary buffer (but doesn’t process them yet).
             - If nothing happens for a while, the Pico logs a timeout and resets, continuing to wait for a valid Python message.

     3. Tera Term’s Turn (Expecting User Input)
         - The Pico listens for characters typed by the user in Tera Term.
         - Characters are added to a buffer one at a time until the user presses Enter.
         - Once the full message is captured:
             - It is sent to the Python client using the custom protocol.
             - The Pico then announces it’s Python’s turn to reply.
         - If the user types something invalid (like a non-printable character) or exceeds the maximum message length, the Pico logs it and resets the buffer.
         - If the user takes too long to respond, the Pico logs a timeout and resets the turn.

     4. Continuous Alternation
         - The Pico keeps repeating this loop: first waiting for Python, then for Tera Term, then Python again, and so on.
- **Significance:** 
     - Alternating Turns: Strictly enforces who can speak and who must wait.
     - Buffer Recovery: Handles cases where users type early (e.g., impatient typing in Tera Term).
     - Timeout Handling: Prevents stalls if one side is inactive.


### 3. Pico Main Function
```c
int main() {
    protocol_init();
    int conn = protocol_connect(NULL, 0);

    char buffer[64];
    bool turn_mode = false;
    bool echo_mode = true;

    printf("Pico is running. Waiting for mode instruction from Python...\n");
    
    // Initial mode selection from Python
    while (echo_mode) {
        int bytes_received = protocol_receive(conn, buffer, sizeof(buffer));
        if (bytes_received > 0) {
            buffer[bytes_received] = '\0';

            if (strcmp(buffer, "__TURN_MODE__") == 0) {
                printf("Switching to turn-based mode...\n");
                turn_mode = true;
                echo_mode = false;
                break;
            }

            // Echo mode: echo back anything received
            protocol_send(conn, buffer, bytes_received);
        }
    }

    if (turn_mode) {
        // If mode switched to turn-based, run tests and enter loop
        run_turn_based_tests(conn);
        run_turn_based_mode(conn);
    }

    protocol_disconnect(conn);
    protocol_cleanup();
    return 0;
}
```
- **Purpose:** To initialize the system and manage the operating mode based on what the Python client sends:
     - Start in Echo Mode
     - If Python sends __TURN_MODE__, switch to Turn-Based Mode
     - Delegate further actions to the appropriate mode logic
- **Details:**
    - When the Pico powers up, it initializes the communication protocol over USB. This sets up the USB serial port so it can start listening for messages from the PC (via Python).
    - By default, the Pico enters Echo Mode. It listens for a command from the Python client. If it receives a special message — __TURN_MODE__ — it knows the user wants to switch to Turn-Based Mode.

- **Significance:** 
     - Modular Entry Point: Based on a single command, the Pico adapts to different testing and usage environments.
     - Hands-Free Testing: The Python client controls the mode selection, removing the need for Tera Term to be open in Echo Mode.
     - Dynamic Debugging: Logs are printed even in Echo Mode, useful for protocol inspection.

### 3.Python: Sending Data (`send`)
```py
def send(self, data):
        print(f"Sending data: {data}")
        if not self.serial or not self.serial.is_open:
            print("Serial port not open!")
            return False
        packet = bytearray([self.HEADER_BYTE, len(data)]) + data
        checksum = self._calculate_checksum(data, len(data))
        packet.append(checksum)
        self.serial.write(packet)
        self.serial.flush()  # Ensure the packet is sent immediately
        print("Data sent successfully")
        return True
```
- **Purpose:** Sends a packet to the Pico.
- **Details:**
     - Validates serial port.
     - Constructs a packet with header (`0xAA`), length, payload, and checksum.
     - Writes the entire packet at once using PySerial’s `write()`.
- **Significance:** Efficiently transmits data, leveraging Python’s buffered I/O.

### 4. Python: Receiving Data (`receive`)
```py
def receive(self, buffer_size):
        if not self.serial or not self.serial.is_open:
            return None

        while True:
            header = self.serial.read(1)
            if len(header) == 0:
                return None
            if header[0] != self.HEADER_BYTE:
                # Skip until we find a valid header
                continue

            length_bytes = self.serial.read(1)
            if len(length_bytes) == 0:
                return None
            length = length_bytes[0]

            if length > buffer_size:
                continue

            data = self.serial.read(length)
            checksum = self.serial.read(1)
            if len(data) != length or len(checksum) != 1:
                continue

            if self._calculate_checksum(data, length) != checksum[0]:
                continue

            return data
```
- **Purpose:** To receive and decode a binary packet from the Pico.
- **Details:**
    - Waits for valid header (`0xAA`) and length.
    - Reads payload and checksum.
    - Verifies checksum before returning data.
    - Returns None on errors (e.g., invalid header, checksum mismatch).
- **Significance:** Robustly handles incoming data with error checking.

### 5. Python `main` Function
```py
if __name__ == "__main__":
    protocol = CustomProtocol('COM9', 9600)  # Change COM9 to your port
    if protocol.connect():
        try:
            time.sleep(2)  # Ensure Pico is ready

            # Ask user for mode
            print("Choose mode:")
            print("1. Echo mode (Pico will echo back everything)")
            print("2. Turn-based mode (Python ↔ Tera Term)")
            mode = input("Enter 1 or 2: ").strip()

            if mode == '2':
                protocol.send(b"__TURN_MODE__")
                print("Sent mode switch command to Pico...")
                while True:
                    log = protocol.receive_raw(timeout=3)
                    if log:
                        print(f"Pico: {log}")
                        if "Test 1" in log:
                            break

                # Send automatic message for Test 1
                test_msg = "Hello from Python (Test 1)"
                protocol.send(test_msg.encode())
                print(f"Sent Test 1 message: {test_msg}")

                # Wait for Echo OK and Test 2 results
                while True:
                    log = protocol.receive_raw(timeout=3)
                    if log:
                        print(f"Pico: {log}")
                        if "Test suite complete" in log:
                            break
                protocol.receive_and_wait(64)
                print("Turn-based mode activated.\n")

                while True:
                    print("\n=== Your turn (Python) ===")
                    user_message = input("Enter message to send (or 'exit' to quit): ").strip()
                    if user_message.lower() == 'exit':
                        break
                    if not user_message:
                        continue
                    protocol.send(user_message.encode())
                    protocol.receive_and_wait(64)
            else:
                print("\nEcho mode activated. Pico will echo back your messages.")
                while True:
                    user_message = input("Enter message to send (or 'exit' to quit): ").strip()
                    if user_message.lower() == 'exit':
                        break
                    if not user_message:
                        continue
                    protocol.send(user_message.encode())
                    response = protocol.receive(64)
                    if response:
                        print("Pico echoed:", response.decode(errors='ignore'))
                    else:
                        print("No valid response received.")
        except KeyboardInterrupt:
            print("\nExiting on user interrupt...")
        finally:
            protocol.cleanup()
    else:
        print("Failed to initialize protocol.")
```
- **Purpose:**
     - Connects to the Pico
     - Asks the user to choose between Echo Mode and Turn-Based Mode
     - Manages all messaging depending on the mode
     - Automatically coordinates testing if Turn-Based Mode is selected
- **Details:**
    - Connects to Pico and prompts user for mode
    - **Echo Mode**: Sends and receives simple messages.
    - **Turn-Based Mode**: Sends `__TURN_MODE__`, runs tests, enters interactive loop.
    - Automatically handles test message and responses.
- **Significance:** Robustly handles incoming data with error checking.


## Output 
### Output of the Communication
#### Echo Mode
![Echo](echopy.png)

![bridge Echo](bridgeecho.png)

#### Turn Based Mode
![Python](py.png)

![tera](tera.png)

![bridge](bridge.png)

#### Test Suite Python
![Test Suite](testsuite.png)

## Conclusion
This project successfully meets Worksheet 2’s objectives by delivering a functional, well-documented protocol. It demonstrates bidirectional communication, error detection, and thorough testing, with room for future enhancements like ACKs or bulk I/O.
