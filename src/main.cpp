/**
 * A weather forecast display system
 * using the Elecrow CrowPanel ESP32 E-Paper HMI 5.79-inch Display.
 *
 * Two display modes (toggled by pressing the side button):
 *   - HOURLY : current conditions + 4 forecasts at 3-hour steps
 *              (wakes at the top of each hour)
 *   - DAILY  : 5-day forecast (today + 4 following days) with high/low
 *              temperatures, rain probability and sunrise/sunset
 *              (wakes every INTERVAL_IN_MINUTES minutes)
 *
 * The weather forecast data is obtained using the OpenWeatherMap API.
 */

#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include "EPD.h"
#include "icons.h"
#include "config.h"
#include "../test/testdata.h" // data for offline test
#include <map>

//=============================================================================
// RTC-retained State  (survives deep sleep)
//=============================================================================

/**
 * Display mode enumeration
 * Stored in RTC RAM so it persists across deep-sleep cycles.
 */
enum DisplayMode : uint8_t {
  MODE_HOURLY = 0,  // Current + 3-hour-step hourly forecast
  MODE_DAILY  = 1   // 5-day daily forecast
};

RTC_DATA_ATTR DisplayMode currentMode = MODE_HOURLY;  ///< Active display mode

//=============================================================================
// Hardware Configuration
//=============================================================================

/** GPIO pin connected to the side button (active-low, use INPUT_PULLUP). */
const int SIDE_BUTTON_PIN = 2;  // Adjust to the actual GPIO on your board

//=============================================================================
// Constants
//=============================================================================

// Test Settings
const bool TEST_MODE = false;      // Test mode (uses test data instead of the API when set to true)

// Display Settings
const int FORECAST_COUNT = 5;      // Number of forecast periods to display

// E-Paper Settings
const int EPD_BUFFER_SIZE = 27200; // Size of E-Paper display buffer

//=============================================================================
// Type Definitions
//=============================================================================

/**
 * Weather icon enumeration
 * Maps to indices in the Weather_Num array in icons.h
 */
enum WeatherIconNumber {
  ICON_CLEAR_DAY = 0,
  ICON_CLEAR_NIGHT = 1,
  ICON_CLOUDS = 2,
  ICON_RAIN = 3,
  ICON_THUNDERSTORM = 4,
  ICON_SNOW = 5,
  ICON_MIST = 6
};

/**
 * Forecast information structure
 * Stores weather forecast data for a specific time period.
 * The `label` field holds "H:MM" in hourly mode and "Mon 12/15" in daily mode.
 */
struct ForecastInfo {
  String label;           // "HH:MM" in hourly mode, "Mon 12/15" in daily mode
  int iconNumber;         // Weather icon number
  float temperature;      // Temperature (C or F depending on TEMPERATURE_UNIT)
  float temperatureMin;   // Daily minimum temperature (daily mode only)
  float pop;              // Probability of precipitation (0.0 - 1.0)
  String sunrise;         // "HH:MM" local time (daily mode only)
  String sunset;          // "HH:MM" local time (daily mode only)
};

//=============================================================================
// Global Constants
//=============================================================================

/**
 * Weather mapping table
 * Maps OpenWeatherMap icon codes to our icon enumeration
 */
std::map<String, WeatherIconNumber> WEATHER_MAPPINGS = {
  {"01d", ICON_CLEAR_DAY},
  {"01n", ICON_CLEAR_NIGHT},
  {"02d", ICON_CLOUDS},
  {"02n", ICON_CLOUDS},
  {"03d", ICON_CLOUDS},
  {"03n", ICON_CLOUDS},
  {"04d", ICON_CLOUDS},
  {"04n", ICON_CLOUDS},
  {"09d", ICON_RAIN},
  {"09n", ICON_RAIN},
  {"10d", ICON_RAIN},
  {"10n", ICON_RAIN},
  {"11d", ICON_THUNDERSTORM},
  {"11n", ICON_THUNDERSTORM},
  {"13d", ICON_SNOW},
  {"13n", ICON_SNOW},
  {"50d", ICON_MIST},
  {"50n", ICON_MIST}
};

//=============================================================================
// Global Variables
//=============================================================================

// E-Paper Display Buffer
uint8_t ImageBW[EPD_BUFFER_SIZE];

// API Related Variables
String jsonBuffer;
int httpResponseCode = 0;

// Array to Store Forecast Data
ForecastInfo forecasts[FORECAST_COUNT];


//=============================================================================
// Deep-sleep Functions
//=============================================================================

/**
 * Returns the number of microseconds until the top of the next full hour.
 * Used in hourly mode so the display refreshes right at the hour mark.
 */
