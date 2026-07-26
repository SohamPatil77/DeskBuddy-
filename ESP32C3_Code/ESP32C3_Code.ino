// ==================================================
// XIAO ESP32-C3 ROBOT FACE
// SH1106 OLED + MPU6050 + Weather + Clock + Battery
// Single-file sketch with module-style sections.
// ==================================================

// --- INCLUDES SECTION ---
// Includes necessary libraries for hardware and features.
#include <WiFi.h>                   // WiFi library to connect to the internet
#include <HTTPClient.h>             // HTTP client library to make requests to the weather API
#include <Arduino_JSON.h>           // JSON library to parse the weather data from the API
#include <Wire.h>                   // I2C library for communication with display and accelerometer
#include <Adafruit_GFX.h>           // Core graphics library for the OLED display
#include <Adafruit_SH110X.h>        // Hardware-specific library for the SH1106 OLED display
#include "time.h"                   // Standard time library for clock functionalities
#include <math.h>                   // Math library for trigonometric functions (sin, cos) used in animations
#include <esp_sleep.h>              // ESP32 sleep library to manage deep sleep and power saving
#include <Fonts/FreeSansBold18pt7b.h> // Custom large font for clock and weather display
#include <Fonts/FreeSansBold9pt7b.h>  // Custom medium font for text display
#include <Fonts/TomThumb.h>           // Tiny 3x5 font, used for the compact top status bar

#include <MPU6050_tockn.h>          // Library for the MPU6050 accelerometer/gyroscope
MPU6050 mpu6050(Wire);              // Initialize the MPU6050 object using the I2C Wire interface

// --- FORWARD DECLARATIONS ---
// Arduino IDE may auto-generate prototypes before struct Eye exists.
// These declarations prevent "'Eye' was not declared" cascade errors.
struct Eye;                                     // Forward declaration of the Eye struct
void drawNormalEye(Eye& e, bool isLeft);        // Function prototype for drawing a normal eye
void drawDizzyEye(Eye& e);                      // Function prototype for drawing a dizzy eye
void drawAngryEye(Eye& e, bool isLeft);         // Function prototype for drawing an angry eye

// ==================================================
// CONFIGURATION SECTION
// ==================================================
// Contains user-configurable variables like WiFi credentials and API keys.
const char* WIFI_SSID = "Samsung s24+";         // Your WiFi network name (SSID)
const char* WIFI_PASSWORD = "soham@0084";       // Your WiFi network password
const char* API_KEY = "abfd9a2c9af299925cffa33ca3d2cd46"; // OpenWeatherMap API key for weather data
const char* CITY = "Pune";                      // City for weather data retrieval
const char* COUNTRY = "IN";                     // Country code for weather data retrieval
const char* TZ_INFO = "IST-5:30";               // Timezone information (Indian Standard Time, UTC+5:30)

// ==================================================
// HARDWARE SECTION
// ==================================================
// Defines pins and hardware characteristics.
#define SCREEN_WIDTH 128                        // OLED display width in pixels
#define SCREEN_HEIGHT 64                        // OLED display height in pixels
#define SDA_PIN D4                              // I2C SDA pin connected to D4
#define SCL_PIN D5                              // I2C SCL pin connected to D5
#define TOUCH_PIN D1                            // Touch sensor input pin connected to D1

#define BATTERY_ADC_PIN D0                      // Analog pin used to measure battery voltage
#define CHARGING_PIN -1                         // Pin used to detect if charging (set to -1 to disable)
#define ENABLE_BATTERY_MONITOR true             // Boolean flag to enable/disable battery monitoring
#define ENABLE_CHARGING_PIN false               // Boolean flag to enable/disable charging detection
#define ENABLE_DEEP_SLEEP true                  // Boolean flag to enable/disable deep sleep mode
#define ENABLE_OTA false                        // Boolean flag to enable/disable Over-The-Air updates
#define TOUCH_ACTIVE_HIGH true                  // Set true if touch sensor outputs HIGH when touched
#define CHARGING_ACTIVE_LOW true                // Set true if charging pin goes LOW when charging

// Battery voltage divider ratio = (R1 + R2) / R2.
// Equal resistors: 2.0. Example 100k + 100k = 2.0.
const float BATTERY_DIVIDER_RATIO = 2.0f;       // Ratio of the resistor divider for battery voltage measurement
const float BATTERY_FULL = 4.20f;               // Maximum voltage of a fully charged LiPo battery
const float BATTERY_EMPTY = 3.30f;              // Minimum safe voltage for a LiPo battery
const int BATTERY_ADC_SAMPLES = 32;             // Number of samples to average for a stable battery reading
const int BATTERY_LOW_PERCENT = 15;             // Percentage threshold to trigger low battery warning
const int BATTERY_CRITICAL_PERCENT = 5;         // Percentage threshold to trigger critical battery deep sleep
const int FACE_CENTER_X = SCREEN_WIDTH / 2;     // X-coordinate for the center of the face
const int EYE_SPACING = 22;                     // Distance in pixels between the two eyes
const int EYE_Y = 36;                           // Y-coordinate for the center of the eyes
const int EYE_SIZE = 28;                        // Width and height of the eyes
const int MOUTH_Y = 55;                         // Y-coordinate for the mouth

// Initialize the OLED display object
Adafruit_SH1106G display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1); // Creates the display object using I2C

// ==================================================
// TIMING SECTION
// ==================================================
// Defines intervals and timeouts for various background tasks.
const unsigned long WEATHER_UPDATE_INTERVAL = 15UL * 60UL * 1000UL; // How often to update weather (15 mins)
const unsigned long WIFI_RECONNECT_INTERVAL = 8000UL;               // How often to retry WiFi connection (8 sec)
const unsigned long WIFI_SEARCH_DURATION    = 5UL * 60UL * 1000UL;  // Stop searching WiFi after 5 minutes from boot
const unsigned long TIME_SYNC_RETRY_INTERVAL = 30000UL;             // How often to retry time synchronization (30 sec)
const unsigned long TIME_RESYNC_INTERVAL = 60UL * 60UL * 1000UL;    // How often to resync time normally (1 hour)
const unsigned long BATTERY_UPDATE_INTERVAL = 1000UL;               // How often to read battery voltage (1 sec)
const unsigned long INACTIVITY_SLEEP_TIME = 5UL * 60UL * 1000UL;    // Time without movement/touch before sleeping (5 mins)
const unsigned long IDLE_POWER_SAVE_TIME = 60UL * 1000UL;           // Time to dim screen for power saving (1 min)
const unsigned long PIXEL_SHIFT_INTERVAL = 3UL * 60UL * 1000UL;     // Interval for pixel shifting to prevent OLED burn-in (3 mins)
const unsigned long LONG_PRESS_TIME = 800;                          // Milliseconds for a long press on the touch sensor
const unsigned long VERY_LONG_PRESS_TIME = 2500;                    // Milliseconds for a very long press on the touch sensor
const unsigned long DOUBLE_TAP_DELAY = 300;                         // Max delay between taps for a double tap (300 ms)

// ==================================================
// PAGES AND MOODS SECTION
// ==================================================
// Enums/defines for the UI pages and robot moods.
#define PAGE_EYES    0                          // ID for the face/eyes page
#define PAGE_CLOCK   1                          // ID for the clock page
#define PAGE_WEATHER 2                          // ID for the weather page
#define PAGE_BATTERY 3                          // ID for the battery status page

#define MOOD_NORMAL     0                       // ID for normal mood
#define MOOD_HAPPY      1                       // ID for happy mood
#define MOOD_SURPRISED  2                       // ID for surprised mood
#define MOOD_SLEEPY     3                       // ID for sleepy mood
#define MOOD_ANGRY      4                       // ID for angry mood
#define MOOD_SAD        5                       // ID for sad mood
#define MOOD_LOVE       6                       // ID for love mood
#define MOOD_DIZZY      7                       // ID for dizzy mood
#define MOOD_RELAXED    8                       // ID for relaxed mood

int currentPage = PAGE_EYES;                    // Tracks the currently displayed page (starts with eyes)
int currentMood = MOOD_HAPPY;                   // Tracks the current active mood (starts happy)
int weatherMood = MOOD_HAPPY;                   // Tracks the mood determined by current weather
int manualMood = -1;                            // Stores user-forced mood (-1 means automatic)
bool sleepModeEnabled = false;                  // Flag indicating if deep sleep features are toggled on
unsigned long lastActivityTime = 0;             // Timestamp of the last detected activity (motion/touch)

// ==================================================
// BATTERY MODULE SECTION
// ==================================================
// Handles reading battery voltage and calculating percentages.
struct BatteryState {                           // Structure to group battery related variables
  float voltage = 4.0f;                         // Current estimated battery voltage
  float filteredPercent = 80.0f;                // Smooth, low-pass filtered battery percentage
  int percent = 80;                             // Final integer battery percentage (0-100)
  bool charging = false;                        // Flag if currently charging
  bool low = false;                             // Flag if battery is low
  bool critical = false;                        // Flag if battery is critical
  unsigned long lastUpdate = 0;                 // Timestamp of last battery reading
};

BatteryState battery;                           // Creates a global instance of BatteryState

// Function to map battery voltage to a percentage using a non-linear curve
float interpolateBatteryPercent(float voltage) {
  static const float volts[] = {                // Array of voltage points (discharge curve)
    3.30f, 3.50f, 3.60f, 3.70f,
    3.80f, 3.90f, 4.00f, 4.10f, 4.20f
  };
  static const uint8_t pct[] = {                // Corresponding battery percentages for the voltages
    0, 10, 20, 35, 50, 65, 80, 90, 100
  };
  const int points = sizeof(pct) / sizeof(pct[0]); // Number of points in the arrays

  if (voltage <= volts[0]) return 0;            // Return 0% if below minimum voltage
  if (voltage >= volts[points - 1]) return 100; // Return 100% if above maximum voltage

  // Linear interpolation between the points
  for (int i = 1; i < points; i++) {
    float highV = volts[i];                     // Upper voltage bound for current segment
    float lowV = volts[i - 1];                  // Lower voltage bound for current segment
    if (voltage <= highV) {                     // If voltage falls in this segment
      int highP = pct[i];                       // Upper percentage bound
      int lowP = pct[i - 1];                    // Lower percentage bound
      // Calculate and return the exact percentage interpolated between points
      return lowP + ((voltage - lowV) / (highV - lowV)) * (highP - lowP);
    }
  }
  return 0;                                     // Fallback return
}

