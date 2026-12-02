#include "sensor_firmware.h"

#define BOARD_IS_S3 0

uint8_t fingers[5];
uint32_t payload[5];

bool firstLoopHappened;
bool gatheredInitialPoints;
bool initialFingerMove[5];
bool started;

uint32_t currInitialPoint;
uint32_t** initialPoints;
uint32_t fingerImprovementAttempts[5];

uint32_t fingerCentroids[5][2];
uint32_t newCentroidSum[5][2];
uint32_t newCentroidChildCounts[5][2];

uint32_t payloadAverages[5];
uint32_t payload_count;

uint32_t voltageAverages[5];

uint32_t int_sqrt (uint32_t x) {
	uint32_t sqrt_x = x;

	for (int i = 0; i < 10; i++) {
		// prevent divide by zero, and lock stddev at 1
		sqrt_x = sqrt_x == 0 ? 1 : sqrt_x;

		// babylonian method of sqrt approximation
		sqrt_x = ( sqrt_x + (x/sqrt_x) ) / 2;
	}
	
	return sqrt_x;
}

void sensor_firmware_setup() {
	if (BOARD_IS_S3) { // custom pin choices for S3
		fingers[0] = 2;
		fingers[1] = 4;
		fingers[2] = 5;
		fingers[3] = 6;
		fingers[4] = 7;
	} else { // regular pin choices for esp-wroom-32
		fingers[0] = l_pinky_r_thumb;
		fingers[1] = l_ring_r_index;
		fingers[2] = middle;
		fingers[3] = l_index_r_ring;
		fingers[4] = l_thumb_r_pinky;
	}

	for (int i = 0; i < 5; i++) {
		payload[i] = 0;
		fingerCentroids[i][0] = 3000;
		fingerCentroids[i][1] = 0;
		newCentroidSum[i][0] = 0;
		newCentroidSum[i][1] = 0;
		newCentroidChildCounts[i][0] = 0;
		newCentroidChildCounts[i][1] = 0;
		initialFingerMove[i] = false;
		fingerImprovementAttempts[i] = 0;
		payloadAverages[i] = 0;
		payload_count = 0;
	}

	started = false;
	gatheredInitialPoints = false;
	firstLoopHappened = false;
	initialPoints = nullptr;
	currInitialPoint = 0;
}

