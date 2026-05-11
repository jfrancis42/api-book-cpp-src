#pragma once
#include <atomic>
#include <map>
#include <mutex>
#include <string>
#include <vector>
#include <algorithm>
#include <sstream>
#include <cstdint>

// Simple histogram with predefined buckets (milliseconds).
class Histogram {
public:
    explicit Histogram(std::vector<double> buckets = {5,10,25,50,100,250,500,1000,5000})
        : buckets_(std::move(buckets)),
          counts_(buckets_.size() + 1, 0)
    {}

    void observe(double value) {
        std::lock_guard<std::mutex> lk(mu_);
        ++total_;
        sum_ += value;
        for (std::size_t i = 0; i < buckets_.size(); ++i) {
            if (value <= buckets_[i]) { ++counts_[i]; break; }
        }
        ++counts_.back();  // +Inf bucket always counts
    }

    double sum() const { std::lock_guard<std::mutex> lk(mu_); return sum_; }
    std::int64_t count() const { std::lock_guard<std::mutex> lk(mu_); return total_; }

    // Returns Prometheus-format histogram lines for the given metric name.
    std::string to_prometheus(const std::string &name) const {
        std::lock_guard<std::mutex> lk(mu_);
        std::ostringstream oss;
        for (std::size_t i = 0; i < buckets_.size(); ++i) {
            oss << name << "_bucket{le=\"" << buckets_[i] << "\"} "
                << counts_[i] << "\n";
        }
        oss << name << "_bucket{le=\"+Inf\"} " << counts_.back() << "\n";
        oss << name << "_sum " << sum_ << "\n";
        oss << name << "_count " << total_ << "\n";
        return oss.str();
    }

private:
    std::vector<double>    buckets_;
    mutable std::vector<std::int64_t> counts_;
    double                 sum_{0};
    std::int64_t           total_{0};
    mutable std::mutex     mu_;
};

// Per-route request counters and latency histogram.
struct RequestMetrics {
    std::atomic<std::int64_t> requests_total{0};
    std::atomic<std::int64_t> errors_total{0};
    Histogram                 latency_ms;

    void record(double duration_ms, bool is_error) {
        ++requests_total;
        if (is_error) ++errors_total;
        latency_ms.observe(duration_ms);
    }
};

// Global metrics registry.
class MetricsRegistry {
public:
    static MetricsRegistry &instance() {
        static MetricsRegistry reg;
        return reg;
    }

    RequestMetrics &get(const std::string &route) {
        std::lock_guard<std::mutex> lk(mu_);
        return metrics_[route];
    }

    // Export all metrics in Prometheus text format.
    std::string to_prometheus() const {
        std::lock_guard<std::mutex> lk(mu_);
        std::ostringstream oss;
        oss << "# HELP http_requests_total Total HTTP requests\n";
        oss << "# TYPE http_requests_total counter\n";
        for (const auto &kv : metrics_) {
            oss << "http_requests_total{route=\"" << kv.first << "\"} "
                << kv.second.requests_total.load() << "\n";
        }
        oss << "# HELP http_errors_total HTTP errors (5xx)\n";
        oss << "# TYPE http_errors_total counter\n";
        for (const auto &kv : metrics_) {
            oss << "http_errors_total{route=\"" << kv.first << "\"} "
                << kv.second.errors_total.load() << "\n";
        }
        oss << "# HELP http_request_duration_ms Request latency histogram\n";
        oss << "# TYPE http_request_duration_ms histogram\n";
        for (const auto &kv : metrics_) {
            std::string prefix = "http_request_duration_ms{route=\"" + kv.first + "\"}";
            oss << kv.second.latency_ms.to_prometheus(prefix);
        }
        return oss.str();
    }

    void reset() {
        std::lock_guard<std::mutex> lk(mu_);
        metrics_.clear();
    }

private:
    mutable std::mutex                     mu_;
    std::map<std::string, RequestMetrics>  metrics_;
};
