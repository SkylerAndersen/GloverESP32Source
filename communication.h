
/*
 * ============================================================
 * CS 576 - Computer Networks and Distributed Systems
 * Project: Stenography Gloves
 * File: communication.h
 * ============================================================
 *
 * PURPOSE:
 * Defines the shared data structures and function declarations
 * for wireless communication between two ESP32-S3 gloves.
 *
 * GLOVE ARCHITECTURE:
 *
 * PRIMARY GLOVE:
 * - Receives sensor readings from the secondary glove.
 * - Combines readings from both hands.
 * - Returns the combined Payload.
 *
 * SECONDARY GLOVE:
 * - Reads five local finger sensors.
 * - Transmits readings to the primary glove using ESP-NOW.
 *
 * HAND IDENTIFICATION:
 * - RIGHT: Identifies the right glove.
 * - LEFT:  Identifies the left glove.
 *
 * PAYLOAD FORMAT:
 * - role:    Primary or secondary glove.
 * - hand:    Left or right glove.
 * - index:   Sample index for downstream processing.
 * - left:    Five left-hand sensor values.
 * - right:   Five right-hand sensor values.
 * - fingers: Five local sensor values for single-hand data.
 *
 * IMPORTANT:
 * The Role, Hand, and Payload definitions follow the team's
 * updated interface.
 *
 * The GLOVE_IS_PRIMARY and GLOVE_IS_RIGHT configuration
 * macros are implementation settings added for ESP-NOW.
 *
 * ============================================================
 */

#ifndef COMMUNICATION_H
#define COMMUNICATION_H

#include <Arduino.h>


// ============================================================
// 1. BOARD CONFIGURATION
// ============================================================

/*
 * Change these values before uploading to each ESP32.
 *
 * PRIMARY RIGHT GLOVE:
 *   GLOVE_IS_PRIMARY = 1
 *   GLOVE_IS_RIGHT   = 1
 *
 * SECONDARY LEFT GLOVE:
 *   GLOVE_IS_PRIMARY = 0
 *   GLOVE_IS_RIGHT   = 0
 *
 * Both boards run the same program, but use different
 * configurations.
 */

#define GLOVE_IS_PRIMARY 1
#define GLOVE_IS_RIGHT   1


// ============================================================
// 2. GLOVE ROLES
// ============================================================

/*
 * PRIMARY:
 * Receives and combines both gloves' sensor readings.
 *
 * SECONDARY:
 * Sends its own sensor readings to the primary glove.
 */

enum class Role {
    PRIMARY,
    SECONDARY
};


// ============================================================
// 3. HAND IDENTIFICATION
// ============================================================

enum class Hand {
    RIGHT,
    LEFT
};


// ============================================================
// 4. PAYLOAD STRUCTURE
// ============================================================

/*
 * This structure follows Skyler's updated interface.
 *
 * On the secondary glove:
 *   - role = SECONDARY
 *   - hand = LEFT or RIGHT
 *   - index = -1
 *   - fingers[] contains local readings
 *   - left[] and right[] remain zero
 *
 * On the primary glove:
 *   - role = PRIMARY
 *   - hand identifies the primary glove
 *   - index contains the requested sample index
 *   - left[] contains left-hand readings
 *   - right[] contains right-hand readings
 *   - fingers[] remains zero
 *
 * NOTE:
 * A zero-filled remote array is not proof that the
 * corresponding fingers are straight.
 * The connection status should be checked separately.
 */

typedef struct json_payload {

    Role role;
    Hand hand;

    int index;

    int left[5];
    int right[5];
    int fingers[5];

} Payload;


// ============================================================
// 5. COMMUNICATION INITIALIZATION
// ============================================================

/*
 * Initializes Wi-Fi and ESP-NOW.
 *
 * PRIMARY:
 * Registers the wireless receive callback.
 *
 * SECONDARY:
 * Configures the wireless broadcast destination.
 *
 * Called once from setup().
 */

void communication_init();


// ============================================================
// 6. MAIN COMMUNICATION FUNCTION
// ============================================================

/*
 * Called after the sensor module updates the five
 * sensor values.
 *
 * INPUT:
 *   sensorData:
 *     Pointer to five uint32_t sensor values.
 *
 *   requestIndex:
 *     Sample index supplied by the main program.
 *
 * OUTPUT:
 *   A Payload containing role, hand, index,
 *   and the appropriate sensor arrays.
 *
 * PRIMARY:
 * Returns combined left/right sensor readings.
 *
 * SECONDARY:
 * Sends its readings over ESP-NOW and returns
 * the local finger readings.
 */

Payload communication_main(
    uint32_t* sensorData,
    uint32_t requestIndex
);


// ============================================================
// 7. CONNECTION STATUS
// ============================================================

/*
 * Returns true if the primary glove has received
 * data from its secondary glove within the configured
 * timeout window.
 *
 * Returns false when:
 * - No secondary glove has been detected.
 * - Received data has become stale.
 * - This device is the secondary glove.
 */

bool communication_has_fresh_peer();


#endif // COMMUNICATION_H
