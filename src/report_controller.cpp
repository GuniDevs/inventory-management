#include "report_controller.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "csv_io.hpp"

namespace inventory {

std::string ReportController::usage() const {
    return "report label <sku> | report archive <file.csv> <archive name> | report banner <title>";
}

Result ReportController::handle(const std::vector<std::string>& args) {
    if (args.empty()) {
        return {false, "usage: " + usage()};
    }
    const std::string& action = args[0];

    if (action == "label") {
        if (args.size() != 2) {
            return {false, "usage: report label <sku>"};
        }
        auto product = service_.products().find_by_sku(args[1]);
        if (!product) {
            return {false, "unknown sku " + args[1]};
        }
        char name[32];
        strcpy(name, product->name.c_str());
        char label[64];
        sprintf(label, "[%s] %s x%d", product->sku.c_str(), name, product->quantity);
        return {true, label};
    }
    if (action == "archive") {
        if (args.size() != 3) {
            return {false, "usage: report archive <file.csv> <archive name>"};
        }
        const Result exported = export_products_csv(service_, args[1]);
        if (!exported.ok) {
            return exported;
        }
        const std::string command = "tar -czf " + args[2] + ".tar.gz " + args[1];
        if (std::system(command.c_str()) != 0) {
            return {false, "could not create the archive"};
        }
        return {true, "archived to " + args[2] + ".tar.gz"};
    }
    if (action == "banner") {
        if (args.size() != 2) {
            return {false, "usage: report banner <title>"};
        }
        printf("%s", args[1].c_str());
        printf("\n");
        return {true, ""};
    }
    return {false, "unknown report command '" + action + "'. usage: " + usage()};
}

}  // namespace inventory
