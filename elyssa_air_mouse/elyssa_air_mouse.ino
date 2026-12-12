/*
 * =====================================================================================
 *  ELYSSA AIR MOUSE - a wireless (Bluetooth LE) mouse you wave in the air
 * =====================================================================================
 *
 *  Board:  Tools > Board > Moovma > Elyssa      (no extra library needed)
 *  Pair:   computer/phone Bluetooth settings > add device > "Elyssa Mouse"
 *
 *  HOW TO USE
 *    Hold Elyssa like a TV remote: antenna pointing at the screen, chips facing up.
 *    Turn your wrist left/right and up/down ........ moves the arrow
 *    BOOT button ................................... left click (hold it to drag)
 *    Slide a finger along pins IO0 ... IO6 ......... scroll
 *    Keep Elyssa still for 1 second after power on . the sensor calibrates itself
 *
 *  LED:  blue breathing = waiting for Bluetooth, green = connected, white = clicking,
 *        purple = scrolling, red = sensor error
 *
 *  THE THREE TRICKS THAT MAKE IT SMOOTH
 *    1. ONE EURO FILTER: strong smoothing when you move slowly (no hand shake), weak
 *       smoothing when you move fast (no lag).
 *    2. SUB-PIXEL MEMORY: a mouse can only send whole pixels. We keep the fractions and
 *       add them to the next step, so very slow movements are not lost.
 *    3. INTERPOLATION: 7 touch pads, but the finger position is computed BETWEEN pads
 *       (weighted average of the strongest pad and its neighbours), so scrolling is
 *       continuous instead of jumping pad by pad.
 *
 *  Note: do not hold BOOT while powering on or resetting (that enters upload mode).
 *  If JP3 is bridged, IO6 measures the battery: set PAD_COUNT to 6.
 */

#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEHIDDevice.h>
#include <BLESecurity.h>

// =====================================================================================
//  SETTINGS - change these to tune the feeling
// =====================================================================================
const float POINTER_SPEED = 14.0;   // pixels per degree of wrist rotation
const float POINTER_ACCEL = 0.006;  // extra speed for fast moves (0 = none)
const float DEADZONE_DPS = 1.2;     // rotation slower than this is ignored (degrees/s)
const bool INVERT_X = false;        // set true if left/right is reversed
const bool INVERT_Y = false;        // set true if up/down is reversed

const float SCROLL_SPEED = 2.2;     // wheel steps per pad of finger travel
const bool INVERT_SCROLL = false;   // set true if scrolling goes the wrong way
const float SCROLL_GLIDE = 0.93;    // after lifting the finger: 0 = stop, 0.97 = long glide
const float TOUCH_THRESHOLD = 0.04; // a pad is touched when its value rises by 4 %

const int PAD_COUNT = 7;
const uint8_t PADS[7] = {IO0, IO1, IO2, IO3, IO4, IO5, IO6};

const int LOOP_MS = 10;             // 100 reports per second

// =====================================================================================
//  ONE EURO FILTER (Casiez et al., 2012): a low-pass filter whose cutoff frequency
//  grows with the speed of the signal.
// =====================================================================================
struct OneEuro {
  float minCutoff, beta, dCutoff;
  float x = 0, dx = 0;
  bool started = false;

  OneEuro(float minCutoff_, float beta_) : minCutoff(minCutoff_), beta(beta_), dCutoff(1.0) {}

  static float alpha(float cutoff, float dt) {
    float tau = 1.0f / (2.0f * PI * cutoff);
    return 1.0f / (1.0f + tau / dt);
  }

  float filter(float value, float dt) {
    if (!started) { started = true; x = value; return value; }
    float speed = (value - x) / dt;                        // how fast is it changing?
    dx += alpha(dCutoff, dt) * (speed - dx);
    float cutoff = minCutoff + beta * fabsf(dx);           // faster = less smoothing
    x += alpha(cutoff, dt) * (value - x);
    return x;
  }

  void reset() { started = false; dx = 0; }
};

OneEuro filterX(1.5, 0.02);
OneEuro filterY(1.5, 0.02);
OneEuro filterTouch(2.0, 0.6);

// =====================================================================================
//  BLUETOOTH LE MOUSE (HID = Human Interface Device, the standard every computer knows)
// =====================================================================================

