#include <Preferences.h>

Preferences prefs;

int redPin = 25;
int greenPin = 26;
int bluePin = 33;
int buzzer = 27;
int ldr = 35;
int sensorPower = 13;
int boardLed = 2;
int button = 0;
int buttons = 34;

String mode = "off";
String modes[] = {"on", "off", "blink", "fade", "heart", "candle", "strobe", "sos", "rainbow"};

int lightNow = 0;
long lightSlow = -1;
unsigned long lastLight = 0;
int lightEvery = 0;
unsigned long lastLightSend = 0;

int night = 0;
bool dark = true;

int alarmLevel = 0;
unsigned long alarmTime = 0;
int alarmBeeps = 0;
unsigned long alarmNext = 0;

bool theremin = false;
int therBright = 0;
int therDark = 4095;

bool buttonDown = false;
unsigned long buttonTime = 0;
int padNow = 0;
int padSeen = 0;
unsigned long padTime = 0;
unsigned long padRead = 0;
int bright = 255;
int cr = 255;
int cg = 255;
int cb = 255;
int speed = 500;
unsigned long last = 0;
bool state = false;
int step = 0;

int heart[] = {1, 1, 1, 7};
int sos[] = {1, 1, 1, 1, 1, 3, 3, 1, 3, 1, 3, 3, 1, 1, 1, 1, 1, 7};

unsigned long beepEnd = 0;
bool beeping = false;

uint8_t ring[8192];
int head = 0;
int tail = 0;
int count = 0;
int used = 0;
long bytesLeft = 0;
bool receiving = false;
bool playing = false;
bool started = false;
unsigned long lastByte = 0;
unsigned long lastSample = 0;
uint8_t buf[64];

long fast[2];
long slow[2];
long peak[2];
long low = 0;
int vizCount = 0;
long played = 0;
bool live = false;
unsigned long liveTime = 0;
bool streaming = false;
unsigned long lastRead = 0;

void setup() {
  Serial.setRxBufferSize(4096);
  Serial.begin(921600);
  pinMode(sensorPower, OUTPUT);
  // digitalWrite(13, LOW);
  digitalWrite(sensorPower, HIGH);
  pinMode(boardLed, OUTPUT);
  digitalWrite(boardLed, LOW);
  pinMode(button, INPUT_PULLUP);
  ledcAttach(redPin, 5000, 8);
  ledcAttach(greenPin, 5000, 8);
  ledcAttach(bluePin, 5000, 8);
  ledcWrite(redPin, 0);
  ledcWrite(greenPin, 0);
  ledcWrite(bluePin, 0);
  ledcAttach(buzzer, 156250, 8);
  ledcWrite(buzzer, 0);

  prefs.begin("panel", true);
  mode = prefs.getString("mode", "off");
  cr = prefs.getInt("cr", 255);
  cg = prefs.getInt("cg", 255);
  cb = prefs.getInt("cb", 255);
  bright = prefs.getInt("bright", 255);
  speed = prefs.getInt("speed", 500);
  night = prefs.getInt("night", 0);
  prefs.end();
}

void saveAll() {
  prefs.begin("panel", false);
  prefs.putString("mode", mode);
  prefs.putInt("cr", cr);
  prefs.putInt("cg", cg);
  prefs.putInt("cb", cb);
  prefs.putInt("bright", bright);
  prefs.putInt("speed", speed);
  prefs.putInt("night", night);
  prefs.end();
}

void forget() {
  prefs.begin("panel", false);
  prefs.clear();
  prefs.end();
}

int readLdr(int times) {
  long sum = 0;
  for (int i = 0; i < times; i++) {
    sum += analogRead(ldr);
  }
  return sum / times;
}

void readLight() {
  if (millis() - lastLight < 20) return;
  lastLight = millis();
  lightNow = readLdr(8);
  if (lightSlow < 0) lightSlow = lightNow * 64L;
  lightSlow += lightNow - (lightSlow >> 6);
  int base = lightSlow >> 6;

  if (night > 0) {
    if (lightNow > night + 40) dark = true;
    if (lightNow < night - 40) dark = false;
  }

  if (alarmLevel > 0 && abs(lightNow - base) > alarmLevel && millis() - alarmTime > 3000) {
    alarmTime = millis();
    alarmBeeps = 6;
    alarmNext = millis();
    Serial.println("alarm");
  }

  if (theremin) {
    int range = max(1, therDark - therBright);
    int shade = (lightNow - therBright) * 100 / range;
    if (shade > 15) {
      int freq = map(constrain(shade, 15, 100), 15, 100, 1500, 200);
      ledcChangeFrequency(buzzer, freq, 8);
      ledcWrite(buzzer, 64);
      beeping = false;
    } else {
      ledcWrite(buzzer, 0);
    }
  }

  if (lightEvery > 0 && millis() - lastLightSend >= lightEvery) {
    lastLightSend = millis();
    Serial.print("l=");
    Serial.println(lightNow);
  }
}

