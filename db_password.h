#pragma once
#include <cstdlib>
#include <stdexcept>
#include <string>

inline std::string poolDatabasePassword()
{
    const char *value = std::getenv("POOL_DB_PASSWORD");
    if (!value || !*value)
        throw std::runtime_error("Set POOL_DB_PASSWORD before running the database test.");
    return value;
}
