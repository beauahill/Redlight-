#pragma once
#include <Arduino.h>

// Light tower + horn. Call celebrateBegin() once.
void celebrateBegin();
void celebrateStart(const String &reason);
void celebrateStop();
void celebrateBeep();   // short tone at the current volume
bool celebrateActive();
void celebrateStopAndWait();   // stop, and return once the horn file is closed
bool hornFilePresent();
String hornProblem();   // why the stored horn cannot play, or "" when it can