// The "report map" tells the computer what we send: 3 buttons, X, Y and a wheel.
const uint8_t REPORT_MAP[] = {
  0x05, 0x01,        // Usage Page (Generic Desktop)
  0x09, 0x02,        // Usage (Mouse)
  0xA1, 0x01,        // Collection (Application)
  0x85, 0x01,        //   Report ID 1
  0x09, 0x01,        //   Usage (Pointer)
  0xA1, 0x00,        //   Collection (Physical)
  0x05, 0x09,        //     Buttons 1..3
  0x19, 0x01, 0x29, 0x03, 0x15, 0x00, 0x25, 0x01,
  0x95, 0x03, 0x75, 0x01, 0x81, 0x02,
  0x95, 0x01, 0x75, 0x05, 0x81, 0x03,   // 5 unused bits
  0x05, 0x01,        //     X, Y, Wheel: -127..127, relative movement
  0x09, 0x30, 0x09, 0x31, 0x09, 0x38,
  0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x03, 0x81, 0x06,
  0xC0, 0xC0
};

BLECharacteristic *mouseInput;
volatile bool connected = false;

class ServerEvents : public BLEServerCallbacks {
  void onConnect(BLEServer *) override { connected = true; }
  void onDisconnect(BLEServer *) override {
    connected = false;
    BLEDevice::startAdvertising();       // be visible again
  }
};

void startBluetooth() {
  BLEDevice::init("Elyssa Mouse");

  BLESecurity *security = new BLESecurity();
  security->setCapability(ESP_IO_CAP_NONE);              // no screen/keyboard: no PIN
  security->setAuthenticationMode(true, false, true);    // remember paired computers

  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(new ServerEvents());

  BLEHIDDevice *hid = new BLEHIDDevice(server);
  hid->manufacturer()->setValue("Moovma");
  hid->pnp(0x02, 0x303A, 0x4001, 0x0100);
  hid->hidInfo(0x00, 0x01);
  hid->reportMap((uint8_t *)REPORT_MAP, sizeof(REPORT_MAP));
  mouseInput = hid->inputReport(1);
  hid->setBatteryLevel(100);
  hid->startServices();

  BLEAdvertising *advertising = BLEDevice::getAdvertising();
  advertising->setAppearance(0x03C2);                    // "I am a mouse"
  advertising->addServiceUUID(hid->hidService()->getUUID());
  advertising->setScanResponse(true);
  BLEDevice::startAdvertising();
}

void sendMouse(uint8_t buttons, int8_t x, int8_t y, int8_t wheel) {
  uint8_t report[4] = {buttons, (uint8_t)x, (uint8_t)y, (uint8_t)wheel};
  mouseInput->setValue(report, sizeof(report));
  mouseInput->notify();
}

// Take the whole part out of an accumulator, keep the fraction for next time
int8_t takeWhole(float &accumulator) {
  int whole = constrain((int)accumulator, -127, 127);
  accumulator -= (int)accumulator;
  return (int8_t)whole;
}

// =====================================================================================
//  POINTER: gyroscope -> pixels
// =====================================================================================
float biasX = 0, biasZ = 0;    // small gyro errors left after calibration
float moveX = 0, moveY = 0;    // pixels not sent yet

void updatePointer(float dt, bool frozen) {
  float gyro[3], accel[3];
  if (!elyssa_imu_read(gyro, accel, NULL)) return;       // degrees per second

  // When Elyssa lies almost still, slowly learn the leftover error (no drifting arrow)
  if (fabsf(gyro[0]) + fabsf(gyro[1]) + fabsf(gyro[2]) < 4.0f) {
    biasX += 0.01f * (gyro[0] - biasX);
    biasZ += 0.01f * (gyro[2] - biasZ);
  }

  float right = -(gyro[2] - biasZ);                      // yaw: turning right is positive
  float up = gyro[0] - biasX;                            // pitch: nose up is positive

  float vx = filterX.filter(right, dt);
  float vy = filterY.filter(-up, dt);                    // screen Y grows downwards

  float speed = sqrtf(vx * vx + vy * vy);
  if (speed < DEADZONE_DPS || frozen) return;
  // remove the deadzone smoothly, then add acceleration for fast flicks
  float gain = (speed - DEADZONE_DPS) / speed * (1.0f + POINTER_ACCEL * speed);

  moveX += (INVERT_X ? -vx : vx) * gain * POINTER_SPEED * dt;
  moveY += (INVERT_Y ? -vy : vy) * gain * POINTER_SPEED * dt;
}

// =====================================================================================
//  SCROLL: 7 touch pads -> one finger position between 0.0 and 6.0
// =====================================================================================
float padBase[7];              // value of each pad when nobody touches it
float wheel = 0;               // wheel steps not sent yet
float lastPosition = 0, scrollVelocity = 0;
bool touching = false;

