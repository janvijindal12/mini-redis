#include "CommandHandler.h"
#include <algorithm>
#include <cctype>
#include <sstream>

using namespace std;

string toUpper(string value) {
    transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) { return static_cast<char>(toupper(c)); });
    return value;
}

bool readSingleArgument(istringstream& input, string& argument) {
    string extra;
    return (input >> argument) && !(input >> extra);
}

bool executeCommand(
    const string& line,
    Storage& store,
    string& response
) {
    istringstream input(line);
    string command;
    input >> command;
    command = toUpper(command);
    response.clear();

    if (command.empty()) return true;

    if (command == "EXIT") {
        string extra;
        if (input >> extra) {
            response = "ERR EXIT takes no arguments";
            return true;
        }
        return false;
    }

    if (command == "PING") {
        string extra;
        if (input >> extra) {
            response = "ERR PING takes no arguments";
        } else {
            response = "PONG";
        }
        return true;
    }

    if (command == "SET") {
        string key;
        string remaining;

        if (!(input >> key)) {
            response = "ERR Usage: SET <key> <value> [EX seconds]";
            return true;
        }

        getline(input >> ws, remaining);

        if (remaining.empty()) {
            response = "ERR Usage: SET <key> <value> [EX seconds]";
            return true;
        }

        istringstream tail(remaining);
        string word;
        string previous;
        string last;

        while (tail >> word) {
            previous = last;
            last = word;
        }

        if (toUpper(previous) == "EX") {
            size_t position = 0;
            int ttl = 0;

            try {
                ttl = stoi(last, &position);
            } catch (...) {
                response = "ERR TTL must be a positive integer";
                return true;
            }

            if (position != last.size() || ttl <= 0) {
                response = "ERR TTL must be a positive integer";
                return true;
            }

            size_t exPosition = remaining.rfind(" " + previous + " " + last);

            if (exPosition == string::npos) {
                response = "ERR Invalid TTL format";
                return true;
            }

            string value = remaining.substr(0, exPosition);

            if (value.empty()) {
                response = "ERR Usage: SET <key> <value> [EX seconds]";
                return true;
            }

            store.set(key, value, ttl);
        } else {
            store.set(key, remaining);
        }

        response = "OK";
        return true;
    }

    if (command == "GET" || command == "DEL" ||
        command == "EXISTS" || command == "TTL" ||
        command == "PERSIST") {
        string key;

        if (!readSingleArgument(input, key)) {
            response = "ERR Usage: " + command + " <key>";
            return true;
        }

        if (command == "GET") {
            string value;
            response = store.get(key, value) ? value : "(nil)";
        } else if (command == "DEL") {
            response = store.remove(key) ? "1" : "0";
        } else if (command == "EXISTS") {
            response = store.exists(key) ? "1" : "0";
        } else if (command == "TTL") {
            response = to_string(store.ttl(key));
        } else {
            response = store.persist(key) ? "1" : "0";
        }

        return true;
    }

    if (command == "EXPIRE") {
        string key;
        string secondsText;
        string extra;

        if (!(input >> key >> secondsText) || (input >> extra)) {
            response = "ERR Usage: EXPIRE <key> <seconds>";
            return true;
        }

        size_t position = 0;
        int secondsValue = 0;

        try {
            secondsValue = stoi(secondsText, &position);
        } catch (...) {
            response = "ERR Expiration must be a positive integer";
            return true;
        }

        if (position != secondsText.size() || secondsValue <= 0) {
            response = "ERR Expiration must be a positive integer";
            return true;
        }

        response = store.expire(key, secondsValue) ? "1" : "0";
        return true;
    }

    if (command == "SAVE" || command == "LOAD") {
        string filename;

        if (!readSingleArgument(input, filename)) {
            response = "ERR Usage: " + command + " <filename>";
            return true;
        }

        bool success = command == "SAVE"
            ? store.save(filename)
            : store.load(filename);

        response = success ? "OK" : "ERR Persistence operation failed";
        return true;
    }

    response = "ERR Unknown command";
    return true;
}
