# Mini Redis C++

An educational in-memory key-value store built from scratch in C++.

The goal of this project is to understand how key-value storage systems and
Redis-like servers work internally, including command processing, TCP
networking, expiration, persistence, and performance.

## Current Status

Phase 1 — Level 1: Project scope and command protocol.

The project is currently in the planning and protocol-definition stage.
Features listed below are planned, not yet implemented.

## Planned Features

- Basic key-value operations: PING, SET, GET, DEL, EXISTS
- TCP server and client
- TTL-based key expiration
- Basic persistence
- Non-blocking I/O and event loop
- LRU eviction and memory limits
- Concurrency and thread safety
- Automated tests and benchmarking

## Project Structure

- `src/` — C++ source code
- `tests/` — Automated tests
- `docs/` — Protocol and design documentation
- `build/` — Local build output; not tracked by Git
- `.local/` — Local-only files; not tracked by Git

## Documentation

- [Command Protocol](docs/protocol.md)
- [Design Decisions](docs/design.md)
- [Security Policy](SECURITY.md)

## Development

The project is being developed and tested locally on macOS using C++.

Build instructions will be added when the build system is configured.