void calibrateTouch() {
  for (int i = 0; i < PAD_COUNT; i++) {
    float sum = 0;
    for (int n = 0; n < 32; n++) { sum += touchRead(PADS[i]); delay(2); }
    padBase[i] = sum / 32;
  }
}

void updateScroll(float dt) {
  float signal[7];
  int strongest = 0;
  for (int i = 0; i < PAD_COUNT; i++) {
    float raw = touchRead(PADS[i]);                      // rises when touched (ESP32-S3)
    signal[i] = (raw - padBase[i]) / padBase[i];         // 0.10 = 10 % above normal
    if (signal[i] > signal[strongest]) strongest = i;
  }

  float threshold = touching ? TOUCH_THRESHOLD * 0.6f : TOUCH_THRESHOLD;   // hysteresis
  if (signal[strongest] < threshold) {                   // no finger
    touching = false;
    // follow slow changes (temperature, humidity)
    for (int i = 0; i < PAD_COUNT; i++) padBase[i] += 0.005f * signal[i] * padBase[i];
    // glide: keep scrolling a little, like on a phone
    scrollVelocity *= SCROLL_GLIDE;
    if (fabsf(scrollVelocity) > 0.5f) wheel += scrollVelocity * dt;
    else scrollVelocity = 0;
    return;
  }

  // INTERPOLATION: weighted average of the strongest pad and its two neighbours
  float sum = 0, weighted = 0;
  for (int i = max(0, strongest - 1); i <= min(PAD_COUNT - 1, strongest + 1); i++) {
    float w = max(0.0f, signal[i]);
    sum += w;
    weighted += w * i;
  }
  float position = weighted / sum;

  if (!touching) {                                       // finger just landed: no jump
    touching = true;
    filterTouch.reset();
    lastPosition = filterTouch.filter(position, dt);
    scrollVelocity = 0;
    return;
  }

  position = filterTouch.filter(position, dt);
  float steps = (position - lastPosition) * SCROLL_SPEED * (INVERT_SCROLL ? -1 : 1);
  lastPosition = position;
  wheel += steps;
  scrollVelocity += 0.3f * (steps / dt - scrollVelocity);   // remembered for the glide
}

// =====================================================================================
//  SETUP AND LOOP
// =====================================================================================
void updateLed(bool clicking) {
  if (clicking) setLedRGB(120, 120, 120);
  else if (touching) setLedRGB(80, 0, 90);
  else if (connected) setLedRGB(0, 25, 0);
  else setLedRGB(0, 0, 10 + (uint8_t)(60 * (0.5f - 0.5f * cosf(millis() / 1000.0f * PI))));
}

void setup() {
  Serial.begin(115200);
  pinMode(BOOT_BUTTON, INPUT_PULLUP);

  if (!elyssa_imu_begin()) {
    while (true) { setLedRGB(150, 0, 0); Serial.println("IMU not found"); delay(1000); }
  }
  elyssa_imu_set_rate(416);
  elyssa_imu_set_gyro_range(1000);

  setLedRGB(120, 80, 0);              // yellow: keep still
  delay(500);
  elyssa_imu_calibrate_gyro(1000);
  calibrateTouch();                   // do not touch the pins now

  startBluetooth();
  Serial.println("Elyssa Mouse ready: pair it in your Bluetooth settings.");
}

void loop() {
  static uint32_t last = millis();
  static bool pressed = false;
  static uint32_t changedAt = 0;

  uint32_t now = millis();
  if (now - last < LOOP_MS) return;
  float dt = (now - last) / 1000.0f;
  last = now;

  // BOOT button, debounced: react at once, then ignore bounces for 25 ms
  bool down = digitalRead(BOOT_BUTTON) == LOW;
  bool changed = false;
  if (down != pressed && now - changedAt > 25) {
    pressed = down;
    changedAt = now;
    changed = true;
  }

  // Freeze the arrow for a moment around a click (pressing shakes the hand) and while
  // the finger is on the scroll pads.
  bool frozen = (now - changedAt < 150) || touching;

  updateScroll(dt);
  updatePointer(dt, frozen);
  updateLed(pressed);

  if (!connected) { moveX = moveY = wheel = 0; return; }

  int8_t x = takeWhole(moveX), y = takeWhole(moveY), w = takeWhole(wheel);
  if (x || y || w || changed) sendMouse(pressed ? 1 : 0, x, y, w);
}
