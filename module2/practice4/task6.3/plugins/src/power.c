#include "plugin_api.h"

#include <stddef.h>
#include <math.h>

int calculate(double a, double b, double *result)
{
    if (result == NULL) {
        return 1;
    }

    *result = pow(a, b);
    return 0;
}
