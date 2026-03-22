

/*
  M5AtomLite_LEDStrip_Fixture.ino
  Control-channel Art-Net fixture for M5 Atom Lite.

  DMX Control Map — 10 channels relative to dmxStartAddress (1-based):
    +0  Primary Red
    +1  Primary Green
    +2  Primary Blue
    +3  Tertiary Red        (accent colour)
    +4  Tertiary Green
    +5  Tertiary Blue
    +6  Master Fader        (0 = off, 255 = full)
    +7  Pattern Select      (0=Solid, 1=Pulse, 2=Chase, 3=Gradient)
    +8  Speed               (0 = slowest, 255 = fastest)
    +9  Intensity           (0 = off,  255 = full)

  Outputs:
    Output One   : GPIO 26, 720 px WS2812B  (white Grove cable)
    Output Two   : GPIO 32, 720 px WS2812B  (yellow Grove cable)
    Button/Status: GPIO 27,  25 px WS2812B  (reserved for device state)

  Art-Net universe: 1 (default)
  DMX start address: configurable via dmxStartAddress (default 1)
*/

#include <ArtnetnodeWifi.h>
#include <FastLED.h>
#include <M5Atom.h>

// ---- WiFi credentials -----------------------------------------------
const char* KNOWN_SSID[]     = {"ArtNET","Drel2Net_Yellow","Drel2Net_Green","Drel2Net","Drel2Net_Net2","Drel2Net_Net5","iiOTPhone"};
const char* KNOWN_PASSWORD[] = {"goodlife","FOLK298811","FOLK298811","FOLK298811","FOLK298811","FOLK298811","folk298811"};
const int   KNOWN_SSID_COUNT = sizeof(KNOWN_SSID) / sizeof(KNOWN_SSID[0]);

// ---- Output / buffer layout -----------------------------------------
const uint16_t max_output_one_pixels = 720;   // Output One  (GPIO 26)
const uint16_t max_output_two_pixels = 720;   // Output Two  (GPIO 32)
const uint16_t max_button_pixels     = 25;    // Button LEDs (GPIO 27)
const uint16_t max_pixels            = max_button_pixels + max_output_one_pixels + max_output_two_pixels;

const uint8_t output_one_gpio  = 26;
const uint8_t output_two_gpio  = 32;
const uint8_t button_gpio      = 27;
const int     button_input_gpio = 39;

const uint16_t button_start     = 0;
const uint16_t output_one_start = max_button_pixels;
const uint16_t output_two_start = max_button_pixels + max_output_one_pixels;

uint8_t output_one_brightness = 155;
uint8_t output_two_brightness = 155;
uint8_t button_brightness     = 51;   // ~20% keeps M5 Atom Matrix cool

CRGB leds[max_pixels];

// ---- Art-Net --------------------------------------------------------
WiFiUDP UdpSend;
ArtnetnodeWifi artnetnode;
const uint16_t artnet_universe = 1;

uint8_t  dmx[512]         = {0};
uint16_t dmx_length       = 0;
bool     dmx_updated      = false;

// ---- DMX start address (1-based, 1–503 to fit 10-channel window) ----
const uint8_t  CTRL_CH_COUNT   = 10;
uint16_t       dmxStartAddress = 1;

// ---- Control map ----------------------------------------------------
struct ControlMap {
  CRGB    primary;
  CRGB    tertiary;
  uint8_t master;
  uint8_t patternId;
  uint8_t speed;
  uint8_t intensity;
};
ControlMap ctrl = { CRGB::Black, CRGB::Black, 0, 0, 128, 255 };

// ---- State ----------------------------------------------------------
bool wifiConnected = false;
bool RGBSelect     = false;

// ---- Pattern timing -------------------------------------------------
uint32_t lastPatternTick = 0;
uint8_t  pulsePhase      = 0;
uint8_t  chaseOffset     = 0;

// ---------------------------------------------------------------------
// Scale a colour by the combined master × intensity envelope.
// ---------------------------------------------------------------------
static CRGB scaledColor(CRGB c, uint8_t master, uint8_t intensity)
{
  uint8_t combined = scale8(master, intensity);
  c.nscale8(combined);
  return c;
}

// ---------------------------------------------------------------------
// Pattern: Solid — fill both outputs with the primary colour.
// ---------------------------------------------------------------------
void pattern_solid(CRGB* buf, uint16_t n)
{
  fill_solid(buf, n, scaledColor(ctrl.primary, ctrl.master, ctrl.intensity));
}

// ---------------------------------------------------------------------
// Pattern: Pulse — sinusoidal brightness on the primary colour.
// ---------------------------------------------------------------------
void pattern_pulse(CRGB* buf, uint16_t n)
{
  uint8_t wave  = sin8(pulsePhase);
  uint8_t scale = scale8(wave, scale8(ctrl.master, ctrl.intensity));
  CRGB    c     = ctrl.primary;
  c.nscale8(scale);
  fill_solid(buf, n, c);
}

