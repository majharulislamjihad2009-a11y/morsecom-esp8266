#include <ESP8266WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// WiFi Configuration
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "WIFI_PASSWORD";

// Telegram Bot Configuration
#define BOT_TOKEN "TG_API_KEY"
#define CHAT_ID "YOUR_TG_CHAT_ID"

// Hardware Pin Definitions
#define OLED_SDA 5
#define OLED_SCL 4
#define BTN_DOT 14
#define BTN_DASH 12
#define BTN_ENTER 13
#define BUZZER_PIN 15

// OLED Display
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_ADDRESS 0x3C

// Timing Constants
#define DOT_DURATION 80
#define DASH_DURATION 240
#define DEBOUNCE_DELAY 50
#define LONG_PRESS_TIME 1000
#define CURSOR_BLINK_MS 400
#define DISPLAY_REFRESH_MS 50
#define TELEGRAM_CHECK_INTERVAL_MS 10000
#define BOOT_ANIMATION_TIME 2000

// Display Layout
#define CHARS_PER_LINE 20

// Morse Commands
const String CMD_SEND = ".-.-..";
const String CMD_BACKSPACE = "........";
const String CMD_SPACE = ".-.-";
const String CMD_CLEAR = "----";
const String CMD_LIBRARY = ".-....";

// Morse Table Structure
struct MorseChar {
  char symbol;
  String pattern;
};

// Morse Code Lookup Table
MorseChar morseMap[] = {
  // Letters
  {'A', ".-"}, {'B', "-..."}, {'C', "-.-."}, {'D', "-.."}, 
  {'E', "."}, {'F', "..-."}, {'G', "--."}, {'H', "...."}, 
  {'I', ".."}, {'J', ".---"}, {'K', "-.-"}, {'L', ".-.."}, 
  {'M', "--"}, {'N', "-."}, {'O', "---"}, {'P', ".--."}, 
  {'Q', "--.-"}, {'R', ".-."}, {'S', "..."}, {'T', "-"}, 
  {'U', "..-"}, {'V', "...-"}, {'W', ".--"}, {'X', "-..-"}, 
  {'Y', "-.--"}, {'Z', "--.."},
  // Numbers
  {'0', "-----"}, {'1', ".----"}, {'2', "..---"}, {'3', "...--"}, 
  {'4', "....-"}, {'5', "....."}, {'6', "-...."}, {'7', "--..."}, 
  {'8', "---.."}, {'9', "----."},
  // Punctuation
  {'.', ".-.-.-"}, {',', "--..--"}, {'?', "..--.."},
  {'!', "-.-.--"}, {'/', "-..-."}, {'(', "-.--."},
  {')', "-.--.-"}, {'&', ".-..."}, {':', "---..."},
  {';', "-.-.-."}, {'=', "-...-"}, {'+', ".-.-."},
  {'-', "-....-"}, {'_', "..--.-"}, {'"', ".-..-."},
  {'@', ".--.-."}, {'\'', ".----."}, {' ', "/"}
};

const int MORSE_COUNT = sizeof(morseMap) / sizeof(morseMap[0]);

enum SystemState {
  STATE_BOOT_ANIMATION,
  STATE_WIFI_CONNECTING,
  STATE_READY,
  STATE_MORSE_INPUT,
  STATE_SENDING,
  STATE_DISPLAYING_INCOMING,
  STATE_LIBRARY_MENU,
  STATE_ERROR
};

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
WiFiClientSecure securedClient;
UniversalTelegramBot bot(BOT_TOKEN, securedClient);

// Global Variables
SystemState currentState = STATE_BOOT_ANIMATION;
String morseBuffer = "";
String textBuffer = "";
String telegramMessage = "";
String senderName = "";
String errorMsg = "";

bool wifiConnected = false;
bool telegramAvailable = false;
bool buzzerEnabled = true;
bool cursorVisible = true;
bool displayNeedsUpdate = true;
bool newMessageReceived = false;

// Library variables
int libraryCurrentChar = 0;
int libraryCursorLine = 0;
int libraryTopIndex = 0;

