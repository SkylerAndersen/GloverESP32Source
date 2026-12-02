#include "client_endpoint.h"

const char* ssid = "WhiteSky-Union";
const char* password = "cv75p4mz";

WebServer http_endpoint(80);
Payload client_payload;

const char* payload_to_json () {
	// create char* with default text to be filled by both left are right
	// arrays in payload
	const char* default_arr = "[0, 0, 0, 0, 0]";
	char* left_arr_text = (char*)malloc(sizeof(char)*16);
	char* right_arr_text = (char*)malloc(sizeof(char)*16);
	for (int i = 0; i < 16; i++) {
		left_arr_text[i] = default_arr[i];
		right_arr_text[i] = default_arr[i];
	}
	left_arr_text[15] = '\0';
	right_arr_text[15] = '\0';

	// copy values from payload to output char*
	left_arr_text[1] = (char)(48 + client_payload.left[0]);
	left_arr_text[4] = (char)(48 + client_payload.left[1]);
	left_arr_text[7] = (char)(48 + client_payload.left[2]);
	left_arr_text[10] = (char)(48 + client_payload.left[3]);
	left_arr_text[13] = (char)(48 + client_payload.left[4]);

	right_arr_text[1] = (char)(48 + client_payload.right[0]);
	right_arr_text[4] = (char)(48 + client_payload.right[1]);
	right_arr_text[7] = (char)(48 + client_payload.right[2]);
	right_arr_text[10] = (char)(48 + client_payload.right[3]);
	right_arr_text[13] = (char)(48 + client_payload.right[4]);

	// cast index
	char* indexCharBuffer = (char*)malloc(sizeof(char)*2);
	*indexCharBuffer = (char)(client_payload.index + 48);
	indexCharBuffer[1] = '\0';

	// get parts for output json as string
	const char* preamble = "{\n\t\"role\": \"primary\",\n\t"
			"\"hand\": \"right\",\n\t"
			"\"index\": ";
	
	const char* index_char = (const char*)(indexCharBuffer);
	const char* left_text = ",\n\t\"left\": ";
	const char* left_values = (const char*)left_arr_text;
	const char* right_text = ",\n\t\"right\": ";
	const char* right_values = (const char*)right_arr_text;
	const char* closer = "\n}";

	// allocate output buffer
	int buffer_len = std::strlen(preamble) + std::strlen(index_char) +
			std::strlen(left_text) + std::strlen(left_values) +
			std::strlen(right_text) + std::strlen(right_values) +
			std::strlen(closer) + 1;
	char* buffer = (char*)malloc(sizeof(char)*buffer_len);
	buffer[0] = '\0';
	std::strcat(buffer, preamble);
	std::strcat(buffer, index_char);
	std::strcat(buffer, left_text);
	std::strcat(buffer, left_values);
	std::strcat(buffer, right_text);
	std::strcat(buffer, right_values);
	std::strcat(buffer, closer);
	free(left_arr_text);
	free(right_arr_text);
	free(indexCharBuffer);

	// create output json
	const char* json = (const char*)buffer;

	return json;
}

void response_handler() {
	/* http_endpoint.send(200, "text/plain", "Hello from ESP32!");
	return; */
	const char* json = payload_to_json();
	http_endpoint.send(200, "application/json", json);
	free((void*)json);
}

void client_endpoint_setup() {
	// connect to WiFi
	Serial.print("Connecting to ");
	Serial.println(ssid);
	WiFi.begin(ssid, password);

	while (WiFi.status() != WL_CONNECTED) {
		delay(500);
	}

	Serial.print("WiFi connected with IP:\n\t");
	Serial.println(WiFi.localIP());

	// route uris
	http_endpoint.on("/", response_handler);

	// start server
	http_endpoint.begin();
	Serial.println("Web endpoint now running.");
}

void client_endpoint_main(Payload external_payload) {
	// copy left and right into local payload
	for (int i = 0; i < 5; i++) {
		client_payload.left[i] = external_payload.left[i];
		client_payload.right[i] = external_payload.right[i];
	}

	// copy payload index
	client_payload.index = external_payload.index;

	// handle requests
	http_endpoint.handleClient();
}
