/*
 * PPG Oximeter - Steady BPM & Serial Plotter
 * Logic: Inverted for Dip Detection
 */

#define maxperiod_siz 80 
#define measures 15      // Increased for more smoothing
#define samp_siz 6       // Increased to filter out more "fuzz"
#define rise_threshold 2 

int T = 20;              
int sensorPin = A1; 
int REDLed = 6;
int IRLed = 7;

// Smoothing variables
float smoothedBPM = 0;
const float smoothingFactor = 0.05; // Lower = slower, steadier BPM changes

void setup() {
   Serial.begin(115200);
   pinMode(sensorPin, INPUT);
   pinMode(REDLed, OUTPUT);
   pinMode(IRLed, OUTPUT);
   analogReadResolution(10);
}

void loop () {
  static float readsIR[samp_siz], sumIR, lastIR, reader, start;
  static float readsRED[samp_siz], sumRED, lastRED;
  static int period = 0, samples = 0, samplesCounter = 0;
  static float readsIRMM[maxperiod_siz], readsREDMM[maxperiod_siz];
  static int ptrMM = 0;
  static float measuresR[measures];
  static int measuresPeriods[measures];
  static int m = 0;
  static int ptr = 0;
  static float beforeIR;
  static bool falling = false; // Changed to falling for dip detection
  static int fall_count = 0;
  static long int last_beat = 0;
  static int SpO2 = 0, avBPM = 0;

  // 1. MEASURE IR
  digitalWrite(REDLed, LOW);
  digitalWrite(IRLed, HIGH);
  int n = 0;
  start = millis();
  reader = 0.;
  do { reader += analogRead(sensorPin); n++; } while (millis() < start + T);  
  reader /= n;
  sumIR -= readsIR[ptr]; sumIR += reader; readsIR[ptr] = reader;
  lastIR = sumIR / samp_siz;

  // 2. MEASURE RED
  digitalWrite(REDLed, HIGH);
  digitalWrite(IRLed, LOW);
  n = 0;
  start = millis();
  reader = 0.;
  do { reader += analogRead(sensorPin); n++; } while (millis() < start + T);  
  reader /= n;
  sumRED -= readsRED[ptr]; sumRED += reader; readsRED[ptr] = reader;
  lastRED = sumRED / samp_siz;

  // 3. DIP DETECTION (Inverted Logic)
  bool beatDetected = false;
  if (lastIR < beforeIR) { // Looking for the drop
    fall_count++;
    if (!falling && fall_count > rise_threshold) {
      falling = true;
      beatDetected = true; 
      
      // Calculate Math
      float IRmax = 0, IRmin = 1023, REDmax = 0, REDmin = 1023;
      for(int i = 0; i < maxperiod_siz; i++) {
        if(readsIRMM[i] > IRmax) IRmax = readsIRMM[i];
        if(readsIRMM[i] > 0 && readsIRMM[i] < IRmin) IRmin = readsIRMM[i];
        if(readsREDMM[i] > REDmax) REDmax = readsREDMM[i];
        if(readsREDMM[i] > 0 && readsREDMM[i] < REDmin) REDmin = readsREDMM[i];
      }
      
      double R = ((REDmax - REDmin) / REDmin) / ((IRmax - IRmin) / IRmin);
      measuresR[m] = R;
      measuresPeriods[m] = millis() - last_beat;
      last_beat = millis();

      int totalP = 0, c = 0;
      for(int i = 1; i < measures; i++) {
        // Filter out "garbage" beats that are too fast or too slow
        if (measuresPeriods[i] > 400 && measuresPeriods[i] < 1500) { 
          c++;
          totalP += measuresPeriods[i];
        }
      }
      
      if (c > 5) {
        int rawBPM = 60000 / (totalP / c);
        // SMOOTHING FILTER: 
        // NewValue = (OldValue * 0.95) + (NewSample * 0.05)
        if (smoothedBPM == 0) smoothedBPM = rawBPM; // Initialize
        smoothedBPM = (smoothedBPM * (1.0 - smoothingFactor)) + (rawBPM * smoothingFactor);
        avBPM = (int)smoothedBPM;
        SpO2 = -19 * R + 99;
      }
      m = (m + 1) % measures;
    }
  } else {
    falling = false;
    fall_count = 0;
  }
  
  readsIRMM[ptrMM] = lastIR;
  readsREDMM[ptrMM] = lastRED;
  ptrMM = (ptrMM + 1) % maxperiod_siz;
  beforeIR = lastIR;

  // --- OUTPUT ---
  // Plotter Format (Keep this open to see the wave)
  Serial.print(lastIR); Serial.print(",");
  Serial.print(beatDetected ? 600 : 450); Serial.print(",");
  Serial.print(avBPM + 500); // Shift BPM up to see it on plot
  Serial.print(",");
  
  // Numerical Text for Serial Monitor (BPM only shows when steady)
  if (beatDetected && avBPM > 0) {
    Serial.print(" | STEADY BPM: ");
    Serial.print(avBPM);
    Serial.print(" | SpO2: ");
    Serial.print(SpO2);
    Serial.println("%");
  } else {
    Serial.println();
  }

  ptr = (ptr + 1) % samp_siz;
}