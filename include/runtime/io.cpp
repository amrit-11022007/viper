#include <iostream>
#include <limits>
#include <string>

#include "runtime.h"

extern "C" {
    void viper_emit_number(double val) {
        std::cout << val << '\n';
    }
    void viper_emit_string(const char* val) {
        std::cout << val << '\n';
    }
    double viper_absorb_number(const char* val) {
        double value{};
        std::cout << val << ' ' << std::flush;
        if (!(std::cin >> value)) {
            std::cerr << "Failed to read a number.\n";
            return std::numeric_limits<double>::quiet_NaN();
        }
        return value;
    }
    char* viper_absorb_string(const char* val) {
        static thread_local std::string value;
        std::cout << val << ' ' << std::flush;
        if (!(std::cin >> std::ws) || !std::getline(std::cin, value)) {
            std::cerr << "Failed to read a string.\n";
            return nullptr;
        }
        return value.data();
    }
}