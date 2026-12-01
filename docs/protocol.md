# Mini Redis Command Protocol

## 1. Overview

Mini Redis uses a line-based text protocol over a TCP connection.

Each request contains one command per line. Each request receives one response line.

## 2. General Rules

- Command names are case-insensitive.
- Keys are case-sensitive.
- Arguments are separated by whitespace.
- Values may contain spaces.
- Each command ends with a newline.
- Empty lines are ignored.
- Invalid commands and invalid arguments return an error.
- Data is stored in memory unless explicitly saved.

## 3. Supported Commands

| Command | Syntax | Description |
|---|---|---|
| PING | `PING` | Checks server availability |
| SET | `SET key value [EX seconds]` | Stores or updates a value |
| GET | `GET key` | Retrieves a value |
| DEL | `DEL key` | Deletes a key |
| EXISTS | `EXISTS key` | Checks whether a key exists |
| EXPIRE | `EXPIRE key seconds` | Sets key expiration |
| TTL | `TTL key` | Returns remaining key lifetime |
| PERSIST | `PERSIST key` | Removes key expiration |
| SAVE | `SAVE filename` | Saves the database to a file |
| LOAD | `LOAD filename` | Loads the database from a file |
| EXIT | `EXIT` | Closes the client connection |

## 4. Command Semantics

### PING

Checks whether the server is responding.

Request:

    PING

Response:

    PONG

### SET

Creates a key or replaces its existing value.

Request:

    SET language C++

Response:

    OK

Values may contain spaces.

Request:

    SET greeting Hello World

Response:

    OK

An optional expiration can be specified in seconds.

Request:

    SET session active EX 60

Response:

    OK

Expiration values must be positive integers.

### GET

Returns the value associated with a key.

Request:

    GET language

Response:

    C++

A missing or expired key returns:

    (nil)

### DEL

Deletes a key.

Returns `1` if the key was deleted and `0` if it did not exist.

### EXISTS

Returns `1` if the key exists and `0` otherwise.

### EXPIRE

Sets an expiration time on an existing key.

Syntax:

    EXPIRE key seconds

Returns `1` if expiration was set and `0` if the key does not exist or the expiration is invalid.

### TTL

Returns the remaining lifetime in seconds.

- `-2`: Key does not exist or has expired.
- `-1`: Key exists without expiration.
- Non-negative integer: Remaining lifetime in seconds.

### PERSIST

Removes the expiration from an existing key.

Returns `1` if expiration was removed and `0` if the key does not exist or has no expiration.

### SAVE

Writes the current database state to the specified file.

Syntax:

    SAVE filename

Returns `OK` on success or an error on failure.

### LOAD

Loads database state from the specified file.

Syntax:

    LOAD filename

Returns `OK` on success or an error on failure.

### EXIT

Closes the current client connection.

## 5. Responses and Errors

Successful commands return their documented response.

Invalid commands, missing arguments, extra arguments, invalid expiration values, and persistence failures return descriptive errors.

Errors use the `ERR` prefix.

## 6. Scope Limitations

The initial protocol does not support authentication, transactions, subscriptions, binary-safe values, or multiple commands within a single request line.

These features may be considered in future versions.