void alarmSound() {
  if (alarmBeeps <= 0 || millis() < alarmNext) return;
  if (alarmBeeps % 2 == 0) {
    ledcChangeFrequency(buzzer, 2000, 8);
    ledcWrite(buzzer, 128);
  } else {
    ledcWrite(buzzer, 0);
  }
  alarmBeeps--;
  alarmNext = millis() + 120;
}

void changeMode(String m) {
  mode = m;
  step = 0;
  state = true;
  last = millis();
}

void checkButton() {
  bool down = false;
  if (digitalRead(button) == LOW) down = true;
  if (down == buttonDown || millis() - buttonTime < 40) return;
  buttonDown = down;
  buttonTime = millis();
  if (down) {
    int next = 0;
    for (int i = 0; i < 9; i++) {
      if (modes[i] == mode) next = i + 1;
    }
    if (next == 9) next = 0;
    changeMode(modes[next]);
    Serial.println("k");
    Serial.print("m=");
    Serial.println(mode);
  }
}

void checkPad() {
  if (millis() - padRead < 5) return;
  padRead = millis();
  int mv = analogReadMilliVolts(buttons);
  int b = 0;
  if (mv > 2600) b = 1;
  else if (mv > 1500) b = 2;
  else if (mv > 500) b = 3;
  if (b != padSeen) {
    padSeen = b;
    padTime = millis();
    return;
  }
  if (b == padNow || millis() - padTime < 30) return;
  padNow = b;
  if (b == 0) return;
  int i = 0;
  for (int k = 0; k < 9; k++) {
    if (modes[k] == mode) i = k;
  }
  if (b == 1) changeMode(modes[(i + 8) % 9]);
  if (b == 2) changeMode(modes[(i + 1) % 9]);
  if (b == 3) {
    if (mode == "off") changeMode("on");
    else changeMode("off");
  }
  Serial.println("k");
  Serial.print("m=");
  Serial.println(mode);
}

int nowR = -1;
int nowG = -1;
int nowB = -1;

void setRgb(int rr, int gg, int bb) {
  if (rr != nowR) {
    nowR = rr;
    ledcWrite(redPin, rr);
  }
  if (gg != nowG) {
    nowG = gg;
    ledcWrite(greenPin, gg);
  }
  if (bb != nowB) {
    nowB = bb;
    ledcWrite(bluePin, bb);
  }
}

void setLed(int v) {
  setRgb(v * cr / 255, v * cg / 255, v * cb / 255);
}

void envelope(int i, long level) {
  level = level << 8;
  if (level > fast[i]) fast[i] = level;
  else fast[i] -= fast[i] >> 10;
  slow[i] += (level - slow[i]) >> 13;
  if (fast[i] > peak[i]) peak[i] = fast[i];
  else peak[i] -= peak[i] >> 14;
}

int brightness(int i) {
  long f = fast[i] >> 8;
  long lo = slow[i] >> 8;
  long hi = peak[i] >> 8;
  long v = 0;
  if (f > lo) v = (f - lo) * 255 / max(1L, hi - lo);
  if (v > 255) v = 255;
  return v * v / 255 * bright / 255;
}

void visualizer(int sample) {
  long x = sample - 128;
  low += (x * 256 - low) >> 2;
  envelope(0, abs(low >> 8));
  envelope(1, abs(x - (low >> 8)));

  vizCount++;
  if (vizCount < 256) return;
  vizCount = 0;
  setRgb(brightness(0), 0, brightness(1));
}

void quiet() {
  ledcWrite(buzzer, 0);
  beeping = false;
}

void startSong(long chunks) {
  quiet();
  ledcChangeFrequency(buzzer, 156250, 8);
  head = 0;
  tail = 0;
  count = 0;
  used = 0;
  played = 0;
  for (int i = 0; i < 2; i++) {
    fast[i] = 0;
    slow[i] = 0;
    peak[i] = 0;
  }
  low = 0;
  vizCount = 0;
  bytesLeft = chunks * 512;
  receiving = true;
  playing = true;
  started = false;
  lastByte = millis();
  lastSample = micros();
  for (int i = 0; i < 16; i++) {
    Serial.write('r');
  }
}

