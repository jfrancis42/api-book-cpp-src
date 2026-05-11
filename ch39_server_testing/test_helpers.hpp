#pragma once
#include <drogon/drogon.h>
#include <gtest/gtest.h>
#include <json/value.h>
#include <json/reader.h>
#include <curl/curl.h>
#include <string>
#include <thread>
#include <chrono>
#include <mutex>

// ---- Server lifecycle helpers -------------------------------------------

inline void start_server(int port = 18090)
{
    static std::once_flag once;
    std::call_once(once, [port] {
        drogon::app()
            .addListener("127.0.0.1", port)
            .setThreadNum(2)
            .setLogLevel(trantor::Logger::kError);

        std::thread([] { drogon::app().run(); }).detach();
        // Wait for the server to start
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
    });
}

// ---- libcurl HTTP helpers -----------------------------------------------

struct Response {
    long        status{0};
    Json::Value json;
    std::string body;
};

namespace detail {
    inline std::size_t curl_write(char *ptr, std::size_t, std::size_t nmemb, void *ud) {
        static_cast<std::string *>(ud)->append(ptr, nmemb);
        return nmemb;
    }
}

inline Response make_request(
    const std::string &method,
    const std::string &path,
    const std::string &body_str = "",
    int port = 18090)
{
    Response resp;
    CURL *curl = curl_easy_init();
    if (!curl) return resp;

    std::string url = "http://127.0.0.1:" + std::to_string(port) + path;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, detail::curl_write);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp.body);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 5000L);

    struct curl_slist *hdrs = nullptr;
    hdrs = curl_slist_append(hdrs, "Content-Type: application/json");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);

    if (method == "POST") {
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body_str.c_str());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE,
                         static_cast<long>(body_str.size()));
    } else if (method == "PUT") {
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "PUT");
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body_str.c_str());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE,
                         static_cast<long>(body_str.size()));
    } else if (method == "DELETE") {
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, "DELETE");
    }
    // else GET (default)

    curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &resp.status);
    curl_slist_free_all(hdrs);
    curl_easy_cleanup(curl);

    if (!resp.body.empty()) {
        Json::Reader reader;
        reader.parse(resp.body, resp.json);
    }
    return resp;
}

inline Response GET(const std::string &path, int port = 18090) {
    return make_request("GET", path, "", port);
}
inline Response POST(const std::string &path, const std::string &body, int port = 18090) {
    return make_request("POST", path, body, port);
}
inline Response PUT(const std::string &path, const std::string &body, int port = 18090) {
    return make_request("PUT", path, body, port);
}
inline Response DEL(const std::string &path, int port = 18090) {
    return make_request("DELETE", path, "", port);
}

// ---- Assertion helpers --------------------------------------------------

inline void assert_status(const Response &r, int expected_code) {
    EXPECT_EQ(r.status, static_cast<long>(expected_code))
        << "Body: " << r.body;
}

inline void assert_json_field(const Response &r,
                               const std::string &field,
                               const std::string &expected)
{
    ASSERT_TRUE(r.json.isMember(field))
        << "Missing field: " << field << " in: " << r.body;
    EXPECT_EQ(r.json[field].asString(), expected);
}

inline void assert_json_field_int(const Response &r,
                                   const std::string &field,
                                   int expected)
{
    ASSERT_TRUE(r.json.isMember(field))
        << "Missing field: " << field;
    EXPECT_EQ(r.json[field].asInt(), expected);
}