uint64_t microsecondsUntilNextHour() {
  // Use getLocalTime instead of time() — on ESP32, time() can remain 0
  // even after SNTP has synced, while getLocalTime always reflects the
  // SNTP-updated clock. configTime(0,0,...) gives us UTC; apply the
  // timezone offset manually to get local min/sec.
  struct tm utcTm;
  if (!getLocalTime(&utcTm, 5000)) {
    Serial.println("microsecondsUntilNextHour: clock not ready, defaulting to 60 min");
    return 3600ULL * 1000000ULL;
  }

  // Convert UTC time-of-day to local time-of-day (no mktime needed, so this
  // also works when the TZ environment is not set).
  int64_t localSeconds = (int64_t)utcTm.tm_hour * 3600 +
                         utcTm.tm_min * 60 + utcTm.tm_sec +
                         (int64_t)TIMEZONE_OFFSET * 3600;
  localSeconds %= 24 * 3600;
  if (localSeconds < 0) localSeconds += 24 * 3600;

  int secsUntilHour = 3600 - (int)(localSeconds % 3600);
  if (secsUntilHour <= 0) secsUntilHour = 3600;

  Serial.print("Seconds until next hour: ");
  Serial.println(secsUntilHour);
  return (uint64_t)secsUntilHour * 1000000ULL;
}

/**
 * Function to Enter Deep-Sleep Mode
 *
 * Always enables EXT0 wakeup on SIDE_BUTTON_PIN (active-low) so the user
 * can switch display modes by pressing the side button at any time.
 *
 * In hourly mode the timer wakes the board at the top of the next hour.
 * In daily mode the timer uses the configured INTERVAL_IN_MINUTES.
 *
 * @param wakeup true if a timer wakeup should also be scheduled
 */
void enterDeepSleep(bool wakeup) {
  Serial.println("Entering Deep-sleep mode.");
  Serial.flush();

  // Put EPD in Sleep Mode Before Entering Deep-Sleep Mode
  EPD_DeepSleep();

  delay(4000);

  // EXT0 wakeup is level-triggered: if the button is still held down the
  // board would immediately wake up again. Wait (briefly) for the release.
  const unsigned long buttonReleaseTimeoutMs = 10000;
  unsigned long waitStart = millis();
  while (digitalRead(SIDE_BUTTON_PIN) == LOW &&
         millis() - waitStart < buttonReleaseTimeoutMs) {
    delay(50);
  }

  // Always enable wakeup on the side button (falling edge = button press)
  esp_sleep_enable_ext0_wakeup((gpio_num_t)SIDE_BUTTON_PIN, 0);

  if (wakeup) {
    uint64_t sleepUs;
    if (currentMode == MODE_HOURLY) {
      sleepUs = microsecondsUntilNextHour();
      Serial.print("Hourly mode: sleeping for ");
      Serial.print((unsigned long)(sleepUs / 1000000ULL));
      Serial.println(" seconds until next hour.");
    } else {
      sleepUs = (uint64_t)INTERVAL_IN_MINUTES * 60ULL * 1000000ULL;
      Serial.print("Daily mode: sleeping for ");
      Serial.print(INTERVAL_IN_MINUTES);
      Serial.println(" minutes.");
    }
    esp_sleep_enable_timer_wakeup(sleepUs);
  }

  esp_deep_sleep_start();
}

//=============================================================================
// Display Functions
//=============================================================================

// Display geometry
const int COLUMN_WIDTH = 158;        // Hourly view: width of one forecast column
const int HOURLY_ICON_SIZE = 128;    // Hourly view: weather icon size
const int DAILY_ROW_HEIGHT = 54;     // Daily view: height of one day row
const int DAILY_ICON_SIZE = 48;      // Daily view: weather icon size
const int TEMP_FONT_SIZE = 36;       // Font size used for temperatures

/**
 * Draws a temperature as "<value>°<unit>" and returns the drawn width.
 * The degree symbol is not part of the bitmap fonts, so it is drawn as
 * two small circles between the value and the unit letter.
 *
 * @param x          Left x coordinate
 * @param y          Top y coordinate
 * @param temperature Temperature value
 * @param fontSize   Bitmap font size (e.g. 24, 36, 44)
 * @return Width of the drawn text in pixels
 */
