#include "stock_controller.hpp"

#include "util.hpp"

namespace inventory {

std::string StockController::usage() const {
    return "stock receive <sku> <quantity> | stock low | stock reorder | stock value";
}

Result StockController::handle(const std::vector<std::string>& args) {
    if (args.empty()) {
        return {false, "usage: " + usage()};
    }
    const std::string& action = args[0];

    if (action == "receive") {
        if (args.size() != 3) {
            return {false, "usage: stock receive <sku> <quantity>"};
        }
        int quantity = 0;
        if (!parse_int(args[2], quantity)) {
            return {false, "quantity must be a whole number"};
        }
        return service_.receive_stock(args[1], quantity);
    }

    if (action == "low") {
        const std::vector<Product> low = service_.low_stock();
        if (low.empty()) {
            return {true, "nothing is low on stock"};
        }
        std::string text;
        for (const Product& product : low) {
            text += product.sku + "  qty " + std::to_string(product.quantity) + " (reorder at " +
                    std::to_string(product.reorder_level) + ")\n";
        }
        return {true, text};
    }

    if (action == "reorder") {
        const std::vector<ReorderLine> plan = service_.reorder_plan();
        if (plan.empty()) {
            return {true, "nothing to reorder"};
        }
        std::string text;
        std::int64_t total = 0;
        for (const ReorderLine& line : plan) {
            text += line.sku + "  order " + std::to_string(line.suggested) + " (have " +
                    std::to_string(line.quantity) + ", cost " + format_money(line.cost_cents) + ")\n";
            total += line.cost_cents;
        }
        text += "total: " + format_money(total);
        return {true, text};
    }

    if (action == "value") {
        return {true, "stock value: " + format_money(service_.stock_value_cents())};
    }

    return {false, "unknown stock command '" + action + "'. usage: " + usage()};
}

}  // namespace inventory
