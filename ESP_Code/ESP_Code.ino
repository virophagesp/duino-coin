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

#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>


// ---------------------- General settings ---------------------- //
// Change the part in brackets to your Duino-Coin username
extern char *DUCO_USER = "my_cool_username";
// Change the part in brackets to your mining key (if you have set it in the wallet)
extern char *MINER_KEY = "mySecretPass";
// Change the part in brackets if you want to set a custom miner name
// Use Auto to autogenerate, None for no custom identifier
extern char *RIG_IDENTIFIER = "None";
// Change the part in brackets to your WiFi name
extern const char SSID[] = "SSID";
// Change the part in brackets to your WiFi password
extern const char PASSWORD[] = "PASSW0RD";
// -------------------------------------------------------------- //

// -------------------- Advanced options ------------------------ //
// Replace HIGH with LOW to switch light off during mining, only works if LED blinking disabled
#define LED_DEFAULT HIGH
// -------------------------------------------------------------- //

// ---------------- Variables and definitions ------------------- //
// You generally do not need to edit stuff below this line
// unless you're know what you're doing.

#define SOFTWARE_VERSION "4.3-experimental"
extern unsigned int hashrate = 0;
extern unsigned int difficulty = 0;
extern String WALLET_ID = "";

IPAddress DNS_SERVER(1, 1, 1, 1); // Cloudflare DNS server


class DSHA1 {
    
public:
    static const size_t OUTPUT_SIZE = 20;

    DSHA1() {
        initialize(s);
    }

    DSHA1 &write(const unsigned char *data, size_t len) {
        size_t bufsize = bytes % 64;
        if (bufsize && bufsize + len >= 64) {
            memcpy(buf + bufsize, data, 64 - bufsize);
            bytes += 64 - bufsize;
            data += 64 - bufsize;
            transform(s, buf);
            bufsize = 0;
        }
        while (len >= 64) {
            transform(s, data);
            bytes += 64;
            data += 64;
            len -= 64;
        }
        if (len > 0) {
            memcpy(buf + bufsize, data, len);
            bytes += len;
        }
        return *this;
    }

    void finalize(unsigned char hash[OUTPUT_SIZE]) {
        const unsigned char pad[64] = {0x80};
        unsigned char sizedesc[8];
        writeBE64(sizedesc, bytes << 3);
        write(pad, 1 + ((119 - (bytes % 64)) % 64));
        write(sizedesc, 8);
        writeBE32(hash, s[0]);
        writeBE32(hash + 4, s[1]);
        writeBE32(hash + 8, s[2]);
        writeBE32(hash + 12, s[3]);
        writeBE32(hash + 16, s[4]);
    }

    DSHA1 &reset() {
        bytes = 0;
        initialize(s);
        return *this;
    }

    // Warmup the cache and get a boost in performance
    DSHA1 &warmup() {
        uint8_t warmup[20];
        this->write((uint8_t *)"warmupwarmupwa", 20).finalize(warmup);
        return *this;
    }

private:
    uint32_t s[5];
    unsigned char buf[64];
    uint64_t bytes;

    const uint32_t k1 = 0x5A827999ul;
    const uint32_t k2 = 0x6ED9EBA1ul;
    const uint32_t k3 = 0x8F1BBCDCul;
    const uint32_t k4 = 0xCA62C1D6ul;

    uint32_t inline f1(uint32_t b, uint32_t c, uint32_t d) { return d ^ (b & (c ^ d)); }
    uint32_t inline f2(uint32_t b, uint32_t c, uint32_t d) { return b ^ c ^ d; }
    uint32_t inline f3(uint32_t b, uint32_t c, uint32_t d) { return (b & c) | (d & (b | c)); }

    uint32_t inline left(uint32_t x) { return (x << 1) | (x >> 31); }

    void inline Round(uint32_t a, uint32_t &b, uint32_t c, uint32_t d, uint32_t &e,
                      uint32_t f, uint32_t k, uint32_t w) {
        e += ((a << 5) | (a >> 27)) + f + k + w;
        b = (b << 30) | (b >> 2);
    }

    void initialize(uint32_t s[5]) {
        s[0] = 0x67452301ul;
        s[1] = 0xEFCDAB89ul;
        s[2] = 0x98BADCFEul;
        s[3] = 0x10325476ul;
        s[4] = 0xC3D2E1F0ul;
    }

