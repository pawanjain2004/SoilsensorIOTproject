#define VOLTAGE     3.37   // <-- measure your board Vcc with multimeter (V)
#define LED         13
#define ArrayLenth  40
#define orpPin      A7


// ======= FILL THESE AFTER YOU MEASURE =======
#define RAW_250   400.0    // example; replace with YOUR stable raw in 250 mV
#define RAW_475   600.0    // example; replace with YOUR stable raw in 475 mV
// ============================================

double orpRaw = 0;
double orpCal = 0;

int orpArray[ArrayLenth];
int orpArrayIndex = 0;

double avergearray(int* arr, int number);

// Calibration parameters
double orpSlope;
double orpIntercept;

void setup(void) {  
  Serial.begin(9600);
  pinMode(LED, OUTPUT);

  // compute slope & intercept from your two calibration points
  orpSlope     = (475.0 - 250.0) / (RAW_475 - RAW_250);
  orpIntercept = 250.0 - orpSlope * RAW_250;

  Serial.print("Slope: ");     Serial.println(orpSlope, 6);
  Serial.print("Intercept: "); Serial.println(orpIntercept, 2);
}

void loop(void) {
  static unsigned long orpTimer  = millis();   // analog sampling interval
  static unsigned long printTime = millis();   // print interval

  if (millis() >= orpTimer) {
    orpTimer = millis() + 20;

    orpArray[orpArrayIndex++] = analogRead(orpPin);    // read every 20ms
    if (orpArrayIndex == ArrayLenth) {
      orpArrayIndex = 0;
    }

    double adcAvg = avergearray(orpArray, ArrayLenth);

    // Original Grove formula for raw ORP in mV
    orpRaw = ((30.0 * VOLTAGE * 1000.0) -
              (75.0 * adcAvg * VOLTAGE * 1000.0 / 1024.0)) / 75.0;

    // Apply your calibration
    orpCal = orpSlope * orpRaw + orpIntercept;
  }

  if (millis() >= printTime) {   // print every 800 ms
    printTime = millis() + 800;

    Serial.print("ORP raw: ");
    Serial.print((int)orpRaw);
    Serial.print(" mV   |   ORP calibrated: ");
    Serial.print((int)orpCal);
    Serial.println(" mV");

    digitalWrite(LED, !digitalRead(LED));
  }
}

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