int drawTemperature(int x, int y, float temperature, int fontSize) {
  char value[8];
  snprintf(value, sizeof(value), "%d", (int)round(temperature));

  int advance  = fontSize / 2;
  int valueWidth = (int)strlen(value) * advance;

  EPD_ShowString(x, y, value, fontSize, BLACK);

  int circleX = x + valueWidth + 5;
  int circleY = y + fontSize / 3;
  EPD_DrawCircle(circleX, circleY, 2, BLACK, false);
  EPD_DrawCircle(circleX, circleY, 3, BLACK, false);

  EPD_ShowString(circleX + 8, y, TEMPERATURE_UNIT == 0 ? "C" : "F", fontSize, BLACK);

  return valueWidth + 8 + advance;
}

/**
 * Draws a temperature centered inside a column of the hourly view.
 */
void drawTemperatureCentered(int columnX, int columnWidth, int y, float temperature) {
  char value[8];
  snprintf(value, sizeof(value), "%d", (int)round(temperature));

  int advance = TEMP_FONT_SIZE / 2;
  int groupWidth = (int)strlen(value) * advance + 8 + advance;
  int x = columnX + (columnWidth - groupWidth) / 2;

  drawTemperature(x, y, temperature, TEMP_FONT_SIZE);
}

/**
 * Renders the hourly view: five columns with time, icon, temperature and
 * probability of precipitation.  The first column shows current conditions.
 */
void displayHourlyForecast() {
  char buffer[16];

  for (int i = 0; i < FORECAST_COUNT; i++) {
    if (forecasts[i].label.length() == 0) continue;

    int baseX = COLUMN_WIDTH * i;

    // Time label, centered at the top of the column
    snprintf(buffer, sizeof(buffer), "%s", forecasts[i].label.c_str());
    int labelWidth = (int)strlen(buffer) * (44 / 2);
    EPD_ShowString(baseX + (COLUMN_WIDTH - labelWidth) / 2, 18, buffer, 44, BLACK);

    // Weather icon, centered in the column
    EPD_ShowPicture(baseX + (COLUMN_WIDTH - HOURLY_ICON_SIZE) / 2, 60,
                    HOURLY_ICON_SIZE, HOURLY_ICON_SIZE,
                    Weather_Num[forecasts[i].iconNumber], WHITE);

    // Temperature
    drawTemperatureCentered(baseX, COLUMN_WIDTH, 190, forecasts[i].temperature);

    // Probability of precipitation (not provided for current conditions)
    if (i > 0) {
      snprintf(buffer, sizeof(buffer), "%d%%", (int)round(100 * forecasts[i].pop));
      int popWidth = (int)strlen(buffer) * (TEMP_FONT_SIZE / 2);
      EPD_ShowString(baseX + (COLUMN_WIDTH - popWidth) / 2, 225, buffer,
                     TEMP_FONT_SIZE, BLACK);
    }
  }

  // Column separators
  for (int i = 1; i < FORECAST_COUNT; i++) {
    EPD_DrawLine(2 + COLUMN_WIDTH * i, 0, 2 + COLUMN_WIDTH * i, EPD_H - 1, BLACK);
  }
}

/**
 * Renders the daily view: one row per day with weekday/date, icon,
 * high/low temperature, rain probability and sunrise/sunset times.
 */
void displayDailyForecast() {
  char buffer[24];

  for (int i = 0; i < FORECAST_COUNT; i++) {
    int y = i * DAILY_ROW_HEIGHT + 1;

    // Row separator
    if (i > 0) {
      // 8 px margin on both sides (visible width is 792 px, not EPD_W)
      EPD_DrawLine(8, i * DAILY_ROW_HEIGHT, 783, i * DAILY_ROW_HEIGHT, BLACK);
    }

    if (forecasts[i].label.length() == 0) continue;

    // Weekday and date, e.g. "Mon 12/15"
    EPD_ShowString(14, y + 2, forecasts[i].label.c_str(), 36, BLACK);

    // Weather icon
    EPD_ShowPictureScaled(190, y + 3, DAILY_ICON_SIZE, DAILY_ICON_SIZE,
                          Weather_Num[forecasts[i].iconNumber], 128, 128, WHITE);

    // High / low temperature
    snprintf(buffer, sizeof(buffer), "%d/%d", (int)round(forecasts[i].temperature),
             (int)round(forecasts[i].temperatureMin));
    EPD_ShowString(252, y + 2, buffer, 36, BLACK);

    int tempWidth = (int)strlen(buffer) * (36 / 2);
    int circleX = 252 + tempWidth + 5;
    EPD_DrawCircle(circleX, y + 14, 2, BLACK, false);
    EPD_DrawCircle(circleX, y + 14, 3, BLACK, false);
    EPD_ShowString(circleX + 8, y + 2, TEMPERATURE_UNIT == 0 ? "C" : "F", 36, BLACK);

    // Probability of precipitation
    snprintf(buffer, sizeof(buffer), "%d%%", (int)round(100 * forecasts[i].pop));
    EPD_ShowString(440, y + 2, buffer, 36, BLACK);

    // Sunrise / sunset
    snprintf(buffer, sizeof(buffer), "Sunrise %s", forecasts[i].sunrise.c_str());
    EPD_ShowString(252, y + 29, buffer, 24, BLACK);
    snprintf(buffer, sizeof(buffer), "Sunset %s", forecasts[i].sunset.c_str());
    EPD_ShowString(480, y + 29, buffer, 24, BLACK);
  }
}