    void transform(uint32_t *s, const unsigned char *chunk) {
        uint32_t a = s[0], b = s[1], c = s[2], d = s[3], e = s[4];
        uint32_t w0, w1, w2, w3, w4, w5, w6, w7, w8, w9, w10, w11, w12, w13, w14, w15;

        Round(a, b, c, d, e, f1(b, c, d), k1, w0 = readBE32(chunk + 0));
        Round(e, a, b, c, d, f1(a, b, c), k1, w1 = readBE32(chunk + 4));
        Round(d, e, a, b, c, f1(e, a, b), k1, w2 = readBE32(chunk + 8));
        Round(c, d, e, a, b, f1(d, e, a), k1, w3 = readBE32(chunk + 12));
        Round(b, c, d, e, a, f1(c, d, e), k1, w4 = readBE32(chunk + 16));
        Round(a, b, c, d, e, f1(b, c, d), k1, w5 = readBE32(chunk + 20));
        Round(e, a, b, c, d, f1(a, b, c), k1, w6 = readBE32(chunk + 24));
        Round(d, e, a, b, c, f1(e, a, b), k1, w7 = readBE32(chunk + 28));
        Round(c, d, e, a, b, f1(d, e, a), k1, w8 = readBE32(chunk + 32));
        Round(b, c, d, e, a, f1(c, d, e), k1, w9 = readBE32(chunk + 36));
        Round(a, b, c, d, e, f1(b, c, d), k1, w10 = readBE32(chunk + 40));
        Round(e, a, b, c, d, f1(a, b, c), k1, w11 = readBE32(chunk + 44));
        Round(d, e, a, b, c, f1(e, a, b), k1, w12 = readBE32(chunk + 48));
        Round(c, d, e, a, b, f1(d, e, a), k1, w13 = readBE32(chunk + 52));
        Round(b, c, d, e, a, f1(c, d, e), k1, w14 = readBE32(chunk + 56));
        Round(a, b, c, d, e, f1(b, c, d), k1, w15 = readBE32(chunk + 60));

        Round(e, a, b, c, d, f1(a, b, c), k1, w0 = left(w0 ^ w13 ^ w8 ^ w2));
        Round(d, e, a, b, c, f1(e, a, b), k1, w1 = left(w1 ^ w14 ^ w9 ^ w3));
        Round(c, d, e, a, b, f1(d, e, a), k1, w2 = left(w2 ^ w15 ^ w10 ^ w4));
        Round(b, c, d, e, a, f1(c, d, e), k1, w3 = left(w3 ^ w0 ^ w11 ^ w5));
        Round(a, b, c, d, e, f2(b, c, d), k2, w4 = left(w4 ^ w1 ^ w12 ^ w6));
        Round(e, a, b, c, d, f2(a, b, c), k2, w5 = left(w5 ^ w2 ^ w13 ^ w7));
        Round(d, e, a, b, c, f2(e, a, b), k2, w6 = left(w6 ^ w3 ^ w14 ^ w8));
        Round(c, d, e, a, b, f2(d, e, a), k2, w7 = left(w7 ^ w4 ^ w15 ^ w9));
        Round(b, c, d, e, a, f2(c, d, e), k2, w8 = left(w8 ^ w5 ^ w0 ^ w10));
        Round(a, b, c, d, e, f2(b, c, d), k2, w9 = left(w9 ^ w6 ^ w1 ^ w11));
        Round(e, a, b, c, d, f2(a, b, c), k2, w10 = left(w10 ^ w7 ^ w2 ^ w12));
        Round(d, e, a, b, c, f2(e, a, b), k2, w11 = left(w11 ^ w8 ^ w3 ^ w13));
        Round(c, d, e, a, b, f2(d, e, a), k2, w12 = left(w12 ^ w9 ^ w4 ^ w14));
        Round(b, c, d, e, a, f2(c, d, e), k2, w13 = left(w13 ^ w10 ^ w5 ^ w15));
        Round(a, b, c, d, e, f2(b, c, d), k2, w14 = left(w14 ^ w11 ^ w6 ^ w0));
        Round(e, a, b, c, d, f2(a, b, c), k2, w15 = left(w15 ^ w12 ^ w7 ^ w1));

        Round(d, e, a, b, c, f2(e, a, b), k2, w0 = left(w0 ^ w13 ^ w8 ^ w2));
        Round(c, d, e, a, b, f2(d, e, a), k2, w1 = left(w1 ^ w14 ^ w9 ^ w3));
        Round(b, c, d, e, a, f2(c, d, e), k2, w2 = left(w2 ^ w15 ^ w10 ^ w4));
        Round(a, b, c, d, e, f2(b, c, d), k2, w3 = left(w3 ^ w0 ^ w11 ^ w5));
        Round(e, a, b, c, d, f2(a, b, c), k2, w4 = left(w4 ^ w1 ^ w12 ^ w6));
        Round(d, e, a, b, c, f2(e, a, b), k2, w5 = left(w5 ^ w2 ^ w13 ^ w7));
        Round(c, d, e, a, b, f2(d, e, a), k2, w6 = left(w6 ^ w3 ^ w14 ^ w8));
        Round(b, c, d, e, a, f2(c, d, e), k2, w7 = left(w7 ^ w4 ^ w15 ^ w9));
        Round(a, b, c, d, e, f3(b, c, d), k3, w8 = left(w8 ^ w5 ^ w0 ^ w10));
        Round(e, a, b, c, d, f3(a, b, c), k3, w9 = left(w9 ^ w6 ^ w1 ^ w11));
        Round(d, e, a, b, c, f3(e, a, b), k3, w10 = left(w10 ^ w7 ^ w2 ^ w12));
        Round(c, d, e, a, b, f3(d, e, a), k3, w11 = left(w11 ^ w8 ^ w3 ^ w13));
        Round(b, c, d, e, a, f3(c, d, e), k3, w12 = left(w12 ^ w9 ^ w4 ^ w14));
        Round(a, b, c, d, e, f3(b, c, d), k3, w13 = left(w13 ^ w10 ^ w5 ^ w15));
        Round(e, a, b, c, d, f3(a, b, c), k3, w14 = left(w14 ^ w11 ^ w6 ^ w0));
        Round(d, e, a, b, c, f3(e, a, b), k3, w15 = left(w15 ^ w12 ^ w7 ^ w1));

        Round(c, d, e, a, b, f3(d, e, a), k3, w0 = left(w0 ^ w13 ^ w8 ^ w2));
        Round(b, c, d, e, a, f3(c, d, e), k3, w1 = left(w1 ^ w14 ^ w9 ^ w3));
        Round(a, b, c, d, e, f3(b, c, d), k3, w2 = left(w2 ^ w15 ^ w10 ^ w4));
        Round(e, a, b, c, d, f3(a, b, c), k3, w3 = left(w3 ^ w0 ^ w11 ^ w5));
        Round(d, e, a, b, c, f3(e, a, b), k3, w4 = left(w4 ^ w1 ^ w12 ^ w6));
        Round(c, d, e, a, b, f3(d, e, a), k3, w5 = left(w5 ^ w2 ^ w13 ^ w7));
        Round(b, c, d, e, a, f3(c, d, e), k3, w6 = left(w6 ^ w3 ^ w14 ^ w8));
        Round(a, b, c, d, e, f3(b, c, d), k3, w7 = left(w7 ^ w4 ^ w15 ^ w9));
        Round(e, a, b, c, d, f3(a, b, c), k3, w8 = left(w8 ^ w5 ^ w0 ^ w10));
        Round(d, e, a, b, c, f3(e, a, b), k3, w9 = left(w9 ^ w6 ^ w1 ^ w11));
        Round(c, d, e, a, b, f3(d, e, a), k3, w10 = left(w10 ^ w7 ^ w2 ^ w12));
        Round(b, c, d, e, a, f3(c, d, e), k3, w11 = left(w11 ^ w8 ^ w3 ^ w13));
        Round(a, b, c, d, e, f2(b, c, d), k4, w12 = left(w12 ^ w9 ^ w4 ^ w14));
        Round(e, a, b, c, d, f2(a, b, c), k4, w13 = left(w13 ^ w10 ^ w5 ^ w15));
        Round(d, e, a, b, c, f2(e, a, b), k4, w14 = left(w14 ^ w11 ^ w6 ^ w0));
        Round(c, d, e, a, b, f2(d, e, a), k4, w15 = left(w15 ^ w12 ^ w7 ^ w1));

        Round(b, c, d, e, a, f2(c, d, e), k4, w0 = left(w0 ^ w13 ^ w8 ^ w2));
        Round(a, b, c, d, e, f2(b, c, d), k4, w1 = left(w1 ^ w14 ^ w9 ^ w3));
        Round(e, a, b, c, d, f2(a, b, c), k4, w2 = left(w2 ^ w15 ^ w10 ^ w4));
        Round(d, e, a, b, c, f2(e, a, b), k4, w3 = left(w3 ^ w0 ^ w11 ^ w5));
        Round(c, d, e, a, b, f2(d, e, a), k4, w4 = left(w4 ^ w1 ^ w12 ^ w6));
        Round(b, c, d, e, a, f2(c, d, e), k4, w5 = left(w5 ^ w2 ^ w13 ^ w7));
        Round(a, b, c, d, e, f2(b, c, d), k4, w6 = left(w6 ^ w3 ^ w14 ^ w8));
        Round(e, a, b, c, d, f2(a, b, c), k4, w7 = left(w7 ^ w4 ^ w15 ^ w9));
        Round(d, e, a, b, c, f2(e, a, b), k4, w8 = left(w8 ^ w5 ^ w0 ^ w10));
        Round(c, d, e, a, b, f2(d, e, a), k4, w9 = left(w9 ^ w6 ^ w1 ^ w11));
        Round(b, c, d, e, a, f2(c, d, e), k4, w10 = left(w10 ^ w7 ^ w2 ^ w12));
        Round(a, b, c, d, e, f2(b, c, d), k4, w11 = left(w11 ^ w8 ^ w3 ^ w13));
        Round(e, a, b, c, d, f2(a, b, c), k4, w12 = left(w12 ^ w9 ^ w4 ^ w14));
        Round(d, e, a, b, c, f2(e, a, b), k4, left(w13 ^ w10 ^ w5 ^ w15));
        Round(c, d, e, a, b, f2(d, e, a), k4, left(w14 ^ w11 ^ w6 ^ w0));
        Round(b, c, d, e, a, f2(c, d, e), k4, left(w15 ^ w12 ^ w7 ^ w1));

        s[0] += a;
        s[1] += b;
        s[2] += c;
        s[3] += d;
        s[4] += e;
    }

