#include "models.hpp"

namespace inventory {

std::string to_string(OrderStatus status) {
    switch (status) {
        case OrderStatus::Open:
            return "open";
        case OrderStatus::Fulfilled:
            return "fulfilled";
        case OrderStatus::Cancelled:
            return "cancelled";
    }
    return "unknown";
}

std::optional<OrderStatus> parse_order_status(const std::string& text) {
    for (OrderStatus status : {OrderStatus::Open, OrderStatus::Fulfilled, OrderStatus::Cancelled}) {
        if (to_string(status) == text) {
            return status;
        }
    }
    return std::nullopt;
}

}  // namespace inventory
