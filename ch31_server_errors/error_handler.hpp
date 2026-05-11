#pragma once
#include <drogon/HttpResponse.h>
#include <drogon/HttpRequest.h>
#include <exception>

// Install global 404 and exception handlers into the Drogon app.
void install_error_handlers();

// Build a 404 response using the uniform error body format.
drogon::HttpResponsePtr make_404_response(const drogon::HttpRequestPtr &req);
