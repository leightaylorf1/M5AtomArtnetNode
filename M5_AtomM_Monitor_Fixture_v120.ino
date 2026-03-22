

/*
Example, transmit all received ArtNet messages (DMX) out of the serial port in plain text.

Stephan Ruloff 2016-2019
https://github.com/rstephan


*/
#include <ArtnetnodeWifi.h>
#include <FastLED.h>
#include <M5Atom.h>

WiFiUDP UdpSend;
ArtnetnodeWifi artnetnode;
// define info for project text
// const char* INFO[] = {"version", "Short_Name", "Long_Name", "M5-AromM_Monitor_Fixture"};
// const char* INFOA[] = {"v120", "M5AtomM-ArtNet", "M5-Atom-Matrix-Art-Net-Node-", "Fixture_Name"};
//Wifi settings
// DEFINE HERE THE KNOWN NETWORKS
const char* KNOWN_SSID[] = {"ArtNET","Drel2Net_Yellow", "Drel2Net_Green", "Drel2Net", "Drel2Net_Net2", "Drel2Net_Net5", "iiOTPhone"};
const char* KNOWN_PASSWORD[] = {"goodlife","FOLK298811", "FOLK298811", "FOLK298811", "FOLK298811", "FOLK298811", "folk298811"};
const int   KNOWN_SSID_COUNT = sizeof(KNOWN_SSID) / sizeof(KNOWN_SSID[0]); // number of known networks
//FastLED Setup
const uint16_t max_strip_pixels = 720;      // NeoPiexel in case of M5 Atom GPIO Pin Connected String
const uint16_t max_backlight_pixels = 720;  // NeoPiexel in case of M5 Atom GPIO Pin Connected String
const uint16_t max_button_pixels = 25;      // NeoPiexel in case of M5 Atom Lite GPIO Pin Connected to Button LED or M5 Atom Matrix
uint8_t max_strip_brightness = 155;         //Set Strip Brightness
uint8_t max_backlight_brightness = 155;     //Set Strip Brightness
uint8_t max_button_brightness = 51;         //Set Strip Brightness M5 Atom Matrix is limited to 20% 51 as will heat up too much
const uint16_t max_pixels = max_button_pixels + max_strip_pixels + max_backlight_pixels ;// All Connected Addresable LEDS added to get the whole arrary size
const uint8_t white_gpio = 26;              // M5 Atom lite G26 GPIO pin (White Cable on Grove Connector)
const uint8_t yellow_gpio = 32;             // M5 Atom lite G32 GPIO pin (Yellow Cable on Grove Connector)
const uint8_t m5_button_gpio = 27;          // M5 Atom lite G27 GPIO pin (m5 atom lite button led or M5 Atom Matrix Pin)
const int m5_button_input_gpio = 39;
const uint16_t button_start = 0;
const uint16_t strip_start = max_button_pixels;
const uint16_t backlight_start = max_button_pixels + max_strip_pixels;
const uint16_t dmx_target_pixels = max_strip_pixels + max_backlight_pixels;
const uint16_t max_dmx_ch = max_pixels * 3; // 3 dmx channels per Pixel is required
CRGB leds[max_pixels];                      // Define array for FastLED 
uint8_t dmx[max_dmx_ch] = {0};              // DMX frame buffer sized for all configured pixels
uint16_t universe_uoi = 1;                  // 0 - 15
bool sendFrame = 1;
bool wifistatus = 0;
bool RGBSelect = 0;
int previousDataLength = 0;

//----------------- End Decalres ---------------------
//----------------------------------------------------

//----------------- Start WiFI CONNECT ---------------