void readSong() {
  int n = Serial.available();
  if (n > 0) {
    lastByte = millis();
    if (n > 64) n = 64;
    if (n > bytesLeft) n = bytesLeft;
    n = Serial.readBytes(buf, n);
    for (int i = 0; i < n; i++) {
      ring[head] = buf[i];
      head = (head + 1) % 8192;
    }
    count += n;
    bytesLeft -= n;
    if (bytesLeft <= 0) receiving = false;
  } else if (millis() - lastByte > 300) {
    receiving = false;
    playing = false;
    count = 0;
    quiet();
  }
}

void playSong() {
  unsigned long us = micros();
  if (us - lastSample < 64) return;
  lastSample += 64;
  if (us - lastSample > 6400) lastSample = us;

  if (!started) {
    if (count >= 4096 || !receiving) started = true;
    else return;
  }

  if (count > 0) {
    ledcWrite(buzzer, ring[tail]);
    played++;
    if (played > 512 && count + bytesLeft > 1024) visualizer(ring[tail]);
    tail = (tail + 1) % 8192;
    count--;
    used++;
    if (used == 512) {
      used = 0;
      if (receiving) Serial.write('r');
    }
  } else if (!receiving) {
    playing = false;
    quiet();
  }
}

bool isMode(String m) {
  for (int i = 0; i < 9; i++) {
    if (modes[i] == m) return true;
  }
  return false;
}

void printInfo() {
  Serial.print("i=");
  Serial.print(millis() / 1000);
  Serial.print(",");
  Serial.print(ESP.getFreeHeap());
  Serial.print(",");
  Serial.print(ESP.getCpuFreqMHz());
  Serial.print(",");
  int rev = ESP.getChipRevision();
  Serial.printf("%s rev %d.%d,", ESP.getChipModel(), rev / 100, rev % 100);
  Serial.print(ESP.getFlashChipSize() / 1024 / 1024);
  Serial.print(",");

  uint64_t mac = ESP.getEfuseMac();
  byte m[6];
  for (int i = 0; i < 6; i++) {
    m[i] = mac % 256;
    mac = mac / 256;
  }
  Serial.printf("%02x:%02x:%02x:%02x:%02x:%02x\n", m[0], m[1], m[2], m[3], m[4], m[5]);
}

void command(String cmd) {
  if (cmd.startsWith("b=")) {
    bright = constrain(cmd.substring(2).toInt(), 0, 255);
  } else if (cmd.startsWith("s=")) {
    speed = constrain(cmd.substring(2).toInt(), 50, 2000);
  } else if (cmd.startsWith("c=")) {
    int x, y, z;
    if (sscanf(cmd.c_str(), "c=%d,%d,%d", &x, &y, &z) == 3) {
      cr = constrain(x, 0, 255);
      cg = constrain(y, 0, 255);
      cb = constrain(z, 0, 255);
    }
  } else if (cmd.startsWith("v=")) {
    int x, y;
    if (sscanf(cmd.c_str(), "v=%d,%d", &x, &y) == 2) {
      live = true;
      liveTime = millis();
      setRgb(x * bright / 255, 0, y * bright / 255);
    }
  } else if (cmd.startsWith("p=")) {
    startSong(cmd.substring(2).toInt());
  } else if (cmd.startsWith("t=")) {
    int comma = cmd.indexOf(',');
    if (comma > 0) {
      int freq = cmd.substring(2, comma).toInt();
      int len = cmd.substring(comma + 1).toInt();
      int vol = 128;
      int comma2 = cmd.indexOf(',', comma + 1);
      if (comma2 > 0) vol = constrain(cmd.substring(comma2 + 1).toInt(), 1, 128);
      if (freq > 0) {
        ledcChangeFrequency(buzzer, constrain(freq, 20, 20000), 8);
        ledcWrite(buzzer, vol);
        beeping = true;
        beepEnd = millis() + len;
      } else {
        quiet();
      }
    }
  } else if (cmd == "gd") {
    streaming = true;
    setRgb(0, 0, 0);
  } else if (cmd == "x") {
    streaming = false;
  } else if (cmd == "l") {
    Serial.print("l=");
    Serial.println(readLdr(32));
  } else if (cmd.startsWith("w=")) {
    lightEvery = constrain(cmd.substring(2).toInt(), 0, 10000);
    if (lightEvery > 0 && lightEvery < 20) lightEvery = 20;
  } else if (cmd.startsWith("o=")) {
    if (cmd == "o=1") digitalWrite(boardLed, HIGH);
    else digitalWrite(boardLed, LOW);
  } else if (cmd.startsWith("n=")) {
    night = constrain(cmd.substring(2).toInt(), 0, 4095);
    dark = true;
  } else if (cmd.startsWith("a=")) {
    alarmLevel = constrain(cmd.substring(2).toInt(), 0, 4095);
    alarmTime = millis();
    if (alarmLevel == 0) {
      alarmBeeps = 0;
      quiet();
    }
  } else if (cmd.startsWith("th=")) {
    int a, c;
    if (sscanf(cmd.c_str() + 3, "%d,%d", &a, &c) == 2 && c > a) {
      therBright = a;
      therDark = c;
      theremin = true;
      ledcChangeFrequency(buzzer, 1000, 8);
    } else {
      theremin = false;
      quiet();
    }
  } else if (cmd == "save") {
    saveAll();
    Serial.println("saved");
  } else if (cmd == "forget") {
    forget();
    Serial.println("forgot");
  } else if (cmd == "id") {
    Serial.println("id=panel 1");
  } else if (cmd == "i") {
    printInfo();
  } else if (cmd == "m") {
    Serial.print("m=");
    Serial.println(mode);
  } else if (isMode(cmd)) {
    changeMode(cmd);
  }
}

