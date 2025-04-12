import serial
import time

class CustomProtocol:
    HEADER_BYTE = 0xAA

    def __init__(self, port='COM7', baudrate=9600):
        self.port = port
        self.baudrate = baudrate
        self.serial = None
        self.running = False
        self.last_received = None
        print(f"Initializing with port {self.port} and baudrate {self.baudrate}")

    def connect(self):
        print("Attempting to connect...")
        try:
            self.serial = serial.Serial(self.port, self.baudrate, timeout=1)
            self.running = True
            print("Connected successfully!")
            self.serial.flushInput()
            self.serial.flushOutput()
            return True
        except serial.SerialException as e:
            print(f"Failed to connect: {e}")
            return False

    def _calculate_checksum(self, data, length):
        checksum = self.HEADER_BYTE ^ length
        for byte in data[:length]:
            checksum ^= byte
        return checksum

    def send(self, data):
        if not self.serial or not self.serial.is_open:
            print("Serial port not open!")
            return False
        packet = bytearray([self.HEADER_BYTE, len(data)]) + data
        checksum = self._calculate_checksum(data, len(data))
        packet.append(checksum)
        self.serial.write(packet)
        self.serial.flush()
        return True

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


    def receive_raw(self, timeout=1):
        if not self.serial or not self.serial.is_open:
            return None
        self.serial.timeout = timeout
        data = self.serial.readline()
        if data:
            return data.decode(errors='ignore').rstrip()
        return None

    def receive_and_wait(self, buffer_size, timeout=20):
        print("Waiting for Pico response...")
        start_time = time.time()
        while time.time() - start_time < timeout:
            received = self.receive(buffer_size)
            if received:
                cleaned = received.rstrip(b'\x00').decode()
                self.last_received = cleaned
                print(f"Pico: {cleaned}")
                if "Python client" in cleaned or "Tera Term" in cleaned:
                    break
            time.sleep(0.1)

    def cleanup(self):
        if self.serial and self.serial.is_open:
            self.serial.close()
            print("Serial connection closed.")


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