// Function to read the raw voltage from the analog pin
float readBatteryVoltageRaw() {
  if (!ENABLE_BATTERY_MONITOR) return battery.voltage; // Return cached voltage if monitoring is disabled
  uint32_t sumMv = 0;                           // Variable to accumulate millivolt readings
  for (int i = 0; i < BATTERY_ADC_SAMPLES; i++) { // Loop to take multiple samples
    sumMv += analogReadMilliVolts(BATTERY_ADC_PIN); // Read voltage in mV and add to sum
    delay(2);                                   // Short delay between readings for stability
  }
  // Average the readings and convert from mV to Volts
  float pinVoltage = (sumMv / (float)BATTERY_ADC_SAMPLES) / 1000.0f;
  return pinVoltage * BATTERY_DIVIDER_RATIO;    // Multiply by the divider ratio to get true battery voltage
}

// Function to check if the device is currently charging
bool readChargingState() {
  if (!ENABLE_CHARGING_PIN) return false;       // Return false if charging pin is disabled
  if (CHARGING_PIN < 0) return false;           // Return false if no valid pin is assigned
  bool pinHigh = digitalRead(CHARGING_PIN) == HIGH; // Read the digital state of the charging pin
  return CHARGING_ACTIVE_LOW ? !pinHigh : pinHigh;  // Return charging state depending on active low/high logic
}

// Main function to update all battery states
void updateBattery(bool force = false) {
  unsigned long now = millis();                 // Get current uptime
  // Skip update if interval hasn't passed and force is false
  if (!force && now - battery.lastUpdate < BATTERY_UPDATE_INTERVAL) return;
  battery.lastUpdate = now;                     // Update the timestamp

  float rawVoltage = readBatteryVoltageRaw();   // Get a new raw voltage reading
  // Apply a low-pass filter to the voltage (88% old value, 12% new value) for smoothing
  battery.voltage = battery.voltage * 0.88f + rawVoltage * 0.12f;

  float rawPercent = interpolateBatteryPercent(battery.voltage); // Convert voltage to percentage
  // Apply a low-pass filter to the percentage (90% old, 10% new) to prevent jitter
  battery.filteredPercent = battery.filteredPercent * 0.90f + rawPercent * 0.10f;
  // Round to nearest integer and constrain between 0 and 100
  battery.percent = constrain((int)(battery.filteredPercent + 0.5f), 0, 100);

  battery.charging = readChargingState();       // Update charging flag
  // Set low flag if percentage drops below low threshold and not charging
  battery.low = battery.percent < BATTERY_LOW_PERCENT && !battery.charging;
  // Set critical flag if percentage drops below critical threshold and not charging
  battery.critical = battery.percent <= BATTERY_CRITICAL_PERCENT && !battery.charging;
}

// Function to get a text description of battery health
const char* batteryHealthText() {
  if (battery.voltage < 3.55f) return "Low";    // Low health if voltage is very low
  if (battery.voltage > 4.25f) return "Check";  // Warning if voltage is suspiciously high (overcharged)
  if (battery.percent >= 80) return "Excellent";// Excellent health if mostly full
  return "Good";                                // Default to good
}

// Function to get calibration status text
const char* batteryCalibrationText() {
  // Warn if voltage goes completely out of expected bounds
  if (battery.voltage < BATTERY_EMPTY - 0.08f || battery.voltage > BATTERY_FULL + 0.08f) return "Cal Check";
  return "Cal OK";                              // Normal calibration
}

// ==================================================
// WEATHER MODULE SECTION
// ==================================================
// Handles time synchronization and fetching weather data from OpenWeatherMap.
float temperature = 0.0f;                       // Current temperature in Celsius
float feelsLike = 0.0f;                         // "Feels like" temperature in Celsius
float windKmh = 0.0f;                           // Wind speed in km/h
int humidity = 0;                               // Humidity percentage
char weatherMain[18] = "Clear";                 // Main weather condition (e.g., Rain, Clear)
char weatherDesc[28] = "Sunny";                 // Detailed weather description
char weatherUpdated[10] = "--:--";              // Timestamp string of the last weather update
bool weatherValid = false;                      // Flag indicating if we have valid weather data
bool internetOk = false;                        // Flag indicating if internet connection is working
bool timeConfigured = false;                    // Flag indicating if NTP servers are configured
bool timeSynced = false;                        // Flag indicating if local time is currently synced
unsigned long lastWeatherUpdate = 0;            // Timestamp of the last successful weather update
unsigned long lastWiFiAttempt = 0;              // Timestamp of the last WiFi reconnection attempt
unsigned long lastTimeSyncAttempt = 0;          // Timestamp of the last NTP time sync attempt
unsigned long wifiSearchStart = 0;              // Timestamp of when device booted (for 5-min WiFi search window)
bool wifiSearchActive = true;                   // True while we are still in the 5-minute WiFi search window
bool wifiJustConnected = false;                 // True for one loop cycle the moment WiFi first connects (triggers fetch)

// Function to determine if it is currently nighttime (between 10 PM and 6 AM)
bool isNightTime() {
  struct tm t;                                  // Time structure
  if (!getLocalTime(&t, 50)) return false;      // If time isn't set, default to false (daytime)
  return t.tm_hour >= 22 || t.tm_hour < 6;      // Return true if hour is >= 22 (10 PM) or < 6 (6 AM)
}

// Function to synchronize the internal clock via NTP over WiFi
bool syncTimeIfNeeded(bool force = false) {
  if (WiFi.status() != WL_CONNECTED) return false; // Abort if WiFi is not connected

  unsigned long now = millis();                 // Get current uptime
  // Choose interval based on whether time is already synced
  unsigned long interval = timeSynced ? TIME_RESYNC_INTERVAL : TIME_SYNC_RETRY_INTERVAL;
  // Check if it's time to sync or if force is applied
  if (!force && now - lastTimeSyncAttempt < interval) return timeSynced;
  lastTimeSyncAttempt = now;                    // Update last attempt time

  if (!timeConfigured || force) {               // If NTP isn't configured yet
    // Configure time using the specified timezone and NTP servers
    configTzTime(TZ_INFO, "in.pool.ntp.org", "pool.ntp.org", "time.nist.gov");
    timeConfigured = true;                      // Mark as configured
  }

  struct tm t;                                  // Structure to hold the time
  if (getLocalTime(&t, 2000)) {                 // Attempt to get the local time with a 2-second timeout
    timeSynced = true;                          // Success, mark as synced
    return true;
  }

  timeSynced = false;                           // Failed to sync
  return false;
}

// Function to format the current time into a string for the weather update timestamp
void stampWeatherUpdateTime() {
  struct tm t;
  if (!getLocalTime(&t, 50)) {                  // If time is unavailable
    strncpy(weatherUpdated, "--:--", sizeof(weatherUpdated)); // Set a placeholder
    return;
  }
  int h12 = t.tm_hour % 12;                     // Convert 24-hour time to 12-hour time
  if (h12 == 0) h12 = 12;                       // Adjust 0 hour to 12
  // Format the string as H:MM[A/P]
  snprintf(weatherUpdated, sizeof(weatherUpdated), "%d:%02d%s", h12, t.tm_min, t.tm_hour >= 12 ? "P" : "A");
}

// Function to determine the robot's mood based on current weather conditions
void updateWeatherMood() {
  if (strcmp(weatherMain, "Clear") == 0) weatherMood = MOOD_HAPPY;                 // Happy when clear
  else if (strcmp(weatherMain, "Rain") == 0 || strcmp(weatherMain, "Drizzle") == 0) weatherMood = MOOD_SAD; // Sad when raining
  else if (strcmp(weatherMain, "Thunderstorm") == 0) weatherMood = MOOD_SURPRISED; // Surprised by thunderstorms
  else if (temperature > 35) weatherMood = MOOD_ANGRY;                             // Angry if it's too hot
  else weatherMood = MOOD_NORMAL;                                                  // Normal for other conditions (clouds, etc)
}

// Function to fetch and parse weather data from the internet
void getWeather() {
  if (WiFi.status() != WL_CONNECTED) {          // Abort if no WiFi connection
    internetOk = false;
    return;
  }

  HTTPClient http;                              // Create an HTTP client object
  http.setTimeout(5000);                        // Set a 5-second timeout for the request

  char url[256];                                // Buffer to hold the request URL
  // Format the URL with the city, country, and API key
  snprintf(url, sizeof(url),
           "http://api.openweathermap.org/data/2.5/weather?q=%s,%s&appid=%s&units=metric",
           CITY, COUNTRY, API_KEY);

  http.begin(url);                              // Initialize the HTTP request with the URL
  int httpCode = http.GET();                    // Execute the GET request
  if (httpCode == 200) {                        // HTTP 200 means success
    String payload = http.getString();          // Get the response body as a string
    JSONVar data = JSON.parse(payload);         // Parse the JSON string into a JSON object
    if (JSON.typeof(data) != "undefined") {     // Check if JSON parsed successfully
      // Extract values from the JSON object
      temperature = (double)data["main"]["temp"];
      feelsLike = (double)data["main"]["feels_like"];
      humidity = (int)data["main"]["humidity"];
      windKmh = ((double)data["wind"]["speed"]) * 3.6f; // Convert m/s to km/h

      const char* mainText = (const char*)data["weather"][0]["main"];       // Extract main weather condition
      const char* descText = (const char*)data["weather"][0]["description"];// Extract description
      // Safely copy strings into our character arrays
      strncpy(weatherMain, mainText ? mainText : "Clear", sizeof(weatherMain) - 1);
      strncpy(weatherDesc, descText ? descText : "Weather", sizeof(weatherDesc) - 1);
      weatherMain[sizeof(weatherMain) - 1] = '\0'; // Ensure null-termination
      weatherDesc[sizeof(weatherDesc) - 1] = '\0';

      weatherValid = true;                      // Mark weather data as valid
      internetOk = true;                        // Mark internet connection as working
      stampWeatherUpdateTime();                 // Update the timestamp string
      updateWeatherMood();                      // Update mood based on new weather
    }
  } else {
    internetOk = false;                         // Request failed, mark internet as bad
  }
  http.end();                                   // Free HTTP client resources
}

