#include "plugin_api.h"

int calculate(double a, double b, double *result)
{
    if (result == 0 || b == 0.0) {
        return 1;
    }
    *result = a / b;
    return 0;
}
