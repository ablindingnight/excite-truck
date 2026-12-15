// Code 0x8002B0A0-0x8002B0B0, imported verbatim from the upstream project (github.com/orangedude27/excite-truck,
// CC0; file src/auto/text_8002B0A0_.c), where its functions match exactly. Unit name is provisional.
// CLEANUP: automated-decompiler source with raw offsets and placeholder types; rewrite with real types
// before the PC port. Tricks are tagged MATCHING-AID.

float abs_float_value(double arg0) {
    double temp = (float)arg0;
    temp = __fabs(temp);
    return temp;
}
