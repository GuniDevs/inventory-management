#pragma once

#include "controller.hpp"
#include "inventory_service.hpp"

namespace inventory {

// report label <sku>
// report archive <file.csv> <archive name>
// report banner <title>
class ReportController : public Controller {
public:
    explicit ReportController(InventoryService& service) : service_(service) {}

    std::string name() const override { return "report"; }
    std::string usage() const override;
    Result handle(const std::vector<std::string>& args) override;

private:
    InventoryService& service_;
};

}  // namespace inventory
