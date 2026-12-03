/*
  NIAT BUDDY 
  Hardware:
    ESP32 DevKit
    128x64 SSD1306 I2C OLED
    TTP223 touch sensor (OUT -> GPIO27)
    3-colour traffic light module (G/Y/R -> GPIO18/19/23)
    3-pin buzzer module (S -> GPIO26, V -> 3V3, G -> GND)
    

  Libraries:
    - Adafruit GFX Library
    - Adafruit SSD1306

  IMPORTANT:
    - Enter your home Wi-Fi details below.
    - Desk Buddy always creates a phone setup hotspot:
        Wi-Fi: NIATBuddy
        Password: buddy1234
        Website: http://192.168.4.1
    - The website can sync time from your phone, even if home Wi-Fi
      is unavailable. Keep the phone connected to NIATBuddy while
      opening the website and setting the alarm.
*/

#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <Wire.h>
#include <time.h>
#include <sys/time.h>
#include <math.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "MochiAnimations.h"

// ---------------- PINS ----------------
#define OLED_SDA       21
#define OLED_SCL       22
#define TOUCH_PIN      27
#define OPTIONAL_LED   25
#define BUZZER_PIN     26

#define GREEN_PIN      18
#define YELLOW_PIN     19
#define RED_PIN        23

#define SCREEN_WIDTH   128
#define SCREEN_HEIGHT  64
#define OLED_ADDRESS   0x3C

// ---------------- WIFI ----------------
const char* WIFI_NAME = "WIFI_NAME";
const char* WIFI_PASSWORD = "WIFI_PASSWORD";

const char* AP_NAME = "NIATBuddy";
const char* AP_PASSWORD = "buddy1234";

const long GMT_OFFSET_SEC = 19800;  // India: UTC + 5:30
const int DAYLIGHT_OFFSET_SEC = 0;

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
WebServer server(80);
Preferences prefs;

bool homeWiFiConnected = false;
bool timeWasSynced = false;

// ---------------- BUZZER ----------------
// Keep passive buzzer mode because tone() worked with your previous code.
const bool PASSIVE_BUZZER = true;

void buzzerOff() {
  noTone(BUZZER_PIN);
  digitalWrite(BUZZER_PIN, LOW);
}

void beep(int frequency, int duration) {
  if (PASSIVE_BUZZER) {
    tone(BUZZER_PIN, frequency, duration);
  } else {
    digitalWrite(BUZZER_PIN, HIGH);
    // This project uses a passive buzzer. Active-buzzer fallback is
    // intentionally simple; use PASSIVE_BUZZER=true for your known setup.
    delay(duration);
    digitalWrite(BUZZER_PIN, LOW);
  }
}

// ---------------- LIGHTS ----------------
// Traffic light module is assumed common-cathode / active-HIGH.
// Use one resistor in series with each colour channel.
void setTraffic(bool red, bool yellow, bool green) {
  digitalWrite(RED_PIN, red ? HIGH : LOW);
  digitalWrite(YELLOW_PIN, yellow ? HIGH : LOW);
  digitalWrite(GREEN_PIN, green ? HIGH : LOW);
}

void lightsOff() {
  setTraffic(false, false, false);
  digitalWrite(OPTIONAL_LED, LOW);
}

// ---------------- TIME HELPERS ----------------
bool readBuddyTime(struct tm &t) {
  if (!getLocalTime(&t, 10)) return false;
  return (t.tm_year + 1900) >= 2024;
}

String timeString() {
  struct tm t;
  if (!readBuddyTime(t)) return "Time not set";
  char b[20];
  strftime(b, sizeof(b), "%I:%M %p", &t);
  return String(b);
}

String dateString() {
  struct tm t;
  if (!readBuddyTime(t)) return "Sync phone time";
  char b[24];
  strftime(b, sizeof(b), "%a, %b %d", &t);
  return String(b);
}

// ---------------- ALARM STORAGE ----------------
int alarmHour = 7;
int alarmMinute = 0;
bool alarmEnabled = false;
int alarmFiredDay = -1;

void loadAlarm() {
  prefs.begin("NIAT BUDDY", false);
  alarmHour = prefs.getInt("hour", 7);
  alarmMinute = prefs.getInt("minute", 0);
  alarmEnabled = prefs.getBool("enabled", false);

  if (alarmHour < 0 || alarmHour > 23) alarmHour = 7;
  if (alarmMinute < 0 || alarmMinute > 59) alarmMinute = 0;
}

void saveAlarm() {
  prefs.putInt("hour", alarmHour);
  prefs.putInt("minute", alarmMinute);
  prefs.putBool("enabled", alarmEnabled);
}

String alarmString() {
  int h = alarmHour % 12;
  if (h == 0) h = 12;
  char b[18];
  snprintf(b, sizeof(b), "%02d:%02d %s",
           h, alarmMinute, alarmHour >= 12 ? "PM" : "AM");
  return String(b);
}

// ---------------- PHONE WEB PAGE ----------------


