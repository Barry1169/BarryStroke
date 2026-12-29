// Inspector.h
// The Inspector: the clips and every parameter the host shows the user.
#pragma once
#include "Host.h"

// DescribeInContext: clips and all parameters, in Inspector order.
OfxStatus describeInContext(OfxImageEffectHandle effect, OfxPropertySetHandle inArgs);
