
/*
 * ============================================================
 * CS 576 - Computer Networks and Distributed Systems
 * Project: Stenography Gloves
 * File: sensors.cpp
 * ============================================================
 *
 * PURPOSE:
 * Produces five binary finger readings for each ESP32-S3.
 *
 * SENSOR OUTPUT:
 *
 * 0 = Finger straight
 * 1 = Finger bent
 *
 * MODES:
 *
 * 1. Simulation mode: No physical sensors required.
 * 2. Physical mode: Reads real flex sensor voltages.
 * 3. Disabled mode: All finger states are zero.
 *
 * CURRENT TEST:
 *
 * PRIMARY / RIGHT:
 *   Fixed pattern: [1, 0, 0, 0, 1]
 *
 * SECONDARY / LEFT:
 *   Cycles through nine patterns every two seconds.
 *
 * This allows us to verify that the primary combines
 * independent readings from both gloves.
 *
 * ============================================================
 */

#include "sensors.h"
#include "communication.h"
#include <Arduino.h>

// ============================================================
// 1. SENSOR CONFIGURATION
// ============================================================

// Number of finger sensors per glove.
constexpr int NUM_SENSORS = 5;

/*
 * SIMULATION CONFIGURATION
 *
 * Current software-only test:
 *
 * ENABLE_SENSOR_SIMULATION = 1
 * ENABLE_FLEX_SENSORS      = 0
 *
 * When physical sensors are connected:
 *
 * ENABLE_SENSOR_SIMULATION = 0
 * ENABLE_FLEX_SENSORS      = 1
 */

#define ENABLE_SENSOR_SIMULATION 1
#define ENABLE_FLEX_SENSORS 0

// Prevent conflicting sensor modes.
#if ENABLE_SENSOR_SIMULATION && ENABLE_FLEX_SENSORS
#error "Simulation and physical sensors cannot both be enabled."
#endif


// ============================================================
// 2. SIMULATION PATTERNS
// ============================================================

/*
 * Finger positions:
 *
 * [Finger 1, Finger 2, Finger 3, Finger 4, Finger 5]
 *
 * The secondary cycles through these patterns.
 */

constexpr uint32_t SIMULATION_INTERVAL_MS = 2000;

static const uint32_t TEST_PATTERNS[][NUM_SENSORS] = {

    {0, 0, 0, 0, 0},  // All straight

    {1, 0, 0, 0, 0},  // Finger 1 bent

    {0, 1, 0, 0, 0},  // Finger 2 bent

    {0, 0, 1, 0, 0},  // Finger 3 bent

    {0, 0, 0, 1, 0},  // Finger 4 bent

    {0, 0, 0, 0, 1},  // Finger 5 bent

    {1, 0, 1, 0, 0},  // Fingers 1 and 3

    {0, 1, 0, 1, 0},  // Fingers 2 and 4

    {1, 1, 1, 1, 1}   // All bent
};

constexpr uint32_t NUM_TEST_PATTERNS =
    sizeof(TEST_PATTERNS) / sizeof(TEST_PATTERNS[0]);


// ============================================================
// 3. PRIMARY / RIGHT SIMULATION PATTERN
// ============================================================

/*
 * The primary uses this fixed pattern.
 *
 * Keeping the right hand constant allows us to
 * confirm that the changing left-hand readings
 * come from the secondary glove.
 */

static const uint32_t RIGHT_TEST_PATTERN[NUM_SENSORS] = {
    1, 0, 0, 0, 1
};


// ============================================================
// 4. PHYSICAL FLEX SENSOR CONFIGURATION
// ============================================================

/*
 * These are placeholder thresholds in millivolts.
 *
 * They must be calibrated with real sensor measurements
 * before relying on physical finger classification.
 */

static const uint32_t FLEX_THRESHOLD_MV[NUM_SENSORS] = {

    1650,
    1650,
    1650,
    1650,
    1650
};

/*
 * Proposed voltage-divider circuit:
 *
 * 3.3V
 *   |
 * Flex sensor
 *   |
 * ADC input
 *   |
 * 10k resistor
 *   |
 * GND
 *
 * With this arrangement, increased flex resistance
 * generally decreases the measured ADC voltage.
 */

constexpr bool BENT_WHEN_VOLTAGE_DECREASES = true;


// ============================================================
// 5. INITIALIZE SENSOR MODULE
// ============================================================

