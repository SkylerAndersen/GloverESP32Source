#ifndef CLIENT_ENDPOINT_H
#define CLIENT_ENDPOINT_H

#include <WiFi.h>
#include <WebServer.h>
#include <cstring>

#ifndef BAUD_RATE
#define BAUD_RATE 115200
#endif

#include "communication.h"

const char* payload_to_json ();
void response_handler();
void client_endpoint_setup();
void client_endpoint_main(Payload external_payload);

#endif