// Timing variables
unsigned long systemStartTime = 0;
unsigned long bootAnimationStart = 0;
unsigned long lastDisplayUpdate = 0;
unsigned long lastCursorBlink = 0;
unsigned long lastTelegramCheck = 0;
unsigned long enterPressStartTime = 0;

// Button states with debouncing
unsigned long lastDotTime = 0;
unsigned long lastDashTime = 0;
unsigned long lastEnterTime = 0;
bool dotPressed = false;
bool dashPressed = false;
bool enterPressed = false;
bool enterLongPressDetected = false;
bool enterVeryLongPressDetected = false;

void setup() {
  Serial.begin(115200);
  delay(100);
  
  systemStartTime = millis();
  bootAnimationStart = millis();
  
  initSystem();
  currentState = STATE_BOOT_ANIMATION;
  
  // Initial beep
  playBeep(1000, 100);
  delay(150);
  playBeep(1200, 100);
}

void loop() {
  unsigned long currentTime = millis();
  
  // Handle boot animation (2 seconds)
  if (currentState == STATE_BOOT_ANIMATION) {
    if (currentTime - bootAnimationStart < BOOT_ANIMATION_TIME) {
      // Update boot animation
      if (currentTime - lastDisplayUpdate > 100) {
        drawBootAnimation();
        lastDisplayUpdate = currentTime;
      }
      return; // Don't process buttons during boot animation
    } else {
      // Boot animation finished, connect to WiFi
      currentState = STATE_WIFI_CONNECTING;
      displayNeedsUpdate = true;
      connectWiFi();
      return;
    }
  }
  
  // Handle buttons (NON-BLOCKING!)
  handleButtons();
  
  // Check for new Telegram messages
  if (wifiConnected && telegramAvailable && 
      (currentTime - lastTelegramCheck) > TELEGRAM_CHECK_INTERVAL_MS) {
    checkForTelegramMessages();
    lastTelegramCheck = currentTime;
  }
  
  // Handle incoming messages
  if (newMessageReceived && (currentState == STATE_READY || currentState == STATE_MORSE_INPUT)) {
    currentState = STATE_DISPLAYING_INCOMING;
    newMessageReceived = false;
    displayNeedsUpdate = true;
  }
  
  // Update display if needed
  if (displayNeedsUpdate || (currentTime - lastDisplayUpdate) > DISPLAY_REFRESH_MS) {
    updateDisplay();
    lastDisplayUpdate = currentTime;
    displayNeedsUpdate = false;
  }
  
  // Cursor blink (ALWAYS update in these states)
  if (currentState == STATE_READY || currentState == STATE_MORSE_INPUT) {
    if ((currentTime - lastCursorBlink) > CURSOR_BLINK_MS) {
      cursorVisible = !cursorVisible;
      lastCursorBlink = currentTime;
      displayNeedsUpdate = true;
    }
  }
  
  // Small delay to prevent watchdog reset
  delay(1);
}