void sensors_init(
    uint32_t* pinIDsLeftToRight,
    float* voltagesLeftToRight,
    uint32_t* sensorData
) {

    // Verify all required arrays are available.
    if (pinIDsLeftToRight == nullptr ||
        voltagesLeftToRight == nullptr ||
        sensorData == nullptr) {

        Serial.println("ERROR: Invalid sensor arrays.");
        return;
    }

    // Preserve the team's original GPIO assignments.
    pinIDsLeftToRight[0] = 2;
    pinIDsLeftToRight[1] = 4;
    pinIDsLeftToRight[2] = 5;
    pinIDsLeftToRight[3] = 6;
    pinIDsLeftToRight[4] = 7;

    // Clear all sensor readings.
    for (int i = 0; i < NUM_SENSORS; ++i) {

        voltagesLeftToRight[i] = 0.0f;
        sensorData[i] = 0;
    }

#if ENABLE_FLEX_SENSORS

    // Set ADC resolution for physical sensors.
    analogReadResolution(12);

    // Configure all five sensor inputs.
    for (int i = 0; i < NUM_SENSORS; ++i) {

        pinMode(
            pinIDsLeftToRight[i],
            INPUT
        );

        analogSetPinAttenuation(
            pinIDsLeftToRight[i],
            ADC_11db
        );
    }

#endif

    // Print initialization information.
    Serial.println();
    Serial.println("=== SENSOR INITIALIZATION ===");

    Serial.print("Number of sensors: ");
    Serial.println(NUM_SENSORS);

#if ENABLE_SENSOR_SIMULATION

    Serial.println("Sensor mode: SIMULATION");

#if GLOVE_IS_PRIMARY

    Serial.println("Simulation role: PRIMARY / RIGHT");
    Serial.println("Pattern type: FIXED");
    Serial.println("Fixed pattern: [1, 0, 0, 0, 1]");

#else

    Serial.println("Simulation role: SECONDARY / LEFT");
    Serial.println("Pattern type: CYCLING");

    Serial.print("Number of patterns: ");
    Serial.println(NUM_TEST_PATTERNS);

    Serial.print("Pattern interval (ms): ");
    Serial.println(SIMULATION_INTERVAL_MS);

#endif

#elif ENABLE_FLEX_SENSORS

    Serial.println("Sensor mode: PHYSICAL");
    Serial.println("ADC voltage readings enabled.");

#else

    Serial.println("Sensor mode: DISABLED");
    Serial.println("All finger readings set to zero.");

#endif

    Serial.println("=============================");
}


// ============================================================
// 6. READ AND PROCESS SENSOR DATA
// ============================================================

void sensors_main(
    uint32_t* pinIDsLeftToRight,
    float* voltagesLeftToRight,
    uint32_t* sensorData
) {

    // Ensure output arrays are valid.
    if (voltagesLeftToRight == nullptr ||
        sensorData == nullptr) {

        return;
    }

    // --------------------------------------------------------
    // MODE A: SIMULATED FINGER READINGS
    // --------------------------------------------------------

#if ENABLE_SENSOR_SIMULATION

#if GLOVE_IS_PRIMARY

    /*
     * PRIMARY / RIGHT
     *
     * Always generates:
     *
     * [1, 0, 0, 0, 1]
     *
     * This remains constant while the secondary's
     * left-hand values change.
     */

    for (int i = 0; i < NUM_SENSORS; ++i) {

        sensorData[i] = RIGHT_TEST_PATTERN[i];

        // No actual voltage reading in simulation.
        voltagesLeftToRight[i] = 0.0f;
    }

#else

    /*
     * SECONDARY / LEFT
     *
     * Changes finger pattern every two seconds.
     *
     * millis() / 2000:
     *   Advances the pattern number every 2 seconds.
     *
     * % NUM_TEST_PATTERNS:
     *   Restarts the sequence after the final pattern.
     */

    const uint32_t patternIndex =
        (millis() / SIMULATION_INTERVAL_MS)
        % NUM_TEST_PATTERNS;

    for (int i = 0; i < NUM_SENSORS; ++i) {

        sensorData[i] =
            TEST_PATTERNS[patternIndex][i];

        voltagesLeftToRight[i] = 0.0f;
    }

#endif

    return;

    // --------------------------------------------------------
    // MODE B: PHYSICAL FLEX SENSOR READINGS
    // --------------------------------------------------------

#elif ENABLE_FLEX_SENSORS

    if (pinIDsLeftToRight == nullptr) {
        return;
    }

    for (int i = 0; i < NUM_SENSORS; ++i) {

        // Read voltage in millivolts.
        uint32_t voltageMV = analogReadMilliVolts(
            pinIDsLeftToRight[i]
        );

        // Convert millivolts into volts.
        voltagesLeftToRight[i] =
            static_cast<float>(voltageMV) / 1000.0f;

        // Determine whether the finger is bent.
        bool fingerBent;

        if (BENT_WHEN_VOLTAGE_DECREASES) {

            fingerBent =
                voltageMV < FLEX_THRESHOLD_MV[i];

        } else {

            fingerBent =
                voltageMV > FLEX_THRESHOLD_MV[i];
        }

        // Store binary finger state.
        sensorData[i] = fingerBent ? 1 : 0;
    }

    // --------------------------------------------------------
    // MODE C: SENSORS DISABLED
    // --------------------------------------------------------

#else

    // No sensors connected and simulation disabled.
    for (int i = 0; i < NUM_SENSORS; ++i) {

        voltagesLeftToRight[i] = 0.0f;
        sensorData[i] = 0;
    }

#endif
}