// connect to wifi – returns true if successful or false if not
boolean ConnectWifi(void)
{
  boolean state = true;
  boolean wifiFound = false;
  int i, n;
  //int i = 0;
  Serial.begin(115200);
  FastLED.addLeds<WS2812B, m5_button_gpio, GRB>(leds, button_start, max_button_pixels); //Set up Fast LED for Button LED to provide WiFi status Feedback

  // ----------------------------------------------------------------
  // Set WiFi to station mode and disconnect from an AP if it was previously connected
  // ----------------------------------------------------------------
  // WiFi.setSleepMode(WIFI_NONE_SLEEP);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  delay(100);
  Serial.println("WiFi Station Mode Scanning Setup done");
        for (int u = 0 ; u < max_button_pixels ; u++) 
        {
          leds[u] = CRGB(139, 0, 139);
        }
        FastLED[0].showLeds(max_button_brightness); // Send FastLED data to the Button Pixel only Purple (WiFi SCAN Mode)
  
  // ----------------------------------------------------------------
  // WiFi.scanNetworks will return the number of networks found
  // ----------------------------------------------------------------
  Serial.println(F("WiFi scan start"));
  int nbVisibleNetworks = WiFi.scanNetworks();
  Serial.println(F("WiFi scan done"));
  if (nbVisibleNetworks == 0) {
    Serial.println(F("no networks found. Reset to try again"));
    while (true); // no need to go further, hang in there, will auto launch the Soft WDT reset
        for (int y = 0 ; y < max_button_pixels ; y++) 
        {
          leds[y] = CRGB(255, 255, 255);
        }
        FastLED[0].showLeds(max_button_brightness); // Send FastLED data to the Button Pixel only Orange (WiFi SCAN Mode)
        wifistatus = false;
  }

  // ----------------------------------------------------------------
  // if you arrive here at least some networks are visible
  // ----------------------------------------------------------------
  Serial.print(nbVisibleNetworks);
  Serial.println(" WiFi network(s) found");

  // ----------------------------------------------------------------
  // check if we recognize one by comparing the visible networks
  // one by one with our list of known networks
  // ----------------------------------------------------------------
  for (i = 0; i < nbVisibleNetworks; ++i) {
    Serial.println(WiFi.SSID(i)); // Print current SSID
    for (n = 0; n < KNOWN_SSID_COUNT; n++) { // walk through the list of known SSID and check for a match
      if (strcmp(KNOWN_SSID[n], WiFi.SSID(i).c_str())) {
        Serial.print(F("\tNot matching Know WiFi SSIDs "));
        Serial.println(KNOWN_SSID[n]);
      } else { // we got a match
        wifiFound = true;
        break; // n is the network index we found
      }
    } // end for each known wifi SSID
    if (wifiFound) break; // break from the "for each visible network" loop
  } // end for each visible network

  if (!wifiFound) {
        for (int t = 0 ; t < max_button_pixels ; t++) 
        {
          leds[t] = CRGB(200, 0, 0);
        }
        FastLED[0].showLeds(max_button_brightness); // Send FastLED data to the Button Pixel only Orange (WiFi SCAN Mode)
        wifistatus = false;
    Serial.println(F("no Known WiFi network identified. Reset to try again"));
    while (true); // no need to go further, hang in there, will auto launch the Soft WDT reset
  }

  // ----------------------------------------------------------------
  // if you arrive here you found 1 known SSID
  // ----------------------------------------------------------------
  Serial.print(F("\nConnecting to WiFi SSID >> "));
  Serial.println(KNOWN_SSID[n]);

  // ----------------------------------------------------------------
  // We try to connect to the WiFi network we found
  // ----------------------------------------------------------------
  WiFi.begin(KNOWN_SSID[n], KNOWN_PASSWORD[n]);

  while (WiFi.status() != WL_CONNECTED) {
    delay(250);
    Serial.print(".");
        for (int r = 0 ; r < max_button_pixels ; r++) 
        {
          leds[r] = CRGB(0, 0, 200);
        }
        FastLED[0].showLeds(max_button_brightness); // Send FastLED data to the Button Pixel only Blue Flash (WiFi connecting)
        delay(250);
        for (int p = 0 ; p < max_button_pixels ; p++) 
        {
          leds[p] = CRGB(0, 0, 0);
        }
        FastLED[0].showLeds(max_button_brightness); // Send FastLED data to the Button Pixel only Blue Flash (WiFi connecting)
  }
  Serial.println("");

  // ----------------------------------------------------------------
  // SUCCESS, you are connected to the known WiFi network
  // ----------------------------------------------------------------
  Serial.println(F("WiFi connected, your IP address is "));
  Serial.println(WiFi.localIP());  
  wifistatus = true;
  return state;
}

//----------- End WiFi Connect -----------------------

//----------------------------------------------------
//----------- Start Artnet Frame ---------------------

void onDmxFrame(uint16_t universe, uint16_t length, uint8_t sequence, uint8_t* data)
{
  if (universe != universe_uoi) return;
  boolean tail = false;


    if (length > max_dmx_ch) 
    {
    length = max_dmx_ch;
    tail = true;
    }

  if ((length % 3) != 0) {
    length -= (length % 3);
  }
   
  // send out the buffer
  for (int i = 0; i < length; i++)
  {
    dmx[i] = data[i];
  }

  for (int i = length; i < max_dmx_ch; i++)
  {
    dmx[i] = 0;
  }

  for (int i = 0; i < length / 3; i++)
  {
    int led = i + (universe - universe_uoi) * (previousDataLength /3);
    int targetLed = strip_start + led;
    if (targetLed < max_pixels)
    {
      leds[targetLed] = CRGB(data[i *3], data[i * 3 + 1], data[i *3 + 2]);
    }
  }
  previousDataLength = length;
  FastLED[1].showLeds(max_strip_brightness); // Send FastLED data to the LED Strip Pixels under DMX(ArtNet) Control
}
//-------- End Artnet Frame --------------------------

