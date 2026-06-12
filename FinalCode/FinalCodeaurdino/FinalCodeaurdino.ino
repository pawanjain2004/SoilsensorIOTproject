#include <OneWire.h>
#include <DallasTemperature.h>
#include <SoftwareSerial.h>

// ======================= NANO <-> ESP SERIAL =======================
SoftwareSerial espSerial(5, 6); // Nano RX=D5, TX=D6

// ======================= SENSOR PINS =======================
#define PH_PIN      A0
#define TDS_PIN     A1
#define TURB_PIN    A2
#define ORP_PIN     A7

// DS18B20
#define ONE_WIRE_BUS 7
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature ds18b20(&oneWire);

// ======================= pH CALIBRATION =======================
// pH ≈ SLOPE * Voltage + INTERCEPT
const float PH_SLOPE     = 12.39;
const float PH_INTERCEPT = -16.89;

// ======================= TDS SETTINGS =======================
float temperature = 25.0;  // will be updated from DS18B20 (same formula, just real temp)

// ======================= ORP SETTINGS =======================
#define VOLTAGE     3.37
#define LED         13
#define ArrayLenth  40

// ======= FILL THESE AFTER YOU MEASURE =======
#define RAW_250   400.0
#define RAW_475   600.0
// ============================================

double orpRaw = 0;
double orpCal = 0;

int orpArray[ArrayLenth];
int orpArrayIndex = 0;

double orpSlope;
double orpIntercept;

double avergearray(int* arr, int number) {
  int i;
  int max, min;
  long amount = 0;

  if (number <= 0) return 0;

  if (number < 5) {
    for (i = 0; i < number; i++) amount += arr[i];
    return (double)amount / number;
  } else {
    if (arr[0] < arr[1]) { min = arr[0]; max = arr[1]; }
    else                 { min = arr[1]; max = arr[0]; }

    for (i = 2; i < number; i++) {
      if (arr[i] < min) {
        amount += min;
        min = arr[i];
      } else if (arr[i] > max) {
        amount += max;
        max = arr[i];
      } else {
        amount += arr[i];
      }
    }
    return (double)amount / (number - 2);
  }
}

void setup() {
  Serial.begin(9600);
  espSerial.begin(9600);

  pinMode(LED, OUTPUT);

  // ORP: compute slope & intercept from calibration points
  orpSlope     = (475.0 - 250.0) / (RAW_475 - RAW_250);
  orpIntercept = 250.0 - orpSlope * RAW_250;

  ds18b20.begin();

  // Optional debug (keep if you want)
  Serial.print("ORP Slope: ");     Serial.println(orpSlope, 6);
  Serial.print("ORP Intercept: "); Serial.println(orpIntercept, 2);
  Serial.println("Nano started. Sending sensor data to ESP...");
  Serial.println();
}

void loop() {
  unsigned long now = millis();

  // Timers to keep sensor logic pacing stable
  static unsigned long orpTimer  = 0;   // 20ms sampling
  static unsigned long printTime = 0;   // 800ms ORP print toggle (also used as heartbeat)

  static unsigned long phTimer   = 0;   // 500ms
  static unsigned long tdsTimer  = 0;   // 1000ms
  static unsigned long turbTimer = 0;   // 100ms
  static unsigned long tempTimer = 0;   // 1000ms
  static unsigned long sendTimer = 0;   // 2000ms send packet to ESP

  // ---------------- ORP sampling (every 20ms) ----------------
  if (now >= orpTimer) {
    orpTimer = now + 20;

    orpArray[orpArrayIndex++] = analogRead(ORP_PIN);
    if (orpArrayIndex == ArrayLenth) orpArrayIndex = 0;

    double adcAvg = avergearray(orpArray, ArrayLenth);

    // Original Grove formula for raw ORP in mV
    orpRaw = ((30.0 * VOLTAGE * 1000.0) -
              (75.0 * adcAvg * VOLTAGE * 1000.0 / 1024.0)) / 75.0;

    // Apply calibration
    orpCal = orpSlope * orpRaw + orpIntercept;
  }

  // ---------------- DS18B20 temperature (every 1000ms) ----------------
  static float tempC = NAN;
  if (now >= tempTimer) {
    tempTimer = now + 1000;

    ds18b20.requestTemperatures();
    tempC = ds18b20.getTempCByIndex(0);

    // Use DS18B20 temperature for TDS compensation (same TDS logic; just real temp)
    if (!isnan(tempC) && tempC > -100 && tempC < 150) {
      temperature = tempC;
    }
  }

  // ---------------- pH (every 500ms) ----------------
  static int   phADC = 0;
  static float phVoltage = 0;
  static float pHValue = 0;
  if (now >= phTimer) {
    phTimer = now + 500;

    phADC = analogRead(PH_PIN);
    phVoltage = (phADC * 5.0) / 1023.0;     // same as your code
    pHValue = PH_SLOPE * phVoltage + PH_INTERCEPT;
  }

  // ---------------- TDS (every 1000ms) ----------------
  static int   tdsADC = 0;
  static float tdsVoltage = 0;
  static float tdsValue = 0;
  if (now >= tdsTimer) {
    tdsTimer = now + 1000;

    tdsADC = analogRead(TDS_PIN);
    tdsVoltage = tdsADC * (5.0 / 1023.0);

    float compensationCoefficient = 1.0 + 0.02 * (temperature - 25.0);
    float compensatedVoltage = tdsVoltage / compensationCoefficient;

    tdsValue = (133.42 * compensatedVoltage * compensatedVoltage * compensatedVoltage
               -255.86 * compensatedVoltage * compensatedVoltage
               +857.39 * compensatedVoltage) * 0.5;
  }

  // ---------------- Turbidity (every 100ms) ----------------
  static int turbADC = 0;
  static int turbidity = 0;
  static const char* turbStatus = "UNKNOWN";
  if (now >= turbTimer) {
    turbTimer = now + 100;

    turbADC = analogRead(TURB_PIN);
    turbidity = map(turbADC, 0, 750, 100, 0);

    // Same logic as your turbidity code (LCD removed)
    if (turbidity < 20) turbStatus = "CLEAR";
    else if (turbidity > 20 && turbidity < 50) turbStatus = "CLOUDY";
    else turbStatus = "DIRTY";
  }

  // ---------------- Optional ORP print heartbeat (every 800ms) ----------------
  if (now >= printTime) {
    printTime = now + 800;
    digitalWrite(LED, !digitalRead(LED));
  }

  // ---------------- Send one combined packet to ESP (every 2000ms) ----------------
  if (now >= sendTimer) {
    sendTimer = now + 2000;

    // CSV key=value (easy to parse on ESP)
    String packet =
      "PH=" + String(pHValue, 2) +
      ",PH_V=" + String(phVoltage, 3) +
      ",ORP_RAW=" + String((int)orpRaw) +
      ",ORP=" + String((int)orpCal) +
      ",TDS=" + String(tdsValue, 0) +
      ",TURB_ADC=" + String(turbADC) +
      ",TURB=" + String(turbidity) +
      ",TURB_S=" + String(turbStatus) +
      ",TEMP_C=" + String(tempC, 1);

    // Send to ESP and also show on Serial Monitor
    espSerial.println(packet);
    Serial.println(packet);
  }
}
