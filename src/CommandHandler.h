#ifndef COMMAND_HANDLER_H
#define COMMAND_HANDLER_H

#include <string>
#include "Storage.h"

bool executeCommand(
    const std::string& line,
    Storage& store,
    std::string& response
);

#endif
