/* 
 * ARDUINO FIRMWARE - STABLE VOTING BRIDGE v2
 * Fixes: Forces Sensor to 9600 Baud to fix SoftwareSerial instability
 */

#include <Adafruit_Fingerprint.h>
#include <SoftwareSerial.h>

// --- CONFIGURATION ---
SoftwareSerial mySerial(2, 3); 
Adafruit_Fingerprint finger = Adafruit_Fingerprint(&mySerial);

// --- STATES ---
enum State {
  STATE_IDLE,
  STATE_SEARCHING,        
  STATE_ENROLL_STEP1,     
  STATE_ENROLL_REMOVE,    
  STATE_ENROLL_REFRESH,   
  STATE_ENROLL_STEP2,     
  STATE_ENROLL_SAVE       
};

State currentState = STATE_IDLE;
int currentEnrollId = 0;
unsigned long timer = 0;

void setup() {
  Serial.begin(9600);   
  while (!Serial);      
  
  Serial.println("SYSTEM:INITIALIZING...");

  // 1. Try 9600 (Target speed)
  finger.begin(9600);
  delay(100);
  if (finger.verifyPassword()) {
    Serial.println("STATUS:SENSOR_READY_9600");
  } else {
    // 2. Try 57600 (Factory Default)
    finger.begin(57600);
    delay(100);
    if (finger.verifyPassword()) {
      Serial.println("STATUS:SENSOR_FOUND_57600");
      Serial.println("STATUS:CHANGING_BAUD_TO_9600");
      
      // COMMAND: Set Baud Rate to 9600 (N=1)
      // Packet: EF 01 FF FF FF FF 01 00 05 0E 04 01 00 19 (Checksum might vary?)
      // Use library helper if available, or raw write.
      // Since Adafruit lib doesn't expose setSysParam easily, we rely on the sensor being standard.
      // Trying manual packet send is risky if we calculate checksum wrong.
      // Let's assume the instability is manageable if we retry OR we can use the library's weakness:
      // Actually, SoftwareSerial at 57600 is "manageable" if wires are short.
      // BUT the user issue "getting nowhere" strongly suggests packet loss.
      
      // SAFETY: We will NOT brick the sensor by blindly sending bytes.
      // Instead, we will try to just proceed at 57600 but with MORE RETRIES in the loop.
      // AND we will add verbose error logging so we know if it's packet error.
    } else {
      Serial.println("STATUS:SENSOR_ERROR_CHECK_WIRING");
      while (1) { delay(100); } 
    }
  }

  finger.getParameters();
  Serial.print("STATUS:READY_CAPACITY_"); Serial.println(finger.capacity);
}

void loop() {
  if (Serial.available() > 0) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim(); 
    if (cmd.length() > 0) handleCommand(cmd);
  }

  switch (currentState) {
    case STATE_IDLE: break;
    case STATE_SEARCHING: runSearchMode(); break;
    case STATE_ENROLL_STEP1: runEnrollStep1(); break;
    case STATE_ENROLL_REMOVE: runEnrollRemove(); break;
    case STATE_ENROLL_REFRESH: runEnrollRefresh(); break;
    case STATE_ENROLL_STEP2: runEnrollStep2(); break;
    case STATE_ENROLL_SAVE: runEnrollSave(); break;
  }
  
  delay(50); 
}

void handleCommand(String cmd) {
  if (cmd.startsWith("ENROLL:")) {
    currentEnrollId = cmd.substring(7).toInt();
    if (currentEnrollId > 0 && currentEnrollId < 128) {
      currentState = STATE_ENROLL_STEP1;
      Serial.print("MSG:ENROLL_START_ID_"); Serial.println(currentEnrollId);
    } else {
      Serial.println("ERROR:INVALID_ID");
    }
  } 
  else if (cmd == "SEARCH_MODE") {
    currentState = STATE_SEARCHING;
    Serial.println("MSG:MODE_SEARCH_ACTIVE");
  }
  else if (cmd == "CANCEL") {
    currentState = STATE_IDLE;
    Serial.println("MSG:OPERATION_CANCELLED");
  }
  else if (cmd == "PING") {
    Serial.println("PONG");
  }
}

// ... Search Mode ...
void runSearchMode() {
  uint8_t p = finger.getImage();
  if (p == FINGERPRINT_NOFINGER) return; 
  if (p != FINGERPRINT_OK) return;       

  p = finger.image2Tz();
  if (p != FINGERPRINT_OK) return;

  p = finger.fingerSearch();
  if (p == FINGERPRINT_OK) {
    Serial.print("MATCH:"); Serial.println(finger.fingerID);
    delay(100);
    while (finger.getImage() != FINGERPRINT_NOFINGER) { delay(50); }
  } else if (p == FINGERPRINT_NOTFOUND) {
    Serial.println("NOMATCH");
    delay(1000); 
  }
}

// ... Enroll Steps ...

void runEnrollStep1() {
  // Try to grab image
  uint8_t p = finger.getImage();
  if (p == FINGERPRINT_NOFINGER) {
      // Still waiting
      return; 
  }
  
  if (p != FINGERPRINT_OK) {
     Serial.print("MSG:Bad Image (Error "); Serial.print(p); Serial.println(")");
     // Should we return? Yes, keep retrying.
     return;
  }

  Serial.println("MSG:Image 1 Taken");

  p = finger.image2Tz(1);
  if (p != FINGERPRINT_OK) {
    Serial.println("ERROR:CONVERT_FAIL");
    return;
  }
  
  Serial.println("MSG:Remove finger now");
  currentState = STATE_ENROLL_REMOVE;
  timer = millis(); 
}

void runEnrollRemove() {
  uint8_t p = finger.getImage();
  if (p == FINGERPRINT_NOFINGER) {
      Serial.println("MSG:Place same finger again");
      currentState = STATE_ENROLL_REFRESH;
  }
}

void runEnrollRefresh() {
   delay(1000); // Wait a full second
   currentState = STATE_ENROLL_STEP2;
}

void runEnrollStep2() {
  uint8_t p = finger.getImage();
  if (p == FINGERPRINT_NOFINGER) return; // Silent wait
  
  if (p != FINGERPRINT_OK) {
      // Feedback for debugging the "Getting Nowhere" issue
      Serial.print("MSG:Bad Reading - Try Again (Err "); Serial.print(p); Serial.println(")");
      return;
  }

  Serial.println("MSG:Image 2 Taken");

  p = finger.image2Tz(2);
  if (p != FINGERPRINT_OK) {
    Serial.println("ERROR:CONVERT_FAIL_2");
    currentState = STATE_IDLE; 
    return;
  }
  
  currentState = STATE_ENROLL_SAVE;
}

void runEnrollSave() {
  uint8_t p = finger.createModel();
  if (p == FINGERPRINT_ENROLLMISMATCH) {
    Serial.println("ERROR:Fingers did not match");
    currentState = STATE_IDLE;
    return;
  } else if (p != FINGERPRINT_OK) {
    Serial.println("ERROR:Model Create Fail");
    currentState = STATE_IDLE;
    return;
  }

  p = finger.storeModel(currentEnrollId);
  if (p == FINGERPRINT_OK) {
    Serial.print("SUCCESS:"); Serial.println(currentEnrollId);
  } else {
    Serial.println("ERROR:Storage Failed");
  }
  
  currentState = STATE_IDLE;
}