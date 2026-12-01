#include <iostream>
#include <string>
#include "CommandHandler.h"

int main() {
    Storage store;
    std::string line;
    std::string response;

    while (true) {
        std::cout << "mini-redis> ";

        if (!std::getline(std::cin, line)) {
            break;
        }

        bool shouldContinue = executeCommand(line, store, response);

        if (!shouldContinue) {
            break;
        }

        if (!response.empty()) {
            std::cout << response << '\n';
        }
    }

    return 0;
}