const char PAGE[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<meta name="theme-color" content="#101426">

<title>NIAT Buddy | Companion</title>

<style>
* {
  box-sizing: border-box;
  margin: 0;
  padding: 0;
}

:root {
  --bg: #101426;
  --card: #202944;
  --cyan: #61e7f2;
  --purple: #9c85ff;
  --text: #f5f6ff;
  --muted: #a5afc9;
}

body {
  min-height: 100vh;
  padding: 25px 16px 40px;
  background:
    radial-gradient(circle at 10% 5%, #31366b 0, transparent 35%),
    radial-gradient(circle at 90% 60%, #392454 0, transparent 35%),
    var(--bg);
  color: var(--text);
  font-family: system-ui, sans-serif;
}

.container {
  max-width: 460px;
  margin: auto;
}

.header {
  display: flex;
  align-items: center;
  gap: 13px;
  margin-bottom: 25px;
}

.robot {
  width: 55px;
  height: 55px;
  display: grid;
  place-items: center;
  border-radius: 18px;
  font-size: 30px;
  background: linear-gradient(135deg, #6e65ff, #47dce8);
  box-shadow: 0 8px 25px #665dff55;
}

.header h1 {
  font-size: 23px;
}

.header p {
  color: var(--muted);
  font-size: 12px;
  margin-top: 3px;
}

.online {
  margin-left: auto;
  color: #65f2b0;
  font-size: 11px;
  font-weight: 700;
}

.dot {
  display: inline-block;
  width: 7px;
  height: 7px;
  border-radius: 50%;
  background: #65f2b0;
  margin-right: 5px;
}

.card {
  background: linear-gradient(145deg, #242d4c, #1a2139);
  border: 1px solid #ffffff13;
  border-radius: 23px;
  padding: 21px;
  margin-bottom: 17px;
  box-shadow: 0 12px 35px #00000022;
}

.card-label {
  font-size: 11px;
  letter-spacing: 1.5px;
  text-transform: uppercase;
  font-weight: 750;
  color: var(--muted);
}

.clock-card {
  text-align: center;
  padding: 27px 18px;
  background: linear-gradient(135deg, #30366a, #24264d, #362451);
}

.clock-icon {
  font-size: 24px;
  margin-bottom: 8px;
}

.clock {
  font-size: clamp(42px, 12vw, 55px);
  font-weight: 750;
  letter-spacing: -2px;
  margin: 9px 0;
  color: var(--cyan);
  font-variant-numeric: tabular-nums;
}

.clock-sub {
  color: #c3c8e5;
  font-size: 12px;
}

.sync-status {
  display: inline-block;
  padding: 8px 13px;
  border-radius: 30px;
  background: #ffffff12;
  margin-top: 17px;
  font-size: 11px;
  color: #b8c5ff;
}

.alarm-top {
  display: flex;
  align-items: center;
  justify-content: space-between;
  margin-bottom: 17px;
}

.alarm-icon {
  font-size: 27px;
}

.alarm-status {
  font-size: 11px;
  padding: 7px 12px;
  border-radius: 20px;
  background: #ffffff12;
  color: var(--muted);
}

.alarm-status.active {
  background: #155b4655;
  color: #6cf2b6;
}

.current-alarm {
  font-size: 27px;
  font-weight: 750;
  margin-bottom: 5px;
}

.alarm-description {
  font-size: 12px;
  color: var(--muted);
  margin-bottom: 20px;
}

label {
  display: block;
  font-size: 13px;
  font-weight: 650;
  margin-bottom: 10px;
}

input[type=time] {
  display: block;
  width: 100%;
  padding: 15px;
  border: 1px solid #ffffff20;
  border-radius: 15px;
  background: #10182c;
  color: white;
  font-size: 24px;
  font-weight: 700;
  outline: none;
  color-scheme: dark;
}

input[type=time]:focus {
  border-color: var(--cyan);
}

.checkbox-row {
  display: flex;
  align-items: center;
  gap: 11px;
  padding: 15px 0 5px;
  cursor: pointer;
}

.checkbox-row input {
  width: 20px;
  height: 20px;
  accent-color: #64e4d2;
}

.checkbox-row span {
  font-size: 13px;
}

button {
  width: 100%;
  border: none;
  border-radius: 14px;
  padding: 15px;
  font-size: 14px;
  font-weight: 750;
  cursor: pointer;
}

button:active {
  transform: scale(.97);
}

.save-btn {
  margin-top: 17px;
  color: #101426;
  background: linear-gradient(100deg, #64e9dc, #69cafa);
}

.sync-btn {
  margin-top: 16px;
  color: white;
  background: linear-gradient(100deg, #665be9, #a276ed);
}

button:disabled {
  opacity: .6;
  cursor: wait;
}

.connection {
  display: flex;
  align-items: center;
  gap: 13px;
}

.connection-icon {
  font-size: 25px;
}

.connection-info {
  flex: 1;
}

.connection-info strong {
  font-size: 13px;
}

.connection-info p {
  font-size: 11px;
  color: var(--muted);
  margin-top: 4px;
}

.connected {
  color: #69f0b4;
  font-size: 11px;
  font-weight: 700;
}

.footer {
  text-align: center;
  color: #818ba9;
  font-size: 11px;
  line-height: 1.8;
  padding: 12px;
}

.footer strong {
  color: #b8c6f5;
}

@media(max-width:360px) {
  body { padding: 18px 11px; }
  .card { padding: 17px; }
  .header h1 { font-size: 20px; }
}
</style>
</head>

<body>
<div class="container">

  <header class="header">
    <div class="robot">🤖</div>
    <div>
      <h1>NIAT Buddy</h1>
      <p>Your little desk companion ❤️</p>
    </div>
    <div class="online">
      <span class="dot"></span>ONLINE
    </div>
  </header>

  <section class="card clock-card">
    <div class="clock-icon">🕒</div>
    <div class="card-label">Buddy's current time</div>
    <div class="clock" id="clock">--:-- --</div>
    <div class="clock-sub">Keep your little buddy on time!</div>

    <div class="sync-status" id="sync">
      Checking time...
    </div>

    <button class="sync-btn" id="syncButton" type="button">
      ↻ &nbsp; Synchronize Phone Time
    </button>
  </section>

  <section class="card">
    <div class="alarm-top">
      <div class="alarm-icon">⏰</div>
      <div class="alarm-status" id="alarmStatus">CHECKING</div>
    </div>

    <div class="card-label">Your daily alarm</div>
    <div class="current-alarm" id="alarm">Loading...</div>

    <div class="alarm-description">
      A little reminder from your NIAT Buddy ✨
    </div>

    <form id="alarmForm">
      <label for="alarmTime">Choose your alarm time</label>

      <input
        type="time"
        id="alarmTime"
        name="time"
        value="07:00"
        required
      >

      <label class="checkbox-row">
        <input
          type="checkbox"
          name="enabled"
          value="1"
          id="enabled"
        >
        <span>Enable daily alarm</span>
      </label>

      <button class="save-btn" id="saveButton" type="submit">
        ✓ &nbsp; Save Alarm Settings
      </button>

      <div class="sync-status" id="saveStatus" style="display:none">
      </div>
    </form>
  </section>

  <section class="card">
    <div class="card-label" style="margin-bottom:17px">
      DEVICE CONNECTION
    </div>

    <div class="connection">
      <div class="connection-icon">📶</div>
      <div class="connection-info">
        <strong>NIAT Buddy Wi-Fi</strong>
        <p>Connected through your phone</p>
      </div>
      <div class="connected">CONNECTED</div>
    </div>
  </section>

  <footer class="footer">
    Made with ❤️ for your desk<br>
    <strong>NIAT BUDDY </strong><br>
    Your tiny robot. Your daily happiness.
  </footer>

</div>

<script>
let alarmTimeTouched = false;
let alarmEnabledTouched = false;

async function syncTime() {
  const status = document.getElementById('sync');
  const button = document.getElementById('syncButton');

  status.textContent = 'Synchronizing phone time...';
  button.disabled = true;

  try {
    const epoch = Math.floor(Date.now() / 1000);

    const response = await fetch(
      '/sync?epoch=' + epoch + '&_=' + Date.now(),
      { cache: 'no-store' }
    );

    if (!response.ok) {
      throw new Error('Time sync failed');
    }

    status.textContent = '✓ Phone time synchronized';
    await refreshStatus();

  } catch(error) {
    status.textContent = 'Connection error. Try again.';
  }

  button.disabled = false;
}

async function refreshStatus() {
  try {
    const response = await fetch('/status?_=' + Date.now(), {
      cache: 'no-store'
    });

    if (!response.ok) return;

    const data = await response.json();

    document.getElementById('clock').textContent = data.time;
    document.getElementById('alarm').textContent = data.alarm;

    if (!alarmTimeTouched) {
      document.getElementById('alarmTime').value = data.input;
    }

    if (!alarmEnabledTouched) {
      document.getElementById('enabled').checked = data.enabled;
    }

    const badge = document.getElementById('alarmStatus');

    if (data.enabled) {
      badge.textContent = '● ACTIVE';
      badge.className = 'alarm-status active';
    } else {
      badge.textContent = '○ DISABLED';
      badge.className = 'alarm-status';
    }

    if (data.valid) {
      document.getElementById('sync').textContent =
        '✓ Buddy clock is ready';
    } else {
      document.getElementById('sync').textContent =
        '⚠ Please synchronize time';
    }

  } catch(error) {
    document.getElementById('sync').textContent =
      'Waiting for NIAT Buddy...';
  }
}

document.getElementById('alarmTime').addEventListener('input', () => {
  alarmTimeTouched = true;
});

document.getElementById('enabled').addEventListener('change', () => {
  alarmEnabledTouched = true;
});

document.getElementById('alarmForm').addEventListener('submit', async (event) => {
  event.preventDefault();

  const time = document.getElementById('alarmTime').value;
  const enabled = document.getElementById('enabled').checked;
  const status = document.getElementById('saveStatus');
  const button = document.getElementById('saveButton');

  if (!time) {
    status.style.display = 'block';
    status.textContent = 'Please select an alarm time.';
    return;
  }

  status.style.display = 'block';
  status.textContent = 'Saving alarm...';
  button.disabled = true;

  try {
    const params = new URLSearchParams();
    params.set('time', time);

    if (enabled) {
      params.set('enabled', '1');
    }

    const response = await fetch('/save?' + params.toString(), {
      method: 'GET',
      cache: 'no-store'
    });

    if (!response.ok) {
      throw new Error(await response.text());
    }

    alarmTimeTouched = false;
    alarmEnabledTouched = false;

    status.textContent = '✓ Alarm settings saved successfully!';

    await refreshStatus();

  } catch(error) {
    status.textContent = 'Could not save. Please try again.';
  }

  button.disabled = false;
});

document.getElementById('syncButton').addEventListener('click', syncTime);

window.addEventListener('load', async () => {
  await refreshStatus();

  // Sync time from phone when opening the page.
  await syncTime();

  setInterval(refreshStatus, 3000);
});
</script>

</body>
</html>
)HTML";



void handleHome() {
  server.send_P(200, "text/html", PAGE);
}

void handleSync() {
  if (!server.hasArg("epoch")) {
    server.send(400, "text/plain", "Missing phone time");
    return;
  }

  time_t epoch = (time_t)server.arg("epoch").toInt();
  if (epoch < 1700000000) {
    server.send(400, "text/plain", "Invalid phone time");
    return;
  }

  struct timeval tv;
  tv.tv_sec = epoch;
  tv.tv_usec = 0;
  settimeofday(&tv, nullptr);
  timeWasSynced = true;

  server.send(200, "text/plain", "Time synchronized");
}

void handleStatus() {
  struct tm t;
  bool valid = readBuddyTime(t);
  char input[6];
  snprintf(input, sizeof(input), "%02d:%02d", alarmHour, alarmMinute);

  String json = "{";
  json += "\"time\":\"" + timeString() + "\",";
  json += "\"alarm\":\"" + alarmString() + (alarmEnabled ? " (ON)" : " (OFF)") + "\",";
  json += "\"input\":\"" + String(input) + "\",";
  json += "\"enabled\":";
  json += (alarmEnabled ? "true" : "false");
  json += ",\"valid\":";
  json += (valid ? "true" : "false");
  json += "}";

  server.send(200, "application/json", json);
}


void handleSave() {
  String value = server.arg("time");

  if (value.length() != 5 || value.charAt(2) != ':') {
    server.send(400, "text/plain", "Please choose a valid alarm time.");
    return;
  }

  int h = value.substring(0, 2).toInt();
  int m = value.substring(3, 5).toInt();

  if (h < 0 || h > 23 || m < 0 || m > 59) {
    server.send(400, "text/plain", "Invalid alarm time.");
    return;
  }

  alarmHour = h;
  alarmMinute = m;

  // Automatically activate alarm whenever a new time is saved.
  alarmEnabled = true;

  // Allow the alarm to ring again on the next scheduled occurrence.
  alarmFiredDay = -1;

  saveAlarm();

  server.sendHeader("Location", "/");
  server.send(303, "text/plain", "Alarm saved and activated");
}


void startWeb() {
  server.on("/", HTTP_GET, handleHome);
  server.on("/sync", HTTP_GET, handleSync);
  server.on("/status", HTTP_GET, handleStatus);
  server.on("/save", HTTP_GET, handleSave);
  server.begin();
}

// ---------------- DASAI-STYLE MOCHI EMOTIONS ----------------
// One tap advances through 15 converted GIF reactions.
enum Emotion {
  HAPPY, ANGRY, CRYING, DANCING, LOVE, SLEEPY, SURPRISED, WINK,
  SMILE, ADORE, DIZZY, PLAYFUL, YAWN, SCARED, GIGGLE
};
const uint8_t EMOTION_COUNT = MOCHI_ANIMATION_COUNT;
Emotion emotion = HAPPY;

const char* emotionNames[] = {
  "HAPPY", "ANGRY", "CRYING", "DANCING", "LOVE", "SLEEPY",
  "SURPRISED", "WINK", "SMILE", "ADORE", "DIZZY", "PLAYFUL",
  "YAWN", "SCARED", "GIGGLE"
};

unsigned long emotionStarted = 0;
unsigned long lastFaceFrame = 0;
bool danceSongPlaying = false;
int danceSongIndex = 0;
unsigned long danceSongNextNote = 0;

MochiAnimation getCurrentMochiAnimation() {
  MochiAnimation animation;
  memcpy_P(&animation, &MOCHI_ANIMATIONS[(uint8_t)emotion], sizeof(animation));
  return animation;
}

void drawFace() {
  MochiAnimation animation = getCurrentMochiAnimation();
  unsigned long elapsed = millis() - emotionStarted;
  unsigned long cycleDuration = 0;

  for (uint8_t i = 0; i < animation.frameCount; i++) {
    cycleDuration += pgm_read_word(&animation.delays[i]);
  }

  if (cycleDuration == 0) return;
  unsigned long position = elapsed % cycleDuration;
  uint8_t frameIndex = 0;
  while (frameIndex + 1 < animation.frameCount) {
    uint16_t frameDelay = pgm_read_word(&animation.delays[frameIndex]);
    if (position < frameDelay) break;
    position -= frameDelay;
    frameIndex++;
  }

  const uint8_t *frameBitmap = animation.frames + ((uint32_t)frameIndex * MOCHI_FRAME_BYTES);
  display.clearDisplay();
  display.drawBitmap(0, 0, frameBitmap, SCREEN_WIDTH, SCREEN_HEIGHT, WHITE);
  display.display();
}

// Keep the existing traffic-light hardware behavior responsive to each emotion.
void updateEmotionLights() {
  unsigned long p = millis() - emotionStarted;
  switch (emotion) {
    case HAPPY:
    case SMILE:
    case GIGGLE:
      setTraffic(false, false, true);
      digitalWrite(OPTIONAL_LED, (p % 1000) < 180);
      break;
    case ANGRY:
      setTraffic(true, false, false);
      digitalWrite(OPTIONAL_LED, (p % 300) < 150);
      break;
    case CRYING:
    case SLEEPY:
    case YAWN:
      setTraffic(false, (p % 2400) < 450, false);
      digitalWrite(OPTIONAL_LED, LOW);
      break;
    case DANCING:
    case PLAYFUL:
    case DIZZY:
      if ((p / 220) % 2 == 0) setTraffic(false, true, true);
      else setTraffic(false, true, false);
      digitalWrite(OPTIONAL_LED, (p / 220) % 2);
      break;
    case LOVE:
    case ADORE:
      if ((p / 500) % 2 == 0) setTraffic(true, false, false);
      else setTraffic(false, false, true);
      digitalWrite(OPTIONAL_LED, (p % 1000) < 500);
      break;
    case SURPRISED:
    case SCARED:
      setTraffic((p % 700) < 350, true, false);
      digitalWrite(OPTIONAL_LED, (p % 250) < 125);
      break;
    case WINK:
      setTraffic(false, true, false);
      digitalWrite(OPTIONAL_LED, (p % 900) < 180);
      break;
    default:
      setTraffic(false, false, true);
      digitalWrite(OPTIONAL_LED, LOW);
      break;
  }
}

void nextEmotion() {
  emotion = (Emotion)(((uint8_t)emotion + 1) % EMOTION_COUNT);
  emotionStarted = millis();
  drawFace();
  updateEmotionLights();

  const int chimes[EMOTION_COUNT] = {
    1047, 220, 440, 1320, 988, 440, 1175, 1047, 880, 988,
    740, 1175, 392, 330, 1318
  };
  tone(BUZZER_PIN, chimes[(uint8_t)emotion], 90);

  // The DANCING reaction now plays the birthday melody.
  if (emotion == DANCING) {
    danceSongPlaying = true;
    danceSongIndex = 0;
    danceSongNextNote = 0;
  } else {
    danceSongPlaying = false;
    buzzerOff();
  }
}

// ---------------- CLOCK ----------------
void drawClock() {
  display.clearDisplay();
  display.setTextColor(WHITE);

  struct tm t;
  if (readBuddyTime(t)) {
    char timeBuf[8];
    char ampm[4];
    char dateBuf[24];
    strftime(timeBuf, sizeof(timeBuf), "%I:%M", &t);
    strftime(ampm, sizeof(ampm), "%p", &t);
    strftime(dateBuf, sizeof(dateBuf), "%a, %b %d", &t);

    display.setTextSize(3);
    display.setCursor(15, 13);
    display.print(timeBuf);

    display.setTextSize(1);
    display.setCursor(105, 17);
    display.print(ampm);

    display.setTextSize(1);
    int w = strlen(dateBuf) * 6;
    display.setCursor((128 - w) / 2, 49);
    display.print(dateBuf);
  } else {
    display.setTextSize(2);
    display.setCursor(12, 12);
    display.print("SYNC TIME");
    display.setTextSize(1);
    display.setCursor(5, 39);
    display.print("Open phone settings:");
    display.setCursor(23, 53);
    display.print("192.168.4.1");
  }
  display.display();
}

// ---------------- MENU ----------------
enum Mode { FACE_MODE, CLOCK_MODE, MENU_MODE, GAME_MODE, BIRTHDAY_MODE,
            QUOTE_MODE, PHONE_MODE, ALARM_MODE };
Mode mode = FACE_MODE;

const char* menuItems[] = {
  "GAME",
  "DAILY   QUOTE",
  "PHONE   ALARM",
  "EXIT"
};
const int MENU_COUNT = 4;
int menuIndex = 0;

void drawMenu() {
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(37, 2);
  display.print("BUDDY MENU");
  display.drawLine(0, 13, 127, 13, WHITE);
  display.setTextSize(2);
  display.setCursor(5, 23);
  display.print("> ");
  display.print(menuItems[menuIndex]);
  display.setTextSize(1);
  display.setCursor(5, 53);
  display.print("Tap:next|Hold:select");
  display.display();
}

void drawPhoneHelp() {
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(20, 1);
  display.print("ALARM SETTINGS");
  display.drawLine(0, 12, 127, 12, WHITE);
  display.setCursor(0, 18);
  display.print("1.Join WiFi:NIATBuddy");
  display.setCursor(0, 29);
  display.print("2.Password:buddy1234");
  display.setCursor(0, 40);
  display.print("3.Open 192.168.4.1");
  display.setCursor(0, 54);
  display.print("Hold to return!");
  display.display();
}

void drawQuote(const char* s) {
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(40, 3);
  display.print("A LITTLE NOTE");
  display.drawLine(0, 14, 127, 14, WHITE);

  int x = 4, y = 25;
  String word = "";
  String line = "";
  String text = String(s) + " ";

  for (int i = 0; i < text.length(); i++) {
    char c = text[i];
    if (c == ' ') {
      if ((line + word).length() > 20) {
        display.setCursor(x, y);
        display.print(line);
        y += 12;
        line = word + " ";
      } else {
        line += word + " ";
      }
      word = "";
    } else {
      word += c;
    }
  }
  if (line.length()) {
    display.setCursor(x, y);
    display.print(line);
  }
  display.display();
}

const char* quotes[] = {
  "Small steps every day!",
  "You can do amazing things.",
  "Keep going. You are doing great.",
  "Debug, learn, repeat!",
  "Your ideas can change the world.",
  "Smile. You have got this!",
  "Dream big. Build bigger.",
  "Progress, not perfection.",
  "Be curious. Keep creating.",
  "One bug at a time!"
};
const int QUOTE_COUNT = sizeof(quotes) / sizeof(quotes[0]);
unsigned long quoteStarted = 0;

void startQuote() {
  int n = random(QUOTE_COUNT);
  drawQuote(quotes[n]);
  quoteStarted = millis();
  mode = QUOTE_MODE;
  tone(BUZZER_PIN, 880, 100);
}

// ---------------- BIRTHDAY SONG ----------------
// Same note sequence and durations as your previous working V2.
const int birthdayNotes[] = {
  392, 392, 440, 392, 523, 494,
  392, 392, 440, 392, 587, 523,
  392, 392, 784, 659, 523, 494, 440,
  698, 698, 659, 523, 587, 523
};

const int birthdayDurations[] = {
  300, 150, 450, 450, 450, 700,
  300, 150, 450, 450, 450, 700,
  300, 150, 450, 450, 450, 450, 700,
  300, 150, 450, 450, 450, 900
};

const int BIRTHDAY_TOTAL = 25;

void updateDanceSong() {
  if (!danceSongPlaying || millis() < danceSongNextNote) return;
  if (danceSongIndex >= BIRTHDAY_TOTAL) {
    danceSongPlaying = false;
    buzzerOff();
    return;
  }
  int duration = birthdayDurations[danceSongIndex];
  tone(BUZZER_PIN, birthdayNotes[danceSongIndex], duration);
  danceSongNextNote = millis() + duration + 70;
  danceSongIndex++;
}
int birthdayIndex = 0;
unsigned long birthdayNextNote = 0;
unsigned long birthdayStarted = 0;
unsigned long birthdayLastFrame = 0;

void startBirthday() {
  mode = BIRTHDAY_MODE;
  birthdayStarted = millis();
  birthdayIndex = 0;
  birthdayNextNote = 0;
  buzzerOff();
}

void birthdayLights() {
  int step = ((millis() - birthdayStarted) / 130) % 6;
  switch (step) {
    case 0: setTraffic(true, false, false); break;
    case 1: setTraffic(false, true, false); break;
    case 2: setTraffic(false, false, true); break;
    case 3: setTraffic(true, true, false); break;
    case 4: setTraffic(false, true, true); break;
    default: setTraffic(true, false, true); break;
  }
  digitalWrite(OPTIONAL_LED, ((millis() / 90) % 2));
}

// Shared face helpers used by the birthday animation.
// These remain available alongside the Mochi GIF emotion player.
void drawEye(int x, int y, int w, int h, int pupilX, bool blink) {
  if (blink) {
    display.drawLine(x + 4, y + h - 5, x + w - 4, y + h - 5, WHITE);
    display.drawLine(x + 8, y + h - 2, x + w - 8, y + h - 2, WHITE);
    return;
  }

  display.fillRoundRect(x, y, w, h, 8, WHITE);
  display.fillRoundRect(x + 4, y + 4, w - 8, h - 7, 5, BLACK);
  display.fillRect(x + 2, y + 1, w - 4, h / 2 - 1, BLACK);
  display.fillCircle(x + w / 2 + pupilX, y + h - 7, 2, BLACK);
}

void bigSmile() {
  display.drawLine(47, 45, 53, 53, WHITE);
  display.drawLine(53, 53, 64, 58, WHITE);
  display.drawLine(64, 58, 75, 53, WHITE);
  display.drawLine(75, 53, 81, 45, WHITE);
}

void drawBirthday() {
  unsigned long e = millis() - birthdayStarted;
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(2);
  display.setCursor(13, 1);
  display.print("HAPPY!");
  display.setTextSize(1);
  display.setCursor(35, 21);
  display.print("BIRTHDAY");

  for (int i = 0; i < 7; i++) {
    int x = (i * 21 + e / 28) % 128;
    int y = 4 + (i * 9) % 55;
    display.drawPixel(x, y, WHITE);
    display.drawPixel(x + 1, y, WHITE);
    display.drawPixel(x, y + 1, WHITE);
  }

  int jump = (int)(4 * sin(e / 115.0));
  drawEye(24, 34 + jump, 27, 20, 0, false);
  drawEye(77, 34 + jump, 27, 20, 0, false);
  bigSmile();
  display.display();
  birthdayLights();
}

void updateBirthdaySong() {
  if (millis() < birthdayNextNote) return;

  if (birthdayIndex >= BIRTHDAY_TOTAL) {
    buzzerOff();
    return;
  }

  int duration = birthdayDurations[birthdayIndex];
  int frequency = birthdayNotes[birthdayIndex];
  buzzerOff();
  tone(BUZZER_PIN, frequency, duration);
  birthdayNextNote = millis() + duration + 70;
  birthdayIndex++;
}

// ---------------- MOCHI JUMP GAME ----------------
// One-touch vertical platform game. Mochi bounces automatically on platforms;
// tapping gives a little upward boost. Horizontal movement is automatic.
static const int PLATFORM_COUNT = 5;
int platformX[PLATFORM_COUNT];
int platformY[PLATFORM_COUNT];
int gamePlayerX = 58;
float gamePlayerY = 43;
float gameVelocityY = 0;
float gameVelocityX = 1.35;
int gameScore = 0;
int gameBestScore = 0;
bool gameOver = false;
unsigned long gameLastFrame = 0;
unsigned long gameOverStarted = 0;

void startGame() {
  mode = GAME_MODE;
  gamePlayerX = 58;
  gamePlayerY = 42;
  gameVelocityY = -2.8;
  gameVelocityX = 1.35;
  gameScore = 0;
  gameBestScore = prefs.getUInt("jumpBest", 0);
  gameOver = false;
  gameLastFrame = 0;
  for (int i = 0; i < PLATFORM_COUNT; i++) {
    platformX[i] = random(4, 100);
    platformY[i] = 57 - i * 13;
  }
  platformX[0] = 48;
  platformY[0] = 57;
  buzzerOff();
  lightsOff();
}

void jumpGamePlayer() {
  if (gameOver) {
    startGame();
    return;
  }
  // A tap gives a stronger jump without requiring a second button.
  if (gameVelocityY > -4.0f) gameVelocityY = -5.2f;
  tone(BUZZER_PIN, 1150, 35);
}

void drawGame() {
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print("GAME");
  display.setCursor(88, 0);
  display.print(gameScore);
  display.drawLine(0, 11, 127, 11, WHITE);

  // Platforms
  for (int i = 0; i < PLATFORM_COUNT; i++) {
    if (platformY[i] >= 12 && platformY[i] < 64) {
      display.drawLine(platformX[i], platformY[i], platformX[i] + 19,
                       platformY[i], WHITE);
      display.drawPixel(platformX[i] + 4, platformY[i] - 1, WHITE);
      display.drawPixel(platformX[i] + 15, platformY[i] - 1, WHITE);
    }
  }

  // Tiny Mochi character with eyes and feet.
  int px = gamePlayerX;
  int py = (int)gamePlayerY;
  display.fillRoundRect(px, py, 12, 11, 4, WHITE);
  display.drawPixel(px + 4, py + 4, BLACK);
  display.drawPixel(px + 8, py + 4, BLACK);
  display.drawLine(px + 3, py + 11, px + 1, py + 14, WHITE);
  display.drawLine(px + 9, py + 11, px + 11, py + 14, WHITE);

  if (gameOver) {
    display.fillRect(17, 22, 94, 30, BLACK);
    display.drawRect(17, 22, 94, 30, WHITE);
    display.setTextSize(1);
    display.setCursor(43, 27);
    display.print("GAME END");
    display.setCursor(27, 39);
    display.print("SCORE:"); display.print(gameScore);
    display.setCursor(20, 54);
    display.print("Tap:retry|Hold:exit");
  } else {
    display.setCursor(3, 54);
    display.print("TAP:BOOST");
    display.setCursor(76, 54);
    display.print("BEST:"); display.print(gameBestScore);
  }
  display.display();
}

void updateGame() {
  if (millis() - gameLastFrame < 35) return;
  gameLastFrame = millis();

  if (gameOver) {
    setTraffic(((millis() / 180) % 2) == 0, false, false);
    digitalWrite(OPTIONAL_LED, ((millis() / 180) % 2) ? HIGH : LOW);
    if ((millis() - gameOverStarted) % 750 < 260) tone(BUZZER_PIN, 220, 120);
    else buzzerOff();
    drawGame();
    return;
  }

  int oldY = (int)gamePlayerY;
  gameVelocityY += 0.24f;
  gamePlayerY += gameVelocityY;

  // Automatic side-to-side movement; bounce off screen edges.
  gamePlayerX += (int)gameVelocityX;
  if (gamePlayerX <= 1) { gamePlayerX = 1; gameVelocityX = 1.35f; }
  if (gamePlayerX >= 114) { gamePlayerX = 114; gameVelocityX = -1.35f; }

  // Land only while falling and crossing a platform from above.
  if (gameVelocityY > 0) {
    for (int i = 0; i < PLATFORM_COUNT; i++) {
      bool overlaps = gamePlayerX + 10 >= platformX[i] && gamePlayerX + 2 <= platformX[i] + 19;
      if (overlaps && oldY + 11 <= platformY[i] && gamePlayerY + 11 >= platformY[i]) {
        gamePlayerY = platformY[i] - 11;
        gameVelocityY = -4.1f;
        tone(BUZZER_PIN, 880, 25);
      }
    }
  }

  // Once Mochi climbs above the middle, scroll platforms down and award height score.
  if (gamePlayerY < 29) {
    int shift = 29 - (int)gamePlayerY;
    gamePlayerY = 29;
    for (int i = 0; i < PLATFORM_COUNT; i++) platformY[i] += shift;
    gameScore += shift;
  }

  // Recycle platforms that leave the bottom with a new random position above.
  for (int i = 0; i < PLATFORM_COUNT; i++) {
    if (platformY[i] > 65) {
      int highest = 12;
      for (int j = 0; j < PLATFORM_COUNT; j++) if (platformY[j] < highest) highest = platformY[j];
      platformY[i] = highest - random(11, 17);
      platformX[i] = random(2, 106);
    }
  }

  if (gamePlayerY > 65) {
    gameOver = true;
    gameOverStarted = millis();
    setTraffic(true, false, false);
    tone(BUZZER_PIN, 180, 450);
    if ((unsigned int)gameScore > prefs.getUInt("jumpBest", 0)) {
      gameBestScore = gameScore;
      prefs.putUInt("jumpBest", gameBestScore);
    }
  } else {
    setTraffic(false, false, true);
    digitalWrite(OPTIONAL_LED, LOW);
  }
  drawGame();
}

// ---------------- ALARM ----------------
bool alarmIsRinging = false;
unsigned long alarmLastDraw = 0;

void checkAlarm() {
  if (!alarmEnabled || alarmIsRinging) return;

  struct tm t;
  if (!readBuddyTime(t)) return;

  if (t.tm_yday != alarmFiredDay &&
      t.tm_hour == alarmHour &&
      t.tm_min == alarmMinute) {
    alarmFiredDay = t.tm_yday;
    alarmIsRinging = true;
    mode = ALARM_MODE;
    buzzerOff();
  }
}

void drawAlarmScreen() {
  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(2);
  display.setCursor(15, 8);
  display.print("WAKE UP!");
  display.setTextSize(1);
  display.setCursor(18, 36);
  display.print(alarmString());
  display.setCursor(13, 53);
  display.print("Tap to stop alarm");
  display.display();
}

void runAlarm() {
  unsigned long p = millis() % 1000;
  setTraffic(p < 500, false, false);
  digitalWrite(OPTIONAL_LED, p < 250);

  if (p < 330) tone(BUZZER_PIN, 880);
  else if (p < 660) tone(BUZZER_PIN, 1175);
  else noTone(BUZZER_PIN);

  if (millis() - alarmLastDraw > 250) {
    alarmLastDraw = millis();
    drawAlarmScreen();
  }
}

void stopAlarm() {
  alarmIsRinging = false;
  buzzerOff();
  lightsOff();
  mode = FACE_MODE;
  emotionStarted = millis();
}

// ---------------- TOUCH CONTROLS ----------------
bool rawTouch = false;
bool stableTouch = false;
unsigned long rawChangedAt = 0;
unsigned long pressStartedAt = 0;
unsigned long lastTapAt = 0;
bool longPressHandled = false;
int pendingTaps = 0;

const unsigned long TOUCH_DEBOUNCE = 35;
const unsigned long LONG_PRESS_MS = 900;
const unsigned long DOUBLE_TAP_WINDOW = 320;

void selectMenuItem() {
  switch (menuIndex) {
    case 0:
      startGame();
      break;
    case 1:
      startQuote();
      break;
    case 2:
      mode = PHONE_MODE;
      drawPhoneHelp();
      break;
    default:
      mode = FACE_MODE;
      emotionStarted = millis();
      drawFace();
      break;
  }
}

void handleTapCount(int count) {
  if (mode == ALARM_MODE) {
    stopAlarm();
    return;
  }

  if (mode == GAME_MODE) {
    jumpGamePlayer();
    return;
  }

  if (mode == MENU_MODE) {
    menuIndex = (menuIndex + 1) % MENU_COUNT;
    drawMenu();
    return;
  }

  if (mode == CLOCK_MODE || mode == BIRTHDAY_MODE ||
      mode == QUOTE_MODE || mode == PHONE_MODE) {
    buzzerOff();
    danceSongPlaying = false;
    mode = FACE_MODE;
    emotionStarted = millis();
    drawFace();
    updateEmotionLights();
    return;
  }

  if (mode == FACE_MODE) {
    if (count == 1) {
      nextEmotion();
    } else if (count == 2) {
      mode = CLOCK_MODE;
      drawClock();
    }
  }
}

void handleLongPress() {
  pendingTaps = 0;

  if (mode == ALARM_MODE) {
    stopAlarm();
    return;
  }

  if (mode == MENU_MODE) {
    selectMenuItem();
    return;
  }

  if (mode == PHONE_MODE || mode == CLOCK_MODE ||
      mode == BIRTHDAY_MODE || mode == QUOTE_MODE || mode == GAME_MODE) {
    buzzerOff();
    danceSongPlaying = false;
    mode = FACE_MODE;
    emotionStarted = millis();
    drawFace();
    updateEmotionLights();
    return;
  }

  mode = MENU_MODE;
  menuIndex = 0;
  drawMenu();
}

void handleTouch() {
  bool reading = (digitalRead(TOUCH_PIN) == HIGH);

  if (reading != rawTouch) {
    rawTouch = reading;
    rawChangedAt = millis();
  }

  if (millis() - rawChangedAt < TOUCH_DEBOUNCE) return;

  if (rawTouch != stableTouch) {
    stableTouch = rawTouch;

    if (stableTouch) {
      pressStartedAt = millis();
      longPressHandled = false;
    } else {
      if (!longPressHandled) {
        pendingTaps++;
        lastTapAt = millis();
      }
    }
  }

  if (stableTouch && !longPressHandled &&
      millis() - pressStartedAt >= LONG_PRESS_MS) {
    longPressHandled = true;
    handleLongPress();
  }

  if (!stableTouch && pendingTaps > 0 &&
      millis() - lastTapAt >= DOUBLE_TAP_WINDOW) {
    int count = pendingTaps;
    pendingTaps = 0;
    handleTapCount(count);
  }
}

// ---------------- WIFI + TIME ----------------
void connectWiFi() {
  // Configure the India timezone even when the ESP32 has no internet.
  // Phone-based time sync will then display local Indian time correctly.
  configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC,
             "pool.ntp.org", "time.google.com");

  // The setup hotspot remains available even while home Wi-Fi connects.
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_NAME, AP_PASSWORD);

  Serial.println();
  Serial.println("NIAT Buddy phone hotspot:");
  Serial.print("Wi-Fi: ");
  Serial.println(AP_NAME);
  Serial.print("Password: ");
  Serial.println(AP_PASSWORD);
  Serial.println("Website: http://192.168.4.1");

  if (String(WIFI_NAME) != "YOUR_WIFI_NAME" &&
      String(WIFI_PASSWORD).length() > 0) {
    WiFi.begin(WIFI_NAME, WIFI_PASSWORD);
    Serial.print("Connecting to home Wi-Fi");

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED &&
           millis() - start < 12000) {
      delay(250);
      Serial.print(".");
    }

    if (WiFi.status() == WL_CONNECTED) {
      homeWiFiConnected = true;
      Serial.println("\nHome Wi-Fi connected.");
      Serial.print("Home network website: http://");
      Serial.println(WiFi.localIP());

      configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC,
                 "pool.ntp.org", "time.google.com");
    } else {
      Serial.println("\nHome Wi-Fi not connected.");
      Serial.println("Use the phone website to sync time.");
    }
  } else {
    Serial.println("Wi-Fi credentials not entered.");
    Serial.println("Use the phone website to sync time.");
  }
}

// ---------------- SETUP ----------------
void setup() {
  Serial.begin(115200);

  pinMode(TOUCH_PIN, INPUT);
  pinMode(OPTIONAL_LED, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(RED_PIN, OUTPUT);
  pinMode(YELLOW_PIN, OUTPUT);
  pinMode(GREEN_PIN, OUTPUT);

  lightsOff();
  buzzerOff();

  Wire.begin(OLED_SDA, OLED_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println("OLED not found. Check SDA/SCL and address 0x3C.");
    while (true) delay(100);
  }

  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(2);
  display.setCursor(15, 17);
  display.println("NIAT");
  display.println("BUDDY");
  display.display();

  randomSeed(esp_random());
  loadAlarm();
  connectWiFi();
  startWeb();

  emotionStarted = millis();
  mode = FACE_MODE;
  drawFace();

  Serial.println("--------------------------------");
  Serial.println("NIAT BUDDY READY");
  Serial.println("One tap: emotion");
  Serial.println("Two taps: clock");
  Serial.println("Hold: menu");
  Serial.print("Alarm: ");
  Serial.println(alarmString());
  Serial.print("Alarm enabled: ");
  Serial.println(alarmEnabled ? "YES" : "NO");
  Serial.println("Phone settings: http://192.168.4.1");
  Serial.println("--------------------------------");
}

// ---------------- MAIN LOOP ----------------
void loop() {
  server.handleClient();
  handleTouch();

  // Check alarm on EVERY loop, including clock, birthday and menu screens.
  checkAlarm();

  if (mode == ALARM_MODE) {
    runAlarm();
    delay(5);
    return;
  }

  if (mode == GAME_MODE) {
    updateGame();
    delay(2);
    return;
  }

  if (mode == FACE_MODE && emotion == DANCING) {
    updateDanceSong();
  }

  if (mode == BIRTHDAY_MODE) {
    if (millis() - birthdayStarted >= 16000) {
      buzzerOff();
      lightsOff();
      mode = FACE_MODE;
      emotionStarted = millis();
    } else {
      updateBirthdaySong();
      if (millis() - birthdayLastFrame >= 90) {
        birthdayLastFrame = millis();
        drawBirthday();
      }
    }
    delay(2);
    return;
  }

  if (mode == CLOCK_MODE) {
    static unsigned long lastClockDraw = 0;
    if (millis() - lastClockDraw >= 500) {
      lastClockDraw = millis();
      drawClock();
    }
    delay(5);
    return;
  }

  if (mode == MENU_MODE || mode == PHONE_MODE) {
    delay(5);
    return;
  }

  if (mode == QUOTE_MODE) {
    if (millis() - quoteStarted >= 5500) {
      mode = FACE_MODE;
      emotionStarted = millis();
    }
    delay(5);
    return;
  }

  if (mode == FACE_MODE) {
    if (millis() - lastFaceFrame >= 70) {
      lastFaceFrame = millis();
      drawFace();
      updateEmotionLights();
    }
  }

  delay(2);
}
