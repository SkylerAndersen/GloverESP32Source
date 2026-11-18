#ifndef COMMUNICATION_H
#define COMMUNICATION_H
#include <Arduino.h>

// Outputs
enum class Role {
	PRIMARY,
	SECONDARY
};

enum class Hand {
	RIGHT,
	LEFT
};

/*
	If you want to use this to send from one hand
	to the other, then fill in Role, Hand, and fingers.
	Set index to -1, and zero out left and right.
	If you want to send all data to the client, then
	have the dominant glove set role to primary,
	specify which hand is sending, set the index.
	The index is i = (i+1) % 5; Update it, and set it.
	Zero out fingers, and set the left and right finger
	data.
*/
typedef struct json_payload {
	Role role;
	Hand hand;
	int index;
	int left[5];
	int right[5];
	int fingers[5];
} Payload;

// Note to teamates: Your function headers go here
void communication_init();
Payload communication_main(uint32_t* sensorData, uint32_t requestIndex);

#endif
