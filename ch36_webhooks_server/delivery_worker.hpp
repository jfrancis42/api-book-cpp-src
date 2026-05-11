#pragma once
#include "webhook_delivery.hpp"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

// Callback type invoked after each delivery attempt.
// Parameters: the (updated) delivery with log entries appended.
using DeliveryResultCb = std::function<void(const WebhookDelivery &)>;

// Callback to actually send HTTP POST — injected so tests can replace it.
// Returns {status_code, error_msg}; status_code==0 means network error.
using HttpPostFn = std::function<std::pair<int,std::string>(
    const std::string &url,
    const std::string &body,
    const std::string &signature,
    const std::string &event_type)>;

class DeliveryWorker {
public:
    explicit DeliveryWorker(HttpPostFn http_post,
                            DeliveryResultCb on_done = {})
        : http_post_(std::move(http_post)),
          on_done_(std::move(on_done)),
          stop_(false)
    {
        thread_ = std::thread([this] { run(); });
    }

    ~DeliveryWorker() {
        {
            std::lock_guard<std::mutex> lk(mu_);
            stop_ = true;
        }
        cv_.notify_all();
        thread_.join();
    }

    // Enqueue a delivery for async processing.
    void enqueue(WebhookDelivery delivery) {
        std::lock_guard<std::mutex> lk(mu_);
        queue_.push_back(std::move(delivery));
        cv_.notify_one();
    }

    std::size_t queue_size() const {
        std::lock_guard<std::mutex> lk(mu_);
        return queue_.size();
    }

private:
    void run() {
        while (true) {
            WebhookDelivery delivery;
            {
                std::unique_lock<std::mutex> lk(mu_);
                cv_.wait(lk, [this] { return stop_ || !queue_.empty(); });
                if (stop_ && queue_.empty()) return;
                delivery = std::move(queue_.front());
                queue_.pop_front();
            }
            process(delivery);
        }
    }

    void process(WebhookDelivery &d) {
        for (int attempt = 0; attempt < d.max_attempts; ++attempt) {
            if (attempt > 0) {
                auto delay = retry_delay(attempt);
                std::this_thread::sleep_for(delay);
            }

            std::string sig = sign_payload(d.secret, d.payload);
            auto [status, err] = http_post_(d.url, d.payload, sig, d.event_type);

            DeliveryAttempt a;
            a.timestamp   = std::chrono::system_clock::now();
            a.status_code = status;
            a.success     = (status >= 200 && status < 300);
            a.error_msg   = err;
            d.log.push_back(a);

            if (a.success) break;
        }
        if (on_done_) on_done_(d);
    }

    HttpPostFn          http_post_;
    DeliveryResultCb    on_done_;
    std::atomic<bool>   stop_;
    mutable std::mutex  mu_;
    std::condition_variable cv_;
    std::deque<WebhookDelivery> queue_;
    std::thread         thread_;
};