// Function to manage WiFi connection with a 5-minute search window
void maintainWiFi() {
  // ── Already connected: make sure search is marked stopped, then exit ──
  if (WiFi.status() == WL_CONNECTED) {
    if (wifiSearchActive) {
      // WiFi just became connected for the first time (or after a drop)
      wifiSearchActive = false;                 // Stop the search timer
      wifiJustConnected = true;                 // Flag so loop() can fetch time & weather immediately
    }
    return;                                     // Nothing else to do
  }

  internetOk = false;                           // We're not connected, so internet is unavailable

  // ── Stop searching after the 5-minute window ──
  if (!wifiSearchActive) return;                // Search window already expired, do nothing

  unsigned long now = millis();                 // Get current uptime
  if (now - wifiSearchStart > WIFI_SEARCH_DURATION) {
    // 5 minutes have passed without a connection - give up to save power
    wifiSearchActive = false;
    WiFi.disconnect(true);                      // Fully disconnect and stop scanning
    WiFi.mode(WIFI_OFF);                        // Turn WiFi radio off to save battery
    return;
  }

  // ── Retry connection every WIFI_RECONNECT_INTERVAL milliseconds ──
  if (now - lastWiFiAttempt < WIFI_RECONNECT_INTERVAL) return;
  lastWiFiAttempt = now;                        // Update retry timestamp

  WiFi.disconnect(false);                       // Drop any stale half-connection
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);         // Try to connect again
}

// ==================================================
// MOTION MODULE SECTION
// ==================================================
// Handles reading the MPU6050 and detecting shakes/tilts.
#define CALIBRATION_SAMPLES 100                 // Number of samples to read during MPU calibration
float calibAngleX = 0, calibAngleY = 0, calibAngleZ = 0; // Baseline calibration angles
bool isCalibrated = false;                      // Flag indicating if MPU is calibrated
bool mpuConnected = false;                      // Flag indicating if MPU was found on I2C bus
float filteredRoll = 0, filteredPitch = 0;      // Smoothed angles for eye movement
float lastAccelX = 0, lastAccelY = 0, lastAccelZ = 0; // Previous accelerometer readings for shake detection
float shakeIntensity = 0;                       // Calculated intensity of current movement
bool isShaking = false;                         // Flag if currently being shaken
bool isAngry = false;                           // Flag if angry due to being shaken
unsigned long shakeStartTime = 0;               // Timestamp when shaking started
unsigned long shakeEndTime = 0;                 // Timestamp when shaking should stop
unsigned long angryEndTime = 0;                 // Timestamp when anger should subside
const int SHAKE_DURATION = 1500;                // Milliseconds to remain in 'shaking/dizzy' state
const int ANGRY_DURATION = 2000;                // Milliseconds to remain in 'angry' state after shaking

// Function to reset the inactivity timer
void markActivity() {
  lastActivityTime = millis();                  // Update the activity timestamp
}

// Helper function to draw a progress bar on the display (used during calibration)
void drawProgressBar(int x, int y, int w, int h, int percent) {
  display.drawRect(x, y, w, h, SH110X_WHITE);   // Draw the outer border of the bar
  int fillW = map(constrain(percent, 0, 100), 0, 100, 0, w - 2); // Map 0-100% to pixel width
  display.fillRect(x + 1, y + 1, fillW, h - 2, SH110X_WHITE); // Fill the bar according to percentage
}

// Function to calibrate the MPU6050 resting position
void calibrateMPU6050() {
  display.clearDisplay();                       // Clear the screen
  display.setFont(NULL);                        // Use default font
  display.setTextColor(SH110X_WHITE);           // Set text color to white
  display.setCursor(18, 16);                    // Set cursor position
  display.print("Calibrating MPU...");          // Show calibration message
  display.display();                            // Update the display

  float sumX = 0, sumY = 0, sumZ = 0;           // Variables to accumulate angle readings
  for (int i = 0; i < CALIBRATION_SAMPLES; i++) { // Loop to take multiple readings
    mpu6050.update();                           // Read data from the MPU
    sumX += mpu6050.getAngleX();                // Add X angle to sum
    sumY += mpu6050.getAngleY();                // Add Y angle to sum
    sumZ += mpu6050.getAngleZ();                // Add Z angle to sum
    display.fillRect(14, 34, 100, 12, SH110X_BLACK); // Clear previous progress bar area
    // Draw the updated progress bar
    drawProgressBar(14, 34, 100, 10, (i + 1) * 100 / CALIBRATION_SAMPLES);
    display.display();                          // Update display
    delay(10);                                  // Small delay between samples
  }

  // Calculate the average angles to set as the baseline (zero) position
  calibAngleX = sumX / CALIBRATION_SAMPLES;
  calibAngleY = sumY / CALIBRATION_SAMPLES;
  calibAngleZ = sumZ / CALIBRATION_SAMPLES;
  filteredRoll = 0;                             // Reset smoothed angles
  filteredPitch = 0;
  isCalibrated = true;                          // Mark as calibrated

  display.clearDisplay();                       // Clear screen
  display.setCursor(45, 28);                    // Position cursor
  display.print("Done");                        // Show done message
  // Draw a checkmark using lines
  display.drawLine(76, 29, 81, 35, SH110X_WHITE);
  display.drawLine(81, 35, 92, 18, SH110X_WHITE);
  display.display();                            // Update display
  delay(700);                                   // Hold message for a moment
}

// Function to put the MPU6050 into sleep mode or wake it up
void setMPU6050Sleep(bool sleepMode) {
  if (!mpuConnected) return;                    // Skip if MPU is not connected
  Wire.beginTransmission(0x68);                 // Start I2C transmission to MPU address (0x68)
  Wire.write(0x6B);                             // Access power management register
  Wire.write(sleepMode ? 0x40 : 0);             // Write sleep bit (0x40) or wake (0)
  Wire.endTransmission(true);                   // End transmission
}

// Function to read motion data and process shake/tilt logic
void updateMotion() {
  if (!mpuConnected || !isCalibrated) return;   // Abort if MPU is unavailable or uncalibrated
  mpu6050.update();                             // Fetch new data from MPU

  // Calculate current roll and pitch by subtracting calibration offsets
  float roll = mpu6050.getAngleX() - calibAngleX;
  float pitch = mpu6050.getAngleY() - calibAngleY;
  // Apply a low-pass filter to smooth the angles (72% old, 28% new)
  filteredRoll = filteredRoll * 0.72f + roll * 0.28f;
  filteredPitch = filteredPitch * 0.72f + pitch * 0.28f;
  // Apply a deadzone: snap to 0 if movement is very small
  if (fabs(filteredRoll) < 0.5f) filteredRoll = 0;
  if (fabs(filteredPitch) < 0.5f) filteredPitch = 0;

  // Get raw accelerometer values
  float ax = mpu6050.getAccX();
  float ay = mpu6050.getAccY();
  float az = mpu6050.getAccZ();
  // Calculate total change in acceleration (delta) across all axes
  float delta = fabs(ax - lastAccelX) + fabs(ay - lastAccelY) + fabs(az - lastAccelZ);
  // Apply a filter to calculate continuous shake intensity
  shakeIntensity = shakeIntensity * 0.65f + delta * 3.5f;

  // If there's significant movement or tilt, reset the inactivity timer
  if (shakeIntensity > 2.2f || fabs(filteredRoll) > 5 || fabs(filteredPitch) > 5) markActivity();

  // If shaking intensely and not already shaking/angry, trigger shake event
  if (shakeIntensity > 20.0f && !isShaking && !isAngry && currentPage == PAGE_EYES) {
    isShaking = true;                           // Set shaking flag
    shakeStartTime = millis();                  // Record start time
    shakeEndTime = millis() + SHAKE_DURATION;   // Set end time
    currentMood = MOOD_DIZZY;                   // Make the robot look dizzy
  }

  // Check if shaking duration has expired
  if (isShaking && millis() >= shakeEndTime) {
    isShaking = false;                          // End shaking state
    isAngry = true;                             // Trigger angry state (annoyed by being shaken)
    angryEndTime = millis() + ANGRY_DURATION;   // Set anger end time
    currentMood = MOOD_ANGRY;                   // Make the robot look angry
  }

  // Check if anger duration has expired
  if (isAngry && millis() >= angryEndTime) isAngry = false; // Subside anger

  // Save current acceleration as last for next calculation loop
  lastAccelX = ax;
  lastAccelY = ay;
  lastAccelZ = az;
}

// ==================================================
// EYES MODULE SECTION
// ==================================================
// Handles physics, blinking, and drawing logic for the robot eyes.
struct Eye {                                    // Structure to hold eye properties and physics state
  float x, y, w, h;                             // Current position and size
  float targetX, targetY, targetW, targetH;     // Target position and size (where it's moving towards)
  float pupilX, pupilY, targetPupilX, targetPupilY; // Current and target positions of the pupil relative to eye center
  float velX, velY, velW, velH, pVelX, pVelY;   // Velocities for position, size, and pupil movement
  bool blinking = false;                        // Flag indicating if the eye is currently mid-blink
  unsigned long lastBlink = 0, nextBlinkTime = 0; // Timestamps for controlling blink intervals

  // Method to initialize the eye's starting parameters
  void init(float _x, float _y, float _w, float _h) {
    x = targetX = _x;
    y = targetY = _y;
    w = targetW = _w;
    h = targetH = _h;
    pupilX = targetPupilX = 0;
    pupilY = targetPupilY = 0;
    velX = velY = velW = velH = pVelX = pVelY = 0;
    nextBlinkTime = millis() + random(2000, 7000); // Schedule first blink randomly between 2-7 seconds
  }

  // Physics method to update eye properties using a spring-damper system
  void update() {
    // Calculate new velocities pulling towards targets, applying friction (0.65)
    velX = (velX + (targetX - x) * 0.15f) * 0.65f;
    velY = (velY + (targetY - y) * 0.15f) * 0.65f;
    velW = (velW + (targetW - w) * 0.15f) * 0.65f;
    velH = (velH + (targetH - h) * 0.15f) * 0.65f;
    // Apply velocities to current positions and sizes
    x += velX;
    y += velY;
    w += velW;
    h += velH;

    // Same physics calculations for the pupil
    pVelX = (pVelX + (targetPupilX - pupilX) * 0.22f) * 0.60f;
    pVelY = (pVelY + (targetPupilY - pupilY) * 0.22f) * 0.60f;
    pupilX += pVelX;
    pupilY += pVelY;
  }
};

