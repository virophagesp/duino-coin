/*
   ____  __  __  ____  _  _  _____       ___  _____  ____  _  _
  (  _ \(  )(  )(_  _)( \( )(  _  )___  / __)(  _  )(_  _)( \( )
   )(_) ))(__)(  _)(_  )  (  )(_)((___)( (__  )(_)(  _)(_  )  (
  (____/(______)(____)(_)\_)(_____)     \___)(_____)(____)(_)\_)
  Official code for all ESP8266/32 boards            version 4.3
  Main .ino file

  The Duino-Coin Team & Community 2019-2024 © MIT Licensed
  https://duinocoin.com
  https://github.com/revoxhere/duino-coin

  If you don't know where to start, visit official website and navigate to
  the Getting Started page. Have fun mining!

  To edit the variables (username, WiFi settings, etc.) use the Settings.h tab!
*/

/* If optimizations cause problems, change them to -O0 (the default) */
#pragma GCC optimize("-Ofast")

/* If during compilation the line below causes a
  "fatal error: arduinoJson.h: No such file or directory"
  message to occur; it means that you do NOT have the
  ArduinoJSON library installed. To install it,
  go to the below link and follow the instructions:
  https://github.com/revoxhere/duino-coin/issues/832 */
#include <ArduinoJson.h>

#include <ESPmDNS.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <WiFiClientSecure.h>

#include <WiFiUdp.h>
#include <ArduinoOTA.h>
#include <WiFiClient.h>
#include <Ticker.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "MiningJob.h"
#include "Settings.h"

// Install TridentTD_EasyFreeRTOS32 if you get an error
#include <TridentTD_EasyFreeRTOS32.h>

void RestartESP(String msg) {
  ESP.restart();
  abort();
}

namespace {
    MiningConfig *configuration = new MiningConfig(
        DUCO_USER,
        RIG_IDENTIFIER,
        MINER_KEY
    );

    EasyMutex mutexClientData, mutexConnectToServer;

    void UpdateHostPort(String input) {
        // Thanks @ricaun for the code
        DynamicJsonDocument doc(256);
        deserializeJson(doc, input);
        const char *name = doc["name"];

        configuration->host = doc["ip"].as<String>().c_str();
        configuration->port = doc["port"].as<int>();
        node_id = String(name);
    }

    void VerifyWifi() {
      while (WiFi.status() != WL_CONNECTED 
              || WiFi.localIP() == IPAddress(0, 0, 0, 0)
              || WiFi.localIP() == IPAddress(192, 168, 4, 2) 
              || WiFi.localIP() == IPAddress(192, 168, 4, 3)) {
          WiFi.disconnect();
          delay(500);
          WiFi.reconnect();
          delay(500);
      }
    }

    String httpGetString(String URL) {
        String payload = "";
        
        WiFiClientSecure client;
        HTTPClient https;
        client.setInsecure();

        https.begin(client, URL);
        https.addHeader("Accept", "*/*");
        
        int httpCode = https.GET();

        if (httpCode == HTTP_CODE_OK || httpCode == HTTP_CODE_MOVED_PERMANENTLY) {
            payload = https.getString();
        } else {
            VerifyWifi();
        }
        https.end();
        return payload;
    }

    void SelectNode() {
        String input = "";
        int waitTime = 1;
        int poolIndex = 0;

        while (input == "") {
            delay(waitTime * 1000);
            
            input = httpGetString("https://server.duinocoin.com/getPool");
            
            // Increase wait time till a maximum of 32 seconds
            // (addresses: Limit connection requests on failure in ESP boards #1041)
            waitTime *= 2;
            if (waitTime > 32) 
                RestartESP("Node fetch unavailable");
        }

        UpdateHostPort(input);
      }

    void SetupWifi() {
      WiFi.begin(SSID, PASSWORD);
      while(WiFi.status() != WL_CONNECTED) {
          delay(100);
      }
      VerifyWifi();
      
      WiFi.config(WiFi.localIP(), WiFi.gatewayIP(), WiFi.subnetMask(), DNS_SERVER);

      SelectNode();
    }

    void SetupOTA() {
        // Prepare OTA handler
        ArduinoOTA.onStart([]()
                           { 
                           });
        ArduinoOTA.onEnd([]()
                         { 
                         });
        ArduinoOTA.onProgress([](unsigned int progress, unsigned int total)
                              { 
                              });
        ArduinoOTA.onError([](ota_error_t error)
                           {
                           });

        ArduinoOTA.setHostname(RIG_IDENTIFIER); // Give port a name
        ArduinoOTA.begin();
    }

} // End of namespace

MiningJob *job;

void setup() {
    pinMode(LED_BUILTIN, OUTPUT);

    WALLET_ID = String(random(0, 2811)); // Needed for miner grouping in the wallet
    job = new MiningJob(0, configuration);

    WiFi.mode(WIFI_STA); // Setup ESP in client mode
    //WiFi.disconnect(true);
    WiFi.setSleep(false);
    
    SetupWifi();
    SetupOTA();

    // Fastest clock mode for 32s
    setCpuFrequencyMhz(240);

    job->blink(BLINK_SETUP_COMPLETE);

    mutexClientData = xSemaphoreCreateMutex();
    mutexConnectToServer = xSemaphoreCreateMutex();

    xTaskCreatePinnedToCore(system_events_func, "system_events_func", 10000, NULL, 1, NULL, 0);
}

void system_events_func(void* parameter) {
  while (true) {
    delay(10);
    ArduinoOTA.handle();
  }
}

void loop() {
  job->mine();
}
