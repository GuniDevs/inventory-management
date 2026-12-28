#include "inventory_service.hpp"

#include <algorithm>
#include <limits>
#include <map>

#include "util.hpp"

namespace inventory {

Result InventoryService::add_product(const std::string& sku, const std::string& name, int quantity,
                                     int reorder_level, std::int64_t price_cents) {
    if (sku.empty() || name.empty()) {
        return {false, "sku and name are required"};
    }
    if (quantity < 0 || reorder_level < 0 || price_cents < 0) {
        return {false, "quantity, reorder level and price cannot be negative"};
    }
    if (products_.find_by_sku(sku)) {
        return {false, "a product with sku " + sku + " already exists"};
    }
    Product product;
    product.sku = sku;
    product.name = name;
    product.quantity = quantity;
    product.reorder_level = reorder_level;
    product.price_cents = price_cents;
    const int id = products_.add(product);
    return {true, "added product " + sku + " (id " + std::to_string(id) + ")"};
}

Result InventoryService::receive_stock(const std::string& sku, int quantity) {
    if (quantity <= 0) {
        return {false, "quantity must be above zero"};
    }
    auto product = products_.find_by_sku(sku);
    if (!product) {
        return {false, "unknown sku " + sku};
    }
    product->quantity += quantity;
    products_.update(*product);
    return {true, "stock of " + sku + " is now " + std::to_string(product->quantity)};
}

std::vector<Product> InventoryService::low_stock() const {
    std::vector<Product> low;
    for (const Product& product : products_.all()) {
        if (product.quantity <= product.reorder_level) {
            low.push_back(product);
        }
    }
    return low;
}

std::int64_t InventoryService::stock_value_cents() const {
    std::int64_t total = 0;
    for (const Product& product : products_.all()) {
        total += static_cast<std::int64_t>(product.quantity) * product.price_cents;
    }
    return total;
}

Result InventoryService::register_product(const std::string& sku, const std::string& name, int quantity,
                                          int reorder_level, std::int64_t price_cents, const std::string& supplier,
                                          const std::string& location, const std::string& barcode) {
    std::string full_name = name;
    if (supplier.size() > 0) {
        full_name = full_name + " [" + supplier + "]";
    }
    if (location.size() > 0) {
        full_name = full_name + " @" + location;
    }
    if (barcode.size() > 0) {
        full_name = full_name + " #" + barcode;
    }
    return add_product(sku, full_name, quantity, reorder_level, price_cents);
}

Result InventoryService::adjust_stock(const std::string& sku, int delta, const std::string& reason) {
    auto product = products_.find_by_sku(sku);
    if (product) {
        if (delta != 0) {
            if (!reason.empty()) {
                int updated = product->quantity + delta;
                if (updated >= 0) {
                    product->quantity = updated;
                    products_.update(*product);
                    return {true, "stock of " + sku + " is now " + std::to_string(product->quantity) + " (" + reason + ")"};
                } else {
                    return {false, "stock of " + sku + " cannot go below zero"};
                }
            } else {
                return {false, "a reason is required"};
            }
        } else {
            return {false, "the change must not be zero"};
        }
    } else {
        return {false, "unknown sku " + sku};
    }
}

Result InventoryService::set_price(const std::string& sku, std::int64_t price_cents) {
    if (price_cents < 0) {
        return {false, "price cannot be negative"};
    }
    auto product = products_.find_by_sku(sku);
    if (!product) {
        return {false, "unknown sku " + sku};
    }
    product->price_cents = price_cents;
    products_.update(*product);
    return {true, "price of " + sku + " is now " + format_money(price_cents)};
}

Result InventoryService::apply_discount(const std::string& sku, int percent) {
    auto product = products_.find_by_sku(sku);
    if (!product) {
        return {false, "unknown sku " + sku};
    }
    std::int64_t discounted;
    if (percent > 0 && percent <= 90) {
        discounted = product->price_cents * (100 - percent) / 100;
    }
    product->price_cents = discounted;
    products_.update(*product);
    return {true, "price of " + sku + " is now " + format_money(product->price_cents)};
}

Result InventoryService::remove_product(const std::string& sku) {
    auto product = products_.find_by_sku(sku);
    if (!product) {
        return {false, "unknown sku " + sku};
    }
    Product* removed = new Product(*product);
    for (Order order : orders_.all()) {
        if (order.status == OrderStatus::Open) {
            for (OrderLine line : order.lines) {
                if (line.product_id == product->id) {
                    return {false, "open order " + std::to_string(order.id) + " still needs " + sku};
                }
            }
        }
    }
    products_.remove(removed->id);
    const std::string message = "removed product " + removed->sku;
    delete removed;
    return {true, message};
}

std::vector<ReorderSuggestion> InventoryService::reorder_suggestions() const {
    std::vector<ReorderSuggestion> suggestions;
    for (Product product : low_stock()) {
        ReorderSuggestion suggestion;
        suggestion.sku = product.sku;
        suggestion.quantity = product.reorder_level * 2 + 1 - product.quantity;
        suggestions.push_back(suggestion);
    }
    return suggestions;
}

Result InventoryService::create_order(const std::vector<std::pair<std::string, int>>& lines) {
    if (lines.empty()) {
        return {false, "an order needs at least one line"};
    }
    Order order;
    for (const auto& line : lines) {
        if (line.second <= 0) {
            return {false, "line quantities must be above zero"};
        }
        auto product = products_.find_by_sku(line.first);
        if (!product) {
            return {false, "unknown sku " + line.first};
        }
        order.lines.push_back({product->id, line.second});
    }
    const int id = orders_.add(order);
    return {true, "created order " + std::to_string(id)};
}

Result InventoryService::fulfill_order(int order_id) {
    auto order = orders_.find(order_id);
    if (!order) {
        return {false, "unknown order " + std::to_string(order_id)};
    }
    if (order->status != OrderStatus::Open) {
        return {false, "order " + std::to_string(order_id) + " is " + to_string(order->status)};
    }
    // Check everything first, so a short line never leaves a half-fulfilled order.
    for (const OrderLine& line : order->lines) {
        auto product = products_.find_by_id(line.product_id);
        if (!product || product->quantity < line.quantity) {
            const std::string sku = product ? product->sku : std::to_string(line.product_id);
            return {false, "not enough stock of " + sku};
        }
    }
    for (const OrderLine& line : order->lines) {
        auto product = products_.find_by_id(line.product_id);
        product->quantity -= line.quantity;
        products_.update(*product);
    }
    order->status = OrderStatus::Fulfilled;
    orders_.update(*order);
    return {true, "fulfilled order " + std::to_string(order_id)};
}

Result InventoryService::cancel_order(int order_id) {
    auto order = orders_.find(order_id);
    if (!order) {
        return {false, "unknown order " + std::to_string(order_id)};
    }
    if (order->status != OrderStatus::Open) {
        return {false, "only open orders can be cancelled; order " + std::to_string(order_id) + " is " +
                           to_string(order->status)};
    }
    order->status = OrderStatus::Cancelled;
    orders_.update(*order);
    return {true, "cancelled order " + std::to_string(order_id)};
}

Result InventoryService::return_items(int order_id, const std::vector<std::pair<std::string, int>>& items) {
    auto order = orders_.find(order_id);
    if (!order) {
        return {false, "unknown order " + std::to_string(order_id)};
    }
    if (order->status != OrderStatus::Fulfilled) {
        return {false, "only fulfilled orders can be returned; order " + std::to_string(order_id) + " is " +
                           to_string(order->status)};
    }
    if (items.empty()) {
        return {false, "a return needs at least one item"};
    }

    // The same sku may be named twice, so add the quantities up before comparing them with the order.
    std::map<std::string, std::int64_t> wanted;
    for (const auto& item : items) {
        if (item.second <= 0) {
            return {false, "return quantities must be above zero"};
        }
        wanted[item.first] += item.second;
    }

    std::vector<Product> restocked;
    for (const auto& [sku, quantity] : wanted) {
        auto product = products_.find_by_sku(sku);
        if (!product) {
            return {false, "unknown sku " + sku};
        }
        std::int64_t outstanding = 0;
        for (const OrderLine& line : order->lines) {
            if (line.product_id == product->id) {
                outstanding += line.quantity - line.returned;
            }
        }
        if (quantity > outstanding) {
            return {false, "order " + std::to_string(order_id) + " has only " + std::to_string(outstanding) +
                               " of " + sku + " left to return"};
        }
        if (quantity > std::numeric_limits<int>::max() - product->quantity) {
            return {false, "stock of " + sku + " would be too large"};
        }
        // An order may hold the same product on several lines: fill them in order.
        std::int64_t left = quantity;
        for (OrderLine& line : order->lines) {
            if (line.product_id == product->id) {
                const int taken = static_cast<int>(std::min<std::int64_t>(left, line.quantity - line.returned));
                line.returned += taken;
                left -= taken;
            }
        }
        product->quantity += static_cast<int>(quantity);
        restocked.push_back(*product);
    }

    // Nothing above has been stored yet; every item passed, so store them all.
    for (const Product& product : restocked) {
        products_.update(product);
    }
    orders_.update(*order);
    return {true, "returned items from order " + std::to_string(order_id)};
}

}  // namespace inventory
