#include <Servo.h>
#include <Keypad.h>
#include <LiquidCrystal.h>

// Servos
const int LOCK_MOTOR_LEFT = 3;
const int LOCK_MOTOR_RIGHT = 2;

// Ultrasonic sensor
const int TRIG_PIN = 12;
const int ECHO_PIN = 13;

const float APPROACH_DISTANCE = 25.0;
const float CLEAR_DISTANCE = 30.0;

bool approachDetected = false;

// PIR sensor
const int PIR_SENSOR_PIN = 7;

// Piezo buzzer
const int PIEZO_BUZZER_PIN = A0;

// LDR sensor
const int LDR_PIN = A1;

int ldrValue = 0;
bool lidOpen = false;

// These are starting placeholders.
const int LID_OPEN_THRESHOLD = 750;
const int LID_CLOSED_THRESHOLD = 300;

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

// Timingchain 
unsigned long lastUpdateTime = 0;
const unsigned long UPDATE_INTERVAL = 500;

unsigned long messageUntil = 0;
bool messageActive = false;

// Password configuration
const String correctPassword = "1234";
String enteredPIN = "";

const int MAX_PIN_LENGTH = 4;
unsigned long lastKeyTime = 0;
const unsigned long INPUT_TIMEOUT = 10000;

bool collectingPIN = false;

// Entry window
bool entryWarningActive = false;
unsigned long entryWarningStart = 0;
const unsigned long ENTRY_WARNING_DURATION = 10000;

// Failed PIN attempts
int failedAttempts = 0;
const int MAX_FAILED_ATTEMPTS = 3;

// Shared 30-second waiting period
bool waitPeriodActive = false;
unsigned long waitPeriodStart = 0;
const unsigned long WAIT_PERIOD_DURATION = 30000;

// PIN access
bool pinEntryEnabled = false;

// Automatic relocking
bool lidOpenedDuringAccess = false;
bool relockPending = false;
unsigned long relockStart = 0;
const unsigned long RELOCK_DELAY = 5000;
const unsigned long RELOCK_DELAY_HM = 5000;

// LCD display object
Servo lockMotorLeft;
Servo lockMotorRight;

LiquidCrystal lcd(22, 23, 24, 25, 26, 27);

// Box state
bool boxUnlocked = false;

// Sensor readings
float currentDistance = -1.0;
bool motionDetected = false;

unsigned long lastSensorReadTime = 0;
const unsigned long SENSOR_INTERVAL = 100;

// Setup function
void setup() {
    Serial.begin(9600);
    lcd.begin(16, 2);

    noTone(PIEZO_BUZZER_PIN);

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
    updateDisplay();
}

// Loop function
void loop() {
    // Read sensors periodically
    if (millis() - lastSensorReadTime >= SENSOR_INTERVAL) {
        lastSensorReadTime = millis();
        updateSensors();
    }

    // Update security states and timers
    updateSecurity();

    // Only accept keypad input during the entry window
    if (pinEntryEnabled && !waitPeriodActive && !boxUnlocked) {
        char key = keypad.getKey();

        if (key) {
            handleKeypad(key);
        }
    }

    // Update LCD periodically
    if (millis() - lastUpdateTime >= UPDATE_INTERVAL) {
        lastUpdateTime = millis();
        updateDisplay();
    }

    // Clear temporary LCD messages
    if (messageActive && millis() >= messageUntil) {
        messageActive = false;
        updateDisplay();
    }

    Serial.print("LDR Reading: ");
    Serial.println(analogRead(LDR_PIN));
}

// Keypad handler function
void handleKeypad(char key) {

    if (!pinEntryEnabled || waitPeriodActive || boxUnlocked) {
        return;
    }

    messageActive = false;

    // Clear PIN
    if (key == '*') {
        enteredPIN = "";
        collectingPIN = false;

        showMessage("PIN CLEARED", "TRY AGAIN", 1000);
        return;
    }

    // Submit PIN
    if (key == '#') {

        if (enteredPIN.length() == MAX_PIN_LENGTH &&
            checkPass(enteredPIN, correctPassword)) {

            // Correct PIN
            entryWarningActive = false;
            pinEntryEnabled = false;
            failedAttempts = 0;

            enteredPIN = "";
            collectingPIN = false;

            lidOpenedDuringAccess = false;
            relockPending = false;

            openBox();
            boxUnlocked = true;

            showMessage("ACCESS GRANTED", "BOX UNLOCKED", 2000);

            Serial.println("Correct PIN. Box unlocked.");
        }
        else {

            // Incorrect PIN
            failedAttempts++;

            enteredPIN = "";
            collectingPIN = false;

            Serial.print("Failed attempts: ");
            Serial.println(failedAttempts);

            if (failedAttempts >= MAX_FAILED_ATTEMPTS) {
                startWaitPeriod("TOO MANY ERRORS");
            }
            else {
                showMessage("ACCESS DENIED", "WRONG PIN", 1500);
            }
        }

        return;
    }

    // Accept numeric digits only
    if (key >= '0' && key <= '9') {

        if (!collectingPIN) {
            collectingPIN = true;
            enteredPIN = "";
        }

        if (enteredPIN.length() < MAX_PIN_LENGTH) {
            enteredPIN += key;
            lastKeyTime = millis();
            displayPIN();
        }
    }
}

