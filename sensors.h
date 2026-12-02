
/*
 * ============================================================
 * CS 576 - Computer Networks and Distributed Systems
 * Project: Stenography Gloves
 * File: sensors.h
 * ============================================================
 *
 * PURPOSE:
 * Declares the functions responsible for producing
 * five finger-state readings on each ESP32-S3 glove.
 *
 * Each finger is represented by a binary value:
 *
 * 0 = Finger straight
 * 1 = Finger bent
 *
 * ============================================================
 * CURRENT DEVELOPMENT PHASE: SENSOR SIMULATION
 * ============================================================
 *
 * Before connecting physical flex sensors, the project
 * will generate simulated finger movements.
 *
 * This allows the team to verify:
 *
 * 1. Sensor data generation.
 * 2. Transmission over ESP-NOW.
 * 3. Reception by the primary glove.
 * 4. Correct combination of left/right sensor arrays.
 * 5. Compatibility with the Payload data structure.
 *
 * EXAMPLE SIMULATION:
 *
 * Secondary / LEFT:
 * sensorData = [1, 0, 1, 0, 0]
 *
 * Primary / RIGHT:
 * sensorData = [0, 1, 0, 1, 0]
 *
 * Combined payload:
 *
 * left  = [1, 0, 1, 0, 0]
 * right = [0, 1, 0, 1, 0]
 *
 * The actual simulation patterns and timing are
 * implemented in sensors.cpp.
 *
 * ============================================================
 * FUTURE PHASE: PHYSICAL FLEX SENSORS
 * ============================================================
 *
 * Each glove will eventually use five flex sensors.
 *
 * The sensors change electrical resistance when bent.
 * A voltage-divider circuit converts these changes
 * into measurable voltage levels.
 *
 * The ESP32-S3 reads these voltages through its ADC.
 *
 * PHYSICAL SENSOR GPIO ASSIGNMENTS:
 *
 * Finger 1 -> GPIO 2
 * Finger 2 -> GPIO 4
 * Finger 3 -> GPIO 5
 * Finger 4 -> GPIO 6
 * Finger 5 -> GPIO 7
 *
 * These assignments are configured in sensors.cpp.
 *
 * Actual voltage thresholds must be calibrated
 * after the sensors are physically connected.
 *
 * ============================================================
 * SYSTEM INTEGRATION
 * ============================================================
 *
 * setup():
 *   sensors_init()
 *
 * loop():
 *   sensors_main()
 *       |
 *       v
 *   sensorData[5]
 *       |
 *       v
 *   communication_main()
 *       |
 *       v
 *   ESP-NOW wireless communication
 *
 * SECONDARY GLOVE:
 * Sends its five finger states to the primary.
 *
 * PRIMARY GLOVE:
 * Combines local and remote finger states.
 *
 * ============================================================
 * IMPORTANT NOTES
 * ============================================================
 *
 * - Simulation does not require physical sensors.
 * - Both modes use the same sensorData[5] interface.
 * - The simulation mode is controlled in sensors.cpp.
 * - This header does not implement communication.
 * - No stenography chord recognition occurs here.
 *
 * ============================================================
 */

#ifndef SENSORS_H
#define SENSORS_H

#include <Arduino.h>
#include "sensor_firmware.h"


// ============================================================
// 1. SENSOR INITIALIZATION
// ============================================================

/*
 * FUNCTION: sensors_init()
 *
 * PURPOSE:
 * Initializes the sensor module.
 *
 * RESPONSIBILITIES:
 *
 * - Assigns GPIO pins to five finger positions.
 * - Initializes the voltage storage array.
 * - Initializes the binary sensor data array.
 * - Configures ADC inputs when physical readings
 *   are enabled in sensors.cpp.
 *
 * PARAMETERS:
 *
 * pinIDsLeftToRight:
 *   Array of five GPIO identifiers.
 *
 * voltagesLeftToRight:
 *   Array of five floating-point sensor voltages.
 *
 * sensorData:
 *   Array of five uint32_t finger states.
 *
 * OUTPUT:
 * Updates the supplied arrays in place.
 *
 * Called once from setup().
 */

void sensors_init(
    uint32_t* pinIDsLeftToRight,
    float* voltagesLeftToRight,
    uint32_t* sensorData
);


// ============================================================
// 2. SENSOR PROCESSING
// ============================================================

/*
 * FUNCTION: sensors_main()
 *
 * PURPOSE:
 * Updates the five finger states.
 *
 * SIMULATION MODE:
 * Produces predefined finger patterns without
 * requiring physical hardware.
 *
 * PHYSICAL MODE:
 * Reads ADC voltages and converts them into
 * binary finger states using calibrated thresholds.
 *
 * PARAMETERS:
 *
 * pinIDsLeftToRight:
 *   GPIO identifiers assigned during initialization.
 *
 * voltagesLeftToRight:
 *   Storage for measured sensor voltages.
 *
 * sensorData:
 *   Output array containing five binary values.
 *
 * EXAMPLE OUTPUT:
 *
 * sensorData = [0, 1, 0, 1, 1]
 *
 * RETURN VALUE:
 * void
 *
 * The results are written directly into sensorData.
 *
 * Called repeatedly from the main Arduino loop.
 */

void sensors_main(
    uint32_t* pinIDsLeftToRight,
    float* voltagesLeftToRight,
    uint32_t* sensorData
);


#endif // SENSORS_H
