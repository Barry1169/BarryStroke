// Host.h
// The host's function tables (suites) and the debug logger. Shared by every .cpp file.
//
// The suite pointers are still plain globals because Overlay.cpp, ShapeData.cpp and
// Render.cpp call them directly. loadSuites() is where they come from: which suites
// exist and which versions to ask for now lives in Shared/include/barry/HostSuites.h.
#pragma once
#include "ofxImageEffect.h"
#include "ofxParam.h"
#include "ofxDrawSuite.h"
#include "barry/HostSuites.h"

extern OfxHost               *gHost;        // stored in setHost
extern OfxImageEffectSuiteV1 *gEffectHost;  // fetched in Load
extern OfxPropertySuiteV1    *gPropHost;
extern OfxParameterSuiteV1   *gParamHost;
extern OfxDrawSuiteV1        *gDrawHost;    // optional suite

// Fetch every suite from the host and publish the globals. Returns false when a
// required suite is missing, which is what kOfxActionLoad must report.
bool loadSuites();

// Maximum number of points. One keyframeable parameter pair per point.
static const int kMaxPts = 16;

// Debug log. Off unless OFX_DEBUG_LOG is 1 (see Host.cpp). Writing is shared (barry/Logger.h).
void logLine(const char *text);
