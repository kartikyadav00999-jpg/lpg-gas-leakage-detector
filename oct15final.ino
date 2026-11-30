#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>
#include <SoftwareSerial.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo valve;
SoftwareSerial sim(2, 3);   // RX = D2 (module TXD), TX = D3 (module RXD via divider)

// Pins
const int GAS_PIN   = A0;
const int RED_LED   = 5;
const int GREEN_LED = 6;
const int BUZZER    = 7;
const int SERVO_PIN = 9;

// Servo settings (continuous-rotation servo)
const int STOP_VALUE      = 90;
const int CLOSE_SPEED     = 180;
const int CLOSE_TIME_MS   = 500;
const int OPEN_SPEED      = 0;       // opposite direction of CLOSE_SPEED
const int OPEN_TIME_MS    = 500;    // adjust so the lever reaches fully open

// Demo mode: open the valve at every power-up. Set false to disable.
const bool OPEN_ON_START = true;

// Gas thresholds
const int THRESHOLD_ON  = 450;
const int THRESHOLD_OFF = 350;
const int CONFIRM_COUNT = 4;

// SMS
const char PHONE[] = "+919910961280";

// Warm-up: 30 s for testing. Use 180000UL for the final demo.
const unsigned long WARMUP_MS = 30000UL;

bool leak = false;
bool valveClosed = false;
bool smsSent = false;
int highCount = 0;

void closeValve() {
  valve.attach(SERVO_PIN);
  valve.write(CLOSE_SPEED);
  delay(CLOSE_TIME_MS);
  valve.write(STOP_VALUE);
  delay(300);
  valve.detach();
}

void openValve() {
  lcd.setCursor(0, 0);
  lcd.print("STARTING...     ");
  lcd.setCursor(0, 1);
  lcd.print("Opening valve...");
  valve.attach(SERVO_PIN);
  valve.write(OPEN_SPEED);
  delay(OPEN_TIME_MS);
  valve.write(STOP_VALUE);
  delay(300);
  valve.detach();
}

void sendSms() {
  while (sim.available()) sim.read();
  sim.println(F("AT+CMGF=1"));
  delay(700);
  sim.print(F("AT+CMGS=\""));
  sim.print(PHONE);
  sim.println(F("\""));
  delay(1500);
  sim.print(F("ALERT: LPG gas leak detected! Gas valve closed."));
  sim.write(26);
  delay(6000);
  while (sim.available()) sim.read();
}

void setup() {
  Serial.begin(9600);
  sim.begin(9600);
  pinMode(RED_LED, OUTPUT);
  pinMode(GREEN_LED, OUTPUT);
  pinMode(BUZZER, OUTPUT);
  lcd.init();
  lcd.backlight();

  if (OPEN_ON_START) {
    openValve();      // regulator was set CLOSED by hand, so open it now
  }
}

void loop() {
  while (sim.available()) sim.read();
  int value = analogRead(GAS_PIN);
  Serial.println(value);

  // Warm-up (the opening above does not count toward it)
  if (millis() < WARMUP_MS + (OPEN_ON_START ? (OPEN_TIME_MS + 300UL) : 0)) {
    unsigned long total = WARMUP_MS + (OPEN_ON_START ? (OPEN_TIME_MS + 300UL) : 0);
    int secondsLeft = (total - millis()) / 1000;
    lcd.setCursor(0, 0);
    lcd.print("WARMING UP...   ");
    lcd.setCursor(0, 1);
    lcd.print("Wait ");
    lcd.print(secondsLeft);
    lcd.print(" s      ");
    digitalWrite(GREEN_LED, LOW);
    digitalWrite(RED_LED, LOW);
    digitalWrite(BUZZER, LOW);
    delay(500);
    return;
  }

  // Leak detection with confirmation and hysteresis
  if (value > THRESHOLD_ON) highCount++;
  else highCount = 0;

  if (highCount >= CONFIRM_COUNT) leak = true;
  if (leak && value < THRESHOLD_OFF) leak = false;

  // Alarm outputs first
  if (leak) {
    digitalWrite(RED_LED, HIGH);
    digitalWrite(GREEN_LED, LOW);
    digitalWrite(BUZZER, HIGH);
    lcd.setCursor(0, 0);
    lcd.print("GAS: LEAK!!     ");
  } else {
    digitalWrite(RED_LED, LOW);
    digitalWrite(GREEN_LED, HIGH);
    digitalWrite(BUZZER, LOW);
    lcd.setCursor(0, 0);
    lcd.print("GAS: SAFE       ");
  }

  // Bottom line
  lcd.setCursor(0, 1);
  if (valveClosed && smsSent) {
    lcd.print("Closed+SMS sent ");
  } else if (valveClosed) {
    lcd.print("Valve: CLOSED   ");
  } else if (leak) {
    lcd.print("Closing valve...");
  } else {
    lcd.print("Value: ");
    lcd.print(value);
    lcd.print("    ");
  }

  // On the first leak: close the valve, then send the SMS
  if (leak && !valveClosed) {
    closeValve();
    valveClosed = true;
  }
  if (leak && valveClosed && !smsSent) {
    lcd.setCursor(0, 1);
    lcd.print("Sending SMS...  ");
    sendSms();
    smsSent = true;
  }

  delay(500);
}