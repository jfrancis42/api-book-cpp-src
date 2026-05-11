#pragma once
#include <chrono>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>

// Structured JSON logger.
// Thread-safe; writes one JSON object per line to std::cout.
class JsonLogger {
public:
    static JsonLogger &instance() {
        static JsonLogger inst;
        return inst;
    }

    void log(const std::string &level,
             const std::string &message,
             const std::string &extra_fields = "")
    {
        auto now = std::chrono::system_clock::now();
        auto ms  = std::chrono::duration_cast<std::chrono::milliseconds>(
                       now.time_since_epoch()).count();

        std::ostringstream oss;
        oss << "{\"ts\":" << ms
            << ",\"level\":\"" << level << "\""
            << ",\"msg\":\"" << escape(message) << "\"";
        if (!extra_fields.empty())
            oss << "," << extra_fields;
        oss << "}";

        std::lock_guard<std::mutex> lk(mu_);
        std::cout << oss.str() << "\n";
    }

    void info(const std::string &msg,  const std::string &extra = "") { log("INFO",  msg, extra); }
    void warn(const std::string &msg,  const std::string &extra = "") { log("WARN",  msg, extra); }
    void error(const std::string &msg, const std::string &extra = "") { log("ERROR", msg, extra); }

    // Build a field fragment: "key":"value"
    static std::string field(const std::string &k, const std::string &v) {
        return "\"" + k + "\":\"" + escape(v) + "\"";
    }
    static std::string field(const std::string &k, long long v) {
        return "\"" + k + "\":" + std::to_string(v);
    }

private:
    JsonLogger() = default;

    static std::string escape(const std::string &s) {
        std::string out;
        out.reserve(s.size());
        for (char c : s) {
            if      (c == '"')  out += "\\\"";
            else if (c == '\\') out += "\\\\";
            else if (c == '\n') out += "\\n";
            else                out += c;
        }
        return out;
    }

    std::mutex mu_;
};

#ifndef LOG_INFO
#  define LOG_INFO(msg, ...)  JsonLogger::instance().info(msg, ##__VA_ARGS__)
#endif
#ifndef LOG_WARN
#  define LOG_WARN(msg, ...)  JsonLogger::instance().warn(msg, ##__VA_ARGS__)
#endif
#ifndef LOG_ERROR
#  define LOG_ERROR(msg, ...) JsonLogger::instance().error(msg, ##__VA_ARGS__)
#endif
