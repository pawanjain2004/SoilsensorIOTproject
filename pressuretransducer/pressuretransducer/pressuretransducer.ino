/*
   Pressure transducer 1.2 MPa depth measurement
   Includes:
   - 5-sample moving average filter for depth
   - 1 second update rate
*/

const int pressureInput = A0;

const float ADC_AIR  = 98.0;     // ADC reading in air (0 depth)
const float ADC_FULL = 921.0;    // ADC at full-scale 1.2 MPa

const float maxPressureMPA = 1.2;

// Moving average buffer
float depthBuffer[5] = {0,0,0,0,0};
int idx = 0;
bool bufferFilled = false;

void setup() {
  Serial.begin(9600);
  delay(500);
  Serial.println("Depth Measurement with 5-Sample Averaging...");
}

void loop() {

  // Read & average ADC (noise reduction)
  const int N = 20;
  long sum = 0;
  for (int i = 0; i < N; i++) {
    sum += analogRead(pressureInput);
    delay(2);
  }
  float adcAvg = sum / (float)N;

  // Convert ADC → pressure (MPa)
  float pressureMPa = (adcAvg - ADC_AIR) * maxPressureMPA / (ADC_FULL - ADC_AIR);
  if (pressureMPa < 0) pressureMPa = 0;

  // Convert pressure → depth
  float depth_m  = pressureMPa * 100.0;
  float depth_cm = depth_m * 100.0;

  // ----- Add depth to moving average buffer -----
  depthBuffer[idx] = depth_cm;
  idx++;

  if (idx >= 5) {
    idx = 0;
    bufferFilled = true;
  }

  // Compute average of last 5 readings
  float depthAvg = 0;
  int count = bufferFilled ? 5 : idx;  // if buffer not filled yet, average fewer samples

  for (int i = 0; i < count; i++) {
    depthAvg += depthBuffer[i];
  }
  depthAvg /= count;

  // ---------- Serial Output ----------
  Serial.print("ADC: ");
  Serial.print(adcAvg, 2);

  Serial.print(" | Depth raw: ");
  Serial.print(depth_cm, 1);
  Serial.print(" cm");

  Serial.print(" | Depth avg(5): ");
  Serial.print(depthAvg, 1);
  Serial.println(" cm");

  delay(1000);  // update every 1 second
}