Eye leftEye, rightEye;                          // Create instances of the two eyes
float currentPupilX = 0, currentPupilY = 0;     // Shared pupil position variables for both eyes
float randomLookX = 0, randomLookY = 0;         // Random offsets for simulated looking around (saccades)
float breathVal = 0;                            // Value used to simulate breathing (subtle vertical bob)
unsigned long lastSaccade = 0;                  // Timestamp of the last random eye movement
unsigned long nextSaccadeTime = 1600;           // Time to wait until the next random eye movement

// Function to draw a heart shape (used for LOVE mood)
void drawHeart(int x, int y, int s, uint16_t color) {
  display.fillCircle(x + s, y + s, s, color);                   // Top left lobe
  display.fillCircle(x + s * 3, y + s, s, color);               // Top right lobe
  display.fillTriangle(x, y + s, x + s * 4, y + s, x + s * 2, y + s * 4, color); // Bottom point
}

// Draws a full heart-shaped eye for LOVE mood, in place of the normal
// rounded-rectangle eye. It's sized to fit inside the eye's own live
// bounding box, which gives it the same blink/breathe/parallax motion as
// every other mood, since it reads e.x/e.y/e.w/e.h from the eye physics
// each frame instead of using a fixed size.
void drawHeartEye(Eye& e) {
  int ix = (int)e.x, iy = (int)e.y, iw = (int)e.w, ih = (int)e.h;
  int s = max(3, (int)(min(iw, ih) / 4.0f));      // drawHeart's bounding box is 4s x 4s
  int hx = ix + (iw - s * 4) / 2;                 // Center the heart horizontally in the eye box
  int hy = iy + (ih - s * 4) / 2;                 // Center the heart vertically in the eye box
  drawHeart(hx, hy, s, SH110X_WHITE);
}

// Function to calculate where the eyes and pupils should be looking
void updateEyeTargets() {
  if (isShaking || isAngry) return;             // Don't calculate normal targets if dizzy or angry

  unsigned long now = millis();                 // Get current time
  // Check if it's time for a random eye movement (saccade)
  if (now - lastSaccade > nextSaccadeTime) {
    lastSaccade = now;                          // Reset timer
    nextSaccadeTime = random(1200, 4500);       // Randomize next saccade time
    randomLookX = random(-45, 46) / 10.0f;      // Generate random target X offset
    randomLookY = random(-25, 26) / 10.0f;      // Generate random target Y offset
  }

  // Calculate target pupil position based on tilt (filteredRoll/Pitch) + random look offset
  float targetX = constrain(filteredRoll / 5.0f + randomLookX, -12.0f, 12.0f);
  float targetY = constrain(filteredPitch / 5.0f + randomLookY, -10.0f, 10.0f);
  // Smoothly move current pupil target towards the calculated target
  currentPupilX = currentPupilX * 0.65f + targetX * 0.35f;
  currentPupilY = currentPupilY * 0.65f + targetY * 0.35f;

  // Apply the target pupil positions to both eyes
  leftEye.targetPupilX = rightEye.targetPupilX = currentPupilX;
  leftEye.targetPupilY = rightEye.targetPupilY = currentPupilY;

  // Calculate breathing bob using a sine wave based on time
  breathVal = sin(now / 850.0f) * 1.3f;
  // Calculate whole eye movement based on tilt (gives a parallax/3D effect)
  float centerOffset = constrain(filteredRoll / 18.0f, -3.0f, 3.0f);
  float verticalOffset = constrain(filteredPitch / 18.0f, -2.0f, 2.0f) + breathVal;
  
  // Set the target positions for the whole eyes on the screen
  leftEye.targetX = FACE_CENTER_X - EYE_SPACING - EYE_SIZE / 2 + centerOffset;
  rightEye.targetX = FACE_CENTER_X + EYE_SPACING - EYE_SIZE / 2 + centerOffset;
  leftEye.targetY = rightEye.targetY = EYE_Y - EYE_SIZE / 2 + verticalOffset;
}

// Function to manage blinking and execute eye physics updates
void updateEyePhysics() {
  updateEyeTargets();                           // First, calculate where they should be

  unsigned long now = millis();                 // Get current time
  // Check if it's time to trigger a blink
  if (now > leftEye.nextBlinkTime) {
    leftEye.blinking = rightEye.blinking = true; // Start blinking
    leftEye.lastBlink = now;                    // Record blink start time
    // Schedule next blink (blinks happen more often if battery is low)
    leftEye.nextBlinkTime = now + random(battery.low ? 1200 : 2000, battery.low ? 3600 : 7000);
  }

  if (leftEye.blinking) {                       // If currently mid-blink
    leftEye.targetH = rightEye.targetH = 2;     // Squish eyes to a height of 2 pixels (closed)
    // Check if enough time has passed to open eyes again (blinks are slower if low battery)
    if (now - leftEye.lastBlink > (unsigned long)(battery.low ? 120 : random(70, 85))) {
      leftEye.blinking = rightEye.blinking = false; // End blink
      leftEye.targetH = rightEye.targetH = battery.low ? 24 : EYE_SIZE; // Restore height
    }
  } else if (currentMood == MOOD_SLEEPY) {      // If in sleepy mood
    leftEye.targetH = rightEye.targetH = 22;    // Eyes are partially closed
  } else {
    leftEye.targetH = rightEye.targetH = EYE_SIZE; // Normal height
  }

  leftEye.update();                             // Calculate physics for left eye
  rightEye.update();                            // Calculate physics for right eye
}

// Function to draw a standard eye with pupil and mood modifiers
void drawNormalEye(Eye& e, bool isLeft) {
  int ix = (int)e.x, iy = (int)e.y, iw = (int)e.w, ih = (int)e.h; // Get integer coordinates and dimensions
  // Draw the white sclera of the eye as a rounded rectangle
  display.fillRoundRect(ix, iy, iw, ih, 8, SH110X_WHITE);

  int pw = iw / 2.2f;                           // Calculate pupil width
  int ph = ih / 2.2f;                           // Calculate pupil height
  // Calculate absolute pupil position on screen, constraining it to stay inside the eye
  int px = constrain(ix + iw / 2 + (int)e.pupilX - pw / 2, ix, ix + iw - pw);
  int py = constrain(iy + ih / 2 + (int)e.pupilY - ph / 2, iy, iy + ih - ph);
  // Draw the black pupil
  display.fillRoundRect(px, py, pw, ph, 4, SH110X_BLACK);
  // Add a small white highlight to the pupil for life-like reflection
  if (iw > 15 && ih > 15) display.fillCircle(px + pw - 4, py + 4, 2, SH110X_WHITE);

  // Apply visual modifiers based on the current mood
  if (currentMood == MOOD_HAPPY || currentMood == MOOD_RELAXED) {
    // Draw a black rectangle over the bottom of the eye to create a happy "cheek raise" arch
    display.fillRect(ix, iy + ih - 9, iw, 11, SH110X_BLACK);
  } else if (currentMood == MOOD_SLEEPY) {
    // Draw a black rectangle over the top half for a sleepy eyelid
    display.fillRect(ix, iy, iw, ih / 2, SH110X_BLACK);
  } else if (currentMood == MOOD_SAD) {
    // Draw slanted lines over the top to create a sad, downturned brow
    if (isLeft) {
      for (int i = 0; i < 7; i++) display.drawLine(ix, iy + i, ix + iw, iy + 4 + i, SH110X_BLACK);
    } else {
      for (int i = 0; i < 7; i++) display.drawLine(ix, iy + 4 + i, ix + iw, iy + i, SH110X_BLACK);
    }
  }
}

// Function to draw swirly dizzy eyes
void drawDizzyEye(Eye& e) {
  int cx = (int)(e.x + e.w / 2);                // Eye center X
  int cy = (int)(e.y + e.h / 2);                // Eye center Y
  display.fillCircle(cx, cy, e.w / 2, SH110X_WHITE); // Draw round white eye
  // Calculate rotation angle based on how long it's been shaking
  float a = (millis() - shakeStartTime) * 0.025f;
  // Draw two rotating black circles acting as swirling pupils
  display.fillCircle(cx + cos(a) * 10, cy + sin(a) * 10, 4, SH110X_BLACK);
  display.fillCircle(cx - cos(a) * 10, cy - sin(a) * 10, 3, SH110X_BLACK);
}

// Function to draw an angry eye
void drawAngryEye(Eye& e, bool isLeft) {
  int ix = (int)e.x, iy = (int)e.y, iw = (int)e.w, ih = (int)e.h;
  display.fillRoundRect(ix, iy, iw, ih, 8, SH110X_WHITE); // Draw white eye
  // Draw a smaller, centered pupil
  display.fillRoundRect(ix + iw / 2 - 5, iy + ih / 2 - 5, 10, 10, 3, SH110X_BLACK);
  // Draw aggressive, downward-slanting black lines as angry eyebrows
  if (isLeft) {
    for (int i = 0; i < 7; i++) display.drawLine(ix - 2, iy - 2 + i, ix + iw + 2, iy + 7 + i, SH110X_BLACK);
  } else {
    for (int i = 0; i < 7; i++) display.drawLine(ix - 2, iy + 7 + i, ix + iw + 2, iy - 2 + i, SH110X_BLACK);
  }
}

// Function to draw the mouth based on mood
void drawMouth() {
  int mx = FACE_CENTER_X, my = MOUTH_Y;         // Mouth center coordinates
  if (currentMood == MOOD_DIZZY && isShaking) {
    // Draw a wavy, oscillating line for dizzy mouth
    for (int i = -8; i <= 8; i++) display.drawPixel(mx + i, my + sin(i * 0.8f + millis() * 0.03f) * 4, SH110X_WHITE);
    return;
  }
  if (currentMood == MOOD_ANGRY && isAngry) {
    // Draw jagged, zigzag-like teeth for angry mouth
    for (int i = -6; i <= 6; i += 3) display.drawLine(mx + i, my - 2, mx + i, my + 2, SH110X_WHITE);
    return;
  }
  if (currentMood == MOOD_HAPPY || currentMood == MOOD_RELAXED || currentMood == MOOD_LOVE) {
    // Draw an upward curved line (smile) using a quadratic equation
    for (int i = -7; i <= 7; i++) display.drawPixel(mx + i, my - (i * i / 18), SH110X_WHITE);
  } else if (currentMood == MOOD_SAD) {
    // Draw a downward curved line (frown) using a quadratic equation
    for (int i = -7; i <= 7; i++) display.drawPixel(mx + i, my + (i * i / 18), SH110X_WHITE);
  } else if (currentMood == MOOD_SURPRISED) {
    // Draw a small circle for an "O" shaped surprised mouth
    display.drawCircle(mx, my + 1, 3, SH110X_WHITE);
  } else {
    // Draw a simple straight line for normal/neutral mood
    display.drawLine(FACE_CENTER_X - 6, MOUTH_Y, FACE_CENTER_X + 6, MOUTH_Y, SH110X_WHITE);
  }
}

