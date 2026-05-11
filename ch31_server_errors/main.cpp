#include <drogon/drogon.h>
#include "error_handler.hpp"
#include "app_error.hpp"
#include <drogon/HttpController.h>

class DemoController : public drogon::HttpController<DemoController> {
public:
    void throwNotFound(const drogon::HttpRequestPtr & /*req*/,
                       std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        throw NotFoundError("item not found");
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(DemoController::throwNotFound, "/demo/missing", drogon::Get);
    METHOD_LIST_END
};

int main()
{
    install_error_handlers();
    drogon::app()
        .addListener("0.0.0.0", 8080)
        .setThreadNum(4)
        .run();
    return 0;
}
