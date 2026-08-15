#ifndef TARGET_NATIVE

#include <Arduino.h>
#include "telemetry_manager.h"

TelemetryManager node;

void setup() {
    // Initialize serial communication
    Serial.begin(115200);
    
    // S3 CDC Serial wait
    delay(1000);
    
    Serial.println("==================================================");
    Serial.println("         OFF-GRID SWARM MESH NODE - V0            ");
    Serial.println("==================================================");
    
    if (node.begin()) {
        Serial.println("[System Setup] System initialized successfully.");
    } else {
        // Unattended operation: never brick on init failure. Sleep briefly and
        // let the watchdog/reboot cycle retry; a hung while(true) would drain
        // the battery to zero with zero telemetry.
        Serial.println("[System Setup] ERROR: System initialization failed. Deep-sleeping and retrying.");
        node.getPowerManager().enterDeepSleep(30000);
    }
}

void loop() {
    // Keep processing telemetry state machine and mesh packets
    node.update();
}

#endif // TARGET_NATIVE