    uint32_t static inline readBE32(const unsigned char *ptr) {
        return __builtin_bswap32(*(uint32_t *)ptr);
    }

    void static inline writeBE32(unsigned char *ptr, uint32_t x) {
        *(uint32_t *)ptr = __builtin_bswap32(x);
    }

    void static inline writeBE64(unsigned char *ptr, uint64_t x) {
        *(uint64_t *)ptr = __builtin_bswap64(x);
    }
};


template <unsigned int max_digits>
class Counter {

public:
  Counter() { reset(); }

  void reset() {
    memset(buffer, '0', max_digits);
    buffer[max_digits] = '\0';
    val = 0;
    len = 1;
  }

  inline Counter &operator++() {
    inc_string(buffer + max_digits - 1);
    ++val;
    return *this;
  }

  inline operator unsigned int() const { return val; }
  inline const char *c_str() const { return buffer + max_digits - len; }
  inline size_t strlen() const { return len; }

protected:
  inline void inc_string(char *c) {
    // In theory, the line below should be uncommented to avoid writing outside the buffer. In practice however,
    // with max_digits set to 10 or more, we can fit all possible unsigned 32-bit integers in the buffer.
    // The check is skipped to gain a small extra speed improvement.
    // if (c >= buffer) return;

    if (*c < '9') {
      *c += 1;
    }
    else {
      *c = '0';
      inc_string(c - 1);
      len = max(max_digits - (c - buffer) + 1, len);
    }
  }

protected:
  char buffer[max_digits + 1];
  unsigned int val;
  size_t len;
};


