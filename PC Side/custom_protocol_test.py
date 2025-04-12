import time
from custom_protocol import CustomProtocol

def run_test_suite():
    results = []

    def log_result(name, passed):
        status = "✅ PASS" if passed else "❌ FAIL"
        print(f"[{status}] {name}")
        results.append((name, passed))

    print("===== Custom Protocol Test Suite =====")
    protocol = CustomProtocol('COM7', 9600)  # <-- Change this COM port as needed

    if not protocol.connect():
        print("❌ Failed to connect. Cannot run tests.")
        return

    try:
        time.sleep(2)  # Allow time for Pico to get ready

        # === Test 1: Basic Echo Test ===
        try:
            print("\nRunning Test 1: Basic Echo")
            message = b"hello"
            protocol.send(message)
            response = protocol.receive(64)
            if response and response.rstrip(b'\x00') == message:
                log_result("Test 1: Echo 'hello'", True)
            else:
                log_result("Test 1: Echo 'hello'", False)
        except Exception as e:
            log_result("Test 1: Echo 'hello'", False)
            print("Error:", e)

        # === Test 2: Echo Test With Different Types of Data ===
        try:
            print("\nRunning Test 2: Echo with different types of data")
            message = b"h2ll012ee"
            protocol.send(message)
            response = protocol.receive(64)
            if response and response.rstrip(b'\x00') == message:
                log_result("Test 2: Echo 'h2ll012ee'", True)
            else:
                log_result("Test 2: Echo 'h2ll012ee'", False)
        except Exception as e:
            log_result("Test 2: Echo 'h2ll012ee'", False)
            print("Error:", e)

        # === Test 3: Echo with longer string ===
        try:
            print("\nRunning Test 3: Echo 'Pico Protocol Test'")
            message = b"Pico Protocol Test"
            protocol.send(message)
            response = protocol.receive(64)
            if response and response.rstrip(b'\x00') == message:
                log_result("Test 3: Echo 'Pico Protocol Test'", True)
            else:
                log_result("Test 3: Echo 'Pico Protocol Test'", False)
        except Exception as e:
            log_result("Test 3: Echo 'Pico Protocol Test'", False)
            print("Error:", e)

        # === Test 4: Send TURN_MODE switch command ===
        try:
            print("\nRunning Test 4: Switch to Turn-Based Mode")
            protocol.send(b"__TURN_MODE__")
            protocol.receive_and_wait(64)
            log_result("Test 4: Switch to Turn-Based Mode", True)
        except Exception as e:
            log_result("Test 4: Switch to Turn-Based Mode", False)
            print("Error:", e)

        # === Test 5: Send turn-based message ===
        try:
            print("\nRunning Test 5: Turn-Based Message")
            message = b"Turn-based test message"
            protocol.send(message)
            response = protocol.receive(64)
            expected_prefix = b"Pico got: "
            if response and response.startswith(expected_prefix):
                log_result("Test 5: Turn-Based Message", True)
            else:
                log_result("Test 5: Turn-Based Message", False)
        except Exception as e:
            log_result("Test 5: Turn-Based Message", False)
            print("Error:", e)

    except KeyboardInterrupt:
        print("\nTest suite interrupted.")
    finally:
        protocol.cleanup()

        # === Summary ===
        print("\n===== TEST SUMMARY =====")
        for name, passed in results:
            status = "PASS" if passed else "FAIL"
            print(f"{name}: {status}")

if __name__ == "__main__":
    run_test_suite()
