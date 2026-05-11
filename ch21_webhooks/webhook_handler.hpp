#pragma once
#include "signature.hpp"
#include <nlohmann/json.hpp>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <thread>
#include <atomic>
#include <stdexcept>

// ---------------------------------------------------------------------------
// WebhookEvent
//
// Parsed webhook delivery. The payload is stored as parsed JSON for easy
// access. Event type comes from X-GitHub-Event; delivery ID from
// X-GitHub-Delivery.
// ---------------------------------------------------------------------------
struct WebhookEvent {
    std::string event_type;   // "push", "pull_request", "issues", etc.
    std::string delivery_id;  // UUID from X-GitHub-Delivery
    nlohmann::json payload;   // parsed JSON body

    bool has_action() const {
        return payload.contains("action");
    }
    std::string action() const {
        return payload.value("action", "");
    }
};

// ---------------------------------------------------------------------------
// WebhookHandler
//
// Embedded HTTP server that:
//   - Listens on 127.0.0.1:<port> (port 0 = OS chooses)
//   - Accepts POST requests
//   - Verifies X-Hub-Signature-256 if a secret is configured
//   - Parses the event type and JSON payload
//   - Calls the registered callback
//
// Designed for single-threaded use in tests. start() spawns a background
// thread; stop() signals it to exit; received events are stored for inspection.
// ---------------------------------------------------------------------------
class WebhookHandler {
public:
    using EventCallback = std::function<void(const WebhookEvent&)>;

    // secret: if non-empty, verify X-Hub-Signature-256 on every request.
    //         Requests with invalid signatures are rejected (403).
    explicit WebhookHandler(std::string secret = "");
    ~WebhookHandler();

    WebhookHandler(const WebhookHandler&) = delete;
    WebhookHandler& operator=(const WebhookHandler&) = delete;

    int port() const { return port_; }

    // Register a callback invoked (on the handler thread) for each valid event.
    void on_event(EventCallback cb) { callback_ = std::move(cb); }

    // Start accepting connections in a background thread.
    void start();

    // Signal the background thread to stop and wait for it.
    void stop();

    // All events received since start() (or since last clear).
    const std::vector<WebhookEvent>& events() const { return events_; }
    void clear_events() { events_.clear(); }

    // Expose last rejection reason for tests
    const std::string& last_error() const { return last_error_; }

private:
    std::string secret_;
    int server_fd_{-1};
    int port_{0};
    std::atomic<bool> running_{false};
    std::thread thread_;
    EventCallback callback_;
    std::vector<WebhookEvent> events_;
    std::string last_error_;

    void accept_loop();
    bool handle_connection(int client_fd);
};
