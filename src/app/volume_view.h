// What the volume controls show for the followed zone's outputs: the number in the controls bar,
// each output's value in its own unit, the slider's scale. Pure, so the host tests build it
// (test/test_volume_view). The rules for a group (a zone of several outputs) follow the music
// server's own app: every output keeps its own level, the bar names the followed one.
#pragma once

#include <Arduino.h>

#include <cmath>
#include <cstdio>

namespace ui::volview {

// An output with any kind of volume: "number", "db" or "incremental" (- / + only).
template <class Output>
bool hasVolume(const Output &o) { return o.volumeType.length() > 0; }

// An output a slider can set: "number" or "db".
template <class Output>
bool hasAbsolute(const Output &o) { return o.volumeType == "number" || o.volumeType == "db"; }

// The output the bar's number stands for: the first with a volume (the zone's first output is
// the one a group was made from). -1 when no output has a volume.
template <class Outputs>
int followed(const Outputs &outputs) {
    int i = 0;
    for (const auto &o : outputs) {
        if (hasVolume(o)) return i;
        i++;
    }
    return -1;
}

// "-23.5 dB" or "42".
template <class Output>
String text(float value, const Output &o) {
    char buf[24];
    if (o.volumeType == "db") snprintf(buf, sizeof buf, "%.1f dB", value);
    else snprintf(buf, sizeof buf, "%.0f", value);
    return buf;
}

// The bar's number: the followed output ("muted" when it is), then " +N" for the N other outputs
// that have a volume of their own, so a group reads "42 +1". An incremental followed output has
// no number: "+1" alone, or nothing.
template <class Outputs>
String barText(const Outputs &outputs) {
    int f = followed(outputs);
    if (f < 0) return "";
    int others = 0, i = 0;
    String out;
    for (const auto &o : outputs) {
        if (i == f) {
            if (o.muted) out = "muted";
            else if (hasAbsolute(o)) out = text(o.value, o);
        } else if (hasVolume(o)) others++;
        i++;
    }
    if (others) out += (out.length() ? " +" : "+") + String(others);
    return out;
}

// The slider's range is 0..sliderMax, one position per step.
template <class Output>
int32_t sliderMax(const Output &o) {
    float step = o.step > 0 ? o.step : 1;
    return (int32_t)lroundf((o.max - o.min) / step);
}

template <class Output>
int32_t sliderPos(const Output &o) {
    float step = o.step > 0 ? o.step : 1;
    return (int32_t)lroundf((o.value - o.min) / step);
}

template <class Output>
float sliderToVolume(const Output &o, int32_t pos) {
    float step = o.step > 0 ? o.step : 1;
    return o.min + pos * step;
}

}  // namespace ui::volview
