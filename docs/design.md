# Mini Redis Design

## 1. Project Goal

Mini Redis is a Redis-inspired in-memory key-value database written in C++.

The project explores command processing, storage design, TCP networking, key expiration, persistence, resource management, and performance.

## 2. Current Architecture

The application is divided into three main components:

- Storage: Maintains key-value entries and handles expiration and persistence.
- Command Handler: Parses client commands, validates arguments, and invokes storage operations.
- TCP Server: Accepts client connections, receives newline-delimited commands, and sends responses.

## 3. Storage Design

The initial storage engine uses a C++ unordered map.

Each entry contains a value and optional expiration metadata.

Average lookup, insertion, and deletion are expected to take constant time under typical hashing assumptions.

Expired entries are removed when accessed or during storage maintenance operations.

## 4. Command Interface

The planned command interface includes:

- PING
- SET
- GET
- DEL
- EXISTS
- EXPIRE
- TTL
- PERSIST
- SAVE
- LOAD
- EXIT

The exact syntax and response conventions are defined in [Command Protocol](protocol.md).

## 5. Networking

The TCP server uses the Berkeley sockets API.

The initial server binds to the loopback address and listens on port 6380.

Commands are received as newline-delimited text. The initial server handles connected clients sequentially.

Non-blocking I/O and concurrent client handling are future improvements.

## 6. Expiration and Persistence

Keys may have an optional time-to-live.

The storage layer tracks expiration timestamps and removes expired entries when they are accessed or inspected.

Basic snapshot persistence uses a versioned file format. Persistence behavior will be verified through automated tests.

## 7. Testing Strategy

Testing will cover:

- Key insertion and retrieval
- Updating existing values
- Missing keys
- Independent keys
- Key deletion and existence checks
- Expiration behavior
- Persistence and recovery
- Command parsing and validation
- TCP client-server communication

## 8. Security and Resource Management

The development server binds to localhost by default.

Input validation, file handling, memory limits, and connection management must be considered before exposing the server to other machines.

## 9. Future Improvements

The planned advanced stages include:

- Non-blocking I/O and an event loop
- LRU eviction and memory limits
- Concurrency and thread safety
- Performance benchmarking
- Replication and protocol extensions
- Allocator and performance experiments
- Robustness testing and release preparation