// ============ NON-BLOCKING BUTTON HANDLING ============
void handleButtons() {
  unsigned long currentTime = millis();
  
  // DOT button (immediate response)
  bool dotNow = digitalRead(BTN_DOT);
  if (dotNow == LOW) {
    if (!dotPressed && (currentTime - lastDotTime) > DEBOUNCE_DELAY) {
      dotPressed = true;
      lastDotTime = currentTime;
      
      if (currentState == STATE_LIBRARY_MENU) {
        // Scroll up in library
        if (libraryCurrentChar > 0) {
          libraryCurrentChar--;
          if (libraryCurrentChar < libraryTopIndex) {
            libraryTopIndex = libraryCurrentChar;
          }
          playBeep(600, 30);
          displayNeedsUpdate = true;
        }
      } else if (currentState == STATE_DISPLAYING_INCOMING) {
        // Simple scroll for incoming messages
        playBeep(600, 30);
        displayNeedsUpdate = true;
      } else if (currentState == STATE_READY || currentState == STATE_MORSE_INPUT) {
        morseBuffer += ".";
        currentState = STATE_MORSE_INPUT;
        playDotTone();
        displayNeedsUpdate = true;
      }
    }
  } else {
    dotPressed = false;
  }
  
  // DASH button (immediate response)
  bool dashNow = digitalRead(BTN_DASH);
  if (dashNow == LOW) {
    if (!dashPressed && (currentTime - lastDashTime) > DEBOUNCE_DELAY) {
      dashPressed = true;
      lastDashTime = currentTime;
      
      if (currentState == STATE_LIBRARY_MENU) {
        // Scroll down in library
        if (libraryCurrentChar < MORSE_COUNT - 1) {
          libraryCurrentChar++;
          if (libraryCurrentChar >= libraryTopIndex + 6) {
            libraryTopIndex = libraryCurrentChar - 5;
          }
          playBeep(600, 30);
          displayNeedsUpdate = true;
        }
      } else if (currentState == STATE_DISPLAYING_INCOMING) {
        // Simple scroll for incoming messages
        playBeep(600, 30);
        displayNeedsUpdate = true;
      } else if (currentState == STATE_READY || currentState == STATE_MORSE_INPUT) {
        morseBuffer += "-";
        currentState = STATE_MORSE_INPUT;
        playDashTone();
        displayNeedsUpdate = true;
      }
    }
  } else {
    dashPressed = false;
  }
  
  // ENTER button with press duration detection (NON-BLOCKING)
  bool enterNow = digitalRead(BTN_ENTER);
  
  if (enterNow == LOW && !enterPressed && (currentTime - lastEnterTime) > DEBOUNCE_DELAY) {
    // Button just pressed
    enterPressed = true;
    enterPressStartTime = currentTime;
    lastEnterTime = currentTime;
    enterLongPressDetected = false;
    enterVeryLongPressDetected = false;
  }
  
  if (enterNow == HIGH && enterPressed) {
    // Button just released
    enterPressed = false;
    unsigned long pressDuration = currentTime - enterPressStartTime;
    
    if (pressDuration < 50) {
      // Ignore bounce
    } else if (pressDuration < LONG_PRESS_TIME) {
      // Short press
      handleShortEnterPress();
    } else if (pressDuration < 3000) {
      // Long press (1-3 seconds)
      if (currentState == STATE_READY || currentState == STATE_MORSE_INPUT) {
        clearInput();
        playBeep(100, 100);
        delay(50);
        playBeep(100, 100);
      }
    }
    // Very long press (>3 seconds) handled below
  }
  
  // Check for very long press while button is held
  if (enterNow == LOW && enterPressed && !enterVeryLongPressDetected) {
    if (currentTime - enterPressStartTime > 3000) {
      enterVeryLongPressDetected = true;
      if (currentState == STATE_READY || currentState == STATE_MORSE_INPUT) {
        clearAll();
        playBeep(100, 100);
        delay(50);
        playBeep(100, 100);
        delay(50);
        playBeep(100, 100);
      }
    }
  }
}

void handleShortEnterPress() {
  if (currentState == STATE_READY || currentState == STATE_MORSE_INPUT) {
    if (morseBuffer.length() > 0) {
      convertMorseToChar();
    } else {
      // Add space if buffer empty
      textBuffer += " ";
      playBeep(400, 100);
      displayNeedsUpdate = true;
    }
  } else if (currentState == STATE_LIBRARY_MENU) {
    // Exit library
    currentState = STATE_READY;
    playDashTone();
    displayNeedsUpdate = true;
  } else if (currentState == STATE_DISPLAYING_INCOMING) {
    // Return to input
    currentState = STATE_READY;
    playDashTone();
    displayNeedsUpdate = true;
  } else if (currentState == STATE_ERROR) {
    currentState = STATE_READY;
    playDotTone();
  }
}