/**
 * Displays weather forecast on the E-Paper display.
 * Dispatches to the hourly or daily layout depending on the active mode.
 */
void displayWeatherForecast()
{
  // Initialize Display
  Paint_NewImage(ImageBW, EPD_W, EPD_H, Rotation, WHITE);
  Paint_Clear(WHITE);
  EPD_FastMode1Init();
  EPD_Display_Clear();
  EPD_Update();
  EPD_Clear_R26A6H();

  if (currentMode == MODE_HOURLY) {
    displayHourlyForecast();
  } else {
    displayDailyForecast();
  }

  // Update Display
  EPD_Display(ImageBW);
  EPD_PartUpdate();

  Serial.print("Weather forecast displayed successfully (mode: ");
  Serial.println(currentMode == MODE_HOURLY ? "HOURLY)" : "DAILY)");
}

/**
 * Displays an error message on the E-Paper display
 * 
 * @param message Error message to display
 */
void displayErrorMessage(const char* message) {
  Serial.print("ERROR: ");
  Serial.println(message);

  // Initialize Display
  Paint_NewImage(ImageBW, EPD_W, EPD_H, Rotation, WHITE);
  Paint_Clear(WHITE);
  EPD_FastMode1Init();
  EPD_Display_Clear();
  EPD_Update();
  EPD_Clear_R26A6H();

  // Display Error Message
  EPD_ShowString(30, 30, "ERROR:", 24, BLACK);
  
  // Process to add line breaks every 56 characters
  const int maxCharsPerLine = 56;
  const int lineHeight = 30;
  int currentLine = 0;
  int messageLength = strlen(message);
  int startPos = 0;
  
  while (startPos < messageLength) {
    char lineBuffer[maxCharsPerLine + 1];
    int charsToDisplay = messageLength - startPos;
    
    // Determine the number of characters to display in this line (maximum 56)
    if (charsToDisplay > maxCharsPerLine) {
      charsToDisplay = maxCharsPerLine;
    }
    
    // Copy the line text to buffer
    strncpy(lineBuffer, message + startPos, charsToDisplay);
    lineBuffer[charsToDisplay] = '\0'; // Add null terminator
    
    // Display the current line
    EPD_ShowString(60, 70 + (lineHeight * currentLine), lineBuffer, 24, BLACK);
    
    // Prepare for the next line
    startPos += charsToDisplay;
    currentLine++;
  }

  // Update Display
  EPD_Display(ImageBW);
  EPD_PartUpdate();
}

//=============================================================================
// Network Functions
//=============================================================================

/**
 * Connects to WiFi network using credentials from config.h
 * 
 * @return true if connection successful, false if failed
 */
bool connectToWiFi() {
  Serial.print("Connecting to WiFi network: ");
  Serial.println(WIFI_SSID);
  
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  
  // Connection Timeout (10 seconds)
  const int wifiTimeoutMs = 10000;
  const int delayMs = 500;
  int attempts = wifiTimeoutMs / delayMs;
  
  // Wait until Connection is Complete
  while (WiFi.status() != WL_CONNECTED && attempts > 0) {
    delay(delayMs);
    Serial.print(".");
    attempts--;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("");
    Serial.print("Connected to WiFi with IP Address: ");
    Serial.println(WiFi.localIP());

    // Synchronize system clock via NTP.
    // Use UTC (offset=0) so time() returns a clean Unix timestamp.
    // Timezone offset is applied manually wherever local time is needed.
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
    Serial.print("Waiting for NTP sync");
    struct tm ntpTime;
    bool synced = false;
    for (int i = 0; i < 40; i++) {   // up to 20 seconds
      delay(500);
      Serial.print(".");
      if (getLocalTime(&ntpTime, 0) && ntpTime.tm_year > 100) {
        synced = true;
        break;
      }
    }
    Serial.println(synced ? " synced." : " timed out!");
    if (synced) {
      Serial.print("UTC time: ");
      Serial.print(ntpTime.tm_hour); Serial.print(":");
      Serial.println(ntpTime.tm_min);
    }

    return true;
  } else {
    Serial.println("");
    Serial.println("Failed to connect to WiFi");
    return false;
  }
}

