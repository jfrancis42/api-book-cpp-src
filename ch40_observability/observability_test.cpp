#include "metrics.hpp"
#include "json_logger.hpp"
#include <gtest/gtest.h>
#include <sstream>
#include <streambuf>
#include <string>

// ---- Prometheus text format output -------------------------------------

TEST(PrometheusOutput, CounterLines) {
    MetricsRegistry reg;
    // Use the local instance, not global
    // We'll call to_prometheus directly on a local registry
    // Since MetricsRegistry has no local instance method, test via global
    MetricsRegistry::instance().reset();
    MetricsRegistry::instance().get("/test").record(5.0, false);
    MetricsRegistry::instance().get("/test").record(15.0, false);
    MetricsRegistry::instance().get("/test").record(200.0, true);

    std::string prom = MetricsRegistry::instance().to_prometheus();
    EXPECT_NE(prom.find("http_requests_total{route=\"/test\"} 3"), std::string::npos)
        << "Prometheus output:\n" << prom;
    EXPECT_NE(prom.find("http_errors_total{route=\"/test\"} 1"), std::string::npos);
}

TEST(PrometheusOutput, HistogramBuckets) {
    MetricsRegistry::instance().reset();
    MetricsRegistry::instance().get("/api").record(5.0, false);

    std::string prom = MetricsRegistry::instance().to_prometheus();
    EXPECT_NE(prom.find("http_request_duration_ms"), std::string::npos);
    EXPECT_NE(prom.find("_bucket{"), std::string::npos);
    EXPECT_NE(prom.find("+Inf"), std::string::npos);
}

TEST(PrometheusOutput, TypeAnnotations) {
    MetricsRegistry::instance().reset();
    MetricsRegistry::instance().get("/x").record(1.0, false);
    std::string prom = MetricsRegistry::instance().to_prometheus();
    EXPECT_NE(prom.find("# TYPE http_requests_total counter"), std::string::npos);
    EXPECT_NE(prom.find("# TYPE http_request_duration_ms histogram"), std::string::npos);
}

// ---- Metrics counting --------------------------------------------------

TEST(MetricsCounting, TotalRequests) {
    MetricsRegistry::instance().reset();
    auto &m = MetricsRegistry::instance().get("/count");
    m.record(1.0, false);
    m.record(2.0, false);
    m.record(3.0, true);
    EXPECT_EQ(m.requests_total.load(), 3);
    EXPECT_EQ(m.errors_total.load(),   1);
}

TEST(MetricsCounting, LatencyHistogram) {
    MetricsRegistry::instance().reset();
    auto &m = MetricsRegistry::instance().get("/lat");
    m.record(5.0, false);
    m.record(25.0, false);
    m.record(1000.0, false);
    EXPECT_EQ(m.latency_ms.count(), 3);
    EXPECT_GE(m.latency_ms.sum(), 1030.0);
}

// ---- Request log format ------------------------------------------------

TEST(LogFormat, JsonFields) {
    // Capture stdout
    std::ostringstream oss;
    auto *old_buf = std::cout.rdbuf(oss.rdbuf());

    JsonLogger::instance().info("test message",
        JsonLogger::field("path", "/api/v1/users") + "," +
        JsonLogger::field("duration_ms", static_cast<long long>(42)));

    std::cout.rdbuf(old_buf);

    std::string output = oss.str();
    EXPECT_NE(output.find("\"level\":\"INFO\""), std::string::npos) << output;
    EXPECT_NE(output.find("\"msg\":\"test message\""), std::string::npos) << output;
    EXPECT_NE(output.find("\"path\":\"/api/v1/users\""), std::string::npos) << output;
    EXPECT_NE(output.find("\"duration_ms\":42"), std::string::npos) << output;
}

TEST(LogFormat, IsValidJsonStructure) {
    std::ostringstream oss;
    auto *old_buf = std::cout.rdbuf(oss.rdbuf());
    JsonLogger::instance().info("ping");
    std::cout.rdbuf(old_buf);

    std::string line = oss.str();
    EXPECT_EQ(line.front(), '{');
    // Find closing } (last non-whitespace char)
    auto pos = line.find_last_not_of(" \n\r\t");
    ASSERT_NE(pos, std::string::npos);
    EXPECT_EQ(line[pos], '}');
}
