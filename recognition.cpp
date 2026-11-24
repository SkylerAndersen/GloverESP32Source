
/*
 * ============================================================
 * CS 576 - Computer Networks and Distributed Systems
 * Project: Stenography Gloves
 * File: recognition.cpp
 * ============================================================
 *
 * PURPOSE:
 * Recognizes multiple ten-finger chord patterns
 * using sensor data from both ESP32-S3 gloves.
 *
 * Each chord consists of:
 * - Five LEFT finger states
 * - Five RIGHT finger states
 *
 * CURRENT TEST CHORDS:
 *
 * CHORD_01:
 * LEFT  = [0, 1, 0, 1, 0]
 * RIGHT = [1, 0, 0, 0, 1]
 *
 * CHORD_02:
 * LEFT  = [1, 0, 1, 0, 0]
 * RIGHT = [1, 0, 0, 0, 1]
 *
 * CHORD_03:
 * LEFT  = [1, 1, 1, 1, 1]
 * RIGHT = [1, 0, 0, 0, 1]
 *
 * RECOGNITION RULES:
 *
 * 1. Only PRIMARY performs recognition.
 * 2. Wireless peer data must be fresh.
 * 3. Both hands must match a defined chord.
 * 4. A match must remain stable for 150 ms.
 * 5. An unchanged chord is reported only once.
 * 6. A chord may be recognized again after release.
 *
 * These are temporary test chord identifiers,
 * not official stenography mappings.
 *
 * ============================================================
 */

#include "recognition.h"
#include <Arduino.h>

namespace {

// ============================================================
// 1. CONFIGURATION
// ============================================================

constexpr int NUM_FINGERS = 5;

constexpr uint32_t CHORD_STABLE_MS = 150;

constexpr int CHORD_NONE = 0;
constexpr int CHORD_01 = 1;
constexpr int CHORD_02 = 2;
constexpr int CHORD_03 = 3;


// ============================================================
// 2. CHORD LOOKUP TABLE
// ============================================================

/*
 * Keeping chord definitions in a table makes it
 * easier to add or remove combinations later.
 */

struct ChordDefinition {

    int id;

    const char* name;

    int left[NUM_FINGERS];

    int right[NUM_FINGERS];
};

const ChordDefinition CHORD_TABLE[] = {

    {
        CHORD_01,
        "CHORD_01",
        {0, 1, 0, 1, 0},
        {1, 0, 0, 0, 1}
    },

    {
        CHORD_02,
        "CHORD_02",
        {1, 0, 1, 0, 0},
        {1, 0, 0, 0, 1}
    },

    {
        CHORD_03,
        "CHORD_03",
        {1, 1, 1, 1, 1},
        {1, 0, 0, 0, 1}
    }
};

constexpr size_t NUM_CHORDS =
    sizeof(CHORD_TABLE) / sizeof(CHORD_TABLE[0]);


// ============================================================
// 3. RECOGNITION STATE
// ============================================================

/*
 * candidateChord:
 * The chord currently being observed.
 *
 * activeChord:
 * The chord most recently recognized.
 *
 * candidateStartMs:
 * When the observed chord last changed.
 */

int candidateChord = CHORD_NONE;

int activeChord = CHORD_NONE;

uint32_t candidateStartMs = 0;


// ============================================================
// 4. HELPER FUNCTIONS
// ============================================================

bool matchesArray(
    const int actual[NUM_FINGERS],
    const int expected[NUM_FINGERS]
) {

    for (int i = 0; i < NUM_FINGERS; ++i) {

        if (actual[i] != expected[i]) {
            return false;
        }
    }

    return true;
}

/*
 * Find the chord definition associated with an ID.
 */

const ChordDefinition* findChord(int chordId) {

    for (size_t i = 0; i < NUM_CHORDS; ++i) {

        if (CHORD_TABLE[i].id == chordId) {
            return &CHORD_TABLE[i];
        }
    }

    return nullptr;
}

/*
 * Find which chord matches the combined Payload.
 *
 * If no defined chord matches, return CHORD_NONE.
 */

int identifyChord(const Payload& payload) {

    for (size_t i = 0; i < NUM_CHORDS; ++i) {

        const ChordDefinition& chord = CHORD_TABLE[i];

        const bool leftMatches = matchesArray(
            payload.left,
            chord.left
        );

        const bool rightMatches = matchesArray(
            payload.right,
            chord.right
        );

        if (leftMatches && rightMatches) {
            return chord.id;
        }
    }

    return CHORD_NONE;
}

/*
 * Print a five-finger array for debugging.
 */

void printChordArray(const int values[NUM_FINGERS]) {

    Serial.print("[");

    for (int i = 0; i < NUM_FINGERS; ++i) {

        if (i > 0) {
            Serial.print(", ");
        }

        Serial.print(values[i]);
    }

    Serial.print("]");
}


// ============================================================
// 5. RECOGNITION DEBUGGING
// ============================================================

void printCandidateDebug(int chordId) {

    const ChordDefinition* chord = findChord(chordId);

    if (chord == nullptr) {
        return;
    }

    Serial.println();
    Serial.println("=== RECOGNITION DEBUG ===");

    Serial.print("Candidate detected: ");
    Serial.println(chord->name);

    Serial.print("Waiting for stability (ms): ");
    Serial.println(CHORD_STABLE_MS);

    Serial.println("=========================");
}

void printRecognition(int chordId) {

    const ChordDefinition* chord = findChord(chordId);

    if (chord == nullptr) {
        return;
    }

    Serial.println();
    Serial.println("=== STENOGRAPHY RECOGNITION ===");

    Serial.print("Recognized: ");
    Serial.println(chord->name);

    Serial.print("Left:  ");
    printChordArray(chord->left);
    Serial.println();

    Serial.print("Right: ");
    printChordArray(chord->right);
    Serial.println();

    Serial.println("Status: STABLE MATCH");

    Serial.println("==============================");
}

} // End anonymous namespace


