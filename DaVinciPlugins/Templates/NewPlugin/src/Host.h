// Host.h
// The host's function tables (suites) and the debug logger. Shared by every .cpp file.
//
// The suite pointers are plain globals because the render and inspector code call
// them directly. loadSuites() is where they come from: which suites exist and which
// versions to ask for lives in Shared/include/barry/HostSuites.h.
#pragma once
#include "ofxImageEffect.h"
#include "ofxParam.h"
#include "barry/HostSuites.h"

extern OfxHost               *gHost;        // stored in setHost
extern OfxImageEffectSuiteV1 *gEffectHost;  // fetched in Load
extern OfxPropertySuiteV1    *gPropHost;
extern OfxParameterSuiteV1   *gParamHost;

// Fetch every suite from the host and publish the globals. Returns false when a
// required suite is missing, which is what kOfxActionLoad must report.
bool loadSuites();

// Debug log. Off unless OFX_DEBUG_LOG is 1 (see Host.cpp).
void logLine(const char *text);
