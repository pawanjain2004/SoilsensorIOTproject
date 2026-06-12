const int TDSPin = A0;
float temperature = 25.0;  // Set your water temperature manually, or read from a DS18B20 sensor

void setup() {
  Serial.begin(9600);
}

void loop() {
  int adcValue = analogRead(TDSPin);
  float voltage = adcValue * (5.0 / 1023.0);

  // Temperature compensation
  float compensationCoefficient = 1.0 + 0.02 * (temperature - 25.0);
  float compensatedVoltage = voltage / compensationCoefficient;

  // TDS calculation for Grove TDS module
  float tdsValue = (133.42 * compensatedVoltage * compensatedVoltage * compensatedVoltage
                   - 255.86 * compensatedVoltage * compensatedVoltage
                   + 857.39 * compensatedVoltage) * 0.5;

  Serial.print("ADC: ");
  Serial.print(adcValue);
  Serial.print(" | Voltage: ");
  Serial.print(voltage, 3);
  Serial.print(" V | TDS: ");
  Serial.print(tdsValue, 0);
  Serial.println(" ppm");

  delay(1000);
}