// ============ MORSE PROCESSING ============
void convertMorseToChar() {
  if (morseBuffer.length() == 0) return;
  
  // Check special commands
  if (morseBuffer == CMD_SEND) {
    if (textBuffer.length() > 0) {
      // Send message
      if (sendTelegramMessage(textBuffer)) {
        playSuccessTone();
        clearInput();
      } else {
        currentState = STATE_ERROR;
        errorMsg = "Send failed";
        playErrorTone();
      }
    } else {
      playBeep(300, 200);
    }
    morseBuffer = "";
    currentState = STATE_READY;
    displayNeedsUpdate = true;
    return;
  }
  
  if (morseBuffer == CMD_BACKSPACE) {
    if (textBuffer.length() > 0) {
      textBuffer.remove(textBuffer.length() - 1);
      playBeep(400, 100);
    }
    morseBuffer = "";
    currentState = STATE_READY;
    displayNeedsUpdate = true;
    return;
  }
  
  if (morseBuffer == CMD_SPACE) {
    textBuffer += " ";
    morseBuffer = "";
    currentState = STATE_READY;
    displayNeedsUpdate = true;
    return;
  }
  
  if (morseBuffer == CMD_CLEAR) {
    clearInput();
    morseBuffer = "";
    currentState = STATE_READY;
    displayNeedsUpdate = true;
    return;
  }
  
  if (morseBuffer == CMD_LIBRARY) {
    currentState = STATE_LIBRARY_MENU;
    libraryCurrentChar = 0;
    libraryTopIndex = 0;
    playBeep(800, 100);
    delay(50);
    playBeep(1000, 100);
    morseBuffer = "";
    displayNeedsUpdate = true;
    return;
  }
  
  // Decode Morse character
  bool found = false;
  for (int i = 0; i < MORSE_COUNT; i++) {
    if (morseMap[i].pattern == morseBuffer) {
      textBuffer += morseMap[i].symbol;
      found = true;
      playBeep(800, 80);
      delay(30);
      playBeep(1000, 80);
      break;
    }
  }
  
  if (!found) {
    playErrorTone();
  }
  
  morseBuffer = "";
  currentState = STATE_READY;
  displayNeedsUpdate = true;
}

void clearInput() {
  textBuffer = "";
  morseBuffer = "";
  displayNeedsUpdate = true;
}

void clearAll() {
  textBuffer = "";
  morseBuffer = "";
  displayNeedsUpdate = true;
}

// ============ TELEGRAM FUNCTIONS ============
bool sendTelegramMessage(const String& message) {
  if (!wifiConnected || !telegramAvailable) {
    return false;
  }
  
  String formattedMsg = "📡 Morsecom Message\n";
  formattedMsg += "----------------\n";
  formattedMsg += message;
  formattedMsg += "\n----------------\n";
  formattedMsg += "From: Morsecom-ESP8266";
  
  bool success = bot.sendMessage(CHAT_ID, formattedMsg);
  return success;
}

// ============ DISPLAY FUNCTIONS ============
void updateDisplay() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);
  
  switch (currentState) {
    case STATE_BOOT_ANIMATION:
      drawBootAnimation();
      break;
    case STATE_WIFI_CONNECTING:
      drawWiFiConnecting();
      break;
    case STATE_READY:
      drawReadyScreen();
      break;
    case STATE_MORSE_INPUT:
      drawMorseInput();
      break;
    case STATE_SENDING:
      drawSending();
      break;
    case STATE_DISPLAYING_INCOMING:
      drawIncomingMessage();
      break;
    case STATE_LIBRARY_MENU:
      drawLibraryMenu();
      break;
    case STATE_ERROR:
      drawErrorScreen();
      break;
  }
  
  display.display();
}

void drawBootAnimation() {
  unsigned long elapsed = millis() - bootAnimationStart;
  int progress = (elapsed * 100) / BOOT_ANIMATION_TIME;
  if (progress > 100) progress = 100;
  
  display.clearDisplay();
  
  // Title
  display.setTextSize(2);
  display.setCursor(15, 10);
  display.print("MORSECOM");
  
  // Version
  display.setTextSize(1);
  display.setCursor(40, 35);
  display.print("ESP8266");
  
  // Loading bar
  display.drawRect(10, 48, 108, 8, WHITE);
  display.fillRect(10, 48, (progress * 108) / 100, 8, WHITE);
  
  // Loading text
  display.setCursor(40, 58);
  display.print("Loading...");
}