// ---------------------------------------------------------------------
// Pattern: Chase — single lit pixel travelling through the strip.
// ---------------------------------------------------------------------
void pattern_chase(CRGB* buf, uint16_t n)
{
  if (n == 0) return;
  fill_solid(buf, n, CRGB::Black);
  uint16_t pos = (uint16_t)map((long)chaseOffset, 0L, 255L, 0L, (long)(n - 1));
  buf[pos] = scaledColor(ctrl.primary, ctrl.master, ctrl.intensity);
}

// ---------------------------------------------------------------------
// Pattern: Gradient — blend from primary to tertiary across the strip.
// ---------------------------------------------------------------------
void pattern_gradient(CRGB* buf, uint16_t n)
{
  if (n == 0) return;
  if (n == 1) { buf[0] = scaledColor(ctrl.primary, ctrl.master, ctrl.intensity); return; }
  for (uint16_t i = 0; i < n; i++) {
    uint8_t t = (uint8_t)map((long)i, 0L, (long)(n - 1), 0L, 255L);
    CRGB    c = blend(ctrl.primary, ctrl.tertiary, t);
    buf[i]    = scaledColor(c, ctrl.master, ctrl.intensity);
  }
}

typedef void (*PatternFunc)(CRGB*, uint16_t);
const PatternFunc PATTERNS[] = {
  pattern_solid,
  pattern_pulse,
  pattern_chase,
  pattern_gradient
};
const uint8_t PATTERN_COUNT = sizeof(PATTERNS) / sizeof(PATTERNS[0]);

// ---------------------------------------------------------------------
// Advance animation state variables.
// Speed=0 → ~250 ms/tick,  Speed=255 → ~1 ms/tick.
// ---------------------------------------------------------------------
void advancePatternTick()
{
  uint32_t now      = millis();
  long     interval = map((long)ctrl.speed, 0L, 255L, 250L, 1L);
  if ((now - lastPatternTick) >= (uint32_t)interval) {
    lastPatternTick = now;
    pulsePhase++;
    chaseOffset++;
  }
}

// ---------------------------------------------------------------------
// Render the active pattern to Output One and Output Two.
// ---------------------------------------------------------------------
void renderOutputs()
{
  uint8_t     id = (ctrl.patternId < PATTERN_COUNT) ? ctrl.patternId : 0;
  PatternFunc fn = PATTERNS[id];
  fn(&leds[output_one_start], max_output_one_pixels);
  fn(&leds[output_two_start], max_output_two_pixels);
}

// ---------------------------------------------------------------------
// Parse 10 control channels from the DMX buffer into ctrl.
// Fails dark (master = 0) if the start-address window is out of range.
// ---------------------------------------------------------------------
void parseControlChannels()
{
  if (dmxStartAddress < 1) dmxStartAddress = 1;
  uint16_t idx = dmxStartAddress - 1;  // convert to 0-based index

  if ((idx + CTRL_CH_COUNT) > 512 || dmx_length < (idx + CTRL_CH_COUNT)) {
    ctrl.master = 0;   // fail dark — insufficient channels in frame
    return;
  }

  ctrl.primary   = CRGB(dmx[idx + 0], dmx[idx + 1], dmx[idx + 2]);
  ctrl.tertiary  = CRGB(dmx[idx + 3], dmx[idx + 4], dmx[idx + 5]);
  ctrl.master    = dmx[idx + 6];
  ctrl.patternId = dmx[idx + 7];
  ctrl.speed     = dmx[idx + 8];
  ctrl.intensity = dmx[idx + 9];
}

// ---------------------------------------------------------------------
// ConnectWifi — scans for known SSIDs and connects; shows progress
// on the button LEDs.  Halts on failure (WDT will reset).
// ---------------------------------------------------------------------
boolean ConnectWifi(void)
{
  boolean wifiFound = false;
  int i, n;

  // FastLED[0] — button strip for connection-state feedback
  FastLED.addLeds<WS2812B, button_gpio, GRB>(leds, button_start, max_button_pixels);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);
  Serial.println("WiFi scanning...");

  fill_solid(&leds[button_start], max_button_pixels, CRGB(139, 0, 139));
  FastLED[0].showLeds(button_brightness);   // Purple = scanning

  int nbVisible = WiFi.scanNetworks();
  Serial.print(nbVisible); Serial.println(" network(s) found");

  if (nbVisible == 0) {
    fill_solid(&leds[button_start], max_button_pixels, CRGB::White);
    FastLED[0].showLeds(button_brightness);
    wifiConnected = false;
    Serial.println(F("No networks found. Halting."));
    while (true);
  }

  for (i = 0; i < nbVisible; i++) {
    for (n = 0; n < KNOWN_SSID_COUNT; n++) {
      if (strcmp(KNOWN_SSID[n], WiFi.SSID(i).c_str()) == 0) {
        wifiFound = true;
        break;
      }
    }
    if (wifiFound) break;
  }

  if (!wifiFound) {
    fill_solid(&leds[button_start], max_button_pixels, CRGB(200, 0, 0));
    FastLED[0].showLeds(button_brightness);
    wifiConnected = false;
    Serial.println(F("No known SSID found. Halting."));
    while (true);
  }

  Serial.print(F("Connecting to: ")); Serial.println(KNOWN_SSID[n]);
  WiFi.begin(KNOWN_SSID[n], KNOWN_PASSWORD[n]);

  while (WiFi.status() != WL_CONNECTED) {
    delay(250);
    fill_solid(&leds[button_start], max_button_pixels, CRGB(0, 0, 200));
    FastLED[0].showLeds(button_brightness);   // Blue flash = connecting
    delay(250);
    fill_solid(&leds[button_start], max_button_pixels, CRGB::Black);
    FastLED[0].showLeds(button_brightness);
  }

  Serial.print(F("Connected. IP: ")); Serial.println(WiFi.localIP());
  wifiConnected = true;
  return true;
}

