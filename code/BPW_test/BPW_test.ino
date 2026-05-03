/*
 * Dual LED PPG Test Code
 * Red: D6 | IR: D7 | Sensor: A1
 */

const int redPin = 6;
const int irPin = 7;
const int sensorPin = A1;

// CHANGE THIS TO SWITCH LIGHTS:
bool useIR = false; 

void setup() {
  Serial.begin(115200);
  pinMode(redPin, OUTPUT);
  pinMode(irPin, OUTPUT);
  
  if (useIR) {
    digitalWrite(irPin, HIGH);
    digitalWrite(redPin, LOW);
  } else {
    digitalWrite(redPin, HIGH);
    digitalWrite(irPin, LOW);
  }
  
  analogReadResolution(10);
  while (!Serial);
}

void loop() {
  long sum = 0;
  for (int i = 0; i < 15; i++) {
    sum += analogRead(sensorPin);
    delay(1);
  }
  int averageReading = sum / 15;

  // Zoomed Scale for the Plotter
  Serial.print(450); 
  Serial.print(" ");
  Serial.print(550); 
  Serial.print(" ");
  Serial.println(averageReading);

  delay(20);
}