// https://github.com/esp8266/Arduino/blob/master/cores/esp8266/TypeConversion.cpp
const char base36Chars[36] PROGMEM = {
    '0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 
    'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z'
};

const uint8_t base36CharValues[75] PROGMEM{
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 0, 0, 0, 0, 0, 0, 0,                                                                        // 0 to 9
    10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 0, 0, 0, 0, 0, 0, // Upper case letters
    10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35                    // Lower case letters
};

#define SPC_TOKEN ' '
#define END_TOKEN '\n'
#define SEP_TOKEN ','
#define IOT_TOKEN '@'

struct MiningConfig {
    String host = "";
    int port = 0;
    String DUCO_USER = "";
    String RIG_IDENTIFIER = "";
    String MINER_KEY = "";
    String MINER_VER = SOFTWARE_VERSION;
    // Normal 32 diff
    String START_DIFF = "ESP32";

    MiningConfig(String DUCO_USER, String RIG_IDENTIFIER, String MINER_KEY)
            : DUCO_USER(DUCO_USER), RIG_IDENTIFIER(RIG_IDENTIFIER), MINER_KEY(MINER_KEY) {}
};

class MiningJob {

public:
    MiningConfig *config;

    MiningJob(MiningConfig *config) {
        this->config = config;
        this->client_buffer = "";
        dsha1 = new DSHA1();
        dsha1->warmup();

        String AutoRigName = "";

        uint64_t chip_id = ESP.getEfuseMac();
        uint16_t chip = (uint16_t)(chip_id >> 32); // Prepare to print a 64 bit value into a char array
        char fullChip[23];
        snprintf(fullChip, 23, "%04X%08X", chip,
                (uint32_t)chip_id); // Store the (actually) 48 bit chip_id into a char array

        chipID = String(fullChip);

        if (strcmp(config->RIG_IDENTIFIER.c_str(), "Auto") == 0) {
            // Autogenerate ID if required
            AutoRigName = "ESP32-" + String(fullChip);
            AutoRigName.toUpperCase();
            config->RIG_IDENTIFIER = AutoRigName.c_str();
        }

    }

