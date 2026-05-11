#pragma once
#include <json/value.h>
#include <string>
#include <vector>
#include <map>

// ---- Schema primitives ---------------------------------------------------

inline Json::Value schema_string(const std::string &description = "")
{
    Json::Value s;
    s["type"] = "string";
    if (!description.empty()) s["description"] = description;
    return s;
}

inline Json::Value schema_integer(const std::string &description = "")
{
    Json::Value s;
    s["type"] = "integer";
    if (!description.empty()) s["description"] = description;
    return s;
}

inline Json::Value schema_boolean(const std::string &description = "")
{
    Json::Value s;
    s["type"] = "boolean";
    if (!description.empty()) s["description"] = description;
    return s;
}

inline Json::Value schema_array(Json::Value items)
{
    Json::Value s;
    s["type"]  = "array";
    s["items"] = std::move(items);
    return s;
}

// ---- Predefined schema for our Todo entity ------------------------------
// generate_schema<Todo>() returns the JSON Schema object for Todo.
// For a compile-time reflection system we would use template specialisation;
// here we specialise by tag type.

struct TodoTag {};
struct UserTag {};

template <typename T>
Json::Value generate_schema();

template <>
inline Json::Value generate_schema<TodoTag>()
{
    Json::Value s;
    s["type"] = "object";
    s["required"] = Json::arrayValue;
    s["required"].append("id");
    s["required"].append("title");

    Json::Value props;
    props["id"]        = schema_integer("Unique identifier");
    props["title"]     = schema_string("Todo title");
    props["done"]      = schema_boolean("Completion status");
    props["owner"]     = schema_string("Owner username");
    s["properties"]    = std::move(props);
    return s;
}

template <>
inline Json::Value generate_schema<UserTag>()
{
    Json::Value s;
    s["type"] = "object";
    s["required"] = Json::arrayValue;
    s["required"].append("id");
    s["required"].append("username");

    Json::Value props;
    props["id"]       = schema_integer("Unique identifier");
    props["username"] = schema_string("Login name");
    props["email"]    = schema_string("Email address");
    s["properties"]   = std::move(props);
    return s;
}

// ---- OpenApiBuilder ------------------------------------------------------

class OpenApiBuilder {
public:
    explicit OpenApiBuilder(std::string title, std::string version)
        : title_(std::move(title)), version_(std::move(version))
    {}

    // Add a component schema.
    OpenApiBuilder &add_schema(const std::string &name, Json::Value schema) {
        schemas_[name] = std::move(schema);
        return *this;
    }

    struct OperationSpec {
        std::string method;      // "get", "post", "put", "delete", "patch"
        std::string path;
        std::string summary;
        std::string tag;
        std::vector<std::string> params;      // param names (path params)
        std::string request_schema_ref;       // e.g. "#/components/schemas/Todo"
        std::string response_schema_ref;
        int         response_code{200};
    };

    OpenApiBuilder &add_operation(OperationSpec op) {
        ops_.push_back(std::move(op));
        return *this;
    }

    // Build the complete OpenAPI 3.1 JSON object.
    Json::Value build() const {
        Json::Value doc;
        doc["openapi"] = "3.1.0";
        doc["info"]["title"]   = title_;
        doc["info"]["version"] = version_;

        // Components / schemas
        Json::Value components;
        for (const auto &kv : schemas_)
            components["schemas"][kv.first] = kv.second;
        doc["components"] = components;

        // Paths
        Json::Value paths;
        for (const auto &op : ops_) {
            Json::Value operation;
            operation["summary"] = op.summary;
            if (!op.tag.empty()) {
                operation["tags"] = Json::arrayValue;
                operation["tags"].append(op.tag);
            }

            // Path parameters
            if (!op.params.empty()) {
                operation["parameters"] = Json::arrayValue;
                for (const auto &p : op.params) {
                    Json::Value param;
                    param["name"]     = p;
                    param["in"]       = "path";
                    param["required"] = true;
                    param["schema"]["type"] = "integer";
                    operation["parameters"].append(param);
                }
            }

            // Request body
            if (!op.request_schema_ref.empty()) {
                operation["requestBody"]["required"] = true;
                operation["requestBody"]["content"]
                    ["application/json"]["schema"]["$ref"] = op.request_schema_ref;
            }

            // Response
            std::string code = std::to_string(op.response_code);
            operation["responses"][code]["description"] = "OK";
            if (!op.response_schema_ref.empty()) {
                operation["responses"][code]["content"]
                    ["application/json"]["schema"]["$ref"] = op.response_schema_ref;
            }

            paths[op.path][op.method] = operation;
        }
        doc["paths"] = paths;
        return doc;
    }

private:
    std::string          title_;
    std::string          version_;
    std::map<std::string, Json::Value> schemas_;
    std::vector<OperationSpec> ops_;
};
