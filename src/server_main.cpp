#include <iostream>
#include <string>
#include <cerrno>
#include <cstring>

#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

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

int main() {
    Storage store;

    int serverSocket = socket(AF_INET, SOCK_STREAM, 0);

    if (serverSocket < 0) {
        cerr << "Socket creation failed\n";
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

    cout << "mini-Redis listening on 127.0.0.1:6380\n";

    while (true) {
        int clientSocket = accept(serverSocket, nullptr, nullptr);

        if (clientSocket < 0) {
            if (errno == EINTR) {
                continue;
            }

            cerr << "Accept failed\n";
            continue;
        }

        int noSignal = 1;
        if (setsockopt(clientSocket, SOL_SOCKET, SO_NOSIGPIPE,
                       &noSignal, sizeof(noSignal)) < 0) {
            close(clientSocket);
            continue;
        }

        cout << "Client connected\n";

        string buffer;
        char chunk[1024];
        bool clientConnected = true;

        while (clientConnected) {
            ssize_t bytesReceived = recv(clientSocket, chunk, sizeof(chunk), 0);

            if (bytesReceived < 0) {
                if (errno == EINTR) {
                    continue;
                }

                break;
            }

            if (bytesReceived == 0) {
                break;
            }

            buffer.append(chunk, static_cast<size_t>(bytesReceived));

            size_t newlinePosition;

            while ((newlinePosition = buffer.find('\n')) != string::npos) {
                string command = buffer.substr(0, newlinePosition);
                buffer.erase(0, newlinePosition + 1);

                if (!command.empty() && command.back() == '\r') {
                    command.pop_back();
                }

                if (command.empty()) {
                    continue;
                }

                string response;
                bool shouldContinue = executeCommand(command, store, response);

                if (!shouldContinue && response.empty()) {
                    clientConnected = false;
                    break;
                }

                response += "\n";

                if (!sendAll(clientSocket, response)) {
                    clientConnected = false;
                    break;
                }

                if (!shouldContinue) {
                    clientConnected = false;
                    break;
                }
            }
        }

        close(clientSocket);
        cout << "Client disconnected\n";
    }

    close(serverSocket);
    return 0;
}
