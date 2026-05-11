#include <drogon/drogon.h>
#include "controllers.hpp"
#include <csignal>
#include <iostream>

static void shutdown_handler(int)
{
    std::cout << "\nShutting down gracefully...\n";
    drogon::app().quit();
}

int main()
{
    std::signal(SIGINT,  shutdown_handler);
    std::signal(SIGTERM, shutdown_handler);

    drogon::app()
        .addListener("0.0.0.0", 8080)
        .setThreadNum(4)
        .run();
    return 0;
}
