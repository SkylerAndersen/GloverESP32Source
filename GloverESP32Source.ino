
/*
 * ============================================================
 * CS 576 - Computer Networks and Distributed Systems
 * Project: Stenography Gloves
 * File: GloverESP32Source.ino
 * ============================================================
 *
 * PURPOSE:
 * Main entry point for both ESP32-S3 stenography gloves.
 *
 * PRIMARY / RIGHT:
 * - Reads five local finger states.
 * - Receives five remote finger states over ESP-NOW.
 * - Combines both hands into one Payload.
 * - Recognizes stable ten-finger test chords.
 * - Displays diagnostic information.
 *
 * SECONDARY / LEFT:
 * - Reads five local finger states.
 * - Transmits the states over ESP-NOW.
 * - Displays local diagnostic information.
 *
 * PROGRAM FLOW:
 *
 * sensors_main()
 *       |
 *       v
 * communication_main()
 *       |
 *       v
 * Payload
 *       |
 *       v
 * recognition_main()  [PRIMARY ONLY]
 *
 * ============================================================
 */

#include "sensors.h"
#include "communication.h"
#include "recognition.h"
#include "client_endpoint.h"

#define BAUDRATE 115200

// ============================================================
// 1. SENSOR ARRAYS
// ============================================================

constexpr int NUM_SENSORS = 5;

// GPIO pins assigned to five finger positions.
uint32_t pinIDsLeftToRight[NUM_SENSORS];

// Voltage values for physical sensor mode.
float voltagesLeftToRight[NUM_SENSORS];

// Binary finger states.
uint32_t sensorData[NUM_SENSORS] = {0};


// ============================================================
// 2. SAMPLE INDEX AND DEBUG TIMING
// ============================================================

/*
 * The Payload contains an index field.
 *
 * This local index cycles from 0 through 4.
 *
 * It is not the ESP-NOW packet sequence number.
 */

uint32_t requestIndex = 0;

// Print glove status approximately every second.
constexpr uint32_t DEBUG_INTERVAL_MS = 1000;

uint32_t lastDebugMs = 0;

// Most recent combined or local payload.
Payload latestPayload{};


// ============================================================
// 3. PRINT SENSOR ARRAY
// ============================================================

void printSensorArray(const int values[5]) {

    Serial.print("[");

    for (int i = 0; i < NUM_SENSORS; ++i) {

        if (i > 0) {
            Serial.print(", ");
        }

        Serial.print(values[i]);
    }

    Serial.print("]");
}


// ============================================================
// 4. DEBUG GLOVE STATUS
// ============================================================

void debugPayload(const Payload& payload) {

    Serial.println();
    Serial.println("=== GLOVE STATUS ===");

    Serial.print("Role: ");

    Serial.println(
        payload.role == Role::PRIMARY
            ? "PRIMARY"
            : "SECONDARY"
    );

    Serial.print("Hand: ");

    Serial.println(
        payload.hand == Hand::RIGHT
            ? "RIGHT"
            : "LEFT"
    );

    Serial.print("Index: ");
    Serial.println(payload.index);

    if (payload.role == Role::PRIMARY) {

        const bool peerFresh =
            communication_has_fresh_peer();

        Serial.print("Peer connected: ");

        Serial.println(
            peerFresh ? "YES" : "NO"
        );

        Serial.print("Left:  ");
        printSensorArray(payload.left);
        Serial.println();

        Serial.print("Right: ");
        printSensorArray(payload.right);
        Serial.println();

        if (!peerFresh) {

            Serial.println(
                "WARNING: Secondary data missing or stale"
            );
        }

    } else {

        Serial.print("Local fingers: ");
        printSensorArray(payload.fingers);
        Serial.println();
    }

    Serial.println("====================");
}


// ============================================================
// 5. SETUP
// ============================================================

void setup() {

    // Start USB Serial communication.
    Serial.begin(BAUDRATE);

    // Allow native USB Serial to initialize.
    delay(2000);

    Serial.println();
    Serial.println("============================");
    Serial.println("CS 576 STENOGRAPHY GLOVES");
    Serial.println("============================");

    // Initialize sensor system.
    sensors_init(
        pinIDsLeftToRight,
        voltagesLeftToRight,
        sensorData
    );

    // Initialize ESP-NOW communication.
    communication_init();

#if GLOVE_IS_PRIMARY

    // The primary performs chord recognition.
    recognition_init();
    client_endpoint_setup();

#else

    Serial.println(
        "Recognition disabled on secondary."
    );

#endif

    Serial.println("Setup complete.");
}


// ============================================================
// 6. MAIN LOOP
// ============================================================

void loop() {

    // --------------------------------------------------------
    // STEP 1: UPDATE LOCAL FINGER STATES
    // --------------------------------------------------------

    sensors_main(
        pinIDsLeftToRight,
        voltagesLeftToRight,
        sensorData
    );

    // --------------------------------------------------------
    // STEP 2: SEND OR RECEIVE WIRELESS SENSOR DATA
    // --------------------------------------------------------

    latestPayload = communication_main(
        sensorData,
        requestIndex
    );

    // --------------------------------------------------------
    // STEP 3: RECOGNIZE COMBINED TEN-FINGER CHORDS
    // --------------------------------------------------------

#if GLOVE_IS_PRIMARY

    /*
     * Only recognize patterns when the secondary's
     * data is recent.
     *
     * Recognition runs every loop iteration, allowing
     * the stability timer to operate independently
     * of the one-second debug printing interval.
     */

    const bool peerFresh =
        communication_has_fresh_peer();

    recognition_main(
        latestPayload,
        peerFresh
    );

    client_endpoint_main(latestPayload);

#endif

    // --------------------------------------------------------
    // STEP 4: PRINT PERIODIC DEBUG INFORMATION
    // --------------------------------------------------------

    const uint32_t now = millis();

    if (static_cast<uint32_t>(
            now - lastDebugMs
        ) >= DEBUG_INTERVAL_MS) {

        lastDebugMs = now;

        debugPayload(latestPayload);

        // Preserve original sample-index behavior.
        requestIndex = (requestIndex + 1) % 5;
    }

    // --------------------------------------------------------
    // STEP 5: YIELD TO ESP32 SYSTEM TASKS
    // --------------------------------------------------------

    delay(1);
}