// ==================================================
// TOUCH MODULE SECTION
// ==================================================
// Handles touch sensor input for gestures (taps, holds).
int tapCounter = 0;                             // Counts number of quick taps
unsigned long lastTapTime = 0;                  // Timestamp of the last tap
bool lastTouchState = false;                    // Previous state of the touch sensor (debounced)
unsigned long pressStartTime = 0;               // Timestamp when touch began
bool longPressHandled = false;                  // Flag to ensure long press triggers only once per touch
bool veryLongPressHandled = false;              // Flag to ensure very long press triggers only once per touch

// --- Debounce state ---
// Capacitive touch pins can flicker for a few ms around a contact edge.
// Without filtering, one physical tap can register as two (or a real
// double-tap's second edge can get lost in the noise window), which is
// what caused "double touch sometimes registers as single click".
const unsigned long TOUCH_DEBOUNCE_TIME = 25;   // ms a reading must be stable before it's trusted
bool rawTouchReading = false;                   // Last raw (unfiltered) pin reading
unsigned long lastRawChangeTime = 0;            // When the raw reading last changed

// Function to read the touch sensor state
bool readTouchActive() {
  bool high = digitalRead(TOUCH_PIN) == HIGH;   // Read the digital pin
  return TOUCH_ACTIVE_HIGH ? high : !high;      // Apply active logic
}

void enterDeepSleep(const char* line1, const char* line2); // Forward declaration

// Function returning a string name for a given mood ID
const char* moodName(int mood) {
  switch (mood) {
    case MOOD_HAPPY: return "Happy";
    case MOOD_NORMAL: return "Normal";
    case MOOD_LOVE: return "Love";
    case MOOD_SURPRISED: return "Surprised";
    case MOOD_SAD: return "Sad";
    case MOOD_SLEEPY: return "Sleepy";
    default: return "Mood";
  }
}

// Utility function to display a temporary centered message on the screen
void showCenteredMessage(const char* line1, const char* line2, unsigned long holdMs = 700) {
  int16_t x1, y1;
  uint16_t w, h;

  display.clearDisplay();                       // Clear display
  display.setTextColor(SH110X_WHITE);           // Set color
  display.setFont(NULL);                        // Default font
  display.setTextSize(1);                       // Default size
  // Calculate text bounds to center line 1
  display.getTextBounds(line1, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_WIDTH - w) / 2, 24);
  display.print(line1);                         // Print line 1
  
  if (line2 && line2[0]) {                      // If line 2 exists
    // Calculate text bounds to center line 2
    display.getTextBounds(line2, 0, 0, &x1, &y1, &w, &h);
    display.setCursor((SCREEN_WIDTH - w) / 2, 40);
    display.print(line2);                       // Print line 2
  }
  display.display();                            // Push to OLED
  delay(holdMs);                                // Wait for specified duration
  markActivity();                               // Reset inactivity timer
}

// Function to cycle manually through moods when double tapped
void cycleManualMood() {
  static int moodIndex = -1;                    // Retain index across function calls
  const int moods[] = {MOOD_HAPPY, MOOD_NORMAL, MOOD_LOVE, MOOD_SURPRISED, MOOD_SAD, MOOD_SLEEPY}; // Array of selectable moods
  const int moodCount = sizeof(moods) / sizeof(moods[0]);

  moodIndex = (moodIndex + 1) % moodCount;      // Increment and wrap index
  manualMood = moods[moodIndex];                // Set manual mood
  currentMood = manualMood;                     // Apply to current mood
  currentPage = PAGE_EYES;                      // Return to face page to show mood
  showCenteredMessage("Mood", moodName(currentMood), 500); // Show confirmation
}

// Function to toggle deep sleep functionality on/off
void toggleSleepMode() {
  sleepModeEnabled = !sleepModeEnabled;         // Invert state
  showCenteredMessage("Sleep Mode", sleepModeEnabled ? "ON" : "OFF", 700); // Show confirmation
}

// Function to switch to the next UI page (single tap)
void nextPage() {
  if (currentPage == PAGE_BATTERY) currentPage = PAGE_EYES; // Wrap from battery back to eyes
  else currentPage = (currentPage + 1) % 3;     // Cycle through eyes -> clock -> weather
}

// Function to handle raw touch input and interpret gestures
void handleTouch() {
  unsigned long now = millis();                 // Get current time

  // --- Debounce the raw pin reading first ---
  // Only accept a state change once it has held steady for
  // TOUCH_DEBOUNCE_TIME, so contact noise can't be mistaken for a tap.
  bool rawNow = readTouchActive();
  if (rawNow != rawTouchReading) {
    rawTouchReading = rawNow;
    lastRawChangeTime = now;
  }
  static bool currentTouch = false;             // Debounced touch state, persists across calls
  if (now - lastRawChangeTime >= TOUCH_DEBOUNCE_TIME) {
    currentTouch = rawTouchReading;
  }

  if (currentTouch && !lastTouchState) {        // Touch just started (edge detection)
    pressStartTime = now;                       // Record start time
    longPressHandled = false;                   // Reset flags
    veryLongPressHandled = false;
    markActivity();                             // Reset inactivity timer
  } else if (currentTouch && lastTouchState) {  // Touch is being held
    // If held very long and hasn't triggered yet
    if (!veryLongPressHandled && now - pressStartTime > VERY_LONG_PRESS_TIME) {
      veryLongPressHandled = true;              // Mark as handled
      longPressHandled = true;                  // Also skip long press
      toggleSleepMode();                        // Execute very long press action
    } 
    // If held long and hasn't triggered yet
    else if (!longPressHandled && now - pressStartTime > LONG_PRESS_TIME) {
      currentPage = PAGE_BATTERY;               // Execute long press action (go to battery page)
      longPressHandled = true;                  // Mark as handled
    }
  } else if (!currentTouch && lastTouchState) { // Touch just released (edge detection)
    // If it was a short tap (didn't trigger long press)
    if (!longPressHandled && now - pressStartTime < LONG_PRESS_TIME) {
      tapCounter++;                             // Increment tap counter
      lastTapTime = now;                        // Record time for double-tap check
    }
  }
  lastTouchState = currentTouch;                // Save state for next loop

  // Process taps if delay has passed (no more taps incoming)
  if (tapCounter > 0 && now - lastTapTime > DOUBLE_TAP_DELAY) {
    if (tapCounter == 1) nextPage();            // Single tap: next page
    else cycleManualMood();                     // Double (or more) tap: cycle mood
    tapCounter = 0;                             // Reset counter
    markActivity();                             // Reset inactivity timer
  }
}

// ==================================================
// DISPLAY MODULE SECTION
// ==================================================
// Handles OLED specific functions, icons, and status bar.
uint8_t currentContrast = 0xCF;                 // Tracks current display brightness level
int pixelShift = 0;                             // Amount to shift screen for burn-in protection
unsigned long lastPixelShift = 0;               // Timestamp of last shift

// Function to change display brightness using hardware commands
void setDisplayContrast(uint8_t contrast) {
  if (contrast == currentContrast) return;      // Do nothing if already set
  currentContrast = contrast;                   // Update variable
  display.oled_command(SH110X_SETCONTRAST);     // Send contrast command
  display.oled_command(contrast);               // Send contrast value
}

// Function to slightly shift the display contents to prevent OLED burn-in
void updatePixelShift() {
  unsigned long now = millis();                 // Get current time
  if (now - lastPixelShift < PIXEL_SHIFT_INTERVAL) return; // Wait for interval
  lastPixelShift = now;                         // Update timestamp
  pixelShift = (pixelShift + 1) % 2;            // Toggle shift between 0 and 1
  display.oled_command(SH110X_SETDISPLAYOFFSET);// Send offset command
  display.oled_command(pixelShift);             // Send offset value
}

// Function to draw the WiFi icon in the status bar
void drawWifiIcon(int x, int y) {
  if (WiFi.status() != WL_CONNECTED) {          // If disconnected
    // Draw an 'X' symbol
    display.drawLine(x + 1, y + 1, x + 8, y + 8, SH110X_WHITE);
    display.drawLine(x + 8, y + 1, x + 1, y + 8, SH110X_WHITE);
    return;
  }
  // Draw a WiFi signal symbol (dot and arcs made of lines)
  display.drawPixel(x + 5, y + 8, SH110X_WHITE); // Dot
  display.drawLine(x + 3, y + 6, x + 5, y + 4, SH110X_WHITE); // Inner arc
  display.drawLine(x + 5, y + 4, x + 7, y + 6, SH110X_WHITE);
  display.drawLine(x + 1, y + 4, x + 5, y + 1, SH110X_WHITE); // Outer arc
  display.drawLine(x + 5, y + 1, x + 9, y + 4, SH110X_WHITE);
}

// Helper to determine how many bars to fill in the battery icon
int batteryFillBlocks() {
  if (battery.charging) return ((millis() / 350) % 5) + 1; // Animate 1-5 blocks if charging
  if (battery.percent >= 90) return 5;          // 5 blocks for 90-100%
  if (battery.percent >= 80) return 4;          // 4 blocks for 80-89%
  if (battery.percent >= 60) return 3;          // 3 blocks for 60-79%
  if (battery.percent >= 40) return 2;          // 2 blocks for 40-59%
  if (battery.percent >= 20) return 1;          // 1 block for 20-39%
  return 0;                                     // 0 blocks for < 20%
}

// Function to draw the battery icon in the status bar (Not currently used in drawStatusBar, kept for utility)
void drawBatteryIcon(int x, int y) {
  display.drawRect(x, y, 20, 8, SH110X_WHITE);  // Draw battery outline
  display.fillRect(x + 20, y + 2, 2, 4, SH110X_WHITE); // Draw battery nub
  int blocks = batteryFillBlocks();             // Get fill level
  // Draw the inner filled blocks
  for (int i = 0; i < blocks; i++) display.fillRect(x + 2 + i * 3, y + 2, 2, 4, SH110X_WHITE);
  if (!battery.charging && battery.percent <= 10) { // If very low
    display.setFont(NULL);
    display.setCursor(x + 8, y);
    display.print("!");                         // Draw warning exclamation
  }
  if (battery.charging) {                       // If charging
    // Draw a lightning bolt
    display.drawLine(x + 10, y, x + 7, y + 4, SH110X_WHITE);
    display.drawLine(x + 7, y + 4, x + 11, y + 4, SH110X_WHITE);
    display.drawLine(x + 11, y + 4, x + 8, y + 8, SH110X_WHITE);
  }
}