/**
 * Disconnects from WiFi to save power
 */
void disconnectWiFi() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  Serial.println("WiFi disconnected for power saving");
}

/**
 * Sends an HTTP GET request to the specified URL
 * 
 * @param url URL to send the request to
 * @return Response content as String
 */
String httpGETRequest(const char* url) {
  WiFiClient client;
  HTTPClient http;

  // Initialize HTTP Client and Specify Server URL
  http.begin(client, url);

  // Set HTTP Request Timeout
  const int httpTimeoutMs = 20000; // HTTP request timeout in milliseconds
  http.setTimeout(httpTimeoutMs);

  Serial.print("Sending HTTP GET request to: ");
  Serial.println(url);

  // Send HTTP GET Request
  httpResponseCode = http.GET();

  // Initialize Response Content
  String payload = "{}";

  // Check Response Code and Process Response Content
  if (httpResponseCode > 0) {
    Serial.print("HTTP Response code: ");
    Serial.println(httpResponseCode);
    
    if (httpResponseCode == HTTP_CODE_OK) {
      // Copy Response to Buffer
      payload = http.getString();
    } else {
      Serial.println("Request failed with non-200 status code");
    }
  } else {
    Serial.print("HTTP Request failed, error code: ");
    Serial.println(httpResponseCode);
  }
  
  // Release HTTP Client Resources
  http.end();
  
  return payload;
}

//=============================================================================
// Weather Forecast Data Processing Functions
//=============================================================================

/**
 * Maps OpenWeatherMap icon code to our internal icon number
 * 
 * @param OpenWeatherMapIcon OpenWeatherMap icon code (e.g., "01d")
 * @return Corresponding internal icon number
 */
int getWeatherIconNum(String OpenWeatherMapIcon) {
  // Search for a Match from the Mapping Table
  if (WEATHER_MAPPINGS.find(OpenWeatherMapIcon) != WEATHER_MAPPINGS.end()) {
    return WEATHER_MAPPINGS[OpenWeatherMapIcon];
  }
  
  // Default is Cloudy if no match found
  Serial.println("Warning: No icon match found for " + OpenWeatherMapIcon + ", using default");
  return ICON_CLOUDS;
}

