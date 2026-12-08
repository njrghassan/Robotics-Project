#include <Servo.h>
#include <Keypad.h>
#include <LiquidCrystal.h>

// Servo motor
const int LOCK_MOTOR_LEFT = 3;
const int LOCK_MOTOR_RIGHT = 2;

// Ultrasonic
const int TRIG_PIN = 12;
const int ECHO_PIN = 13;

// PIR sensor
const int PIR_SENSOR_PIN = 7;

// Buzzzzzzzzzzzzzzzz
const int PIEZO_BUZZER_PIN = A0;

// keypad configuration
const int keypadRows = 4;
const int keypadCols = 4;

char keys[keypadRows][keypadCols] = {
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}
};

byte rowPins[keypadRows] = {52, 50, 48, 46}; // Connect to the row pinouts of the keypad
byte colPins[keypadCols] = {53, 51, 49, 47}; // Connect to the column pinouts of the keypad

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, keypadRows, keypadCols); // ChatGPT

// The correct password for the box
const String correctPassword = "1234"; // Change this to your desired password
String enteredPIN = "";

unsigned long lastKeyTime = 0;
const unsigned long INPUT_TIMEOUT = 10000; // 10 seconds

bool collectingPIN = false;


// Variable to keep track of the last time the distance was updated
unsigned long lastUpdateTime = 0;

// THe servo oobject for the locking mechnism
Servo lockMotorLeft;
Servo lockMotorRight;

// Initialize the LCD with the correct pin numbers    
LiquidCrystal lcd(22, 23, 24, 25, 26, 27); 

void setup() {
    Serial.begin(9600);

    // LCD to say hello
    lcd.begin(16, 2); 
    lcd.setCursor(0, 0);
    lcd.print("Hello, World!");
    lcd.setCursor(0, 1);
    lcd.print("Arduino Uno");

    // Attach the servo to the specified pin
    lockMotorLeft.attach(LOCK_MOTOR_LEFT);
    lockMotorRight.attach(LOCK_MOTOR_RIGHT);

    // Set the piezo buzzer pin as an output
    pinMode(PIEZO_BUZZER_PIN, OUTPUT);

    // Initialize the ultrasonic sensor
    initUltrasonicSensor(TRIG_PIN, ECHO_PIN);

    // Initialize the PIR sensor
    pinMode(PIR_SENSOR_PIN, INPUT);
}

void loop() {
    // Checking the keypad for any key presses
    char key = keypad.getKey();
   
    Serial.print("Distance: ");
    if (timeToUpdate(lastUpdateTime, 20UL)) {
        float distance = measureDistance(TRIG_PIN, ECHO_PIN);
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Distance: ");
        if (distance < 0) {
            lcd.print("Out of range");
            Serial.print("99! ");
        } else {
            lcd.print(distance);
            lcd.print(" cm");
            Serial.print(distance);
            Serial.print("cm. ");
        }
    }
    else{
        Serial.print("N/A. ");
    }

    if (digitalRead(PIR_SENSOR_PIN) == HIGH) {
        lcd.setCursor(0, 1);
        lcd.print("Motion Detected!");

        digitalWrite(PIEZO_BUZZER_PIN, LOW); // Turn on the piezo buzzer
        // lockMotorLeft.write(90); // Lock the mechanism
        // lockMotorRight.write(90);

        Serial.print("Motion detected! Locking the mechanism.");
    } 
    else {
        lcd.setCursor(0, 1);
        lcd.print("No Motion       ");

        // lockMotorLeft.write(0); // Unlock the mechanism
        // lockMotorRight.write(0);

        Serial.print("No motion detected. Unlocking the mechanism. ");
    }

    // Printing keypad
    Serial.print("Key Pressed: ");
    if (key){
        if (!collectingPIN) {
            collectingPIN = true;
            enteredPIN = "";
        }

        lastKeyTime = millis();
        Serial.print(key);

        // * clears the current PIN
        if (key == '*') {
            enteredPIN = "";
            Serial.println();
            Serial.print("PIN cleared");
        }
        else if (key == '#') {
            lcd.clear();
            lcd.setCursor(0, 0);
            lcd.print("Entered PIN:");
            lcd.setCursor(0, 1);
            lcd.print(enteredPIN);

            // Process PIN authentication here
            enteredPIN = "";
            collectingPIN = false;
        }
        else if (key >= '0' && key <= '9') {
            enteredPIN += key;
        }
    }
    else{
        Serial.print("N/A");
    }

    // Check for timeout CHATGPT
    if (collectingPIN && millis() - lastKeyTime >= INPUT_TIMEOUT) {
        enteredPIN = "";
        collectingPIN = false;

        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Input timeout!");
        lcd.setCursor(0, 1);
        lcd.print("PIN cleared.");
        Serial.println("Input timeout! PIN cleared.");
    }


    digitalWrite(PIEZO_BUZZER_PIN, HIGH); // Turn off the piezo buzzer
    Serial.println();
}

void openBox(){
    lockMotorLeft.write(90); //40 for closing 90 for opening
    lockMotorRight.write(90); // 130 for closing for 90 opening
}

void closeBox(){
    lockMotorLeft.write(40); //40 for closing 90 for opening
    lockMotorRight.write(130); // 130 for closing for 90 opening
}

bool checkPass(String inputPass, String correctPass) {
    if (inputPass == correctPass) {
        Serial.println("Correct password entered.");
        return true;
    } else {
        Serial.println("Incorrect password entered.");
        return false;
    }
}

// Function to check if it's time to update the distance measurement
bool timeToUpdate(unsigned long &lastUpdateTime, unsigned long intervalMs) {
    unsigned long currentTime = millis();
    if (currentTime - lastUpdateTime >= intervalMs) {
        lastUpdateTime = currentTime;
        return true;
    }
    return false;
}

// Function to initialize the ultrasonic sensor
void initUltrasonicSensor(int trigPin, int echoPin) {
    pinMode(trigPin, OUTPUT);
    pinMode(echoPin, INPUT);
    digitalWrite(trigPin, LOW);
}

// Function to measure distance using the ultrasonic sensor
float measureDistance(int trigPin, int echoPin) {
    const unsigned long ECHO_TIMEOUT_US = 30000;

    digitalWrite(trigPin, LOW);
    delayMicroseconds(2);
    digitalWrite(trigPin, HIGH);
    delayMicroseconds(10);
    digitalWrite(trigPin, LOW);

    unsigned long pulseUs = pulseIn(echoPin, HIGH, ECHO_TIMEOUT_US);
    if (pulseUs == 0) {
        return -1.0f;
    }

    float distanceCm = pulseUs * 0.0343f / 2.0f;
    if (distanceCm < 2.0f || distanceCm > 400.0f) {
        return -1.0f;
    }
    return distanceCm;
}