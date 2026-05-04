#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// OLED Configuration (Product 938)
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1 
#define i2c_Address 0x3d 

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// Hardware Pins
int sensorPin = A1; 
int REDLed = 6;
int IRLed = 7;
int T = 20;

// Signal Logic (Original Stable Values)
#define maxperiod_siz 80 
#define samp_siz 4       
#define rise_threshold 2 

void setup() {
  Serial.begin(115200);
  pinMode(sensorPin, INPUT);
  pinMode(REDLed, OUTPUT);
  pinMode(IRLed, OUTPUT);
  analogReadResolution(10);

  // Initialize OLED
  if(!display.begin(SSD1306_SWITCHCAPVCC, i2c_Address)) {
    for(;;); 
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.display();
}

void loop() {
  static float readsIR[samp_siz], sumIR, lastIR, reader, start;
  static float readsRED[samp_siz], sumRED, lastRED;
  static float readsIRMM[maxperiod_siz], readsREDMM[maxperiod_siz];
  static int ptrMM = 0, ptr = 0;
  static float beforeIR;
  static bool falling = false;
  static int fall_count = 0;
  static long int last_beat = 0;
  
  static bool isSampling = false;
  static bool isFrozen = false; 
  static long samplingStartTime = 0;
  static long finalBPM = 0;
  static float finalSpO2 = 0;
  static long totalBPM = 0;
  static float totalSpO2 = 0;
  static int validBeatCount = 0;

  // 1. SERIAL COMMAND INPUT
  if (Serial.available() > 0) {
    char cmd = Serial.read();
    if (cmd == 's' && !isSampling) {
      isSampling = true;
      isFrozen = false;
      samplingStartTime = millis();
      totalBPM = 0; totalSpO2 = 0; validBeatCount = 0;
    }
    if (cmd == 'r') { 
      isFrozen = false; 
      isSampling = false; 
    }
  }

  // 2. SENSOR READING (Fixed Timing)
  digitalWrite(REDLed, LOW); digitalWrite(IRLed, HIGH);
  int n = 0; start = millis(); reader = 0.;
  do { reader += analogRead(sensorPin); n++; } while (millis() < start + T);  
  reader /= n;
  sumIR -= readsIR[ptr]; sumIR += reader; readsIR[ptr] = reader;
  lastIR = sumIR / samp_siz;

  digitalWrite(REDLed, HIGH); digitalWrite(IRLed, LOW);
  n = 0; start = millis(); reader = 0.;
  do { reader += analogRead(sensorPin); n++; } while (millis() < start + T);  
  reader /= n;
  sumRED -= readsRED[ptr]; sumRED += reader; readsRED[ptr] = reader;
  lastRED = sumRED / samp_siz;

  // 3. BEAT DETECTION
  bool beatDetected = false;
  if (lastIR < beforeIR) {
    fall_count++;
    if (!falling && fall_count > rise_threshold) {
      falling = true;
      beatDetected = true; 
      
      float IRmax = 0, IRmin = 1023, REDmax = 0, REDmin = 1023;
      for(int i = 0; i < maxperiod_siz; i++) {
        if(readsIRMM[i] > IRmax) IRmax = readsIRMM[i];
        if(readsIRMM[i] > 0 && readsIRMM[i] < IRmin) IRmin = readsIRMM[i];
        if(readsREDMM[i] > REDmax) REDmax = readsREDMM[i];
        if(readsREDMM[i] > 0 && readsREDMM[i] < REDmin) REDmin = readsREDMM[i];
      }
      
      long timeSinceStart = millis() - samplingStartTime;
      if (isSampling && timeSinceStart > 10000 && timeSinceStart < 25000) { 
        long delta = millis() - last_beat;
        if (delta > 450 && delta < 1300) { 
          double R = ((REDmax - REDmin) / REDmin) / ((IRmax - IRmin) / IRmin);
          totalBPM += (60000 / delta);
          totalSpO2 += (-15 * R + 112);
          validBeatCount++;
        }
      }
      last_beat = millis();
    }
  } else { falling = false; fall_count = 0; }

  // 4. FIXED SERIAL PLOTTER OUTPUT
  float zoomedWave = (lastIR - 635) * 20 + 600; // Original fixed zoom
  Serial.print(500); Serial.print(",");
  Serial.print(700); Serial.print(",");
  Serial.print(zoomedWave); Serial.print(",");
  Serial.println(beatDetected ? 680 : 520);

  // 5. TEST TIMER LOGIC
  if (isSampling && (millis() - samplingStartTime > 25000)) {
    isSampling = false;
    isFrozen = true;
    finalBPM = (validBeatCount > 4) ? (totalBPM / validBeatCount) : 0;
    finalSpO2 = (validBeatCount > 4) ? (totalSpO2 / validBeatCount) : 0;
  }

  // 6. OLED DISPLAY (DYNAMC LABELS + THICK BAR)
  if (!isFrozen) {
    display.clearDisplay();
    if (!isSampling) {
      display.setTextSize(2); display.setCursor(0, 5); display.println("READY");
      display.setTextSize(1); display.setCursor(0, 30); display.println("Place finger & type 's'");
      display.drawRect(0, 50, 128, 12, SSD1306_WHITE); // Empty Tray
    } else {
      long elapsed = (millis() - samplingStartTime);
      display.setTextSize(2); display.setCursor(0, 5);
      
      if(elapsed < 10000) display.println("WAITING..");
      else display.println("SAMPLING..");
      
      if (beatDetected) display.fillCircle(115, 12, 6, SSD1306_WHITE);
      
      int barWidth = map(elapsed, 0, 25000, 0, 128);
      display.fillRect(0, 48, barWidth, 14, SSD1306_WHITE); // Thick Progress Bar
    }
    display.display();
  } else {
    // FROZEN RESULT SCREEN
    display.clearDisplay();
    display.setTextSize(2);
    display.setCursor(0, 0);
    display.print("BPM: "); display.println(finalBPM);
    display.setCursor(0, 25);
    display.print("O2%: "); display.print((int)finalSpO2);
    display.setTextSize(1);
    display.setCursor(0, 55);
    display.println("Send 'r' to Restart");
    display.display();
  }

  // Update Memory Arrays
  readsIRMM[ptrMM] = lastIR; readsREDMM[ptrMM] = lastRED;
  ptrMM = (ptrMM + 1) % maxperiod_siz;
  beforeIR = lastIR; ptr = (ptr + 1) % samp_siz;
}