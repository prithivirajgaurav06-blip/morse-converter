
#include <LiquidCrystal.h>

// LCD pins: RS, E, D4, D5, D6, D7
LiquidCrystal lcd(12, 11, 5, 4, 3, 2);

// Button and piezo pins
const int morseButtonPin = 6;    // Main morse button (for dots and dashes via timing)
const int morsePiezoPin = 7;     // Main piezo for morse feedback
const int dashButtonPin = 8;     // Dedicated dash button (any press = dash)
const int dashPiezoPin = 9;      // Dedicated piezo for dash feedback

// LED pins for dot and dash indicators
const int dotLedPin = A0;    // Dot LED (e.g., Blue)
const int dashLedPin = A1;   // Dash LED (e.g., Red)

// Timing constants
const int DOT_TIME = 300;    // Maximum time for dot (milliseconds)
const int DASH_TIME = 1000;  // Minimum time for dash (milliseconds)
const int LETTER_GAP = 1000; // Time between letters
const int WORD_GAP = 2000;   // Time between words
const int DEBOUNCE_TIME = 50; // Button debounce time

// Morse code definitions
struct MorseChar {
  char character;
  const char* code;
};

// International Morse Code (limited to alphanumeric for simplicity)
MorseChar morseAlphabet[] = {
  {'A', ".-"}, {'B', "-..."}, {'C', "-.-."}, {'D', "-.."}, {'E', "."},
  {'F', "..-."}, {'G', "--."}, {'H', "...."}, {'I', ".."}, {'J', ".---"},
  {'K', "-.-"}, {'L', ".-.."}, {'M', "--"}, {'N', "-."}, {'O', "---"},
  {'P', ".--."}, {'Q', "--.-"}, {'R', ".-."}, {'S', "..."}, {'T', "-"},
  {'U', "..-"}, {'V', "...-"}, {'W', ".--"}, {'X', "-..-"}, {'Y', "-.--"},
  {'Z', "--.."}, {'0', "-----"}, {'1', ".----"}, {'2', "..---"}, {'3', "...--"},
  {'4', "....-"}, {'5', "....."}, {'6', "-...."}, {'7', "--..."}, {'8', "---.."},
  {'9', "----."}
};

const int ALPHABET_SIZE = sizeof(morseAlphabet) / sizeof(morseAlphabet[0]);

// Variables for Morse code input
String currentMorse = "";
String currentWord = "";
String fullMessage = "";
unsigned long morseButtonPressTime = 0;
unsigned long dashButtonPressTime = 0;
bool morseButtonWasPressed = false;
bool dashButtonWasPressed = false;
unsigned long lastInputTime = 0;
bool isDot = false;
bool isDash = false;
unsigned long ledOffTime = 0;

// Button debouncing variables
bool lastMorseButtonState = HIGH;
bool lastDashButtonState = HIGH;
unsigned long lastMorseDebounceTime = 0;
unsigned long lastDashDebounceTime = 0;

void setup() {
  // Initialize LCD
  lcd.begin(16, 2);
  lcd.clear();
  lcd.print("Morse Decoder");
  lcd.setCursor(0, 1);
  lcd.print("2 Inputs Ready");
  
  // Initialize pins
  pinMode(morseButtonPin, INPUT_PULLUP);
  pinMode(morsePiezoPin, OUTPUT);
  pinMode(dashButtonPin, INPUT_PULLUP);
  pinMode(dashPiezoPin, OUTPUT);
  
  // Initialize LED pins
  pinMode(dotLedPin, OUTPUT);
  pinMode(dashLedPin, OUTPUT);
  
  // Turn off LEDs initially
  digitalWrite(dotLedPin, LOW);
  digitalWrite(dashLedPin, LOW);
  
  Serial.begin(9600);
  Serial.println("Morse Decoder Started - 2 Input System");
  Serial.println("Morse Button: Short press = DOT, Long press = DASH");
  Serial.println("Dash Button: Any press = DASH");
  delay(1000);
}

