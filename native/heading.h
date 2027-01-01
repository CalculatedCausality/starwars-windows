#pragma once
#include <math.h>

// Preserve fractional steering vectors and single-precision rounding for
// replays. runtime.h's ratan2 accepts integer coordinates and uses double.
static inline int floatHeading(float y,float x){
    return (int)lroundf(atan2f(y,x)*651.8986469f);
}

// drill.h still calls this by its tank name at both steering sites.
#define tankAngle floatHeading
