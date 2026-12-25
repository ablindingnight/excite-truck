// Single-precision fabs wrapper imported from github.com/orangedude27/excite-truck (CC0).

float abs_float_value(double x) {
    double temp = (float)x;
    temp = __fabs(temp);
    return temp;
}
