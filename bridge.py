import serial
import time

pico_port = 'COM7'
virtual_port1 = 'COM8'
virtual_port2 = 'COM10'

def connect_port(port, baudrate):
    max_attempts = 3
    for attempt in range(max_attempts):
        try:
            ser = serial.Serial(port, baudrate, timeout=1)
            ser.flushInput()
            ser.flushOutput()
            return ser
        except serial.SerialException as e:
            print(f"Failed to connect to {port} (attempt {attempt + 1}/{max_attempts}): {e}")
            time.sleep(1)
    raise serial.SerialException(f"Could not connect to {port} after {max_attempts} attempts")

try:
    pico = connect_port(pico_port, 9600)
    virtual1 = connect_port(virtual_port1, 9600)
    virtual2 = connect_port(virtual_port2, 9600)
    print(f"Bridge started: {pico_port} <-> {virtual_port1} and {virtual_port2}")
except serial.SerialException as e:
    print(f"Error opening ports: {e}")
    exit(1)

try:
    while True:
        try:
            if pico.in_waiting:
                data = pico.read(min(pico.in_waiting, 1024))  # Limit read size
                virtual1.write(data)
                virtual2.write(data)
                virtual1.flush()
                virtual2.flush()
                print(f"Pico -> Virtual: {data}")

            if virtual1.in_waiting:
                data = virtual1.read(min(virtual1.in_waiting, 1024))
                pico.write(data)
                pico.flush()
                print(f"Virtual1 -> Pico (Python): {data}")

            if virtual2.in_waiting:
                data = virtual2.read(min(virtual2.in_waiting, 1024))
                pico.write(data)
                pico.flush()
                print(f"Virtual2 -> Pico (Tera Term): {data}")

            time.sleep(0.01)
        except serial.SerialException as e:
            print(f"Serial error: {e}")
            time.sleep(1)  # Wait before retrying
except KeyboardInterrupt:
    print("\nStopping bridge...")
finally:
    pico.close()
    virtual1.close()
    virtual2.close()
    print("Ports closed.")