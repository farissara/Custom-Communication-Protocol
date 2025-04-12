#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "protocol.h"
#include <string.h>
#include <stdio.h>

// Global flag to track if the protocol has been initialized
static int is_initialized = 0;
// Mode flag: 0 = turn-based mode, 1 = echo mode
static int echo_mode_enabled = 0;

// Initializes the USB Serial communication system
void protocol_init(void) {
    // Check if already initialized to prevent reinitialization
    if (!is_initialized) {
        // Initialize standard I/O for USB Serial
        stdio_init_all();
        // Wait until the USB connection is established with the host (PC)
        while (!stdio_usb_connected()) {
            sleep_ms(100);  // Delay 100ms between checks to avoid busy-waiting
        }
        sleep_ms(1000);  // Additional delay to ensure stable connection
        is_initialized = 1;  // Mark as initialized
    }
}

// Establishes a connection 
// Returns a connection handle (always 1 for simplicity)
int protocol_connect(const char* address, int port) {
    // Ensure the protocol is initialized before proceeding
    if (!is_initialized) {
        protocol_init();
    }
    return 1;  // USB Serial doesn't require address/port
}

// Calculates the XOR checksum for a packet
// XORs the header, length, and all payload bytes
static uint8_t calculate_checksum(Packet* packet) {
    uint8_t checksum = 0;
    checksum ^= packet->header;  // XOR with header
    checksum ^= packet->length;  // XOR with length
    // XOR with each byte of the payload
    for (int i = 0; i < packet->length; i++) {
        checksum ^= packet->data[i];
    }
    return checksum;
}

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

// Placeholder for disconnecting the connection (not needed for USB Serial)
void protocol_disconnect(int connectionHandle) {
    // No operation required
}

// Cleans up the protocol module by resetting the initialization state
void protocol_cleanup(void) {
    is_initialized = 0;
}

// -------------------------------
// Turn-Based Mode: Test Suite
// -------------------------------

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

// -------------------------------
// Turn-Based Mode: Communication Loop
// -------------------------------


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

// -------------------------------
// Main Function
// -------------------------------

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