void loop() {
  // Turn off LEDs after indicating dot/dash
  if ((isDot || isDash) && millis() - ledOffTime > 200) {
    if (isDot) {
      digitalWrite(dotLedPin, LOW);
      isDot = false;
    }
    if (isDash) {
      digitalWrite(dashLedPin, LOW);
      isDash = false;
    }
  }
  
  // Check for DASH BUTTON (dedicated dash input)
  int dashReading = digitalRead(dashButtonPin);
  
  // Debounce dash button
  if (dashReading != lastDashButtonState) {
    lastDashDebounceTime = millis();
  }
  
  if ((millis() - lastDashDebounceTime) > DEBOUNCE_TIME) {
    // Dash button state is stable
    
    if (dashReading == LOW && !dashButtonWasPressed) {
      // Dash button just pressed
      dashButtonPressTime = millis();
      dashButtonWasPressed = true;
      tone(dashPiezoPin, 600, 50);  // Feedback on press
      
      // Visual feedback - turn on dash LED during press
      analogWrite(dashLedPin, 100);
    }
    
    if (dashReading == HIGH && dashButtonWasPressed) {
      // Dash button released
      dashButtonWasPressed = false;
      
      // Any press on dash button = DASH
      currentMorse += "-";
      Serial.println("Dash button: DASH entered");
      Serial.println("Current Morse: " + currentMorse);
      
      // Longer dash feedback
      tone(dashPiezoPin, 550, 400);
      
      // Light up dash LED fully
      digitalWrite(dashLedPin, HIGH);
      isDash = true;
      ledOffTime = millis();
      
      lastInputTime = millis();
      updateLCD();
    }
  }
  
  lastDashButtonState = dashReading;
  
  // Visual feedback during dash button press
  if (dashButtonWasPressed) {
    unsigned long pressDuration = millis() - dashButtonPressTime;
    // Pulse the dash LED while holding
    int brightness = 100 + (sin(millis() / 200.0) * 100);
    analogWrite(dashLedPin, constrain(brightness, 50, 200));
  }
  
  // Check for MORSE BUTTON (timing-based dot/dash)
  int morseReading = digitalRead(morseButtonPin);
  
  // Debounce morse button
  if (morseReading != lastMorseButtonState) {
    lastMorseDebounceTime = millis();
  }
  
  if ((millis() - lastMorseDebounceTime) > DEBOUNCE_TIME) {
    // Morse button state is stable
    
    if (morseReading == LOW && !morseButtonWasPressed) {
      // Morse button just pressed
      morseButtonPressTime = millis();
      morseButtonWasPressed = true;
      tone(morsePiezoPin, 800, 50);  // Higher pitch feedback
      
      // Visual feedback - turn on dot LED during press
      analogWrite(dotLedPin, 100);
      analogWrite(dashLedPin, 20);   // Dim dash LED
    }
    
    if (morseReading == HIGH && morseButtonWasPressed) {
      // Morse button released
      morseButtonWasPressed = false;
      
      // Calculate press duration
      unsigned long pressDuration = millis() - morseButtonPressTime;
      
      // Turn off LEDs
      digitalWrite(dotLedPin, LOW);
      digitalWrite(dashLedPin, LOW);
      
      // Determine if it's a dot or dash based on timing
      if (pressDuration <= DOT_TIME) {
        // DOT (short press)
        currentMorse += ".";
        Serial.println("Morse button: DOT entered (" + String(pressDuration) + "ms)");
        Serial.println("Current Morse: " + currentMorse);
        
        tone(morsePiezoPin, 1000, 100);  // High, short beep for dot
        
        // Light up dot LED
        digitalWrite(dotLedPin, HIGH);
        isDot = true;
        ledOffTime = millis();
        
      } else if (pressDuration >= DASH_TIME) {
        // DASH (long press)
        currentMorse += "-";
        Serial.println("Morse button: DASH entered (" + String(pressDuration) + "ms)");
        Serial.println("Current Morse: " + currentMorse);
        
        tone(morsePiezoPin, 700, 400);  // Medium pitch, longer beep for dash
        
        // Light up dash LED
        digitalWrite(dashLedPin, HIGH);
        isDash = true;
        ledOffTime = millis();
        
      } else {
        // Press between dot and dash time (ambiguous)
        tone(morsePiezoPin, 400, 300);  // Error tone
        Serial.println("Ambiguous press: " + String(pressDuration) + "ms");
        
        // Error flash
        for (int i = 0; i < 3; i++) {
          digitalWrite(dotLedPin, HIGH);
          digitalWrite(dashLedPin, HIGH);
          delay(100);
          digitalWrite(dotLedPin, LOW);
          digitalWrite(dashLedPin, LOW);
          delay(100);
        }
      }
      
      lastInputTime = millis();
      updateLCD();
    }
  }
  
  lastMorseButtonState = morseReading;
  
  // Visual feedback during morse button press
  if (morseButtonWasPressed) {
    unsigned long pressDuration = millis() - morseButtonPressTime;
    
    // Different visual feedback based on press duration
    if (pressDuration < DOT_TIME) {
      // During potential dot press - pulse dot LED
      int dotBrightness = 150 + (sin(millis() / 100.0) * 100);
      analogWrite(dotLedPin, constrain(dotBrightness, 100, 250));
      analogWrite(dashLedPin, 10);
    } else if (pressDuration < DASH_TIME) {
      // Transition period - both LEDs pulse
      int brightness = 100 + (sin(millis() / 150.0) * 100);
      analogWrite(dotLedPin, brightness);
      analogWrite(dashLedPin, 255 - brightness);
    } else {
      // During dash press - dash LED dominant
      analogWrite(dotLedPin, 50);
      int dashBrightness = 150 + (sin(millis() / 200.0) * 100);
      analogWrite(dashLedPin, constrain(dashBrightness, 100, 250));
    }
  }
  
  // Check for letter/word completion
  if (currentMorse.length() > 0 && millis() - lastInputTime > LETTER_GAP) {
    // Time to decode the Morse character
    char decodedChar = decodeMorse(currentMorse);
    Serial.println("Decoding: " + currentMorse + " -> " + String(decodedChar));
    
    if (decodedChar != '?') {
      currentWord += decodedChar;
      fullMessage += decodedChar;
      
      // Visual feedback for successful decode
      flashBothLEDs(2, 100);
      Serial.println("Decoded as: " + String(decodedChar));
    } else {
      // Visual feedback for error
      errorFlashLEDs();
      Serial.println("Invalid Morse code");
    }
    
    currentMorse = "";
    lastInputTime = millis();
    updateLCD();
  }
  
  // Auto space after word gap (no space button now)
  if (currentWord.length() > 0 && millis() - lastInputTime > WORD_GAP) {
    // Add space automatically
    fullMessage += " ";
    currentWord = "";
    
    // Visual feedback for space
    for (int i = 0; i < 2; i++) {
      digitalWrite(dotLedPin, HIGH);
      digitalWrite(dashLedPin, HIGH);
      delay(200);
      digitalWrite(dotLedPin, LOW);
      digitalWrite(dashLedPin, LOW);
      if (i < 1) delay(200);
    }
    
    Serial.println("Auto space added");
    updateLCD();
    lastInputTime = millis();
  }
}

