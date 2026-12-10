#include "runtime.h"

#include <cmath>

extern "C" {

double viper_sqrt(double value) {
    return std::sqrt(value);
}

double viper_sin(double value) {
    return std::sin(value);
}

double viper_cos(double value) {
    return std::cos(value);
}

double viper_pow(double x, double y) {
    return std::pow(x, y);
}

double viper_abs(double value) {
    return std::abs(value);
}

}