void drawWiFiConnecting() {
  display.setCursor(20, 20);
  display.println("WiFi Connecting");
  display.setCursor(10, 40);
  display.print("SSID: ");
  display.println(ssid);
}

void drawReadyScreen() {
  // Status bar
  display.setCursor(0, 0);
  display.print("MORSECOM");
  
  if (wifiConnected) {
    display.setCursor(90, 0);
    display.print(WiFi.RSSI());
    display.print("dBm");
  }
  
  // Text buffer
  display.setCursor(0, 12);
  if (textBuffer.length() == 0) {
    if (cursorVisible) {
      display.print("_");
    }
  } else {
    String displayText = textBuffer;
    if (displayText.length() > CHARS_PER_LINE) {
      displayText = "..." + displayText.substring(displayText.length() - CHARS_PER_LINE + 3);
    }
    display.print(displayText);
    
    if (cursorVisible && displayText.length() < CHARS_PER_LINE) {
      display.print("_");
    }
  }
  
  // Morse buffer
  display.setCursor(0, 24);
  display.print("Morse: ");
  display.print(morseBuffer);
  
  if (cursorVisible && morseBuffer.length() < 10) {
    display.print("_");
  }
  
  // Show translation if available
  for (int i = 0; i < MORSE_COUNT; i++) {
    if (morseMap[i].pattern == morseBuffer) {
      display.setCursor(100, 24);
      display.print("> ");
      display.print(morseMap[i].symbol);
      break;
    }
  }
  
  // Counter
  display.setCursor(0, 56);
  display.print(textBuffer.length());
  display.print(" ch");
}

void drawMorseInput() {
  drawReadyScreen();
}

void drawSending() {
  display.setCursor(30, 20);
  display.println("SENDING");
  
  static int dots = 0;
  dots = (millis() / 300) % 4;
  display.setCursor(70, 20);
  for (int i = 0; i < dots; i++) {
    display.print(".");
  }
  
  // Message preview
  display.setCursor(0, 40);
  if (textBuffer.length() > 18) {
    String shortMsg = textBuffer.substring(0, 15) + "...";
    display.print(shortMsg);
  } else {
    display.print(textBuffer);
  }
}

void drawIncomingMessage() {
  // Header
  display.setCursor(0, 0);
  display.print("NEW MESSAGE");
  
  // Sender
  display.setCursor(0, 12);
  display.print("From: ");
  
  if (senderName.length() > 15) {
    String shortName = senderName.substring(0, 15);
    display.print(shortName);
    display.print("...");
  } else {
    display.print(senderName);
  }
  
  // Message content
  String displayMsg = telegramMessage;
  displayMsg.replace("\n", " ");
  
  int startPos = 0;
  int linesDisplayed = 0;
  
  for (int i = 0; i < 4 && startPos < displayMsg.length(); i++) {
    int yPos = 24 + (i * 10);
    display.setCursor(0, yPos);
    
    int endPos = startPos + CHARS_PER_LINE;
    if (endPos > displayMsg.length()) {
      endPos = displayMsg.length();
    }
    
    String line = displayMsg.substring(startPos, endPos);
    display.print(line);
    
    startPos = endPos;
    linesDisplayed++;
  }
}

