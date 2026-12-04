#ifndef PLUGIN_API_H
#define PLUGIN_API_H

/* Every plugin exports exactly one operation with this interface.
   Return 0 on success and non-zero on an operation error. */
int calculate(double a, double b, double *result);

#endif
