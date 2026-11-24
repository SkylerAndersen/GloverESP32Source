
/*
 * ============================================================
 * CS 576 - Computer Networks and Distributed Systems
 * Project: Stenography Gloves
 * File: communication.cpp
 * ============================================================
 *
 * PURPOSE:
 * Wireless communication between two ESP32-S3 gloves.
 *
 * PRIMARY / RIGHT:
 * - Receives secondary glove packets.
 * - Combines left and right finger readings.
 * - Detects stale connections.
 * - Recovers after the secondary restarts.
 *
 * SECONDARY / LEFT:
 * - Broadcasts five sensor values every 50 ms.
 * - Tracks packets queued for transmission.
 * - Tracks send callback success and failures.
 *
 * DEBUGGING:
 * Every 2 seconds, prints wireless diagnostics.
 *
 * NOTE:
 * Both ESP32 boards must use Wi-Fi channel 1.
 * No physical sensors are required for this
 * communication test.
 * ============================================================
 */

#include "communication.h"

#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_idf_version.h>
#include <string.h>

namespace {

// ============================================================
// 1. CONFIGURATION
// ============================================================

constexpr uint8_t WIFI_CHANNEL = 1;

constexpr uint32_t PACKET_MAGIC = 0x474C5631UL;

constexpr uint32_t SEND_INTERVAL_MS = 50;
constexpr uint32_t PEER_TIMEOUT_MS = 500;
constexpr uint32_t DIAGNOSTIC_INTERVAL_MS = 2000;

constexpr uint8_t BROADCAST_MAC[6] = {
    0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF
};

constexpr Role gloveRole =
    GLOVE_IS_PRIMARY
        ? Role::PRIMARY
        : Role::SECONDARY;

constexpr Hand gloveHand =
    GLOVE_IS_RIGHT
        ? Hand::RIGHT
        : Hand::LEFT;


// ============================================================
// 2. WIRELESS PACKET STRUCTURE
// ============================================================

/*
 * Packet format must remain identical on both boards.
 *
 * magic:    Identifies our protocol.
 * version:  Packet format version.
 * role:     1 means secondary.
 * hand:     0 = right, 1 = left.
 * sequence: Increasing packet number.
 * fingers:  Five binary finger readings.
 */

struct __attribute__((packed)) SensorPacket {

    uint32_t magic;

    uint8_t version;
    uint8_t role;
    uint8_t hand;
    uint8_t reserved;

    uint32_t sequence;

    uint32_t fingers[5];
};

static_assert(
    sizeof(SensorPacket) == 32,
    "Unexpected packet size"
);


// ============================================================
// 3. SHARED STATE
// ============================================================

portMUX_TYPE dataMux = portMUX_INITIALIZER_UNLOCKED;

uint32_t remoteFingers[5] = {0};

uint8_t peerMac[6] = {0};

bool peerSeen = false;
bool peerPaired = false;
bool communicationReady = false;

uint32_t lastReceivedMs = 0;
uint32_t lastReceivedSequence = 0;

uint32_t packetsAccepted = 0;
uint32_t packetsRejected = 0;
uint32_t sequenceResyncs = 0;

uint32_t packetsQueued = 0;
uint32_t queueFailures = 0;

uint32_t sendSuccess = 0;
uint32_t sendFailures = 0;

uint32_t sendSequence = 0;
uint32_t lastSendMs = 0;
uint32_t lastDiagnosticMs = 0;


// ============================================================
// 4. HELPER FUNCTIONS
// ============================================================

void printMac(const uint8_t mac[6]) {

    for (int i = 0; i < 6; ++i) {

        if (i > 0) {
            Serial.print(":");
        }

        if (mac[i] < 16) {
            Serial.print("0");
        }

        Serial.print(mac[i], HEX);
    }
}

void copyFingers(
    int destination[5],
    const uint32_t source[5]
) {

    for (int i = 0; i < 5; ++i) {

        destination[i] =
            source[i] ? 1 : 0;
    }
}


// ============================================================
// 5. SEND CALLBACK
// ============================================================

/*
 * ESP-NOW invokes this after a transmission attempt.
 *
 * SUCCESS:
 * The ESP-NOW stack reports MAC-layer success.
 *
 * FAILURE:
 * The transmission was not successful.
 *
 * Broadcast success is not proof that our primary
 * processed the packet.
 *
 * Callbacks run in the Wi-Fi task.
 * Keep them short and avoid Serial printing.
 */

void onDataSent(
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 5, 0)
    const esp_now_send_info_t* info,
#else
    const uint8_t* mac,
#endif
    esp_now_send_status_t status
) {

    (void)status;

#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 5, 0)
    (void)info;
#else
    (void)mac;
#endif

    portENTER_CRITICAL(&dataMux);

    if (status == ESP_NOW_SEND_SUCCESS) {

        ++sendSuccess;

    } else {

        ++sendFailures;
    }

    portEXIT_CRITICAL(&dataMux);
}