// Draws a small hollow circle to stand in for a real "°" character.
// The custom Free Sans "...7b" fonts and TomThumb only include 7-bit
// ASCII glyphs, so there's no actual degree symbol available to print in
// them — this keeps temperature readouts consistent everywhere instead
// of silently dropping the character or printing a garbled byte.
void drawDegreeMark(int x, int y, int r) {
  display.drawCircle(x, y, r, SH110X_WHITE);
}

// Function to draw the top status bar (WiFi + time, temp, battery %)
// Uses TomThumb, a tiny 3x5 bitmap font, instead of the default 5x7 font —
// noticeably smaller and tighter, leaving more room for the page content
// below. Layout: WiFi icon + time on the left, temperature centered,
// battery percentage right-aligned.
void drawStatusBar() {
  display.setFont(&TomThumb);                   // Compact status-bar font
  display.setTextSize(1);
  display.setTextColor(SH110X_WHITE);           // White color

  struct tm t;                                  // Time struct
  char tinyTime[6] = "--:--";                   // Default time string
  // If time is set, format it as HH:MM
  if (getLocalTime(&t, 50)) snprintf(tinyTime, sizeof(tinyTime), "%02d:%02d", t.tm_hour, t.tm_min);

  // Temperature number and the "C" are measured and drawn separately (with
  // a drawn degree mark in between) rather than baked into one string.
  char tempNum[5];                              // Just the number, e.g. "24" or "--"
  if (weatherValid) snprintf(tempNum, sizeof(tempNum), "%d", (int)(temperature + 0.5f));
  else snprintf(tempNum, sizeof(tempNum), "--");

  char batteryText[7];                          // Battery string
  snprintf(batteryText, sizeof(batteryText), "%d%%", battery.percent); // Format as "XX%"

  int16_t x1, y1;
  uint16_t w, h;
  const int topY = 2;                           // Shared top alignment for every element

  // --- Left: WiFi icon + time ---
  drawWifiIcon(0, 0);
  display.getTextBounds(tinyTime, 0, 0, &x1, &y1, &w, &h);
  display.setCursor(12, topY - y1);
  display.print(tinyTime);

  // --- Center: temperature, with a small drawn degree mark ---
  uint16_t numW, numH, cW, cH;
  display.getTextBounds(tempNum, 0, 0, &x1, &y1, &numW, &numH);
  display.getTextBounds("C", 0, 0, &x1, &y1, &cW, &cH);
  const int degreeR = 1;                        // Tiny circle to match the tiny font
  const int gap = 2;                            // Spacing between number / degree mark / C
  int totalW = numW + gap + (degreeR * 2) + gap + cW;
  int startX = (SCREEN_WIDTH - totalW) / 2;

  display.setCursor(startX, topY - y1);
  display.print(tempNum);
  int circleCx = startX + numW + gap + degreeR;
  drawDegreeMark(circleCx, topY + degreeR, degreeR);
  display.setCursor(circleCx + degreeR + gap, topY - y1);
  display.print("C");

  // --- Right: battery percentage, right-aligned ---
  display.getTextBounds(batteryText, 0, 0, &x1, &y1, &w, &h);
  display.setCursor(SCREEN_WIDTH - (int)w - 1, topY - y1);
  display.print(batteryText);
}

// Helper to draw a sun icon. Rays scale proportionally with the radius
// (rather than a fixed pixel offset) so the icon can be sized down for
// this small screen without the rays looking oversized relative to the disc.
void drawSunIcon(int cx, int cy, int r) {
  display.fillCircle(cx, cy, r, SH110X_WHITE);    // Center circle
  // Draw 8 rays around the sun
  for (int a = 0; a < 360; a += 45) {
    float rad = a * DEG_TO_RAD;                 // Convert degrees to radians
    float innerR = r * 1.3f;                    // Ray start, just outside the disc
    float outerR = r * 1.9f;                    // Ray end
    display.drawLine(cx + cos(rad) * innerR, cy + sin(rad) * innerR,
                     cx + cos(rad) * outerR, cy + sin(rad) * outerR, SH110X_WHITE);
  }
}

// Helper to draw a cloud icon, centered on (cx, cy). All three weather
// icons (sun/cloud/rain) now take a *center point* rather than a top-left
// corner, and are sized to the same compact ~16px footprint. That's what
// keeps them visually aligned with each other on the weather page instead
// of jumping to a different height depending on the condition.
void drawCloudIcon(int cx, int cy) {
  display.fillCircle(cx - 7, cy + 2, 4, SH110X_WHITE);  // Left puff
  display.fillCircle(cx,     cy - 2, 5, SH110X_WHITE);  // Center puff (tallest)
  display.fillCircle(cx + 7, cy + 2, 4, SH110X_WHITE);  // Right puff
  display.fillRect(cx - 10, cy + 2, 20, 4, SH110X_WHITE); // Base
}

// Helper to draw a rain cloud icon, centered on (cx, cy)
void drawRainIcon(int cx, int cy) {
  drawCloudIcon(cx, cy - 1);                    // Cloud, nudged up slightly to leave room for drops
  // Three short slanted rain drops below the cloud
  for (int i = 0; i < 3; i++) {
    int dx = cx - 7 + i * 7;
    display.drawLine(dx, cy + 3, dx - 1, cy + 6, SH110X_WHITE);
  }
}

// Function to route to the correct weather icon drawing function
void drawWeatherIcon(int cx, int cy, const char* type) {
  if (strcmp(type, "Clear") == 0) drawSunIcon(cx, cy, 4); // Sun for clear
  else if (strcmp(type, "Rain") == 0 || strcmp(type, "Drizzle") == 0 || strcmp(type, "Thunderstorm") == 0) drawRainIcon(cx, cy); // Rain cloud
  else drawCloudIcon(cx, cy);                   // Standard cloud for anything else
}

// Function to overlay a low battery warning on the screen
void drawLowBatteryNotice() {
  display.setFont(NULL);                        // Standard font
  display.fillRect(18, 48, 92, 16, SH110X_BLACK); // Clear background area
  display.drawRoundRect(16, 46, 96, 18, 3, SH110X_WHITE); // Draw border
  display.setCursor(28, 49);                    // Cursor for line 1
  display.print("LOW BATTERY!");                // Warning text
  display.setCursor(27, 57);                    // Cursor for line 2
  display.print("Please Charge");               // Instruction text
}

// Function to draw an offline/reconnecting animation page
void drawNoInternetPage() {
  display.setFont(NULL);
  display.setTextSize(1);
  // Draw an antenna icon
  display.drawCircle(64, 24, 3, SH110X_WHITE);
  display.drawCircle(64, 24, 8, SH110X_WHITE);
  display.fillRect(54, 25, 21, 9, SH110X_BLACK);
  display.drawLine(64, 27, 64, 34, SH110X_WHITE);
  display.setCursor(29, 39);
  display.print("Reconnecting");                // Text

  // Draw animated dots
  int activeDots = (millis() / 300) % 4;        // Calculate which dot is active
  for (int i = 0; i < 3; i++) {
    int x = 51 + i * 10;
    if (i < activeDots) display.fillCircle(x, 54, 2, SH110X_WHITE); // Filled dot
    else display.drawCircle(x, 54, 2, SH110X_WHITE);                // Empty dot
  }
}

// ==================================================
// PAGE DRAWING SECTION
// ==================================================
// Functions for rendering the different main UI pages.

// Draws the main Face page (PAGE_EYES)
void drawEmoPage() {
  updateEyePhysics();                           // Calculate new eye positions
  // Draw eyes based on mood and physics state
  if (currentMood == MOOD_DIZZY && isShaking) {
    drawDizzyEye(leftEye);
    drawDizzyEye(rightEye);
  } else if (currentMood == MOOD_ANGRY && isAngry) {
    drawAngryEye(leftEye, true);
    drawAngryEye(rightEye, false);
  } else if (currentMood == MOOD_LOVE) {
    // Eyes themselves become hearts in love mode, instead of normal
    // eyes with a small heart icon floating nearby.
    drawHeartEye(leftEye);
    drawHeartEye(rightEye);
  } else {
    drawNormalEye(leftEye, true);
    drawNormalEye(rightEye, false);
  }

  drawMouth();                                  // Draw the mouth

  // Overlay special status indicators over the face
  if (battery.low && !battery.charging) drawLowBatteryNotice();
  else if (battery.charging) {
    display.setFont(NULL);
    display.setCursor(5, 52);
    display.print("CHG");                       // Charging indicator
  }
}

// Draws the Clock page (PAGE_CLOCK)
void drawClockPage() {
  struct tm t;
  if (!getLocalTime(&t, 50)) {                  // If time isn't set yet
    display.setFont(NULL);
    display.setCursor(38, 30);
    display.print("Syncing...");                // Show syncing message
    return;
  }

  char timeStr[6];
  int h12 = t.tm_hour % 12;                     // Convert to 12h
  if (h12 == 0) h12 = 12;
  snprintf(timeStr, sizeof(timeStr), "%d:%02d", h12, t.tm_min); // Format time

  display.setFont(&FreeSansBold18pt7b);         // Large bold font for time
  display.setTextSize(1);
  int16_t x1, y1;
  uint16_t w, h;
  // Get text bounds to center the time string
  display.getTextBounds(timeStr, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_WIDTH - w) / 2, 34);
  display.print(timeStr);                       // Print large time

  display.setFont(NULL);                        // Standard font for date
  display.setTextSize(1);

  char dayStr[12], dateStr[18];
  strftime(dayStr, sizeof(dayStr), "%A", &t);   // Format day of week (e.g., "Monday")
  strftime(dateStr, sizeof(dateStr), "%d %b", &t);// Format date (e.g., "01 Jan")

  // Center and print day of week
  display.getTextBounds(dayStr, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_WIDTH - w) / 2, 44);
  display.print(dayStr);
  // Center and print date
  display.getTextBounds(dateStr, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_WIDTH - w) / 2, 56);
  display.print(dateStr);
}

