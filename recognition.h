
/*
 * ============================================================
 * CS 576 - Computer Networks and Distributed Systems
 * Project: Stenography Gloves
 * File: recognition.h
 * ============================================================
 *
 * PURPOSE:
 * Declares the stenography chord recognition module.
 *
 * The primary glove combines finger readings from
 * both hands and passes them to this module.
 *
 * RECOGNITION RULES:
 *
 * 1. Recognition runs only on the primary glove.
 * 2. Both left and right arrays must match a chord.
 * 3. The chord must remain stable before acceptance.
 * 4. An unchanged chord is not repeatedly reported.
 * 5. Stale secondary data must not be recognized.
 *
 * CURRENT DEVELOPMENT STAGE:
 *
 * Recognizes one temporary test chord, CHORD_01.
 *
 * Future versions can implement actual stenography
 * chord mappings without changing sensor collection
 * or ESP-NOW communication.
 *
 * ============================================================
 */

#ifndef RECOGNITION_H
#define RECOGNITION_H

#include <Arduino.h>
#include "communication.h"

// Initialize recognition state.
// Call once from setup().
void recognition_init();

// Evaluate the latest combined sensor payload.
// Call repeatedly from loop() on the primary glove.
//
// peerFresh:
// true  = secondary data is recent
// false = secondary data is missing or stale
void recognition_main(
    const Payload& payload,
    bool peerFresh
);

#endif // RECOGNITION_H
