#include <drogon/drogon.h>
#include <drogon/HttpController.h>
#include "openapi_builder.hpp"
#include <json/value.h>
#include <json/writer.h>
#include <string>

static const std::string SWAGGER_UI_HTML = R"html(
<!DOCTYPE html>
<html>
<head>
  <title>API Docs</title>
  <meta charset="utf-8"/>
  <link rel="stylesheet"
        href="https://unpkg.com/swagger-ui-dist@5/swagger-ui.css"/>
</head>
<body>
<div id="swagger-ui"></div>
<script src="https://unpkg.com/swagger-ui-dist@5/swagger-ui-bundle.js"></script>
<script>
  SwaggerUIBundle({
    url: "/openapi.json",
    dom_id: '#swagger-ui',
    presets: [SwaggerUIBundle.presets.apis, SwaggerUIBundle.SwaggerUIStandalonePreset],
    layout: "StandaloneLayout"
  });
</script>
</body>
</html>
)html";

// Build the spec once at startup
static Json::Value build_spec()
{
    OpenApiBuilder builder("Todo API", "1.0.0");
    builder.add_schema("Todo",  generate_schema<TodoTag>());
    builder.add_schema("User",  generate_schema<UserTag>());

    builder.add_operation({
        .method   = "get",
        .path     = "/todos",
        .summary  = "List all todos",
        .tag      = "todos",
        .response_schema_ref = "#/components/schemas/Todo",
    });
    builder.add_operation({
        .method   = "post",
        .path     = "/todos",
        .summary  = "Create a todo",
        .tag      = "todos",
        .request_schema_ref  = "#/components/schemas/Todo",
        .response_schema_ref = "#/components/schemas/Todo",
        .response_code       = 201,
    });
    builder.add_operation({
        .method   = "get",
        .path     = "/todos/{id}",
        .summary  = "Get a todo",
        .tag      = "todos",
        .params   = {"id"},
        .response_schema_ref = "#/components/schemas/Todo",
    });
    return builder.build();
}

static const Json::Value g_spec = build_spec();

class DocsController : public drogon::HttpController<DocsController> {
public:
    void getSpec(const drogon::HttpRequestPtr &,
                 std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        cb(drogon::HttpResponse::newHttpJsonResponse(g_spec));
    }

    void getSwaggerUi(const drogon::HttpRequestPtr &,
                      std::function<void(const drogon::HttpResponsePtr &)> &&cb)
    {
        auto resp = drogon::HttpResponse::newHttpResponse();
        resp->setContentTypeCode(drogon::CT_TEXT_HTML);
        resp->setBody(SWAGGER_UI_HTML);
        cb(resp);
    }

    METHOD_LIST_BEGIN
    ADD_METHOD_TO(DocsController::getSpec,      "/openapi.json", drogon::Get);
    ADD_METHOD_TO(DocsController::getSwaggerUi, "/docs",         drogon::Get);
    METHOD_LIST_END
};

int main()
{
    drogon::app()
        .addListener("0.0.0.0", 8080)
        .setThreadNum(4)
        .run();
    return 0;
}
