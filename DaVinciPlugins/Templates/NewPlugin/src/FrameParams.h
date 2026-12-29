// FrameParams.h
// Every plain parameter the render needs, read ONCE per frame into one struct.
// Adding a control = add a field here and one line in FrameParams.cpp.
#pragma once
#include "Host.h"

struct FrameParams {
    double opacity = 100.0;   // percent: 0 = transparent, 100 = unchanged
};

FrameParams readFrameParams(OfxParamSetHandle paramSet, double time);