// ============================================================
// 6. INITIALIZE RECOGNITION
// ============================================================

void recognition_init() {

    candidateChord = CHORD_NONE;

    activeChord = CHORD_NONE;

    candidateStartMs = 0;

    Serial.println();
    Serial.println("=== RECOGNITION INITIALIZATION ===");

    Serial.println("Recognition module ready.");

    Serial.print("Configured test chords: ");
    Serial.println(NUM_CHORDS);

    Serial.print("Required stable time (ms): ");
    Serial.println(CHORD_STABLE_MS);

    for (size_t i = 0; i < NUM_CHORDS; ++i) {

        Serial.print(" - ");
        Serial.println(CHORD_TABLE[i].name);
    }

    Serial.println("==================================");
}


// ============================================================
// 7. MAIN RECOGNITION FUNCTION
// ============================================================

void recognition_main(
    const Payload& payload,
    bool peerFresh
) {

    // --------------------------------------------------------
    // STEP 1: CONFIRM PRIMARY ROLE
    // --------------------------------------------------------

    if (payload.role != Role::PRIMARY) {
        return;
    }

    // --------------------------------------------------------
    // STEP 2: REQUIRE FRESH WIRELESS DATA
    // --------------------------------------------------------

    if (!peerFresh) {

        candidateChord = CHORD_NONE;

        activeChord = CHORD_NONE;

        candidateStartMs = 0;

        return;
    }

    // --------------------------------------------------------
    // STEP 3: IDENTIFY CURRENT CHORD
    // --------------------------------------------------------

    const uint32_t now = millis();

    const int detectedChord = identifyChord(payload);

    // --------------------------------------------------------
    // STEP 4: TRACK CHANGING CHORD CANDIDATES
    // --------------------------------------------------------

    if (detectedChord != candidateChord) {

        candidateChord = detectedChord;

        candidateStartMs = now;

        if (candidateChord != CHORD_NONE) {

            printCandidateDebug(candidateChord);
        }

        return;
    }

    // --------------------------------------------------------
    // STEP 5: REQUIRE STABILITY
    // --------------------------------------------------------

    if (static_cast<uint32_t>(
            now - candidateStartMs
        ) < CHORD_STABLE_MS) {

        return;
    }

    // --------------------------------------------------------
    // STEP 6: REARM AFTER RELEASE
    // --------------------------------------------------------

    /*
     * When no registered chord matches, clear
     * the previously recognized chord.
     *
     * This allows the same chord to be recognized
     * again after its pattern is released.
     */

    if (candidateChord == CHORD_NONE) {

        activeChord = CHORD_NONE;

        return;
    }

    // --------------------------------------------------------
    // STEP 7: PREVENT REPEATED RECOGNITION
    // --------------------------------------------------------

    if (candidateChord == activeChord) {
        return;
    }

    // --------------------------------------------------------
    // STEP 8: REPORT RECOGNITION
    // --------------------------------------------------------

    activeChord = candidateChord;

    printRecognition(activeChord);
}