//----------------------------------------------------
//-------- Start SETUP -------------------------------
void setup()
{
  // set-up serial for debug output
  Serial.begin(115200);
  Serial.print("M5-AromM_Monitor_Fixture_v120");
  Serial.println();
  Serial.println();
  pinMode(m5_button_input_gpio, INPUT);
  // max. 17 characters
  artnetnode.setShortName("M5AtomM-ArtNet120");
  // max. 63 characters
  artnetnode.setLongName("M5-Atom-Matrix-Art-Net-Node-v120");
  // set a starting universe if you wish, defaults to 0
  artnetnode.setNumPorts(1);
  artnetnode.enableDMXOutput(0);
  artnetnode.setStartingUniverse(1);
  ConnectWifi();
      if (wifistatus == false)
    {
      for (int r = 0 ; r < max_button_pixels ; r++) 
      {
        leds[r] = CRGB(139, 0, 0);
      }
      FastLED[0].showLeds(max_button_brightness); // Send FastLED data to the Button Pixel only Red (WiFi Not Connected)
      Serial.print("Set button LED to Red WifiStatus False ");
      Serial.println();
    }
    else
    {
      for (int g = 0 ; g < max_button_pixels ; g++) 
      {
        leds[g] = CRGB(0, 139, 0);
      }
      FastLED[0].showLeds(max_button_brightness); // Send FastLED data to the Button Pixel only Green (WiFi connected)
      Serial.print("Set button LED to Green WifiStatus True ");
      Serial.println();  
    }
    // this will be called for each packet received
  artnetnode.setArtDmxCallback(onDmxFrame);
  artnetnode.begin();
  RGBSelect = digitalRead(m5_button_input_gpio);
  if (RGBSelect == HIGH)
    {
      //FastLED.addLeds<WS2812B, m5_button_gpio, GRB>(leds, 0,max_button_pixels);
      FastLED.addLeds<WS2812B, white_gpio, GRB>(leds, strip_start, max_strip_pixels);
      FastLED.addLeds<WS2812B, yellow_gpio, GRB>(leds, backlight_start, max_backlight_pixels);
      //FastLED.setBrightness(240); //Max 255
      Serial.print("RGB Set to Green-Red-Blue ");
      Serial.println(); 
    }
    else
    {
      //FastLED.addLeds<WS2812B, m5_button_gpio, GRB>(leds, 0,max_button_pixels);
      FastLED.addLeds<WS2812B, white_gpio, RGB>(leds, strip_start, max_strip_pixels);
      FastLED.addLeds<WS2812B, yellow_gpio, RGB>(leds, backlight_start, max_backlight_pixels);
      //FastLED.setBrightness(240); //Max 255 
      Serial.print("RGB Set to Red-Green-Blue ");
      Serial.println(); 
    }

  for(int v = 0; v < max_pixels; v++) 
  {
    leds[v] = CRGB::Black;
    FastLED[1].showLeds(max_strip_brightness);
    FastLED[2].showLeds(max_backlight_brightness);
  }
  Serial.print("Set LED Strip and Backlight to Black (Setup) ");
  Serial.println();
    for (int l = 0 ; l < max_pixels ; l++) 
  {
    leds[l] = CRGB(255, 255, 255);
  }

    FastLED[1].showLeds(max_strip_brightness);
    FastLED[2].showLeds(max_backlight_brightness);
    Serial.print("Set LED Strip and Backlight to Default Color (Setup) ");
    Serial.println();

}
//-------- End SETUP ---------------------------------

//----------------------------------------------------
//-------- Start Artnet Loop -------------------------
void loop()
{
  // we call the read function inside the loop
  uint16_t code = artnetnode.read();
  //artnetnode.read();
  if (code) 
  {
    if (code == OpDmx)
    {
    int rec_num; //LED Received Number
    int ch = 0;
    int availableChannels = previousDataLength;
    if (availableChannels > max_dmx_ch) {
      availableChannels = max_dmx_ch;
    }
    int pixelCount = availableChannels / 3;
    if (pixelCount > dmx_target_pixels) {
      pixelCount = dmx_target_pixels;
    }

     for(rec_num = 0; rec_num < pixelCount; rec_num++)
      {
       leds[strip_start + rec_num] = CRGB(dmx[ch], dmx[ch + 1], dmx[ch + 2]);
       ch = ch + 3;
      }
    }
    else if (code == OpPoll) 
    {
    // Keep quiet during runtime visual comparison.
    }
  FastLED[0].showLeds(max_button_brightness);
  FastLED[1].showLeds(max_strip_brightness);      // Send FastLED data to the LED Strip Pixels under DMX(ArtNet) Control
  FastLED[2].showLeds(max_backlight_brightness);  // Send FastLED data to the LED backlight Pixels under DMX(ArtNet) Control
  }
}

//-------- End Artnet Loop ---------------------------

//----------------------------------------------------
//-------- End of Program ----------------------------