// ============================================================
// 6. RECEIVE CALLBACK
// ============================================================

/*
 * Executed automatically when a wireless packet arrives.
 *
 * Validates:
 * - Packet length
 * - Protocol signature
 * - Protocol version
 * - Secondary glove role
 * - Opposite hand
 * - Finger values
 * - Sender MAC address
 *
 * RESTART RECOVERY:
 *
 * If a known sender becomes stale, its new sequence
 * can be accepted even if the sequence counter reset.
 *
 * This is a diagnostic recovery strategy, not a
 * security or replay-protection mechanism.
 */

void onDataReceived(
    const esp_now_recv_info_t* info,
    const uint8_t* data,
    int length
) {

    if (gloveRole != Role::PRIMARY) {
        return;
    }

    if (info == nullptr ||
        info->src_addr == nullptr ||
        data == nullptr ||
        length != static_cast<int>(
            sizeof(SensorPacket)
        )) {

        return;
    }

    SensorPacket packet{};

    memcpy(
        &packet,
        data,
        sizeof(packet)
    );

    const uint8_t localHand =
        gloveHand == Hand::RIGHT ? 0 : 1;

    if (packet.magic != PACKET_MAGIC ||
        packet.version != 1 ||
        packet.role != 1 ||
        packet.hand > 1 ||
        packet.hand == localHand) {

        portENTER_CRITICAL(&dataMux);
        ++packetsRejected;
        portEXIT_CRITICAL(&dataMux);

        return;
    }

    for (int i = 0; i < 5; ++i) {

        if (packet.fingers[i] > 1) {

            portENTER_CRITICAL(&dataMux);
            ++packetsRejected;
            portEXIT_CRITICAL(&dataMux);

            return;
        }
    }

    const uint32_t now = millis();

    portENTER_CRITICAL(&dataMux);

    bool matchingPeer =
        !peerPaired ||
        memcmp(
            peerMac,
            info->src_addr,
            6
        ) == 0;

    if (!matchingPeer) {

        ++packetsRejected;

        portEXIT_CRITICAL(&dataMux);
        return;
    }

    if (!peerPaired) {

        memcpy(
            peerMac,
            info->src_addr,
            6
        );

        peerPaired = true;
    }

    // Detect whether previous readings became stale.
    const bool timedOut =
        peerSeen &&
        static_cast<uint32_t>(
            now - lastReceivedMs
        ) > PEER_TIMEOUT_MS;

    // Compare sequence numbers with rollover support.
    const bool newerSequence =
        !peerSeen ||
        static_cast<int32_t>(
            packet.sequence -
            lastReceivedSequence
        ) > 0;

    /*
     * Accept a new sequence after the old connection
     * has timed out.
     *
     * This lets us recover when the secondary resets
     * its sequence counter after rebooting.
     */
    const bool acceptPacket =
        newerSequence || timedOut;

    if (acceptPacket) {

        if (timedOut && !newerSequence) {
            ++sequenceResyncs;
        }

        for (int i = 0; i < 5; ++i) {

            remoteFingers[i] =
                packet.fingers[i];
        }

        lastReceivedSequence =
            packet.sequence;

        lastReceivedMs = now;

        peerSeen = true;

        ++packetsAccepted;

    } else {

        ++packetsRejected;
    }

    portEXIT_CRITICAL(&dataMux);
}


// ============================================================
// 7. DIAGNOSTIC OUTPUT
// ============================================================