// Draws the Weather detail page (PAGE_WEATHER)
void drawWeatherPage() {
  // Show error page if internet or weather data is unavailable
  if (WiFi.status() != WL_CONNECTED || !internetOk || !weatherValid) {
    drawNoInternetPage();
    return;
  }

  int16_t x1, y1;

  // Icon is drawn from one shared center point regardless of condition
  // (sun/cloud/rain), so it always sits in the same place instead of
  // shifting up or down depending on the weather type.
  const int iconCx = SCREEN_WIDTH / 2;
  const int iconCy = 19;
  drawWeatherIcon(iconCx, iconCy, weatherMain);

  int topY = 28;                                // Just below the icon

  // --- Big temperature, with a drawn degree mark (this font has no ° glyph) ---
  display.setFont(&FreeSansBold18pt7b);         // Large font for temperature
  display.setTextSize(1);
  int tempInt = (int)(temperature + 0.5f);      // Round temperature
  char tempNum[6];
  snprintf(tempNum, sizeof(tempNum), "%d", tempInt); // Just the number
  uint16_t numW, numH, cW, cH;
  display.getTextBounds(tempNum, 0, 0, &x1, &y1, &numW, &numH);
  display.getTextBounds("C", 0, 0, &x1, &y1, &cW, &cH);
  const int bigDegreeR = 3;                     // Bigger circle to match the large font
  const int bigGap = 3;                         // Spacing between number / degree mark / C
  int tempTotalW = numW + bigGap + (bigDegreeR * 2) + bigGap + cW;
  int tempStartX = (SCREEN_WIDTH - tempTotalW) / 2;
  // Subtracting y1 (the glyph's top offset from the cursor) places the
  // actual top of the glyph at topY, the same trick used on the battery
  // page — this is what keeps the icon and the number from overlapping
  // no matter how tall this font actually renders.
  display.setCursor(tempStartX, topY - y1);
  display.print(tempNum);
  int tempCircleCx = tempStartX + numW + bigGap + bigDegreeR;
  // Degree mark sits near the top of the number, like a real ° would
  drawDegreeMark(tempCircleCx, topY + bigDegreeR, bigDegreeR);
  display.setCursor(tempCircleCx + bigDegreeR + bigGap, topY - y1);
  display.print("C");
  topY += (int)numH + 1;                        // Advance past temp + small gap

  // --- "Feels like" line, same drawn-degree-mark treatment ---
  display.setFont(NULL);                        // Standard font
  display.setTextSize(1);
  char feelsNum[6];
  snprintf(feelsNum, sizeof(feelsNum), "%d", (int)(feelsLike + 0.5f));
  uint16_t prefixW, prefixH;
  display.getTextBounds("Feels ", 0, 0, &x1, &y1, &prefixW, &prefixH);
  display.getTextBounds(feelsNum, 0, 0, &x1, &y1, &numW, &numH);
  display.getTextBounds("C", 0, 0, &x1, &y1, &cW, &cH);
  const int smallDegreeR = 1;
  const int smallGap = 1;
  int feelsTotalW = prefixW + numW + smallGap + (smallDegreeR * 2) + smallGap + cW;
  int feelsStartX = (SCREEN_WIDTH - feelsTotalW) / 2; // Centered, unlike the old hardcoded x=31
  display.setCursor(feelsStartX, topY - y1);
  display.print("Feels ");
  display.print(feelsNum);
  int feelsCircleCx = feelsStartX + prefixW + numW + smallGap + smallDegreeR;
  drawDegreeMark(feelsCircleCx, topY + smallDegreeR, smallDegreeR);
  display.setCursor(feelsCircleCx + smallDegreeR + smallGap, topY - y1);
  display.print("C");
}

// Draws the detailed Battery status page (PAGE_BATTERY)
// Lines are stacked dynamically from each font's *measured* height (via
// getTextBounds) rather than hardcoded Y coordinates. The old fixed
// coordinates assumed the big 18pt percentage glyph was shorter than it
// actually renders, so it visually overlapped the "BATTERY" title above
// it. Computing each line's top from the previous line's real height
// guarantees consistent spacing no matter which font ends up in use.
void drawBatteryPage() {
  int16_t x1, y1;
  uint16_t w, h;
  int topY = 11;                                // Start just below the status bar

  // --- Title "BATTERY" ---
  display.setFont(NULL);                        // Standard font
  display.setTextSize(1);
  display.getTextBounds("BATTERY", 0, 0, &x1, &y1, &w, &h);
  // getTextBounds' y1 is the offset from the cursor to the glyph's top edge
  // (negative for fonts drawn above the cursor baseline), so subtracting it
  // places the actual top of the glyph at topY.
  display.setCursor((SCREEN_WIDTH - w) / 2, topY - y1);
  display.print("BATTERY");
  topY += h + 3;                                // Advance past title + small gap

  // --- Big percentage ---
  char pct[8];
  snprintf(pct, sizeof(pct), "%d%%", battery.percent); // Format percentage string

  display.setFont(&FreeSansBold18pt7b);         // Large font for percentage
  display.setTextSize(1);
  display.getTextBounds(pct, 0, 0, &x1, &y1, &w, &h);
  // Scale down font if percentage text (like "100%") is too wide for screen
  if (w > 100) {
    display.setFont(&FreeSansBold9pt7b);        // Medium font
    display.getTextBounds(pct, 0, 0, &x1, &y1, &w, &h);
  }
  display.setCursor((SCREEN_WIDTH - w) / 2, topY - y1);
  display.print(pct);                           // Print large percentage
  topY += h + 4;                                // Advance past percentage + gap

  // --- Status line (charging / voltage + health) ---
  display.setFont(NULL);                        // Standard font for details
  display.setTextSize(1);
  char statusLine[22];
  if (battery.charging) snprintf(statusLine, sizeof(statusLine), "Charging...");
  else snprintf(statusLine, sizeof(statusLine), "%.2fV %s", battery.voltage, batteryHealthText());
  display.getTextBounds(statusLine, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_WIDTH - w) / 2, topY - y1);
  display.print(statusLine);
  topY += h + 3;                                // Advance past status line + gap

  // --- Detail line (calibration + sleep mode) ---
  char detailLine[22];
  snprintf(detailLine, sizeof(detailLine), "%s  Sleep %s", batteryCalibrationText(), sleepModeEnabled ? "ON" : "OFF");
  display.getTextBounds(detailLine, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_WIDTH - w) / 2, topY - y1);
  display.print(detailLine);
}

// ==================================================
// BOOT / SLEEP / MOOD SECTION
// ==================================================
// Startup animations, sleep transitions, and mood evaluation.

// Helper to draw eyes opening during boot animation
void drawBootEyes(int openness) {
  display.clearDisplay();                       // Clear display
  // Draw white rectangles acting as eyes, height controlled by 'openness'
  display.fillRoundRect(30, 22 + (32 - openness) / 2, 28, openness, 7, SH110X_WHITE);
  display.fillRoundRect(70, 22 + (32 - openness) / 2, 28, openness, 7, SH110X_WHITE);
  // Draw pupils only if eyes are sufficiently open
  if (openness > 12) {
    display.fillCircle(44, 38, 5, SH110X_BLACK);
    display.fillCircle(84, 38, 5, SH110X_BLACK);
  }
  display.display();                            // Push to OLED
}

// Sequence to play the startup animation
void playBootAnimation() {
  display.setTextColor(SH110X_WHITE);
  display.setFont(NULL);
  display.clearDisplay();
  display.setCursor(38, 28);
  display.print("Power On");                    // Initial text
  display.display();
  delay(700);

  // Animate eyes opening slowly
  for (int h = 2; h <= 32; h += 3) {
    drawBootEyes(h);
    delay(35);
  }
  delay(250);
  drawBootEyes(3);                              // Quick blink closed
  delay(120);
  drawBootEyes(32);                             // Eyes back open
  delay(350);

  display.clearDisplay();
  display.setCursor(30, 25);
  display.print("Hello Soham");                 // Personalized greeting
  display.setCursor(51, 39);
  display.print("\\o/");                        // ASCII art arms up
  display.display();
  delay(1200);                                  // Hold greeting
}

// Sequence to display initialization status screens
void showBootStatus(const char* line) {
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.setFont(NULL);
  display.setTextSize(2);                       // Large text for title
  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds("PENGU", 0, 0, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_WIDTH - w) / 2, 18);
  display.print("PENGU");                       // Robot name title

  display.setTextSize(1);                       // Small text for subtitle
  display.getTextBounds("Initializing...", 0, 0, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_WIDTH - w) / 2, 38);
  display.print("Initializing...");

  display.setFont(NULL);
  display.setTextSize(1);
  display.setCursor(2, 56);
  display.print(line);                          // Print the current status step (e.g. "WiFi...")

  // Animate a loading bar
  for (int activeDots = 0; activeDots < 3; activeDots++) {
    display.fillRect(50, 47, 30, 7, SH110X_BLACK); // Clear dot area
    for (int i = 0; i < 3; i++) {               // Draw 3 dots
      int dotX = 55 + i * 9;
      if (i <= activeDots) display.fillCircle(dotX, 50, 2, SH110X_WHITE); // Fill up to active
      else display.drawCircle(dotX, 50, 2, SH110X_WHITE);                 // Outline for rest
    }
    display.display();                          // Update display
    delay(120);
  }
}

// Function to test if MPU6050 is responding on I2C
bool checkMPU6050Connection() {
  Wire.beginTransmission(0x68);                 // MPU6050 I2C address
  return Wire.endTransmission() == 0;           // Returns true if ACK received (0 error)
}

// Function to display the MPU sensor test result
void showMPUStatus(bool connected) {
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.setFont(NULL);
  display.setCursor(16, 18);
  display.print("Checking MPU6050...");
  display.setCursor(25, 38);
  if (connected) {
    display.print("Connected");                 // Success message
    // Draw checkmark
    display.drawLine(80, 38, 85, 44, SH110X_WHITE);
    display.drawLine(85, 44, 96, 28, SH110X_WHITE);
  } else {
    display.print("MPU6050 Error!");            // Failure message
  }
  display.display();
  delay(900);                                   // Hold message
}

