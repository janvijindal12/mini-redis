#include <iostream>
#include <string>
#include <unordered_map>
#include <cerrno>
#include <cstring>

#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/event.h>


#include "Storage.h"
#include "CommandHandler.h"

using namespace std;

bool sendAll(int clientSocket, const string& message) {
    size_t totalSent = 0;

    while (totalSent < message.size()) {
        ssize_t sent = send(
            clientSocket,
            message.data() + totalSent,
            message.size() - totalSent,
            0
        );

        if (sent < 0) {
            if (errno == EINTR) {
                continue;
            }

            return false;
        }

        if (sent == 0) {
            return false;
        }

        totalSent += static_cast<size_t>(sent);
    }

    return true;
}

bool setNonBlocking(int socketFd) {
    int flags = fcntl(socketFd, F_GETFL, 0);

    if (flags < 0) {
        return false;
    }

    return fcntl(socketFd, F_SETFL, flags | O_NONBLOCK) >= 0;
}

struct ClientState {
    string inputBuffer;
    string outputBuffer;
    size_t bytesSent = 0;
    bool closeAfterWrite = false;
};

bool updateEvent(int kqueueFd, int socketFd, int filter, int flags) {
    struct kevent event;
    EV_SET(&event, socketFd, filter, flags, 0, 0, nullptr);
    return kevent(kqueueFd, &event, 1, nullptr, 0, nullptr) >= 0;
}

void acceptClients(
    int serverSocket,
    int kqueueFd,
    unordered_map<int, ClientState>& clients
) {
    while (true) {
        int clientSocket = accept(serverSocket, nullptr, nullptr);

        if (clientSocket < 0) {
            if (errno == EINTR) {
                continue;
            }

            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            }

            cerr << "Accept failed: " << strerror(errno) << '\n';
            break;
        }

        int noSignal = 1;

        if (setsockopt(clientSocket, SOL_SOCKET, SO_NOSIGPIPE,
                       &noSignal, sizeof(noSignal)) < 0 ||
            !setNonBlocking(clientSocket) ||
            !updateEvent(kqueueFd, clientSocket, EVFILT_READ, EV_ADD)) {
            close(clientSocket);
            continue;
        }

        clients.emplace(clientSocket, ClientState{});
        cout << "Client connected: " << clientSocket << '\n';
    }
}

void removeClient(
    int socketFd,
    int kqueueFd,
    unordered_map<int, ClientState>& clients
) {
    updateEvent(kqueueFd, socketFd, EVFILT_READ, EV_DELETE);
    updateEvent(kqueueFd, socketFd, EVFILT_WRITE, EV_DELETE);
    close(socketFd);
    clients.erase(socketFd);
    cout << "Client disconnected: " << socketFd << '\n';
}

void handleClientRead(
    int socketFd,
    int kqueueFd,
    unordered_map<int, ClientState>& clients,
    Storage& store
) {
    char chunk[4096];

    while (true) {
        ssize_t received = recv(socketFd, chunk, sizeof(chunk), 0);

        if (received < 0) {
            if (errno == EINTR) {
                continue;
            }

            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                break;
            }

            removeClient(socketFd, kqueueFd, clients);
            return;
        }

        if (received == 0) {
            ClientState& client = clients.at(socketFd);
            client.closeAfterWrite = true;

            if (client.outputBuffer.empty()) {
                removeClient(socketFd, kqueueFd, clients);
                return;
            }

            if (!updateEvent(kqueueFd, socketFd, EVFILT_WRITE, EV_ADD)) {
                removeClient(socketFd, kqueueFd, clients);
            }

            return;
        }

        ClientState& client = clients.at(socketFd);
        client.inputBuffer.append(chunk, static_cast<size_t>(received));

        size_t newlinePosition;

        while ((newlinePosition = client.inputBuffer.find('\n')) != string::npos) {
            string command = client.inputBuffer.substr(0, newlinePosition);
            client.inputBuffer.erase(0, newlinePosition + 1);

            if (!command.empty() && command.back() == '\r') {
                command.pop_back();
            }

            if (command.empty()) {
                continue;
            }

            string response;
            bool shouldContinue = executeCommand(command, store, response);

            if (!shouldContinue && response.empty()) {
                client.closeAfterWrite = true;

                if (client.outputBuffer.empty()) {
                    removeClient(socketFd, kqueueFd, clients);
                    return;
                }

                break;
            }

            response += "\n";
            client.outputBuffer += response;

            if (!shouldContinue) {
                client.closeAfterWrite = true;
                break;
            }
        }

        if (!client.outputBuffer.empty()) {
            if (!updateEvent(kqueueFd, socketFd, EVFILT_WRITE, EV_ADD)) {
                removeClient(socketFd, kqueueFd, clients);
            }
            return;
        }

        if (client.closeAfterWrite) {
            removeClient(socketFd, kqueueFd, clients);
            return;
        }
    }
}

