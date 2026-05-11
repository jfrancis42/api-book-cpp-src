#include <drogon/drogon.h>
#include "health_controller.hpp"

int main()
{
    drogon::app()
        .addListener("0.0.0.0", 8080)
        .setThreadNum(4)
        .run();
    return 0;
}
