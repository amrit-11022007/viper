#include <cassert>
#include <cmath>

#include "runtime/runtime.h"

int main() {
    assert(std::fabs(viper_sqrt(9.0) - 3.0) < 1e-9);
    assert(std::fabs(viper_sin(0.0)) < 1e-9);
    assert(std::fabs(viper_cos(0.0) - 1.0) < 1e-9);
    assert(std::fabs(viper_pow(2.0, 3.0) - 8.0) < 1e-9);
    assert(std::fabs(viper_abs(-7.0) - 7.0) < 1e-9);
}
