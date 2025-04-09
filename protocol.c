#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "protocol.h"
#include <string.h>
#include <stdio.h>

static int is_initialized = 0;

void protocol_init(void) {
    if (!is_initialized) {
        stdio_init_all();
        while (!stdio_usb_connected()) {
            sleep_ms(100);
        }
        sleep_ms(1000);
        is_initialized = 1;
    }
}

int protocol_connect(const char* address, int port) {
    if (!is_initialized) {
        protocol_init();
    }
    return 1;
}

static uint8_t calculate_checksum(Packet* packet) {
    uint8_t checksum = 0;
    checksum ^= packet->header;
    checksum ^= packet->length;
    for (int i = 0; i < packet->length; i++) {
        checksum ^= packet->data[i];
    }
    return checksum;
}

int protocol_send(int connectionHandle, const void* data, int dataSize) {
    if (dataSize > MAX_PACKET_SIZE || dataSize <= 0) {
        printf("Send failed: Invalid dataSize %d\n", dataSize);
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
        int result = putchar_raw(buffer[i]);
        if (result == PICO_ERROR_TIMEOUT || result == PICO_ERROR_GENERIC) {
            printf("Transmission failed at byte %d\n", i);
            return -1;
        }
    }
    printf("Sent packet: header=0x%02X, length=%d, checksum=0x%02X\n", packet.header, packet.length, packet.checksum);
    return dataSize;
}

int protocol_receive(int connectionHandle, void* buffer, int bufferSize) {
    if (bufferSize <= 0) {
        printf("Receive failed: Invalid bufferSize %d\n", bufferSize);
        return -1;
    }
    Packet packet;
    uint32_t start_time = time_us_32();
    packet.header = getchar_timeout_us(5000000);
    if (packet.header != HEADER_BYTE) {
        return -1;
    }
    packet.length = getchar_timeout_us(5000000);
    if (packet.length > MAX_PACKET_SIZE || packet.length > bufferSize) {
        printf("Invalid length: %d\n", packet.length);
        return -1;
    }
    for (int i = 0; i < packet.length; i++) {
        if ((time_us_32() - start_time) / 1000000 > 10) {  // Total timeout of 10 seconds
            printf("Timeout receiving packet data\n");
            return -1;
        }
        packet.data[i] = getchar_timeout_us(5000000);
    }
    if ((time_us_32() - start_time) / 1000000 > 10) {
        printf("Timeout receiving checksum\n");
        return -1;
    }
    packet.checksum = getchar_timeout_us(5000000);
    if (calculate_checksum(&packet) != packet.checksum) {
        printf("Checksum mismatch\n");
        return -1;
    }
    memcpy(buffer, packet.data, packet.length);
    return packet.length;
}

void protocol_disconnect(int connectionHandle) {
}

void protocol_cleanup(void) {
    is_initialized = 0;
}

int main() {
    protocol_init();
    int conn = protocol_connect(NULL, 0);
    char buffer[64];
    char text_buffer[64];
    int text_index = 0;
    bool text_mode = false;
    bool expect_packet = true;
    uint32_t last_packet_time = time_us_32();
    char temp_text_buffer[64];
    int temp_text_index = 0;
    bool temp_text_mode = false;

    printf("Running Pico test suite...\n");

    const char* test_data = "Test Pico";
    int sent = protocol_send(conn, test_data, strlen(test_data) + 1);
    printf("Test 1: Send %s - %d bytes sent\n", sent > 0 ? "Passed" : "Failed", sent);

    printf("Test 2: Please send a packet from Tera Term or Python client (20s timeout)...\n");
    int bytes_received = protocol_receive(conn, buffer, sizeof(buffer));
    if (bytes_received > 0) {
        buffer[bytes_received] = '\0';
        printf("Test 2: Received '%s' - Passed\n", buffer);
        protocol_send(conn, "Echo OK", 8);
    } else {
        printf("Test 2: Receive - Failed\n");
    }

    printf("Test suite complete. Entering normal mode...\n");
    printf("Python client: Send a packet to start. Tera Term: Please wait for Python's message.\n");
    sleep_ms(2000);

    while (1) {
        if (expect_packet) {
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
                printf("Python sent: %s. Tera Term: Please type your response and press Enter...\n", buffer);
                expect_packet = false;
                last_packet_time = time_us_32();

                if (temp_text_index > 0 && temp_text_mode) {
                    memcpy(text_buffer, temp_text_buffer, temp_text_index);
                    text_index = temp_text_index;
                    text_mode = temp_text_mode;
                    temp_text_index = 0;
                    temp_text_mode = false;
                }
            } else {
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
                    } else if (c < 32 || c > 126) {  // Ignore non-printable characters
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
                } else {
                    if ((time_us_32() - last_packet_time) / 1000000 > 30) {
                        printf("Timeout waiting for Python packet. Resetting to expect Python...\n");
                        printf("Python client: Send a packet to start. Tera Term: Please wait for Python's message.\n");
                        expect_packet = true;
                        temp_text_index = 0;
                        temp_text_mode = false;
                        last_packet_time = time_us_32();
                    }
                }
            }
        } else {
            int c = getchar_timeout_us(100000);
            if (c != PICO_ERROR_TIMEOUT && c != PICO_ERROR_GENERIC) {
                if (c == '\r' || c == '\n') {
                    if (text_mode && text_index > 0) {
                        text_buffer[text_index] = '\0';
                        printf("Received text from Tera Term: %s\n", text_buffer);
                        protocol_send(conn, text_buffer, text_index + 1);
                        text_index = 0;
                        text_mode = false;
                        printf("Tera Term sent: %s. Python client: Please type your response...\n", text_buffer);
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
            } else {
                if ((time_us_32() - last_packet_time) / 1000000 > 30) {
                    printf("Timeout waiting for Tera Term text. Resetting to expect Python...\n");
                    printf("Python client: Send a packet to start. Tera Term: Please wait for Python's message.\n");
                    expect_packet = true;
                    text_index = 0;
                    text_mode = false;
                    last_packet_time = time_us_32();
                }
            }
        }
    }

    protocol_disconnect(conn);
    protocol_cleanup();
    return 0;
}