// Function to prepare and enter deep sleep mode to save battery
void enterDeepSleep(const char* line1, const char* line2) {
  int16_t x1, y1;
  uint16_t w, h;

  // Abort sleep if disabled globally or by user toggle
  if (!ENABLE_DEEP_SLEEP || !sleepModeEnabled) {
    display.clearDisplay();
    display.setFont(NULL);
    display.setTextSize(1);
    display.setTextColor(SH110X_WHITE);
    // Show disabled message
    display.getTextBounds("Sleep Disabled", 0, 0, &x1, &y1, &w, &h);
    display.setCursor((SCREEN_WIDTH - w) / 2, 25);
    display.print("Sleep Disabled");
    display.getTextBounds("Debug mode ON", 0, 0, &x1, &y1, &w, &h);
    display.setCursor((SCREEN_WIDTH - w) / 2, 40);
    display.print("Debug mode ON");
    display.display();
    delay(900);
    markActivity();                             // Reset inactivity timer so it doesn't immediately try again
    return;
  }

  // Show sleep goodbye message
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.setFont(NULL);
  display.setTextSize(1);
  display.getTextBounds(line1, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((SCREEN_WIDTH - w) / 2, 25);
  display.print(line1);
  if (line2 && line2[0]) {
    display.getTextBounds(line2, 0, 0, &x1, &y1, &w, &h);
    display.setCursor((SCREEN_WIDTH - w) / 2, 40);
    display.print(line2);
  }
  display.display();
  delay(1200);                                  // Hold goodbye message

  // Wait for user to release touch button before sleeping, to prevent immediate wake
  unsigned long waitStart = millis();
  while (readTouchActive() && millis() - waitStart < 2000) delay(20);

  // Turn off display entirely
  display.clearDisplay();
  display.display();
  setMPU6050Sleep(true);                        // Put MPU sensor to sleep
  display.oled_command(SH110X_DISPLAYOFF);      // Send hardware OFF command to OLED

  // Configure ESP32 to wake up on touch pin interaction
#if defined(CONFIG_IDF_TARGET_ESP32C3) && CONFIG_IDF_TARGET_ESP32C3
  // ESP32-C3 specific wake config
  esp_deep_sleep_enable_gpio_wakeup(1ULL << TOUCH_PIN,
    TOUCH_ACTIVE_HIGH ? ESP_GPIO_WAKEUP_GPIO_HIGH : ESP_GPIO_WAKEUP_GPIO_LOW);
#else
  // Standard ESP32 wake config
  esp_sleep_enable_ext0_wakeup((gpio_num_t)TOUCH_PIN, TOUCH_ACTIVE_HIGH ? 1 : 0);
#endif
  esp_deep_sleep_start();                       // Execute deep sleep (code stops here until wake)
}

// Function to force sleep if battery is dangerously low
void showCriticalBatteryAndSleep() {
  if (ENABLE_DEEP_SLEEP && sleepModeEnabled) {
    enterDeepSleep("Good Night", "Sleeping..."); // Sleep to prevent battery damage
  }
}

// Logic engine that decides the robot's current mood based on priorities
void updateMoodEngine() {
  if (isShaking) currentMood = MOOD_DIZZY;      // Highest priority: physical shaking
  else if (isAngry) currentMood = MOOD_ANGRY;   // High priority: aftermath of shaking
  else if (battery.charging) currentMood = MOOD_RELAXED; // High priority: charging feels good
  else if (battery.low || isNightTime()) currentMood = MOOD_SLEEPY; // Medium priority: low power or nighttime
  else if (manualMood >= 0) currentMood = manualMood; // User selected mood overrides automatic weather mood
  else currentMood = weatherMood;               // Lowest priority: mood based on weather
}

// ==================================================
// SETUP SECTION
// ==================================================
// Arduino setup() function, runs once on boot.
void setup() {
  Serial.begin(115200);                         // Start serial monitor for debugging
  setCpuFrequencyMhz(80);                       // Underclock CPU to 80MHz to save power
  delay(300);                                   // Brief delay to let power stabilize

  Wire.begin(SDA_PIN, SCL_PIN);                 // Initialize I2C bus for display and MPU
  pinMode(TOUCH_PIN, INPUT);                    // Configure touch pin
  // Configure charging pin with pullup if active low
  if (ENABLE_CHARGING_PIN && CHARGING_PIN >= 0) pinMode(CHARGING_PIN, CHARGING_ACTIVE_LOW ? INPUT_PULLUP : INPUT);
  if (ENABLE_BATTERY_MONITOR) {
    analogReadResolution(12);                   // Set ADC to 12-bit (0-4095)
    analogSetPinAttenuation(BATTERY_ADC_PIN, ADC_11db); // Set ADC attenuation for up to 3.3V range
  }

  display.begin(0x3C, true);                    // Initialize OLED at address 0x3C
  display.setTextColor(SH110X_WHITE);           // Default color
  display.clearDisplay();                       // Clear buffer
  setDisplayContrast(0xCF);                     // Set default contrast (brightness)

  showBootStatus("Sensors...");                 // Show sensor init status
  updateBattery(true);                          // Force an initial battery reading
  mpuConnected = checkMPU6050Connection();      // Verify MPU is wired correctly
  showMPUStatus(mpuConnected);                  // Show result on screen
  if (mpuConnected) {
    mpu6050.begin();                            // Initialize MPU library
    setMPU6050Sleep(false);                     // Wake up MPU
    calibrateMPU6050();                         // Calculate zero offsets
  }

  // Initialize eye objects with starting positions
  leftEye.init(FACE_CENTER_X - EYE_SPACING - EYE_SIZE / 2, EYE_Y - EYE_SIZE / 2, EYE_SIZE, EYE_SIZE);
  rightEye.init(FACE_CENTER_X + EYE_SPACING - EYE_SIZE / 2, EYE_Y - EYE_SIZE / 2, EYE_SIZE, EYE_SIZE);

  showBootStatus("WiFi...");                    // Show WiFi init status

  // ── Start WiFi and record the search-start time ──
  // We no longer block here for 15 seconds. Instead we attempt a quick
  // 8-second connect during boot, then let maintainWiFi() handle retries
  // in the background for up to 5 minutes.
  wifiSearchStart = millis();                   // Start the 5-minute search window
  WiFi.mode(WIFI_STA);                          // Station mode (connect to router, not AP)
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);         // Begin connection attempt

  // Short boot-time wait: give WiFi ~8 seconds to connect on first try
  unsigned long wifiBootWait = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - wifiBootWait < 8000) {
    delay(400);
    display.print(".");                         // Animated dots while waiting
    display.display();
  }

  // If connected during boot, fetch time and weather immediately
  if (WiFi.status() == WL_CONNECTED) {
    wifiSearchActive = false;                   // Connected, no more searching needed
    syncTimeIfNeeded(true);                     // Force NTP clock sync
    showBootStatus("Weather...");               // Show weather fetch status on screen
    getWeather();                               // Fetch initial weather data
    lastWeatherUpdate = weatherValid ? millis() : 0; // Mark update time if successful
  }
  // If NOT connected after 8s, wifiSearchActive stays true and
  // maintainWiFi() in loop() will keep trying for up to 5 minutes.

  showBootStatus("Ready!");                     // Boot complete
  delay(700);
  markActivity();                               // Reset inactivity timer
}

// ==================================================
// LOOP SECTION
// ==================================================
// Arduino loop() function, runs repeatedly.
void loop() {
  handleTouch();                                // Check and process touch inputs
  updateBattery();                              // Read and process battery voltage
  updateMotion();                               // Read and process accelerometer data
  maintainWiFi();                               // Handle background WiFi (5-min search window)
  syncTimeIfNeeded(false);                      // Periodic NTP time synchronization check
  updatePixelShift();                           // Perform OLED burn-in protection shift

  // ── If WiFi just connected for the first time, immediately fetch time & weather ──
  // This handles the case where WiFi connects AFTER boot (background reconnect)
  if (wifiJustConnected) {
    wifiJustConnected = false;                  // Clear the one-shot flag
    syncTimeIfNeeded(true);                     // Force immediate NTP time sync
    if (!weatherValid) {                        // Fetch weather if we don't have it yet
      getWeather();
      lastWeatherUpdate = millis();
    }
  }

  // Force sleep if battery is dangerously empty
  if (ENABLE_DEEP_SLEEP && battery.critical) showCriticalBatteryAndSleep();

  // Screen dimming logic for power saving
  bool idlePowerSave = millis() - lastActivityTime > IDLE_POWER_SAVE_TIME; // True if inactive
  if (battery.low) setDisplayContrast(0x25);    // Very dim if battery is low
  else if (idlePowerSave) setDisplayContrast(0x55); // Dim if idle
  else setDisplayContrast(0xCF);                // Normal brightness otherwise

  // Determine if it's time to fetch new weather data
  bool weatherDue = weatherValid
    ? (millis() - lastWeatherUpdate > WEATHER_UPDATE_INTERVAL) // Normal interval if we have data
    : (lastWeatherUpdate == 0 || millis() - lastWeatherUpdate > 30000UL); // 30s retry if previous failed
  // Execute fetch if connected and due
  if (WiFi.status() == WL_CONNECTED && weatherDue) {
    getWeather();
    lastWeatherUpdate = millis();               // Update timestamp
  }

  updateMoodEngine();                           // Recalculate current mood state

  // Auto-sleep check based on inactivity time
  if (ENABLE_DEEP_SLEEP && millis() - lastActivityTime > INACTIVITY_SLEEP_TIME && !battery.charging) {
    enterDeepSleep("Good Night", "Sleeping...");// Go to sleep
  }

  display.clearDisplay();                       // Clear screen buffer for new frame
  drawStatusBar();                              // Always draw top status bar

  // Route to the correct drawing function based on the active page
  if (currentPage == PAGE_EYES) drawEmoPage();
  else if (currentPage == PAGE_CLOCK) drawClockPage();
  else if (currentPage == PAGE_WEATHER) drawWeatherPage();
  else if (currentPage == PAGE_BATTERY) drawBatteryPage();

  display.display();                            // Send buffer to OLED hardware

  // Variable frame delay to save power: slower framerate on low battery or idle.
  // Previously this was a single blocking delay(), which meant handleTouch()
  // wasn't called at all while it ran (up to 120ms). A quick double-tap could
  // have its second press-and-release happen entirely inside that window and
  // never get sampled, registering as a single tap instead. Polling touch
  // every ~5ms during the same window keeps overall frame pacing the same
  // while catching fast taps reliably.
  unsigned long frameDelay = battery.low ? 120 : (idlePowerSave ? 70 : 20);
  unsigned long frameStart = millis();
  while (millis() - frameStart < frameDelay) {
    handleTouch();                              // Keep sampling touch during the pacing delay
    delay(5);
  }
}