// Start and wait period after the 10 seconds
void startWaitPeriod(String reason) {

    waitPeriodActive = true;
    waitPeriodStart = millis();

    entryWarningActive = false;
    pinEntryEnabled = false;

    enteredPIN = "";
    collectingPIN = false;

    noTone(PIEZO_BUZZER_PIN);

    showMessage(reason, "WAIT 30 SECONDS", 2000);

    Serial.println("30-second waiting period started.");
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
    if (messageActive || collectingPIN) {
        return;
    }

    // 30-second waiting period
    if (waitPeriodActive) {

        unsigned long elapsed = millis() - waitPeriodStart;

        int secondsLeft =
            (WAIT_PERIOD_DURATION - elapsed + 999) / 1000;

        lcd.setCursor(0, 0);
        lcd.print("SYSTEM LOCKED   ");

        lcd.setCursor(0, 1);
        lcd.print("WAIT: ");
        lcd.print(secondsLeft);
        lcd.print(" SECONDS   ");

        return;
    }

    // 10-second entry window
    if (entryWarningActive) {

        unsigned long elapsed = millis() - entryWarningStart;

        int secondsLeft =
            (ENTRY_WARNING_DURATION - elapsed + 999) / 1000;

        lcd.setCursor(0, 0);
        lcd.print("ENTRY DETECTED  ");

        lcd.setCursor(0, 1);
        lcd.print("ENTER PIN: ");
        lcd.print(secondsLeft);
        lcd.print("   ");

        return;
    }

    // Unlocked
    if (boxUnlocked) {

        lcd.setCursor(0, 0);
        lcd.print("BOX: UNLOCKED   ");

        lcd.setCursor(0, 1);

        if (relockPending) {
            unsigned long elapsed = millis() - relockStart;

            int secondsLeft = (RELOCK_DELAY - elapsed + 999) / 1000;

            lcd.print("LOCKING IN: ");
            lcd.print(secondsLeft);
            lcd.print("   ");
        }
        else if (lidOpen) {
            lcd.print("LID OPEN        ");
        }
        else {
            lcd.print("OPEN THE LID    ");
        }

        return;
    }

    // Default locked screen
    lcd.setCursor(0, 0);
    lcd.print("ENTER PIN       ");

    lcd.setCursor(0, 1);
    lcd.print("WAITING FOR USER");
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

// Update sensor readings function - CHATGPT
void updateSensors() {
    // LDR must always be monitored
    ldrValue = analogRead(LDR_PIN);

    // Current assumption:
    // Bright = lid open
    // Dark = lid closed

    if (!lidOpen && ldrValue >= LID_OPEN_THRESHOLD) {
        lidOpen = true;
    }
    else if (lidOpen && ldrValue <= LID_CLOSED_THRESHOLD) {
        lidOpen = false;
    }

    // Stop reading PIR and ultrasonic while unlocked
    if (boxUnlocked) {
        return;
    }

    // Read PIR
    motionDetected = digitalRead(PIR_SENSOR_PIN) == HIGH;

    // Read ultrasonic sensor
    currentDistance = measureDistance(TRIG_PIN, ECHO_PIN);

    // Approach detection with hysteresis
    if (currentDistance > 0) {

        if (!approachDetected &&
            currentDistance <= APPROACH_DISTANCE) {

            approachDetected = true;
        }
        else if (approachDetected &&
                 currentDistance >= CLEAR_DISTANCE) {

            approachDetected = false;
        }
    }
}

// Update security system function -- CHATGPT
void updateSecurity() {

    // ---------------------------------
    // UNLOCKED: Handle lid and relocking
    // ---------------------------------

    if (boxUnlocked) {

        // The lid has been opened
        if (lidOpen) {
            lidOpenedDuringAccess = true;
            relockPending = false;
        }

        // The lid was opened and is now closed
        if (lidOpenedDuringAccess && !lidOpen && !relockPending) {

            relockPending = true;
            relockStart = millis();

            showMessage("LID CLOSED", "LOCKING IN 5S", 2000);

            Serial.println("Lid closed. Five-second relock timer started.");
        }

        // Wait five seconds before locking
        if (relockPending && millis() - relockStart >= RELOCK_DELAY) {
            closeBox();

            boxUnlocked = false;
            relockPending = false;
            lidOpenedDuringAccess = false;

            failedAttempts = 0;

            showMessage("Move Hand Away", "REMOVE!!", 2000);

            Serial.println("Box automatically locked.");

            delay(RELOCK_DELAY_HM);

            showMessage("BOX LOCKED", "ENTER PIN", 2000);
        }

        return;
    }

    // ---------------------------------
    // LOCKED: Handle lid tampering
    // ---------------------------------

    if (lidOpen) {
        tone(PIEZO_BUZZER_PIN, 2000);
    }
    else {
        noTone(PIEZO_BUZZER_PIN);
    }

    // ---------------------------------
    // Handle the 30-second wait
    // ---------------------------------

    if (waitPeriodActive) {

        unsigned long elapsed = millis() - waitPeriodStart;

        if (elapsed >= WAIT_PERIOD_DURATION) {

            waitPeriodActive = false;
            failedAttempts = 0;

            enteredPIN = "";
            collectingPIN = false;

            showMessage("ENTER PIN", "ACCESS AVAILABLE", 2000);

            Serial.println("Waiting period ended.");
        }
        else {
            return;
        }
    }

    // ---------------------------------
    // Detect a person
    // ---------------------------------

    bool personDetected = motionDetected || approachDetected;

    // Start the 10-second entry window
    if (!entryWarningActive && personDetected) {

        entryWarningActive = true;
        pinEntryEnabled = true;

        entryWarningStart = millis();

        enteredPIN = "";
        collectingPIN = false;

        showMessage("ENTRY DETECTED", "ENTER PIN: 10S", 1500);

        Serial.println("10-second entry window started.");
    }

    // ---------------------------------
    // Check the 10-second timeout
    // ---------------------------------

    if (entryWarningActive &&
        millis() - entryWarningStart >= ENTRY_WARNING_DURATION) {

        startWaitPeriod("TIME EXPIRED");

        Serial.println("Entry window expired.");
    }
}