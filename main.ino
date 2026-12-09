#include <Servo.h>
#include <Keypad.h>
#include <LiquidCrystal.h>

// Servos
const int LOCK_MOTOR_LEFT = 3;
const int LOCK_MOTOR_RIGHT = 2;

// Ultrasonic sensor
const int TRIG_PIN = 12;
const int ECHO_PIN = 13;

// PIR sensor
const int PIR_SENSOR_PIN = 7;

// Piezo buzzer
const int PIEZO_BUZZER_PIN = A0;

// KeyPad configuration - CHATGPT
const int keypadRows = 4;
const int keypadCols = 4;

char keys[keypadRows][keypadCols] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};

byte rowPins[keypadRows] = {52, 50, 48, 46};
byte colPins[keypadCols] = {53, 51, 49, 47};

Keypad keypad = Keypad(
    makeKeymap(keys),
    rowPins,
    colPins,
    keypadRows,
    keypadCols
);

// Password configuration
const String correctPassword = "1234";
String enteredPIN = "";

const int MAX_PIN_LENGTH = 4;
unsigned long lastKeyTime = 0;
const unsigned long INPUT_TIMEOUT = 10000;

bool collectingPIN = false;

// Timingchain 
unsigned long lastUpdateTime = 0;
const unsigned long UPDATE_INTERVAL = 500;

unsigned long messageUntil = 0;
bool messageActive = false;

// LCD display object
Servo lockMotorLeft;
Servo lockMotorRight;

LiquidCrystal lcd(22, 23, 24, 25, 26, 27);

// Box state
bool boxUnlocked = false;

// Setup function
void setup() {
    Serial.begin(9600);
    lcd.begin(16, 2);

    // Initialize servos
    lockMotorLeft.attach(LOCK_MOTOR_LEFT);
    lockMotorRight.attach(LOCK_MOTOR_RIGHT);

    // Start in the locked position
    closeBox();

    // Initialize sensors
    pinMode(PIR_SENSOR_PIN, INPUT);

    pinMode(PIEZO_BUZZER_PIN, OUTPUT);

    // ultrasonic sensor pins
    pinMode(TRIG_PIN, OUTPUT);
    pinMode(ECHO_PIN, INPUT);

    digitalWrite(TRIG_PIN, LOW);

    lcd.setCursor(0, 0);
    lcd.print("Sentinel System");

    lcd.setCursor(0, 1);
    lcd.print("Box Locked");

    delay(1500);

    lcd.clear();
}

// Loop function
void loop() {
    // 1. Check keypad
    char key = keypad.getKey();

    if (key) {
        handleKeypad(key);
    }

    // 2. Check PIN timeout
    if (collectingPIN && millis() - lastKeyTime >= INPUT_TIMEOUT) {
        enteredPIN = "";
        collectingPIN = false;

        showMessage("Input timeout!", "PIN cleared", 2000);
        Serial.println("PIN entry timed out.");

        tone(PIEZO_BUZZER_PIN, 1000, 150);
    }

    // 3. Update LCD and sensors periodically
    if (millis() - lastUpdateTime >= UPDATE_INTERVAL) {

        lastUpdateTime = millis();

        updateDisplay();
    }

    // 4. Check whether temporary LCD message expired
    if (messageActive && millis() >= messageUntil) {
        messageActive = false;
        updateDisplay();
    }
}

// Keypad handling function
void handleKeypad(char key) {

    Serial.print("Key pressed: ");
    Serial.println(key);

    messageActive = false;

    // Clear current PIN
    if (key == '*') {

        enteredPIN = "";
        collectingPIN = false;

        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("PIN cleared");
        return;
    }

    // Submit PIN
    if (key == '#') {

    if (enteredPIN.length() == MAX_PIN_LENGTH) {
        if (checkPass(enteredPIN, correctPassword)) {
            openBox();
            boxUnlocked = true;

            showMessage("Access granted", "Box unlocked", 2000);
        } 
        else {
            showMessage("Access denied", "Wrong PIN", 2000);

            closeBox();
            boxUnlocked = false;
        }
    } 
    else {
      showMessage("Invalid PIN", "Enter 4 digits", 2000);
    }

    enteredPIN = "";
    collectingPIN = false;

    return;
  }

  // Accept numeric digits only
  if (key >= '0' && key <= '9') {
    if (!collectingPIN) {

        collectingPIN = true;
        enteredPIN = "";
    }

    // Enforce four-digit PIN limit
    if (enteredPIN.length() < MAX_PIN_LENGTH) {
        enteredPIN += key;
        lastKeyTime = millis();
        displayPIN();
    }
  }
}

// LCD display function for PIN entry
void displayPIN() {
    lcd.clear();    
    lcd.setCursor(0, 0);

    lcd.print("Enter PIN:");    
    lcd.setCursor(0, 1);
    for (int i = 0; i < enteredPIN.length(); i++) {
      lcd.print('*');
    }
}

// LCD message display function
void showMessage(String line1, String line2, unsigned long duration) {
    lcd.clear();    
    lcd.setCursor(0, 0);
    lcd.print(line1);

    lcd.setCursor(0, 1);
    lcd.print(line2);

    messageActive = true;
    messageUntil = millis() + duration;
}

// Display update function
void updateDisplay() {
    // Don't overwrite an active message or PIN entry
    if (messageActive || collectingPIN) {
      return;
    }

    lcd.setCursor(0, 0);

    if (boxUnlocked) {
      lcd.print("Box: UNLOCKED   ");
    } else {
      lcd.print("Box: LOCKED     ");
    }

    lcd.setCursor(0, 1);

    if (digitalRead(PIR_SENSOR_PIN) == HIGH) {  
      lcd.print("Motion detected ");    
    } 
    else {

        float distance = measureDistance(TRIG_PIN, ECHO_PIN);

    if (distance < 0) {
        lcd.print("No range        ");
    } 
    else {
        lcd.print("Dist: ");
        lcd.print(distance, 1);
        lcd.print(" cm     ");
    }
  }
}

// open and close box functions
void openBox() {
    lockMotorLeft.write(90);
    lockMotorRight.write(90);
}

// close box function
void closeBox() {
    lockMotorLeft.write(40);
    lockMotorRight.write(130);
}

// Verify password function
bool checkPass(String inputPass, String correctPass) {
    if (inputPass == correctPass) {
        Serial.println("Correct password.");
        return true;
    } 
    else {
        Serial.println("Incorrect password.");
        return false;

    }
}

// Measure distance function using ultrasonic sensor
float measureDistance(int trigPin, int echoPin) {
    const unsigned long ECHO_TIMEOUT_US = 30000;

    digitalWrite(trigPin, LOW);
    delayMicroseconds(2);

    digitalWrite(trigPin, HIGH);
    delayMicroseconds(10);

    digitalWrite(trigPin, LOW);

    unsigned long pulseUs = pulseIn(echoPin, HIGH, ECHO_TIMEOUT_US);

    if (pulseUs == 0) {
        return -1.0;
    }

    float distanceCm = pulseUs * 0.0343 / 2.0;

    if (distanceCm < 2.0 || distanceCm > 400.0) {
        return -1.0;
    }

    return distanceCm;
}
