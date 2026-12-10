#pragma once

extern "C" {
    void viper_emit_number(double val);
    void viper_emit_string(const char* val);
    double viper_absorb_number(const char* val);
    char* viper_absorb_string(const char* val);

    double viper_sqrt(double value);
    double viper_sin(double value);
    double viper_cos(double value);
    double viper_pow(double x, double y);
    double viper_abs(double value);
}