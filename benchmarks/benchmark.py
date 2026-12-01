import argparse
import socket
import threading
import time
from statistics import mean

HOST = "127.0.0.1"
PORT = 6380


def connect():
    client = socket.create_connection((HOST, PORT), timeout=10)
    client.settimeout(10)
    return client, client.makefile("rwb")


def command(stream, value):
    stream.write((value + "\n").encode())
    stream.flush()
    return stream.readline().decode().rstrip("\r\n")


def percentile(values, percentage):
    ordered = sorted(values)
    index = max(0, (len(ordered) * percentage + 99) // 100 - 1)
    return ordered[index]


def run_phase(mode, operations, clients, value):
    barrier = threading.Barrier(clients + 1)
    results = [[] for _ in range(clients)]
    errors = []

    def worker(worker_id, count):
        client = None
        stream = None

        try:
            client, stream = connect()
            barrier.wait()

            for index in range(count):
                key = f"bench:{worker_id}:{index}"

                start = time.perf_counter_ns()

                if mode == "SET":
                    response = command(stream, f"SET {key} {value}")
                    expected = "OK"
                else:
                    response = command(stream, f"GET {key}")
                    expected = value

                elapsed = time.perf_counter_ns() - start

                if response != expected:
                    raise RuntimeError(
                        f"{mode} failed for {key}: received {response!r}"
                    )

                results[worker_id].append(elapsed)

        except Exception as error:
            errors.append(str(error))

        finally:
            if stream:
                stream.close()
            if client:
                client.close()

    threads = []
    base = operations // clients
    remainder = operations % clients

    for worker_id in range(clients):
        count = base + (1 if worker_id < remainder else 0)
        thread = threading.Thread(target=worker, args=(worker_id, count))
        threads.append(thread)
        thread.start()

    start = time.perf_counter()
    barrier.wait()

    for thread in threads:
        thread.join()

    elapsed = time.perf_counter() - start
    latencies = [item for group in results for item in group]

    if errors:
        raise RuntimeError("; ".join(errors))

    if len(latencies) != operations:
        raise RuntimeError(
            f"Expected {operations} operations, completed {len(latencies)}"
        )

    latencies_us = [item / 1000 for item in latencies]

    print(f"\n{mode} benchmark")
    print(f"Operations: {len(latencies)}")
    print(f"Clients: {clients}")
    print(f"Total time: {elapsed:.3f} seconds")
    print(f"Throughput: {len(latencies) / elapsed:.2f} ops/sec")
    print(f"Average latency: {mean(latencies_us):.2f} us")
    print(f"P50 latency: {percentile(latencies_us, 50):.2f} us")
    print(f"P95 latency: {percentile(latencies_us, 95):.2f} us")
    print(f"P99 latency: {percentile(latencies_us, 99):.2f} us")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--operations", type=int, default=10000)
    parser.add_argument("--clients", type=int, default=1)
    parser.add_argument("--value-size", type=int, default=32)
    args = parser.parse_args()

    if args.operations < 1 or args.clients < 1 or args.value_size < 1:
        parser.error("All arguments must be positive integers")

    value = "x" * args.value_size

    print("Mini Redis TCP Benchmark")
    print(f"Server: {HOST}:{PORT}")
    print(f"Operations per phase: {args.operations}")
    print(f"Clients: {args.clients}")
    print(f"Value size: {args.value_size} bytes")

    run_phase("SET", args.operations, args.clients, value)
    run_phase("GET", args.operations, args.clients, value)


if __name__ == "__main__":
    main()
