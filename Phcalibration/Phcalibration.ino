// pH Sensor with 3-point best-fit calibration
// Board: Arduino Nano

const int PH_PIN = A0;   // Analog pin where pH sensor output is connected

// === CALIBRATION (computed from your pH 4.00, 6.86, 9.18 data) ===
// pH ≈ SLOPE * Voltage + INTERCEPT
const float SLOPE     = 12.39;    // from fitting your 3 points
const float INTERCEPT = -16.89;   // from fitting your 3 points

void setup() {
  Serial.begin(9600);
  while (!Serial) {;}

  Serial.println("pH Sensor with 3-point best-fit calibration");
  Serial.println("------------------------------------------");
  Serial.print("Formula: pH = ");
  Serial.print(SLOPE, 4);
  Serial.print(" * Voltage + ");
  Serial.println(INTERCEPT, 4);
  Serial.println();
}

void loop() {
  int rawValue = analogRead(PH_PIN);          // 0–1023
  float voltage = (rawValue * 5.0) / 1023.0;  // Assuming 5V ADC reference

  // Calculate pH using calibration line
  float pHValue = SLOPE * voltage + INTERCEPT;

  Serial.print("Raw ADC: ");
  Serial.print(rawValue);
  Serial.print("  |  Voltage: ");
  Serial.print(voltage, 3);
  Serial.print(" V");

  Serial.print("  |  pH: ");
  Serial.println(pHValue, 2);

  delay(500);
}
