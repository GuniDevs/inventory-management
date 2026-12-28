#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace inventory {

struct Product {
    int id = 0;
    std::string sku;
    std::string name;
    int quantity = 0;
    int reorder_level = 0;
    std::int64_t price_cents = 0;
};

enum class OrderStatus { Open, Fulfilled, Cancelled };

struct OrderLine {
    int product_id = 0;
    int quantity = 0;
    int returned = 0;  // units sent back after the order was fulfilled
};

struct Order {
    int id = 0;
    std::vector<OrderLine> lines;
    OrderStatus status = OrderStatus::Open;
};

// How many units of a product to order so it is back above its reorder level.
struct ReorderSuggestion {
    std::string sku;
    std::int64_t quantity = 0;
};

// What every service call and controller returns: did it work, and a message for the user.
struct Result {
    bool ok = false;
    std::string message;
};

std::string to_string(OrderStatus status);

// The status named by the text to_string() gives, or nothing when the text names no status.
std::optional<OrderStatus> parse_order_status(const std::string& text);

}  // namespace inventory
