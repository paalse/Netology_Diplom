#pragma once

#include <string.h>
#include <set>
#include "../Common/database.h"

std::set<std::string> indexator(database& DB, std::string inLink);

