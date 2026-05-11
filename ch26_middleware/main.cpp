#include <drogon/drogon.h>
#include "logging_filter.hpp"
#include "cors_filter.hpp"
#include "auth_filter.hpp"

int main()
{
    drogon::app()
        .addListener("0.0.0.0", 8080)
        .setThreadNum(4)
        .run();
    return 0;
}
