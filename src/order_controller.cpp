#include "order_controller.hpp"

#include <utility>

#include "util.hpp"

namespace inventory {
namespace {

// Reads "<sku>:<quantity>" words from args[first] on. Returns a failed Result naming the first bad word.
Result parse_lines(const std::vector<std::string>& args, std::size_t first,
                   std::vector<std::pair<std::string, int>>& lines) {
    for (std::size_t i = first; i < args.size(); i++) {
        const std::size_t colon = args[i].rfind(':');
        int quantity = 0;
        if (colon == std::string::npos || colon == 0 || !parse_int(args[i].substr(colon + 1), quantity)) {
            return {false, "each line must look like <sku>:<quantity>, got '" + args[i] + "'"};
        }
        lines.emplace_back(args[i].substr(0, colon), quantity);
    }
    return {true, ""};
}

}  // namespace

std::string OrderController::usage() const {
    return "order create <sku:quantity>... | order fulfill <id> | order cancel <id> | "
           "order return <id> <sku:quantity>... | order list [status]";
}

Result OrderController::handle(const std::vector<std::string>& args) {
    if (args.empty()) {
        return {false, "usage: " + usage()};
    }
    const std::string& action = args[0];

    if (action == "create") {
        std::vector<std::pair<std::string, int>> lines;
        const Result parsed = parse_lines(args, 1, lines);
        return parsed.ok ? service_.create_order(lines) : parsed;
    }

    if (action == "return") {
        int id = 0;
        if (args.size() < 3 || !parse_int(args[1], id)) {
            return {false, "usage: order return <id> <sku:quantity>..."};
        }
        std::vector<std::pair<std::string, int>> items;
        const Result parsed = parse_lines(args, 2, items);
        return parsed.ok ? service_.return_items(id, items) : parsed;
    }

    if (action == "fulfill" || action == "cancel") {
        int id = 0;
        if (args.size() != 2 || !parse_int(args[1], id)) {
            return {false, "usage: order " + action + " <id>"};
        }
        return action == "fulfill" ? service_.fulfill_order(id) : service_.cancel_order(id);
    }

    if (action == "list") {
        std::optional<OrderStatus> wanted;
        if (args.size() > 1) {
            wanted = parse_order_status(args[1]);
            if (args.size() > 2 || !wanted) {
                return {false, "usage: order list [open|fulfilled|cancelled]"};
            }
        }
        const std::vector<Order> orders = service_.orders().all();
        if (orders.empty()) {
            return {true, "no orders yet"};
        }
        std::string text;
        for (const Order& order : orders) {
            if (wanted && order.status != *wanted) {
                continue;
            }
            text += "order " + std::to_string(order.id) + "  " + to_string(order.status) + "  " +
                    std::to_string(order.lines.size()) + " line(s)\n";
        }
        if (text.empty()) {
            return {true, "no " + to_string(*wanted) + " orders"};
        }
        return {true, text};
    }

    return {false, "unknown order command '" + action + "'. usage: " + usage()};
}

}  // namespace inventory