void readCommand() {
  if (Serial.available() == 0) return;
  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  command(cmd);
}

void blinkLed() {
  if (state) setLed(bright);
  else setLed(0);
}

void rainbow() {
  unsigned long now = millis();
  int h = now % (speed * 6) * 1536 / (speed * 6);
  int part = h / 256;
  int x = h % 256;
  int rr = 0;
  int gg = 0;
  int bb = 0;
  if (part == 0) {
    rr = 255;
    gg = x;
  } else if (part == 1) {
    rr = 255 - x;
    gg = 255;
  } else if (part == 2) {
    gg = 255;
    bb = x;
  } else if (part == 3) {
    gg = 255 - x;
    bb = 255;
  } else if (part == 4) {
    rr = x;
    bb = 255;
  } else {
    rr = 255;
    bb = 255 - x;
  }
  setRgb(rr * bright / 255, gg * bright / 255, bb * bright / 255);
}

void showMode() {
  unsigned long now = millis();

  if (night > 0 && !dark) {
    setLed(0);
    return;
  }

  if (mode == "on") {
    setLed(bright);
  } else if (mode == "off") {
    setLed(0);
  } else if (mode == "blink") {
    if (now - last >= speed) {
      last = now;
      state = !state;
    }
    blinkLed();
  } else if (mode == "fade") {
    long t = now % (speed * 2);
    if (t > speed) t = speed * 2 - t;
    setLed(t * t / speed * bright / speed);
  } else if (mode == "heart") {
    if (now - last >= heart[step] * (speed / 5)) {
      last = now;
      step++;
      if (step == 4) step = 0;
    }
    if (step % 2 == 0) setLed(bright);
    else setLed(0);
  } else if (mode == "sos") {
    if (now - last >= sos[step] * (speed / 4)) {
      last = now;
      step++;
      if (step == 18) step = 0;
    }
    if (step % 2 == 0) setLed(bright);
    else setLed(0);
  } else if (mode == "candle") {
    // if (now - last >= 100) {
    if (now - last >= 60) {
      last = now;
      setLed(random(bright / 4, bright + 1));
    }
  } else if (mode == "rainbow") {
    rainbow();
  } else if (mode == "strobe") {
    int wait = speed / 2;
    if (state) wait = 20;
    if (now - last >= wait) {
      last = now;
      state = !state;
    }
    blinkLed();
  }
}

void loop() {
  if (streaming) {
    readCommand();
    if (micros() - lastRead >= 1000) {
      lastRead = micros();
      Serial.println(readLdr(4));
    }
    return;
  }

  if (receiving) readSong();
  else readCommand();

  if (playing) playSong();

  if (beeping && (long)(millis() - beepEnd) >= 0) quiet();

  if (!receiving && !playing) {
    readLight();
    checkButton();
    checkPad();
    alarmSound();
  }

  if (live && millis() - liveTime > 500) live = false;

  if (playing && started) return;
  if (live) return;
  showMode();
}
