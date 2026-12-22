#pragma once

// Joins the home WiFi in the background, so the buttons, lights and horn work
// from the moment the light has power, with or without a network.
void wifiBegin();
bool wifiReady();     // true once the light has joined for the first time
void wifiForget();    // erase the WiFi details and the password, then restart
