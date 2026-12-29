// Render.h
// The Render action: the pixel loop. Today it multiplies the source by Opacity.
#pragma once
#include "Host.h"

OfxStatus render(OfxImageEffectHandle effect, OfxPropertySetHandle inArgs);