/** Weekday abbreviations indexed by tm_wday (0 = Sunday). */
const char* const WEEKDAY_NAMES[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

/**
 * Converts a UTC Unix timestamp to local broken-down time.
 * The API returns UTC; TIMEZONE_OFFSET is applied manually.
 */
struct tm toLocalTime(long unixTime) {
  time_t localTime = (time_t)unixTime + (time_t)TIMEZONE_OFFSET * 3600;
  struct tm result;
  gmtime_r(&localTime, &result);
  return result;
}

/**
 * Formats a UTC Unix timestamp as local "HH:MM".
 */
void formatClock(char* out, size_t size, long unixTime) {
  struct tm timeinfo = toLocalTime(unixTime);
  snprintf(out, size, "%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min);
}

/**
 * Stores hourly weather information in the forecast array.
 * The label is formatted as "H:MM" local time.
 *
 * @param index      Index in the forecast array
 * @param unixTime   Unix timestamp (UTC)
 * @param iconCode   OpenWeatherMap icon code
 * @param temperature Temperature
 * @param pop        Probability of precipitation (0.0 - 1.0)
 */
void storeHourlyInfo(int index, long unixTime, const String& iconCode,
                     float temperature, float pop) {
  if (index < 0 || index >= FORECAST_COUNT) {
    displayErrorMessage("Invalid forecast index");
    enterDeepSleep(true);
    return;
  }

  struct tm timeinfo = toLocalTime(unixTime);

  char label[8];
  snprintf(label, sizeof(label), "%d:%02d", timeinfo.tm_hour, timeinfo.tm_min);
  forecasts[index].label          = label;
  forecasts[index].iconNumber     = getWeatherIconNum(iconCode);
  forecasts[index].temperature    = temperature;
  forecasts[index].temperatureMin = temperature;
  forecasts[index].pop            = pop;
}

/**
 * Stores daily weather information in the forecast array.
 * The label is the weekday plus date (e.g. "Mon 12/15").
 *
 * @param index      Index in the forecast array
 * @param unixTime   Unix timestamp (UTC) of the day
 * @param iconCode   OpenWeatherMap icon code
 * @param temperatureMax Daytime high temperature
 * @param temperatureMin Night time low temperature
 * @param pop        Probability of precipitation (0.0 - 1.0)
 * @param sunrise    Sunrise Unix timestamp (UTC)
 * @param sunset     Sunset Unix timestamp (UTC)
 */
void storeDailyInfo(int index, long unixTime, const String& iconCode,
                    float temperatureMax, float temperatureMin, float pop,
                    long sunrise, long sunset) {
  if (index < 0 || index >= FORECAST_COUNT) {
    displayErrorMessage("Invalid forecast index");
    enterDeepSleep(true);
    return;
  }

  struct tm timeinfo = toLocalTime(unixTime);

  char label[16];
  snprintf(label, sizeof(label), "%s %d/%d", WEEKDAY_NAMES[timeinfo.tm_wday],
           timeinfo.tm_mon + 1, timeinfo.tm_mday);
  char clock[8];
  formatClock(clock, sizeof(clock), sunrise);
  forecasts[index].sunrise = clock;
  formatClock(clock, sizeof(clock), sunset);
  forecasts[index].sunset = clock;

  forecasts[index].label          = label;
  forecasts[index].iconNumber     = getWeatherIconNum(iconCode);
  forecasts[index].temperature    = temperatureMax;
  forecasts[index].temperatureMin = temperatureMin;
  forecasts[index].pop            = pop;
}

/**
 * Prints weather forecast data to Serial for debugging
 */
void printWeatherData() {
  Serial.println("\n--- Weather Forecast Data ---");
  for (int i = 0; i < FORECAST_COUNT; i++) {
    if (forecasts[i].label.length() > 0) {
      Serial.print("Label: ");
      Serial.print(forecasts[i].label);
      Serial.print(" | IconNumber: ");
      Serial.print(forecasts[i].iconNumber);
      Serial.print(" | Temperature: ");
      Serial.print(forecasts[i].temperature);
      if (currentMode == MODE_DAILY) {
        Serial.print(" (min ");
        Serial.print(forecasts[i].temperatureMin);
        Serial.print(")");
      }
      Serial.print(TEMPERATURE_UNIT == 0 ? " C" : " F");
      Serial.print(" | POP: ");
      Serial.print((int)round(100 * forecasts[i].pop));
      Serial.print("%");
      if (forecasts[i].sunrise.length() > 0) {
        Serial.print(" | Sunrise: ");
        Serial.print(forecasts[i].sunrise);
        Serial.print(" | Sunset: ");
        Serial.print(forecasts[i].sunset);
      }
      Serial.println();
    }
  }
}

/**
 * Fetches weather forecast data from OpenWeatherMap API or test data.
 *
 * The `exclude` parameter is adjusted per mode:
 *   - HOURLY mode excludes daily data
 *   - DAILY  mode excludes hourly data
 *
 * @param useTestData If true, uses test data instead of API
 * @return JSON string containing weather data, or empty string on failure
 */
String fetchWeatherData(bool useTestData = TEST_MODE) {
  // Returns Test Data When in test mode
  if (useTestData) {
    Serial.println("Using test data instead of API");
    return String(TEST_WEATHER_DATA);
  }

  // Check WiFi Connection Status
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi Disconnected. Attempting to reconnect...");
    if (!connectToWiFi()) {
      Serial.println("WiFi reconnection failed");
      return "";
    }
  }

  // Build OpenWeatherMap API Request URL
  // Exclude the data array that is NOT needed for the current mode
  const char* excludeParam = (currentMode == MODE_HOURLY)
    ? "minutely,daily,alerts"
    : "minutely,hourly,alerts";

  String url = "http://api.openweathermap.org";
  url += "/data/3.0/onecall";
  url += "?lat=" + String((float) LATITUDE, 5);
  url += "&lon=" + String((float) LONGITUDE, 5);
  url += "&units=" + String(TEMPERATURE_UNIT == 0 ? "metric" : "imperial") + "&lang=en&exclude=" + excludeParam;
  url += "&appid=" + (String) OPENWEATHERMAP_API_KEY;

  Serial.print("Fetching weather forecast data (mode: ");
  Serial.print(currentMode == MODE_HOURLY ? "HOURLY" : "DAILY");
  Serial.println(") from OpenWeatherMap...");

  // Send HTTP Request and Get Response
  int retryCount = 0;
  bool exitLoop = false;
  String responseData = "";

  const int maxRetryCount = 3;     // Maximum number of retry attempts
  while (retryCount < maxRetryCount && !exitLoop) {
    responseData = httpGETRequest(url.c_str());

    // Retry on server-side errors and transport (negative) errors
    bool retryable = httpResponseCode < 0 ||
      httpResponseCode == HTTP_CODE_INTERNAL_SERVER_ERROR ||
      httpResponseCode == HTTP_CODE_BAD_GATEWAY ||
      httpResponseCode == HTTP_CODE_SERVICE_UNAVAILABLE ||
      httpResponseCode == HTTP_CODE_GATEWAY_TIMEOUT;
    if (retryable) {
      retryCount++;
      Serial.print("Temporary error (");
      Serial.print(httpResponseCode);
      Serial.print("). Retry attempt ");
      Serial.print(retryCount);
      Serial.print(" of ");
      Serial.println(maxRetryCount);
      if (retryCount < maxRetryCount) {
        delay(60000);
      }
      continue;
    }

    switch (httpResponseCode) {
      case HTTP_CODE_OK:
        exitLoop = true;
        break;
      case HTTP_CODE_BAD_REQUEST:
        exitLoop = true;
        displayErrorMessage("Either some mandatory parameters in the request are missing or some of request parameters have incorrect format or values out of allowed range.");
        enterDeepSleep(false);
        break;
      case HTTP_CODE_UNAUTHORIZED:
        exitLoop = true;
        displayErrorMessage("Unauthorized. API token was not provided in the request or API token provided in the request is not granted access.");
        enterDeepSleep(false);
        break;
      case HTTP_CODE_NOT_FOUND:
        exitLoop = true;
        displayErrorMessage("Data with requested parameters (lat, lon, date etc) does not exist in service database.");
        enterDeepSleep(false);
        break;
      case HTTP_CODE_TOO_MANY_REQUESTS:
        exitLoop = true;
        displayErrorMessage("Key quota of requests for provided API to this API was exceeded.");
        enterDeepSleep(false);
        break;
      default: {
        exitLoop = true;
        char numchar[64];
        snprintf(numchar, sizeof(numchar), "Unknown Error. httpResponseCode: %d", httpResponseCode);
        displayErrorMessage(numchar);
        enterDeepSleep(false);
        break;
      }
    }
  }

  if (!exitLoop) {
    displayErrorMessage("Failed to fetch weather forecast data after multiple attempts");
    enterDeepSleep(true);   // retry at the next scheduled wakeup
    return "";
  }

  return responseData;
}

/**
 * Analyzes hourly weather data JSON and stores it in the forecast array.
 *
 * Slot 0 = current conditions.
 * Slots 1–4 = hourly[1], hourly[4], hourly[7], hourly[10]
 * (i.e. the next full hour and then every 3 hours).
 *
 * @param jsonData JSON string containing weather data
 * @return true if analysis was successful, false otherwise
 */
bool analyzeHourlyWeatherData(const String& jsonData) {
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, jsonData);

  if (error != DeserializationError::Ok) {
    Serial.print("JSON parsing failed! Error: ");
    Serial.println(error.c_str());
    String errorMsg = "JSON parsing failed! Error: " + String(error.c_str());
    displayErrorMessage(errorMsg.c_str());
    return false;
  }

  // Slot 0: current conditions
  storeHourlyInfo(0,
    doc["current"]["dt"],
    doc["current"]["weather"][0]["icon"].as<String>(),
    doc["current"]["temp"].as<float>(),
    doc["current"]["pop"].as<float>());

  // Determine the offset into the hourly array for the NEXT full hour.
  // The OWC hourly array starts at the current hour, so index 1 is already
  // the next full-hour entry.  We then step every 3 hours from there.
  // Slots: hourly[1], hourly[4], hourly[7], hourly[10]  → +3 h steps
  const int hourlyIndices[] = {1, 4, 7, 10};

  for (int i = 0; i < 4; i++) {
    int idx = hourlyIndices[i];
    if (idx < (int)doc["hourly"].size()) {
      storeHourlyInfo(i + 1,
        doc["hourly"][idx]["dt"],
        doc["hourly"][idx]["weather"][0]["icon"].as<String>(),
        doc["hourly"][idx]["temp"].as<float>(),
        doc["hourly"][idx]["pop"].as<float>());
    } else {
      Serial.print("Warning: hourly index ");
      Serial.print(idx);
      Serial.println(" is out of range");
    }
  }

  printWeatherData();
  Serial.println("Hourly weather data analyzed successfully");
  return true;
}