    bool max_micros_elapsed(unsigned long current, unsigned long max_elapsed) {
        static unsigned long _start = 0;

        if ((current - _start) > max_elapsed) {
            _start = current;
            return true;
        }
        return false;
    }

    void handleSystemEvents(void) {
        delay(10); // Required vTaskDelay by ESP-IDF
        yield();
    }

    void mine() {
        if (!client.connected()) {
            unsigned int stopWatch = millis();
            while (!client.connect(config->host.c_str(), config->port)) {
                if (max_micros_elapsed(micros(), 100000)) {
                    handleSystemEvents();
                } 
                if (millis()-stopWatch>100000) ESP.restart();
            }
            
            waitForClientData();
        }

        client.print("JOB," +
                     String(config->DUCO_USER) +
                     SEP_TOKEN + config->START_DIFF + 
                     SEP_TOKEN + String(config->MINER_KEY) + 
                     END_TOKEN);

        waitForClientData();

        // Create a non-constant copy of the input string
        char *job_str_copy = strdup(client_buffer.c_str());

        if (job_str_copy) {
            String tokens[3];
            char *token = strtok(job_str_copy, ",");
            for (int i = 0; token != NULL && i < 3; i++) {
                tokens[i] = token;
                token = strtok(NULL, ",");
            }

            last_block_hash = tokens[0];
            expected_hash_str = tokens[1];
            hexStringToUint8Array(expected_hash_str, expected_hash, 20);
            difficulty = tokens[2].toInt() * 100 + 1;

            // Free the memory allocated by strdup
            free(job_str_copy);
        }
          
        dsha1->reset().write((const unsigned char *)getLastBlockHash().c_str(), getLastBlockHash().length());

        int start_time = micros();
        max_micros_elapsed(start_time, 0);
        for (Counter<10> counter; counter < difficulty; ++counter) {
            DSHA1 ctx = *dsha1;
            ctx.write((const unsigned char *)counter.c_str(), counter.strlen()).finalize(hashArray);
            
            #if defined(ESP32)
                #define SYSTEM_TIMEOUT 100000 // 10ms for esp32 looks like the lowest value without false watchdog triggers
            #else 
                #define SYSTEM_TIMEOUT 500000 // 50ms for 8266 for same reason as above
            #endif
            if (max_micros_elapsed(micros(), SYSTEM_TIMEOUT)) {
                handleSystemEvents();
            } 

            if (memcmp(getExpectedHash(), hashArray, 20) == 0) {
                unsigned long elapsed_time = micros() - start_time;
                float elapsed_time_s = elapsed_time * .000001f;

                hashrate = counter / elapsed_time_s;

                client.print(String(counter) +
                            SEP_TOKEN + String(hashrate) +
                            SEP_TOKEN + MINER_BANNER +
                            SPC_TOKEN + config->MINER_VER +
                            SEP_TOKEN + config->RIG_IDENTIFIER +
                            SEP_TOKEN + "DUCOID" + String(chipID) +
                            SEP_TOKEN + String(WALLET_ID) +
                            END_TOKEN);

                waitForClientData();
                
                break;
            }
        }
    }

private:
    String client_buffer;
    uint8_t hashArray[20];
    String last_block_hash;
    String expected_hash_str;
    uint8_t expected_hash[20];
    DSHA1 *dsha1;
    WiFiClient client;
    String chipID = "";