void drawLibraryMenu() {
  display.clearDisplay();
  
  // Header
  display.setCursor(0, 0);
  display.print("MORSE LIBRARY");
  
  // Position
  display.setCursor(90, 0);
  display.print(libraryCurrentChar + 1);
  display.print("/");
  display.print(MORSE_COUNT);
  
  // Draw 6 characters
  for (int i = 0; i < 6; i++) {
    int charIndex = libraryTopIndex + i;
    if (charIndex >= MORSE_COUNT) break;
    
    int yPos = 10 + (i * 9);
    
    // Highlight current line
    if (charIndex == libraryCurrentChar) {
      display.fillRect(0, yPos - 1, 128, 9, WHITE);
      display.setTextColor(BLACK);
    }
    
    display.setCursor(5, yPos);
    display.print(morseMap[charIndex].symbol);
    display.print("  :  ");
    display.print(morseMap[charIndex].pattern);
    
    if (charIndex == libraryCurrentChar) {
      display.setTextColor(WHITE);
    }
  }
}

void drawErrorScreen() {
  display.setCursor(40, 20);
  display.println("ERROR");
  display.setCursor(10, 40);
  
  if (errorMsg.length() > 21) {
    display.println(errorMsg.substring(0, 21));
    display.setCursor(10, 50);
    display.println(errorMsg.substring(21));
  } else {
    display.println(errorMsg);
  }
}

// ============ SYSTEM FUNCTIONS ============
void initSystem() {
  Wire.begin(OLED_SDA, OLED_SCL);
  
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println("OLED init failed");
    while (1);
  }
  
  display.clearDisplay();
  display.setTextColor(WHITE);
  
  pinMode(BTN_DOT, INPUT_PULLUP);
  pinMode(BTN_DASH, INPUT_PULLUP);
  pinMode(BTN_ENTER, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);
  
  Serial.println("System initialized");
}

void connectWiFi() {
  Serial.print("Connecting to WiFi...");
  
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 30) {
    delay(500);
    Serial.print(".");
    attempts++;
    
    // Update display
    displayNeedsUpdate = true;
    updateDisplay();
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;
    Serial.println("\nWiFi connected");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
    
    // Initialize Telegram
    securedClient.setInsecure();
    securedClient.setTimeout(10000);
    telegramAvailable = bot.getMe();
    
    if (telegramAvailable) {
      Serial.println("Telegram bot ready");
      // Simple status message
      String statusMsg = "Morsecom Online\n";
      statusMsg += "IP: ";
      statusMsg += WiFi.localIP().toString();
      bot.sendMessage(CHAT_ID, statusMsg);
    }
    
    currentState = STATE_READY;
    displayNeedsUpdate = true;
    playSuccessTone();
  } else {
    Serial.println("\nWiFi failed");
    currentState = STATE_ERROR;
    errorMsg = "WiFi failed";
    playErrorTone();
  }
}

void checkForTelegramMessages() {
  if (!wifiConnected || !telegramAvailable) return;
  
  int num = bot.getUpdates(bot.last_message_received + 1);
  
  if (num > 0) {
    for (int i = 0; i < num; i++) {
      String text = bot.messages[i].text;
      String from = bot.messages[i].from_name;
      
      if (text.length() > 0) {
        senderName = from;
        telegramMessage = text;
        newMessageReceived = true;
        
        // Alert tone
        playBeep(150, 150);
        delay(100);
        playBeep(150, 150);
        
        Serial.print("Message from ");
        Serial.print(senderName);
        Serial.print(": ");
        Serial.println(telegramMessage);
      }
    }
  }
}

// ============ AUDIO FUNCTIONS ============
void playBeep(int freq, int duration) {
  if (duration <= 0) return;
  
  int period = 1000000L / freq;
  int cycles = duration * 1000L / period;
  
  for (int i = 0; i < cycles; i++) {
    digitalWrite(BUZZER_PIN, HIGH);
    delayMicroseconds(period / 2);
    digitalWrite(BUZZER_PIN, LOW);
    delayMicroseconds(period / 2);
  }
}

void playDotTone() {
  playBeep(1200, DOT_DURATION);
}

void playDashTone() {
  playBeep(800, DASH_DURATION);
}

void playSuccessTone() {
  playBeep(1000, 100);
  delay(30);
  playBeep(1200, 100);
  delay(30);
  playBeep(1500, 150);
}

void playErrorTone() {
  playBeep(400, 300);
  delay(100);
  playBeep(300, 400);
}