void printDiagnostics() {

    const uint32_t now = millis();

    if (static_cast<uint32_t>(
            now - lastDiagnosticMs
        ) < DIAGNOSTIC_INTERVAL_MS) {

        return;
    }

    lastDiagnosticMs = now;

    Serial.println();
    Serial.println(
        "--- ESP-NOW DIAGNOSTICS ---"
    );

    Serial.print("Role: ");
    Serial.println(
        gloveRole == Role::PRIMARY
            ? "PRIMARY"
            : "SECONDARY"
    );

    Serial.print("Hand: ");
    Serial.println(
        gloveHand == Hand::RIGHT
            ? "RIGHT"
            : "LEFT"
    );

    Serial.print("ESP-NOW initialized: ");
    Serial.println(
        communicationReady ? "YES" : "NO"
    );

    uint8_t channel = 0;

    wifi_second_chan_t secondChannel =
        WIFI_SECOND_CHAN_NONE;

    if (esp_wifi_get_channel(
            &channel,
            &secondChannel
        ) == ESP_OK) {

        Serial.print("Actual Wi-Fi channel: ");
        Serial.println(channel);
    }

    // --------------------------------------------------------
    // SECONDARY
    // --------------------------------------------------------

    if (gloveRole == Role::SECONDARY) {

        uint32_t successes;
        uint32_t failures;

        portENTER_CRITICAL(&dataMux);

        successes = sendSuccess;
        failures = sendFailures;

        portEXIT_CRITICAL(&dataMux);

        Serial.print("Packets queued: ");
        Serial.println(packetsQueued);

        Serial.print("Queue failures: ");
        Serial.println(queueFailures);

        Serial.print("Send callback successes: ");
        Serial.println(successes);

        Serial.print("Send callback failures: ");
        Serial.println(failures);

    } else {

        // ----------------------------------------------------
        // PRIMARY
        // ----------------------------------------------------

        uint32_t accepted;
        uint32_t rejected;
        uint32_t resyncs;

        uint32_t receivedTime;

        bool seen;
        bool paired;

        uint8_t mac[6];

        portENTER_CRITICAL(&dataMux);

        accepted = packetsAccepted;
        rejected = packetsRejected;
        resyncs = sequenceResyncs;

        receivedTime = lastReceivedMs;

        seen = peerSeen;
        paired = peerPaired;

        memcpy(mac, peerMac, 6);

        portEXIT_CRITICAL(&dataMux);

        const bool fresh =
            seen &&
            static_cast<uint32_t>(
                now - receivedTime
            ) <= PEER_TIMEOUT_MS;

        Serial.print("Packets accepted: ");
        Serial.println(accepted);

        Serial.print("Packets rejected: ");
        Serial.println(rejected);

        Serial.print("Sequence resyncs: ");
        Serial.println(resyncs);

        Serial.print("Paired sender: ");

        if (paired) {
            printMac(mac);
        } else {
            Serial.print("NONE");
        }

        Serial.println();

        Serial.print("Fresh peer data: ");
        Serial.println(fresh ? "YES" : "NO");

        if (seen) {

            Serial.print(
                "Last accepted packet age (ms): "
            );

            Serial.println(
                static_cast<uint32_t>(
                    now - receivedTime
                )
            );
        }
    }

    Serial.println(
        "---------------------------"
    );
}


// ============================================================
// 8. INITIALIZATION
// ============================================================

} // End anonymous namespace

void communication_init() {

    Serial.println();
    Serial.println(
        "=== COMMUNICATION INITIALIZATION ==="
    );

    Serial.print("Role: ");
    Serial.println(
        gloveRole == Role::PRIMARY
            ? "PRIMARY"
            : "SECONDARY"
    );

    Serial.print("Hand: ");
    Serial.println(
        gloveHand == Hand::RIGHT
            ? "RIGHT"
            : "LEFT"
    );

    WiFi.mode(WIFI_STA);
    WiFi.disconnect();

    WiFi.setChannel(WIFI_CHANNEL);

    Serial.print("ESP-NOW MAC: ");
    Serial.println(WiFi.macAddress());

    if (esp_now_init() != ESP_OK) {

        Serial.println(
            "ERROR: ESP-NOW initialization failed"
        );

        return;
    }

    if (gloveRole == Role::PRIMARY) {

        if (esp_now_register_recv_cb(
                onDataReceived
            ) != ESP_OK) {

            Serial.println(
                "ERROR: Receive callback registration"
            );

            esp_now_deinit();
            return;
        }

    } else {

        // Register the secondary's send callback.
        if (esp_now_register_send_cb(
                onDataSent
            ) != ESP_OK) {

            Serial.println(
                "ERROR: Send callback registration"
            );

            esp_now_deinit();
            return;
        }

        esp_now_peer_info_t peer{};

        memcpy(
            peer.peer_addr,
            BROADCAST_MAC,
            6
        );

        peer.channel = WIFI_CHANNEL;
        peer.ifidx = WIFI_IF_STA;
        peer.encrypt = false;

        if (esp_now_add_peer(
                &peer
            ) != ESP_OK) {

            Serial.println(
                "ERROR: Broadcast peer setup failed"
            );

            esp_now_deinit();
            return;
        }
    }

    communicationReady = true;

    Serial.println(
        "ESP-NOW ready on channel 1"
    );

    Serial.println(
        "Communication initialization complete."
    );
}