// ---------------------------------------------------------------------
// Art-Net DMX callback — capture raw frame, set update flag.
// No pixel writes here; all rendering happens in loop().
// ---------------------------------------------------------------------
void onDmxFrame(uint16_t universe, uint16_t length, uint8_t sequence, uint8_t* data)
{
  if (universe != artnet_universe) return;

  uint16_t cap = (length > 512) ? 512 : length;
  for (uint16_t i = 0;   i < cap; i++) dmx[i] = data[i];
  for (uint16_t i = cap; i < 512; i++) dmx[i] = 0;
  dmx_length  = cap;
  dmx_updated = true;
}

// ---------------------------------------------------------------------
// setup
// ---------------------------------------------------------------------
void setup()
{
  Serial.begin(115200);
  Serial.println("M5AtomLite_LEDStrip_Fixture v1");

  pinMode(button_input_gpio, INPUT);

  artnetnode.setShortName("M5Atom-Strip-FX");
  artnetnode.setLongName("M5-Atom-Lite-Strip-Fixture-v1");
  artnetnode.setNumPorts(1);
  artnetnode.enableDMXOutput(0);
  artnetnode.setStartingUniverse(artnet_universe);

  ConnectWifi();

  if (!wifiConnected) {
    fill_solid(&leds[button_start], max_button_pixels, CRGB(139, 0, 0));
    FastLED[0].showLeds(button_brightness);   // Red = no WiFi
  } else {
    fill_solid(&leds[button_start], max_button_pixels, CRGB(0, 139, 0));
    FastLED[0].showLeds(button_brightness);   // Green = connected
  }

  artnetnode.setArtDmxCallback(onDmxFrame);
  artnetnode.begin();

  // Detect WS2812B colour order: hold button during boot for GRB, release for RGB
  RGBSelect = digitalRead(button_input_gpio);
  if (RGBSelect == HIGH) {
    FastLED.addLeds<WS2812B, output_one_gpio, GRB>(leds, output_one_start, max_output_one_pixels);  // FastLED[1]
    FastLED.addLeds<WS2812B, output_two_gpio, GRB>(leds, output_two_start, max_output_two_pixels);  // FastLED[2]
    Serial.println("Color order: GRB");
  } else {
    FastLED.addLeds<WS2812B, output_one_gpio, RGB>(leds, output_one_start, max_output_one_pixels);  // FastLED[1]
    FastLED.addLeds<WS2812B, output_two_gpio, RGB>(leds, output_two_start, max_output_two_pixels);  // FastLED[2]
    Serial.println("Color order: RGB");
  }

  // Startup sequence: blank → white flash → blank
  fill_solid(leds, max_pixels, CRGB::Black);
  FastLED[1].showLeds(output_one_brightness);
  FastLED[2].showLeds(output_two_brightness);
  delay(200);

  fill_solid(&leds[output_one_start], max_output_one_pixels, CRGB::White);
  fill_solid(&leds[output_two_start], max_output_two_pixels, CRGB::White);
  FastLED[1].showLeds(output_one_brightness);
  FastLED[2].showLeds(output_two_brightness);
  delay(500);

  fill_solid(&leds[output_one_start], max_output_one_pixels, CRGB::Black);
  fill_solid(&leds[output_two_start], max_output_two_pixels, CRGB::Black);
  FastLED[1].showLeds(output_one_brightness);
  FastLED[2].showLeds(output_two_brightness);

  Serial.print("DMX start address: "); Serial.println(dmxStartAddress);
  Serial.println("Ready.");
}

// ---------------------------------------------------------------------
// loop
// ---------------------------------------------------------------------
void loop()
{
  uint16_t code = artnetnode.read();

  if (code == OpDmx && dmx_updated) {
    dmx_updated = false;
    parseControlChannels();
  }

  advancePatternTick();
  renderOutputs();

  FastLED[0].showLeds(button_brightness);
  FastLED[1].showLeds(output_one_brightness);
  FastLED[2].showLeds(output_two_brightness);
}

// ---------------------------------------------------------------------
// End of M5AtomLite_LEDStrip_Fixture
// ---------------------------------------------------------------------