void handleClientWrite(
    int socketFd,
    int kqueueFd,
    unordered_map<int, ClientState>& clients
) {
    ClientState& client = clients.at(socketFd);

    while (client.bytesSent < client.outputBuffer.size()) {
        ssize_t sent = send(
            socketFd,
            client.outputBuffer.data() + client.bytesSent,
            client.outputBuffer.size() - client.bytesSent,
            0
        );

        if (sent < 0) {
            if (errno == EINTR) {
                continue;
            }

            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                return;
            }

            removeClient(socketFd, kqueueFd, clients);
            return;
        }

        if (sent == 0) {
            removeClient(socketFd, kqueueFd, clients);
            return;
        }

        client.bytesSent += static_cast<size_t>(sent);
    }

    client.outputBuffer.clear();
    client.bytesSent = 0;

    updateEvent(kqueueFd, socketFd, EVFILT_WRITE, EV_DELETE);

    if (client.closeAfterWrite) {
        removeClient(socketFd, kqueueFd, clients);
    }
}

int main() {
    Storage store;

    int serverSocket = socket(AF_INET, SOCK_STREAM, 0);

    if (serverSocket < 0) {
        cerr << "Socket creation failed\n";
        return 1;
    }

    if (!setNonBlocking(serverSocket)) {
        cerr << "Failed to set server socket non-blocking\n";
        close(serverSocket);
        return 1;
    }

    int reuse = 1;
    setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    sockaddr_in serverAddress{};
    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(6380);
    serverAddress.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    if (::bind(
        serverSocket,
        reinterpret_cast<sockaddr*>(&serverAddress),
        sizeof(serverAddress)
    ) < 0) {
        cerr << "Bind failed: " << strerror(errno) << '\n';
        close(serverSocket);
        return 1;
    }

    if (listen(serverSocket, 5) < 0) {
        cerr << "Listen failed\n";
        close(serverSocket);
        return 1;
    }

    int kqueueFd = kqueue();

    if (kqueueFd < 0) {
        cerr << "Failed to create kqueue: " << strerror(errno) << '\n';
        close(serverSocket);
        return 1;
    }

    struct kevent serverEvent;
    EV_SET(&serverEvent, serverSocket, EVFILT_READ, EV_ADD, 0, 0, nullptr);

    if (kevent(kqueueFd, &serverEvent, 1, nullptr, 0, nullptr) < 0) {
        cerr << "Failed to register server socket: " << strerror(errno) << '\n';
        close(kqueueFd);
        close(serverSocket);
        return 1;
    }

    unordered_map<int, ClientState> clients;
    const int MAX_EVENTS = 64;
    struct kevent events[MAX_EVENTS];

    cout << "mini-Redis listening on 127.0.0.1:6380\n";

    while (true) {
        int eventCount = kevent(
            kqueueFd,
            nullptr,
            0,
            events,
            MAX_EVENTS,
            nullptr
        );

        if (eventCount < 0) {
            if (errno == EINTR) {
                continue;
            }

            cerr << "kqueue wait failed: " << strerror(errno) << '\n';
            break;
        }

        for (int i = 0; i < eventCount; i++) {
            int socketFd = static_cast<int>(events[i].ident);

            if (events[i].flags & EV_ERROR) {
                if (socketFd == serverSocket) {
                    cerr << "Listening socket event error\n";
                    continue;
                }

                if (clients.count(socketFd)) {
                    removeClient(socketFd, kqueueFd, clients);
                }

                continue;
            }

            if (socketFd == serverSocket) {
                acceptClients(serverSocket, kqueueFd, clients);
                continue;
            }

            if (!clients.count(socketFd)) {
                continue;
            }

            if (events[i].filter == EVFILT_READ) {
                handleClientRead(socketFd, kqueueFd, clients, store);
            } else if (events[i].filter == EVFILT_WRITE) {
                handleClientWrite(socketFd, kqueueFd, clients);
            }
        }
    }

    close(serverSocket);
    return 0;
}