// ============================================================
// 9. CONNECTION FRESHNESS
// ============================================================

bool communication_has_fresh_peer() {

    if (gloveRole != Role::PRIMARY) {
        return false;
    }

    bool seen;
    uint32_t timestamp;

    portENTER_CRITICAL(&dataMux);

    seen = peerSeen;
    timestamp = lastReceivedMs;

    portEXIT_CRITICAL(&dataMux);

    return seen &&
        static_cast<uint32_t>(
            millis() - timestamp
        ) <= PEER_TIMEOUT_MS;
}


// ============================================================
// 10. COMMUNICATION MAIN
// ============================================================

Payload communication_main(
    uint32_t* sensorData,
    uint32_t requestIndex
) {

    Payload result{};

    result.role = gloveRole;
    result.hand = gloveHand;

    result.index =
        gloveRole == Role::PRIMARY
            ? static_cast<int>(requestIndex % 5)
            : -1;

    if (sensorData == nullptr) {
        printDiagnostics();
        return result;
    }

    // --------------------------------------------------------
    // SECONDARY: TRANSMIT
    // --------------------------------------------------------

    if (gloveRole == Role::SECONDARY) {

        copyFingers(
            result.fingers,
            sensorData
        );

        if (communicationReady) {

            const uint32_t now = millis();

            if (sendSequence == 0 ||
                static_cast<uint32_t>(
                    now - lastSendMs
                ) >= SEND_INTERVAL_MS) {

                SensorPacket packet{};

                packet.magic = PACKET_MAGIC;
                packet.version = 1;
                packet.role = 1;

                packet.hand =
                    gloveHand == Hand::RIGHT ? 0 : 1;

                packet.sequence = ++sendSequence;

                for (int i = 0; i < 5; ++i) {

                    packet.fingers[i] =
                        sensorData[i] ? 1 : 0;
                }

                esp_err_t status = esp_now_send(
                    BROADCAST_MAC,
                    reinterpret_cast<const uint8_t*>(
                        &packet
                    ),
                    sizeof(packet)
                );

                if (status == ESP_OK) {

                    ++packetsQueued;

                } else {

                    ++queueFailures;
                }

                lastSendMs = now;
            }
        }

        printDiagnostics();
        return result;
    }

    // --------------------------------------------------------
    // PRIMARY: COMBINE DATA
    // --------------------------------------------------------

    uint32_t remote[5] = {0};

    bool seen;
    uint32_t receivedTime;

    portENTER_CRITICAL(&dataMux);

    seen = peerSeen;
    receivedTime = lastReceivedMs;

    for (int i = 0; i < 5; ++i) {

        remote[i] = remoteFingers[i];
    }

    portEXIT_CRITICAL(&dataMux);

    const bool fresh =
        seen &&
        static_cast<uint32_t>(
            millis() - receivedTime
        ) <= PEER_TIMEOUT_MS;

    if (gloveHand == Hand::RIGHT) {

        copyFingers(
            result.right,
            sensorData
        );

        if (fresh) {
            copyFingers(
                result.left,
                remote
            );
        }

    } else {

        copyFingers(
            result.left,
            sensorData
        );

        if (fresh) {
            copyFingers(
                result.right,
                remote
            );
        }
    }

    printDiagnostics();

    return result;
}
