import os
import socket
import subprocess
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SERVER = ROOT / "build" / "mini-redis-server"
SNAPSHOT = ROOT / "build" / "tcp_integration.rdb"
HOST = "127.0.0.1"
PORT = 6380

passed = 0
server = None

def check(condition, name):
    global passed
    if not condition:
        raise AssertionError(name)
    passed += 1
    print(f"PASS: {name}")

def connect():
    client = socket.create_connection((HOST, PORT), timeout=3)
    client.settimeout(3)
    return client, client.makefile("rwb")

def command(stream, value):
    stream.write((value + "\n").encode())
    stream.flush()
    return stream.readline().decode().rstrip("\r\n")

try:
    SNAPSHOT.unlink(missing_ok=True)
    server = subprocess.Popen(
        [str(SERVER)],
        cwd=ROOT,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL
    )

    for _ in range(50):
        if server.poll() is not None:
            raise RuntimeError("Server exited during startup")
        try:
            client, stream = connect()
            break
        except OSError:
            time.sleep(0.1)
    else:
        raise RuntimeError("Server did not start")

    check(command(stream, "PING") == "PONG", "TCP PING")

    check(command(stream, "SET tcp_key hello") == "OK", "TCP SET")
    check(command(stream, "GET tcp_key") == "hello", "TCP GET")

    check(command(stream, "SET spaced value with spaces") == "OK", "TCP SET value with spaces")
    check(command(stream, "GET spaced") == "value with spaces", "TCP GET value with spaces")

    check(command(stream, "EXISTS tcp_key") == "1", "TCP EXISTS")
    check(command(stream, "DEL tcp_key") == "1", "TCP DEL")
    check(command(stream, "GET tcp_key") == "(nil)", "TCP GET deleted key")

    stream.write(b"PING\nSET pipeline one\nGET pipeline\n")
    stream.flush()
    check(
        [stream.readline().decode().strip() for _ in range(3)] == ["PONG", "OK", "one"],
        "Multiple commands in one packet"
    )

    check(command(stream, "SET expiring value EX 1") == "OK", "TCP SET with TTL")
    time.sleep(1.2)
    check(command(stream, "GET expiring") == "(nil)", "TCP TTL expiration")

    check(command(stream, "SET persistent saved") == "OK", "TCP persistence setup")
    check(command(stream, f"SAVE {SNAPSHOT.relative_to(ROOT)}") == "OK", "TCP SAVE")
    check(command(stream, "DEL persistent") == "1", "TCP delete before LOAD")
    check(command(stream, f"LOAD {SNAPSHOT.relative_to(ROOT)}") == "OK", "TCP LOAD")
    check(command(stream, "GET persistent") == "saved", "TCP persistence recovery")

    stream.close()
    client.close()

    client, stream = connect()
    check(command(stream, "PING") == "PONG", "Client reconnect")

    stream.close()
    client.close()

    client, stream = connect()
    stream.write(b"")
    stream.flush()
    stream.close()
    client.close()

    client, stream = connect()
    check(command(stream, "PING") == "PONG", "Server survives client disconnect")

    check(command(stream, "UNKNOWN") == "ERR Unknown command", "TCP unknown command")

    stream.close()
    client.close()

    client, stream = connect()
    client.sendall(b"\nPING\r\n")
    check(stream.readline().decode().strip() == "PONG", "Ignore empty lines and accept CRLF")
    stream.close()
    client.close()

    client, stream = connect()
    client.sendall(b"PI")
    time.sleep(0.1)
    client.sendall(b"NG\n")
    check(stream.readline().decode().strip() == "PONG", "Handle fragmented command delivery")
    stream.close()
    client.close()

    client, stream = connect()
    check(command(stream, "EXIT extra") == "ERR EXIT takes no arguments", "Reject EXIT arguments")
    check(command(stream, "PING") == "PONG", "Connection remains open after invalid EXIT")
    stream.write(b"EXIT\n")
    stream.flush()
    check(stream.readline() == b"", "EXIT closes client connection")
    stream.close()
    client.close()

    client, stream = connect()
    check(command(stream, "PING") == "PONG", "Server remains available after EXIT")
    stream.close()
    client.close()

    idle_client, idle_stream = connect()
    active_client, active_stream = connect()

    check(
        command(active_stream, "PING") == "PONG",
        "Active client responds while another client is idle"
    )
    check(
        command(active_stream, "SET shared_multi_client value") == "OK",
        "Active client writes while another client is idle"
    )
    check(
        command(idle_stream, "GET shared_multi_client") == "value",
        "Idle client can issue commands after another client"
    )

    third_client, third_stream = connect()

    active_stream.write(b"SET multi_a alpha\n")
    third_stream.write(b"SET multi_b beta\n")
    idle_stream.write(b"SET multi_c gamma\n")

    active_stream.flush()
    third_stream.flush()
    idle_stream.flush()

    check(
        [active_stream.readline().decode().strip(),
         third_stream.readline().decode().strip(),
         idle_stream.readline().decode().strip()] == ["OK", "OK", "OK"],
        "Three active clients write simultaneously"
    )

    check(command(active_stream, "GET multi_b") == "beta",
          "First client reads second client's value")
    check(command(third_stream, "GET multi_c") == "gamma",
          "Second client reads third client's value")
    check(command(idle_stream, "GET multi_a") == "alpha",
          "Third client reads first client's value")

    third_stream.close()
    third_client.close()
    idle_stream.close()
    idle_client.close()
    active_stream.close()
    active_client.close()

    client, stream = connect()

    for i in range(100):
        check(command(stream, f"SET stress_{i} value_{i}") == "OK",
              f"Stress SET key {i}")

    for i in range(100):
        check(command(stream, f"GET stress_{i}") == f"value_{i}",
              f"Stress GET key {i}")

    large_value = "x" * 16384
    check(command(stream, f"SET large_value {large_value}") == "OK",
          "Store large value")
    check(command(stream, "GET large_value") == large_value,
          "Retrieve large value")

    stream.close()
    client.close()

    print(f"\nAll {passed} TCP integration tests passed!")

finally:
    if server is not None:
        server.terminate()
        try:
            server.wait(timeout=3)
        except subprocess.TimeoutExpired:
            server.kill()
            server.wait()
    SNAPSHOT.unlink(missing_ok=True)
