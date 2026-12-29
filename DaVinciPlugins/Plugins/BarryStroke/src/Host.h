// Host.h
// The host's function tables (suites) and the debug logger. Shared by every .cpp file.
//
// The suite pointers are still plain globals because Render.cpp and the region
// actions call them directly. barrySuites() is where they come from: which
// suites exist and which versions to ask for now lives in
// Shared/include/barry/HostSuites.h instead of being repeated here.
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

// Debug log. Same file, same default (on) and same call sites as before, but the
// writing, the format and the thread safety now come from barry/Logger.h.
void logLine(const char *text);