/**
 * Analyzes daily weather data JSON and stores it in the forecast array.
 *
 * Slots 0–4 = daily[0] … daily[4]  (today + next 4 days).
 * Temperature shown is the daytime high (temp.max) and night low (temp.min).
 *
 * @param jsonData JSON string containing weather data
 * @return true if analysis was successful, false otherwise
 */
bool analyzeDailyWeatherData(const String& jsonData) {
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, jsonData);

  if (error != DeserializationError::Ok) {
    Serial.print("JSON parsing failed! Error: ");
    Serial.println(error.c_str());
    String errorMsg = "JSON parsing failed! Error: " + String(error.c_str());
    displayErrorMessage(errorMsg.c_str());
    return false;
  }

  if (doc["daily"].size() == 0) {
    Serial.println("No daily forecast data in response");
    displayErrorMessage("No daily forecast data in response");
    return false;
  }

  for (int i = 0; i < FORECAST_COUNT; i++) {
    if (i < (int)doc["daily"].size()) {
      storeDailyInfo(i,
        doc["daily"][i]["dt"],
        doc["daily"][i]["weather"][0]["icon"].as<String>(),
        doc["daily"][i]["temp"]["max"].as<float>(),
        doc["daily"][i]["temp"]["min"].as<float>(),
        doc["daily"][i]["pop"].as<float>(),
        doc["daily"][i]["sunrise"],
        doc["daily"][i]["sunset"]);
    } else {
      Serial.print("Warning: daily index ");
      Serial.print(i);
      Serial.println(" is out of range");
    }
  }

  printWeatherData();
  Serial.println("Daily weather data analyzed successfully");
  return true;
}