    String MINER_BANNER = "Official ESP32 Miner";

    uint8_t *hexStringToUint8Array(const String &hexString, uint8_t *uint8Array, const uint32_t arrayLength) {
        assert(hexString.length() >= arrayLength * 2);
        const char *hexChars = hexString.c_str();
        for (uint32_t i = 0; i < arrayLength; ++i) {
            uint8Array[i] = (pgm_read_byte(base36CharValues + hexChars[i * 2] - '0') << 4) + pgm_read_byte(base36CharValues + hexChars[i * 2 + 1] - '0');
        }
        return uint8Array;
    }

    void waitForClientData() {
        client_buffer = "";
        unsigned int stopWatch = millis();
        while (client.connected()) {
            if (client.available()) {
                client_buffer = client.readStringUntil(END_TOKEN);
                if (client_buffer.length() == 1 && client_buffer[0] == END_TOKEN)
                    client_buffer = "???\n"; // NOTE: Should never happen
                break;
            }
            if (max_micros_elapsed(micros(), 100000)) {
                handleSystemEvents();
            }
            if (millis()-stopWatch>120000) {
              ESP.restart();
            }
        }
    }

    const String &getLastBlockHash() const { return last_block_hash; }
    const uint8_t *getExpectedHash() const { return expected_hash; }
};


MiningJob *job;

void setup() {
    MiningConfig *configuration = new MiningConfig(
        DUCO_USER,
        RIG_IDENTIFIER,
        MINER_KEY
    );

    pinMode(2, OUTPUT);

    WALLET_ID = String(random(0, 2811)); // Needed for miner grouping in the wallet
    job = new MiningJob(configuration);

    WiFi.mode(WIFI_STA); // Setup ESP in client mode
    //WiFi.disconnect(true);
    WiFi.setSleep(false);
    
    WiFi.begin(SSID, PASSWORD);
    while(WiFi.status() != WL_CONNECTED) {
        delay(100);
    }
    while (WiFi.status() != WL_CONNECTED 
            || WiFi.localIP() == IPAddress(0, 0, 0, 0)
            || WiFi.localIP() == IPAddress(192, 168, 4, 2) 
            || WiFi.localIP() == IPAddress(192, 168, 4, 3)) {
        WiFi.disconnect();
        delay(500);
        WiFi.reconnect();
        delay(500);
    }
    
    WiFi.config(WiFi.localIP(), WiFi.gatewayIP(), WiFi.subnetMask(), DNS_SERVER);

    String input = "";
    int waitTime = 1;
    int poolIndex = 0;

    while (input == "") {
        delay(waitTime * 1000);
        
        WiFiClientSecure client;
        HTTPClient https;
        client.setInsecure();

        https.begin(client, "https://server.duinocoin.com/getPool");
        https.addHeader("Accept", "*/*");
        
        int httpCode = https.GET();

        if (httpCode == HTTP_CODE_OK || httpCode == HTTP_CODE_MOVED_PERMANENTLY) {
            input = https.getString();
        } else {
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
        https.end();
        
        // Increase wait time till a maximum of 32 seconds
        // (addresses: Limit connection requests on failure in ESP boards #1041)
        waitTime *= 2;
        if (waitTime > 32) {
            ESP.restart();
            abort();
        }
      }

    // Thanks @ricaun for the code
    DynamicJsonDocument doc(256);
    deserializeJson(doc, input);

    configuration->host = doc["ip"].as<String>().c_str();
    configuration->port = doc["port"].as<int>();

    // Fastest clock mode for 32s
    setCpuFrequencyMhz(240);

    digitalWrite(2, LED_DEFAULT);
}

void loop() {
  job->mine();
}