uint32_t* sensor_firmware_main() {
	// wait <delay> millis before any reads, and allocate space for initial
	if (!firstLoopHappened) {
		Serial.println("Waiting for voltage to stablize...");

		firstLoopHappened = true;
		delay(500);
		initialPoints = (uint32_t**) malloc(sizeof(uint32_t*) * 5);
		for (int i = 0; i < 5; i++) {
			initialPoints[i] = (uint32_t*)malloc(sizeof(uint32_t)
						* 100);
		}

		Serial.println("Voltage stablized.");
		Serial.println("Initial calibration reads starting...");
	}

	// the first 100 millis, read every milli and compute the average
	if (!gatheredInitialPoints) {

		// if all points are read, compute mean and stddev
		if (currInitialPoint >= 100) {
			Serial.println("Finished calibration reads.");
			Serial.println("Computing min, max, mean, and stddev"
				" for current states...");
			gatheredInitialPoints = true;
			
			uint32_t fingerMeans[5];
			uint32_t fingerStandardDevs[5];
			for (int i = 0; i < 5; i++) {
				fingerMeans[i] = 0;
				fingerStandardDevs[i] = 0;
			}

			// compute means
			for (int i = 0; i < 5; i++) {
				for (int j = 0; j < 100; j++) {
					fingerMeans[i] += initialPoints[i][j];
				}
				fingerMeans[i] /= 100;
			}

			// compute standard deviations
			for (int i = 0; i < 5; i++) {
				for (int j = 0; j < 100; j++) {
					int deviation = (int)
							(initialPoints[i][j]);
					deviation -= (int)(fingerMeans[i]);
					deviation = deviation * deviation;
					fingerStandardDevs[i] += 
						(uint32_t)deviation;
				}
				fingerStandardDevs[i] /= 100;
				fingerStandardDevs[i] = 
					int_sqrt(fingerStandardDevs[i]);
				// stddev cant be zero, and is often
				// conservative. In is a threshold to action
				// we inflate it artificially to be safer
				fingerStandardDevs[i] += 3;
			}

			// compute high and low centroids
			// at this stage, both a high and low event may not have
			// occurred yet. high and low initial centroids may be 
			// adjusted later, still before the k-means algorithm
			// starts
			for (int i = 0; i < 5; i++) {
				for (int j = 0; j < 100; j++) {
					if (initialPoints[i][j] <
						fingerCentroids[i][0]) {
						fingerCentroids[i][0] =
							initialPoints[i][j];
					}

					if (initialPoints[i][j] >
						fingerCentroids[i][1]) {
						fingerCentroids[i][1] =
							initialPoints[i][j];
					}
				}
			}

			// swap initialPoints[fingers][readings] to
			// initialPoints[fingers][mean + stddev pair]
			for (int i = 0; i < 5; i++) {
				free(initialPoints[i]);
				initialPoints[i] = (uint32_t*)malloc(2 *
							sizeof(uint32_t));
				initialPoints[i][0] = fingerMeans[i];
				initialPoints[i][1] = fingerStandardDevs[i];
				Serial.print("Finger ");
				Serial.print(i+1);
				Serial.print(" has mean ");
				Serial.print(fingerMeans[i]);
				Serial.print(" and stddev ");
				Serial.println(fingerStandardDevs[i]);
			}

			Serial.println("Finished analysis of initial state.");
			Serial.println("Waiting for all fingers to move "
				"so analysis can be done on two states for "
				"each finger...");

			return nullptr;
		}

		// read in the points
		int read = 0;
		for (int i = 0; i < 5; i++) {
			read = analogReadMilliVolts(fingers[i]);
			read = read < 500 ? 500 : read;
			initialPoints[i][currInitialPoint] = read;
		}
		currInitialPoint++;
		delay(1);
		return nullptr;
	}

	// if not started, wait for movement to outside of initial state
	// then check if centroids can be improved for each finger
	if (!started) {

		bool movedAll = initialFingerMove[0];
		bool improvedAll = fingerImprovementAttempts[0] == 100;
		for (int i = 1; i < 5; i++) {
			movedAll = movedAll && initialFingerMove[i];
			improvedAll = improvedAll &&
				fingerImprovementAttempts[i] == 100;
		}

		if (movedAll && improvedAll) {
			started = true;

			Serial.println("Uninformed calibration complete.");
			Serial.println("Beginning normal execution. "
				"Improvements still occur during normal "
				"execution.");
			for (int i = 0; i < 5; i++) {
				Serial.print("Finger ");
				Serial.print(i+1);
				Serial.print(" has centroids ");
				Serial.print(fingerCentroids[i][0]);
				Serial.print(" and ");
				Serial.println(fingerCentroids[i][1]);
			}

			return nullptr;
		}

		// check if we can start improving each finger's centroids yet
		bool canBeImproved[5];
		uint32_t reads[5];
		for (int i = 0; i < 5; i++) {
			reads[i] = analogReadMilliVolts(fingers[i]);

			// if it has already moved, then it was previously
			// determined that we will try to improve it now
			if (initialFingerMove[i] && !canBeImproved[i]) {
				canBeImproved[i] = true;
			}

			// if can be improved, improve then continue
			if (canBeImproved[i]) {
				if (fingerImprovementAttempts[i] >= 100) {
					continue;
				}

				if (reads[i] < 500) {
					continue;
				}

				// attempt improvement
				if (reads[i] < fingerCentroids[i][0]) {
					fingerCentroids[i][0] = reads[i];
				}

				if (reads[i] > fingerCentroids[i][1]) {
					fingerCentroids[i][1] = reads[i];
				}

				fingerImprovementAttempts[i] += 1;
				
				continue;
			}

			// before checking for a move, skip if the reading
			// appears to be a random drop in voltage
			if (reads[i] < 500)
				continue;
			
			// determine if a move has occurred and that we should
			// start trying to improve the centroids
			int mean = (int)(initialPoints[i][0]);
			int stddev = (int)(initialPoints[i][1]);
			int zscore = ((int)reads[i] - mean) / stddev;
			zscore = zscore < 0 ? -zscore : zscore;

			// at 3 stddevs we are sure the finger has moved
			if (zscore > 2) {
				initialFingerMove[i] = true;
				canBeImproved[i] = true;
				Serial.print("Finger ");
				Serial.print(i+1);
				Serial.println(" moved.");
				Serial.println("Second calibration read for "
					"this finger beginning...");
			}
		}

		return nullptr;
	}

	// 		regular execution

	// read and get unstablized payload, flicker and no sample
	for (int i = 0; i < 5; i++) {
		// read, normalize
		uint32_t read = analogReadMilliVolts(fingers[i]);
		read = read < 500 ? 500 : read;

		// get means and stddev
		int mean = (int)(initialPoints[i][0]);
		int stddev = (int)(initialPoints[i][1]);
		int zscore = ((int)read - mean) / stddev;

		// if its low, thats a press
		payloadAverages[i] += zscore < -5 ? 1 : 0;

		// temporarily store voltages
		// voltageAverages[i] += read;
	}

	// do not continue if we do not have sample
	if (payload_count < 100) {
		delay(1);
		payload_count++;
		return nullptr;
	}

	// stablize sample by getting average reading
	for (int i = 0; i < 5; i++) {
		payload[i] = (payloadAverages[i] + 50) / 100;
		// voltageAverages[i] /= 100;
		payloadAverages[i] = 0;
	}
	payload_count = 0;

	return payload;

/* 		Abandond K-Means Clusting Approach
	// take readings, ignore drops, and determine which centroid they
	// belong to. Add them to the newCentroid for the next adjustment
	for (int i = 0; i < 5; i++) {

		// ensure centroids are correctly identified
		if (fingerCentroids[i][0] > fingerCentroids[i][1]) {
		    uint32_t temp = fingerCentroids[i][0];
		    fingerCentroids[i][0] = fingerCentroids[i][1];
		    fingerCentroids[i][1] = temp;
		}

		// read, normalize, and find distances
		uint32_t read = analogReadMilliVolts(fingers[i]);
		read = read < 500 ? 500 : read;
		uint32_t low_dist = read > fingerCentroids[i][0] ?
				read - fingerCentroids[i][0] :
				fingerCentroids[i][0] - read;
		uint32_t high_dist = read > fingerCentroids[i][1] ?
				read - fingerCentroids[i][1] :
				fingerCentroids[i][1] - read;

		// handle centroid work
		if (low_dist < high_dist) { // reading added to low centroid
			newCentroidSum[i][0] += read;
			newCentroidChildCounts[i][0] += 1;
		} else { // reading added to high centroid
			newCentroidSum[i][1] += read;
			newCentroidChildCounts[i][1] += 1;
		}
	}

	// if no finger has 100 new children across both centroids, return
	// sample still needs data
	bool enoughData = false;
	for (int i = 0; i < 5; i++) {
		uint32_t numChildren = newCentroidChildCounts[i][0] +
			newCentroidChildCounts[i][1];
		if (numChildren >= 100)
			enoughData = true;
	}
	if (!enoughData) {
		delay(1);
		return nullptr;
	}

	// when we have a full sample, determine readings, update centroids
	for (int i = 0; i < 5; i++) {
		// determine readings
		bool finger_down = newCentroidChildCounts[i][0] >
			newCentroidChildCounts[i][1];
		payload[i] = finger_down ? 1 : 0;

		// update centroids
		if (newCentroidChildCounts[i][0] > 30) {
			fingerCentroids[i][0] += newCentroidSum[i][0] /
				newCentroidChildCounts[i][0];
			fingerCentroids[i][0] /= 2;

			// counteract drift
			uint32_t gap = fingerCentroids[i][1] -
				fingerCentroids[i][0];
			bool inversion = fingerCentroids[i][1] < fingerCentroids[i][0];
			if (gap < 10 || inversion) {
				fingerCentroids[i][0] = 
					fingerCentroids[i][1] - 10;
			}
		}

		if (newCentroidChildCounts[i][1] > 30) {
			fingerCentroids[i][1] += newCentroidSum[i][1] /
				newCentroidChildCounts[i][1];
			fingerCentroids[i][1] /= 2;

			// counteract drift
			uint32_t gap = fingerCentroids[i][1] -
				fingerCentroids[i][0];
			bool inversion = fingerCentroids[i][1] < fingerCentroids[i][0];
			if (gap < 10 || inversion) {
				fingerCentroids[i][1] = 
					fingerCentroids[i][0] + 10;
			}
		}


		// reset new centroid data structures
		newCentroidSum[i][0] = 0;
		newCentroidSum[i][1] = 0;
		newCentroidChildCounts[i][0] = 0;
		newCentroidChildCounts[i][1] = 0;
	}

	// print payload
	Serial.print("[ ");
	Serial.print(payload[0]);
	for (int i = 1; i < 5; i++) {
		Serial.print(", ");
		Serial.print(payload[i]);
	}
	Serial.print(" ]");

	// print voltages
	Serial.print(" [ ");
	Serial.print(voltageAverages[0]);
	for (int i = 1; i < 5; i++) {
		Serial.print(", ");
		Serial.print(voltageAverages[i]);
	}
	Serial.println(" ]");

	for (int i = 0; i < 5; i++) {
		voltageAverages[i] = 0;
	}

	Serial.print(" ]  [ {");

	// print centroids
	Serial.print(fingerCentroids[0][0]);
	Serial.print(",");
	Serial.print(fingerCentroids[0][1]);
	for (int i = 1; i < 5; i++) {
		Serial.print("}, {");
		Serial.print(fingerCentroids[i][0]);
		Serial.print(",");
		Serial.print(fingerCentroids[i][1]);
	}
	Serial.println("} ]");
*/
}
