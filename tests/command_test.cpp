#include <cstdlib>
#include <iostream>
#include <string>
#include <cstdio>

#include "CommandHandler.h"

using namespace std;

int main() {
    Storage store;
    string response;

    auto check = [](bool condition, const string& name) {
        if (!condition) {
            cerr << "FAIL: " << name << '\n';
            exit(1);
        }
        cout << "PASS: " << name << '\n';
    };

    auto run = [&](const string& command) {
        return executeCommand(command, store, response);
    };

    check(run("PING") && response == "PONG", "PING");
    check(run("ping") && response == "PONG", "Case-insensitive command");

    check(run("SET language C++") && response == "OK", "SET");
    check(run("GET language") && response == "C++", "GET");
    check(run("SET greeting Hello World") && response == "OK", "SET value with spaces");
    check(run("GET greeting") && response == "Hello World", "GET value with spaces");

    check(run("EXISTS language") && response == "1", "EXISTS existing key");
    check(run("DEL language") && response == "1", "DEL existing key");
    check(run("EXISTS language") && response == "0", "EXISTS deleted key");
    check(run("GET language") && response == "(nil)", "GET missing key");

    check(run("SET session active") && response == "OK", "SET session");
    check(run("EXPIRE session 30") && response == "1", "EXPIRE");
    check(run("TTL session") && stoll(response) >= 0, "TTL active key");
    check(run("PERSIST session") && response == "1", "PERSIST");
    check(run("TTL session") && response == "-1", "TTL persistent key");

    check(run("SET temporary active EX 30") && response == "OK", "SET with EX");
    check(run("TTL temporary") && stoll(response) >= 0, "SET EX TTL");

    check(run("SET saved_key persistent_value") && response == "OK", "SET snapshot key");
    check(run("SAVE build/command_snapshot.rdb") && response == "OK", "SAVE");

    check(run("DEL saved_key") && response == "1", "Delete before LOAD");
    check(run("LOAD build/command_snapshot.rdb") && response == "OK", "LOAD");
    check(run("GET saved_key") && response == "persistent_value", "Recover snapshot value");

    check(run("UNKNOWN") && response == "ERR Unknown command", "Unknown command");
    check(run("GET") && response.find("ERR ") == 0, "Missing argument");
    check(run("GET language extra") && response.find("ERR ") == 0, "Extra argument");
    check(run("SET invalid value EX 0") &&
          response == "ERR TTL must be a positive integer", "Reject invalid SET TTL");
    check(run("EXPIRE session abc") &&
          response == "ERR Expiration must be a positive integer", "Reject invalid EXPIRE");
    check(run("PING extra") && response == "ERR PING takes no arguments",
          "Reject extra PING argument");
    check(run("EXIT extra") && response == "ERR EXIT takes no arguments",
          "Reject extra EXIT argument");
    check(!run("EXIT"), "EXIT closes connection");
    check(run("") && response.empty(), "Ignore empty command");

    remove("build/command_snapshot.rdb");

    cout << "\nAll command tests passed!\n";
    return 0;
}