/**
 * Dispatches JSON parsing to the correct analyzer for the active mode.
 *
 * @param jsonData JSON string containing weather data
 * @return true if analysis was successful, false otherwise
 */
bool analyzeWeatherData(const String& jsonData) {
  if (currentMode == MODE_HOURLY) {
    return analyzeHourlyWeatherData(jsonData);
  } else {
    return analyzeDailyWeatherData(jsonData);
  }
}

/**
 * Fetches and analyzes weather forecast data
 *
 * Retrieves current weather and forecast data, then stores it in the
 * forecast array.
 *
 * @return true if data was fetched and analyzed successfully
 */
bool fetchAndAnalyzeWeatherData() {
  // Fetch weather data
  String jsonData = fetchWeatherData();

  // Check if data was fetched successfully
  if (jsonData.isEmpty()) {
    displayErrorMessage("Failed to fetch weather data");
    return false;
  }

  // Store JSON data in global buffer for potential debugging
  jsonBuffer = jsonData;

  // Analyze the weather data
  return analyzeWeatherData(jsonData);
}

/**
 * Function to Perform Initialization
 *
 * On every boot the wakeup cause is checked:
 *   - EXT0 (button press): toggle the display mode, then proceed normally.
 *   - Timer or first power-on:  use the current (persisted) mode.
 */
void setup() {
  // Initialize Serial Communication
  Serial.begin(115200);
  Serial.println("Weather Forecast Display System Starting...");

  // Configure the side button pin
  pinMode(SIDE_BUTTON_PIN, INPUT_PULLUP);

  // Check wakeup cause and toggle mode when the button was pressed
  esp_sleep_wakeup_cause_t wakeupCause = esp_sleep_get_wakeup_cause();
  if (wakeupCause == ESP_SLEEP_WAKEUP_EXT0) {
    // Button wakeup: flip the mode
    currentMode = (currentMode == MODE_HOURLY) ? MODE_DAILY : MODE_HOURLY;
    Serial.print("Button pressed – switching to mode: ");
    Serial.println(currentMode == MODE_HOURLY ? "HOURLY" : "DAILY");
  } else {
    Serial.print("Timer/power-on wakeup – current mode: ");
    Serial.println(currentMode == MODE_HOURLY ? "HOURLY" : "DAILY");
  }

  // Set E-Paper Display Power Pin
  const int epdPowerPin = 7;     // GPIO pin for E-Paper power control
  pinMode(epdPowerPin, OUTPUT);
  digitalWrite(epdPowerPin, HIGH);

  // Initialize E-Paper Display GPIO
  EPD_GPIOInit();

  // Connect to WiFi and synchronize the system clock via NTP.
  // This must happen even in TEST_MODE so that microsecondsUntilNextHour()
  // has a valid clock to work with.
  if (!connectToWiFi()) {
    displayErrorMessage("WiFi Connection Error");
    // Retry at the next scheduled wakeup instead of staying asleep forever.
    enterDeepSleep(true);
    return;
  }

  // Fetch and Analyze Weather forecast Data (uses test JSON when TEST_MODE=true)
  if (!fetchAndAnalyzeWeatherData()) {
    enterDeepSleep(true);   // retry at the next scheduled wakeup
  }

  // Disconnect WiFi to save power
  disconnectWiFi();

  // Display Weather Forecast
  displayWeatherForecast();

  // Enter Deep-Sleep Mode (timer aligned to next hour in HOURLY mode)
  enterDeepSleep(true);
}

/**
 * Main Loop Function
 * Not Executed When Using Deep-Sleep Mode
 */
void loop() {
}