char decodeMorse(String morseCode) {
  for (int i = 0; i < ALPHABET_SIZE; i++) {
    if (morseCode == morseAlphabet[i].code) {
      return morseAlphabet[i].character;
    }
  }
  return '?';  // Unknown character
}

void updateLCD() {
  lcd.clear();
  
  // Line 1: Show current input status
  lcd.setCursor(0, 0);
  if (currentMorse.length() > 0) {
    lcd.print("Code: ");
    lcd.print(currentMorse);
    // Show dots for remaining space
    int spaces = 10 - currentMorse.length();
    for (int i = 0; i < spaces; i++) {
      lcd.print(" ");
    }
  } else if (currentWord.length() > 0) {
    lcd.print("Word: ");
    lcd.print(currentWord);
  } else {
    lcd.print("Morse: ./-  Dash: -");
  }
  
  // Line 2: Show the decoded message (last 16 chars)
  lcd.setCursor(0, 1);
  if (fullMessage.length() > 16) {
    lcd.print(fullMessage.substring(fullMessage.length() - 16));
  } else {
    lcd.print(fullMessage);
    // Clear remaining spaces
    for (int i = fullMessage.length(); i < 16; i++) {
      lcd.print(" ");
    }
  }
}

// Helper function to flash both LEDs
void flashBothLEDs(int times, int duration) {
  for (int i = 0; i < times; i++) {
    digitalWrite(dotLedPin, HIGH);
    digitalWrite(dashLedPin, HIGH);
    delay(duration);
    digitalWrite(dotLedPin, LOW);
    digitalWrite(dashLedPin, LOW);
    if (i < times - 1) delay(duration);
  }
}

// Helper function for error indication
void errorFlashLEDs() {
  for (int i = 0; i < 5; i++) {
    digitalWrite(dotLedPin, HIGH);
    delay(80);
    digitalWrite(dotLedPin, LOW);
    digitalWrite(dashLedPin, HIGH);
    delay(80);
    digitalWrite(dashLedPin, LOW);
  }
}