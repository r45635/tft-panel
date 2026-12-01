// Lets ArduinoJson parse an HTTP answer straight from the socket without taking a pause for the
// end of the answer.
//
// 🪤 deserializeJson(doc, http.getStream()) reads through NetworkClient::readBytes(), which stops
// at the first read() < 0. NetworkClientSecure::read() returns -1 whenever no decrypted byte is
// waiting at that instant (avail <= 0), while the connection is still open and the rest of the
// answer is on its way. On the LAN the whole answer is already there; over the Internet a 23 KB
// lyrics answer arrives in several TLS records, and a gap between two of them ended the parse
// with IncompleteInput (2026-11-30, TFT-LYRICS-API from 140 ms away: 2 of 4 lookups, though the
// server had sent every byte). http.setTimeout() does not help: the timeout is never reached.
//
// This reader treats "nothing yet" as nothing yet: it waits while the connection is open, up to
// `gapMs` without a byte, and ends only on a closed connection with nothing left, or on that gap.
// ArduinoJson takes any class with read() and readBytes() as a reader.
#pragma once

#include <Arduino.h>
#include <HTTPClient.h>

namespace net {

class PatientReader {
public:
    PatientReader(HTTPClient &http, uint32_t gapMs) : http_(http), stream_(http.getStreamPtr()), gapMs_(gapMs) {}

    int read() {
        char c;
        return readBytes(&c, 1) ? static_cast<unsigned char>(c) : -1;
    }

    size_t readBytes(char *buffer, size_t length) {
        size_t got = 0;
        uint32_t lastByte = millis();
        while (got < length && stream_) {
            int avail = stream_->available();
            if (avail > 0) {
                size_t want = length - got < (size_t)avail ? length - got : (size_t)avail;
                int n = stream_->read(reinterpret_cast<uint8_t *>(buffer) + got, want);
                if (n > 0) {
                    got += n;
                    lastByte = millis();
                    continue;
                }
            } else if (!http_.connected()) {
                break;   // closed, and nothing left to read: the answer is over
            }
            if (millis() - lastByte > gapMs_) break;
            delay(1);
        }
        return got;
    }

private:
    HTTPClient &http_;
    NetworkClient *stream_;
    uint32_t gapMs_;
};

}  // namespace net
