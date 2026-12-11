#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <math.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

constexpr int WIDTH = 64, HEIGHT = 32;
constexpr float TAU = 6.28318530718f;
constexpr uint32_t WINDOW_US = 40000;
constexpr uint32_t AUTO_INTERVAL = 5500;
const uint8_t adcPins[] = {1, 2, 4};
const char* bands[] = {"BASS", "MID", "TREBLE"};
const char* modes[] = {"Three-Band Spectrum",   "Energy Waves",   "Neon DNA",
                       "Kaleidoscope",          "Signal History", "Audio Stained Glass",
                       "Professional Spectrum", "Bhangra Thumka", "Musical Sand Dunes",
                       "Animated Circuit Flow"};
constexpr int MODE_COUNT = sizeof(modes) / sizeof(modes[0]);
MatrixPanel_I2S_DMA* matrix = nullptr;
uint8_t mode = 1, brightness = 100;
bool autoMode = true, autoGain = true, telemetry = true;
float sensitivity[] = {1.0f, 1.25f, 1.0f}, noiseFloor[] = {22.35f, 21.94f, 41.72f};
float dcMean[3] = {}, raw[3] = {}, clean[3] = {}, level[3] = {}, peak[3] = {};
float masterGain = 1, noiseMargin = 1.50f, referenceLevel = 65, fs = 0;
float beatAverage = 0, beatFlash = 0, dnaPhase = 0, kaleido = 0;
uint32_t frame = 0, lastBeat = 0, lastMode = 0, lastPrint = 0;
uint8_t history[3][64] = {};
uint8_t histHead = 0;
uint32_t lastHistory = 0;
float unit(float x) {
    return constrain(x, 0.0f, 1.0f);
}

float energy() {
    return (level[0] + level[1] + level[2]) / 3;
}

uint16_t rgb(int r, int g, int b) {
    return matrix->color565(constrain(r, 0, 255), constrain(g, 0, 255), constrain(b, 0, 255));
}

uint16_t bandColor(int i, float v) {
    int c = roundf(255 * unit(v));
    return rgb(i == 0 ? c : 0, i == 1 ? c : 0, i == 2 ? c : 0);
}

void acquire() {
    uint64_t sum[3] = {}, sq[3] = {};
    uint32_t n = 0, start = micros();
    while (uint32_t(micros() - start) < WINDOW_US) {
        for (int i = 0; i < 3; i++) {
            uint16_t x = analogRead(adcPins[i]);
            sum[i] += x;
            sq[i] += (uint64_t)x * x;
        }
        n++;
    }
    if (!n)
        return;
    fs = n * 1000000.0f / uint32_t(micros() - start);
    for (int i = 0; i < 3; i++) {
        double m = (double)sum[i] / n;
        dcMean[i] = m;
        raw[i] = sqrt(fmax(0.0, (double)sq[i] / n - m * m));
    }
}

void calibrate() {
    Serial.println("Pause audio: calibrating noise with DMA active");
    matrix->clearScreen();
    matrix->setTextColor(rgb(100, 100, 100));
    matrix->setCursor(2, 3);
    matrix->print("CALIBRATE");
    float power[3] = {};
    for (int j = 0; j < 60; j++) {
        acquire();
        for (int i = 0; i < 3; i++)
            power[i] += raw[i] * raw[i];
        matrix->fillRect(2, 20, (j + 1) * 60 / 60, 5, rgb(0, 160, 80));
    }
    for (int i = 0; i < 3; i++) {
        noiseFloor[i] = sqrtf(power[i] / 60);
        clean[i] = level[i] = peak[i] = 0;
        Serial.printf("%s noise %.2f\n", bands[i], noiseFloor[i]);
    }
    memset(history, 0, sizeof(history));
    histHead = 0;
    lastHistory = millis();
    referenceLevel = 65;
    beatAverage = beatFlash = 0;
    lastBeat = millis();
    matrix->clearScreen();
    Serial.println("Calibration complete");
}

void processAudio() {
    float largest = 0;
    for (int i = 0; i < 3; i++) {
        clean[i] = raw[i] > noiseFloor[i] * noiseMargin
                       ? sqrtf(fmaxf(0, raw[i] * raw[i] - noiseFloor[i] * noiseFloor[i]))
                       : 0;
        largest = fmaxf(largest, clean[i] * sensitivity[i]);
    }
    if (autoGain) {
        float target = fmaxf(40, largest);
        referenceLevel += (target > referenceLevel ? .10f : .015f) * (target - referenceLevel);
    } else
        referenceLevel = 65;
    for (int i = 0; i < 3; i++) {
        float t = unit(clean[i] * sensitivity[i] * masterGain / referenceLevel);
        level[i] += (t > level[i] ? .75f : .22f) * (t - level[i]);
        if (level[i] < .015f)
            level[i] = 0;
        peak[i] = fmaxf(level[i], peak[i] - .018f);
    }
    beatAverage = .94f * beatAverage + .06f * clean[0];
    beatFlash *= .80f;
    if (clean[0] > 15 && clean[0] > beatAverage * 1.55f && millis() - lastBeat > 180) {
        lastBeat = millis();
        beatFlash = 1;
    }
}

void spectrum() {
    matrix->clearScreen();
    matrix->setTextSize(1);
    for (int i = 0; i < 3; i++) {
        int x = 2 + 21 * i, h = roundf(level[i] * 22);
        matrix->drawRect(x, 0, 18, 24, bandColor(i, .18f));
        for (int y = 0; y < h; y++)
            matrix->drawFastHLine(x + 1, 22 - y, 16, bandColor(i, .3f + .7f * y / 22));
        if (peak[i] > .02f)
            matrix->drawFastHLine(x + 1, 22 - roundf(peak[i] * 21), 16, rgb(200, 200, 200));
        matrix->setTextColor(bandColor(i, .9f));
        matrix->setCursor(x, 24);
        matrix->print(i == 0 ? "BAS" : i == 1 ? "MID" : "TRE");
    }
}

void waves() {
    matrix->clearScreen();
    for (int i = 0; i < 3; i++) {
        float amp = 12 * level[i];
        if (amp < .2f)
            continue;
        int prev = 16;
        for (int x = 0; x < 64; x++) {
            int y = constrain(
                (int)(16 + amp * sinf(x * (.12f + i * .08f) + frame * (.16f + i * .06f))), 0, 31);
            if (x)
                matrix->drawLine(x - 1, prev, x, y, bandColor(i, 1));
            prev = y;
        }
    }
}

void dna() {
    matrix->clearScreen();
    dnaPhase = fmodf(dnaPhase + .04f + level[1] * .22f, TAU);
    float amp = 3 + 11 * level[0], l = unit(.10f + energy() * 1.8f);
    uint16_t c1 = rgb(15 * l, 240 * l, 255 * l), c2 = rgb(255 * l, 25 * l, 180 * l),
             rung = rgb(120 * level[2], 100 * level[2], 255 * level[2]);
    int p1 = 16, p2 = 16;
    for (int x = 0; x < 64; x++) {
        int d = roundf(amp * sinf(x * .16f + dnaPhase)), y1 = 16 + d, y2 = 16 - d;
        if (x % 5 == 0 && level[2] > .04f)
            matrix->drawLine(x, y1, x, y2, rung);
        if (x) {
            matrix->drawLine(x - 1, p1, x, y1, c1);
            matrix->drawLine(x - 1, p2, x, y2, c2);
        }
        if (energy() > .4f) {
            matrix->drawPixel(x, y1 + 1, c1);
            matrix->drawPixel(x, y2 - 1, c2);
        }
        p1 = y1;
        p2 = y2;
    }
    if (beatFlash > .5f)
        for (int x = 4; x < 64; x += 12)
            matrix->drawPixel(x, 16 + roundf(amp * sinf(x * .16f + dnaPhase)), rgb(255, 255, 255));
}

void kaleidoscope() {
    matrix->clearScreen();
    kaleido = fmodf(kaleido + .025f + .15f * level[1], TAU);
    for (int i = 0; i < 3; i++) {
        float e = level[i];
        if (e < .025f)
            continue;
        float r = 3 + i * 3.5f + 4 * e, outer = fminf(15, r + 2 * level[0]),
              inner = r * (.35f + .35f * level[2]), rot = kaleido * (i % 2 ? -1 : 1) + i * TAU / 12;
        uint16_t c = i == 0   ? rgb(255 * e, 35 * e, 150 * e)
                     : i == 1 ? rgb(20 * e, 255 * e, 230 * e)
                              : rgb(160 * e, 60 * e, 255 * e);
        for (int j = 0; j < 6; j++) {
            float a = rot + TAU * j / 6, b = rot + TAU * (j + 1) / 6, m = (a + b) / 2;
            int x1 = 32 + roundf(1.6f * outer * cosf(a)), y1 = 16 + roundf(outer * sinf(a)),
                x2 = 32 + roundf(1.6f * outer * cosf(b)), y2 = 16 + roundf(outer * sinf(b)),
                xm = 32 + roundf(1.6f * inner * cosf(m)), ym = 16 + roundf(inner * sinf(m));
            matrix->drawLine(x1, y1, xm, ym, c);
            matrix->drawLine(xm, ym, x2, y2, c);
            matrix->drawLine(x1, y1, x2, y2, c);
            if (level[2] > .4f)
                matrix->drawPixel(x1, y1, rgb(200, 180, 255));
        }
    }
    if (beatFlash > .3f)
        matrix->fillCircle(32, 16, 1 + roundf(2 * beatFlash),
                           rgb(255 * beatFlash, 255 * beatFlash, 255 * beatFlash));
}

void updateHistory() {
    if (millis() - lastHistory < 100)
        return;
    lastHistory = millis();
    for (int i = 0; i < 3; i++)
        history[i][histHead] = (uint8_t)roundf(constrain(clean[i], 0.0f, 100.0f));
    histHead = (histHead + 1) % 64;
}

void signalHistory() {
    matrix->clearScreen();
    for (int i = 0; i < 3; i++) {
        int base = 9 + i * 11;
        matrix->drawFastHLine(0, base, 64, bandColor(i, .12f));
        int prev = base;
        for (int x = 0; x < 64; x++) {
            int y = base - roundf(history[i][(histHead + x) % 64] * .09f);
            if (x)
                matrix->drawLine(x - 1, prev, x, y, bandColor(i, .85f));
            prev = y;
        }
    }
}

// Mode 6: moving Voronoi mosaic, lead borders and band-driven glass colours.
void stainedGlass() {
    constexpr int N = 12;
    int sx[N], sy[N];
    uint16_t colors[N];
    const int palette[6][3] = {{240, 45, 95},  {25, 190, 210}, {245, 155, 30},
                               {125, 65, 235}, {40, 210, 105}, {230, 75, 190}};
    float t = fmodf(millis() * 0.001f, 6283.1853f);
    for (int i = 0; i < N; i++) {
        int b = i % 3;
        sx[i] = 8 + (i % 4) * 16 + roundf((2 + 5 * level[b]) * sinf(t * .5f + i * 2.1f));
        sy[i] = 5 + (i / 4) * 11 + roundf((1 + 3 * level[b]) * cosf(t * .7f + i * 1.7f));
        float l = .12f + .88f * level[b];
        colors[i] = rgb(palette[i % 6][0] * l, palette[i % 6][1] * l, palette[i % 6][2] * l);
    }
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 64; x++) {
            int best = 100000, second = 100000, k = 0;
            for (int i = 0; i < N; i++) {
                int dx = x - sx[i], dy = y - sy[i], d = dx * dx + dy * dy;
                if (d < best) {
                    second = best;
                    best = d;
                    k = i;
                } else if (d < second)
                    second = d;
            }
            matrix->drawPixel(x, y, second - best < 13 ? rgb(3, 3, 5) : colors[k]);
        }
}

// Mode 7: interpolated 16-bar display (three measured bands only).
bool rainbowPalette = false;
float barLevel[16] = {}, barPeak[16] = {};
uint32_t barHold[16] = {}, lastBarUpdate = 0;
void resetBars() {
    memset(barLevel, 0, sizeof(barLevel));
    memset(barPeak, 0, sizeof(barPeak));
    memset(barHold, 0, sizeof(barHold));
    lastBarUpdate = millis();
}

void updateBars() {
    uint32_t now = millis();
    float dt = constrain((now - lastBarUpdate) * .001f, 0.001f, .20f);
    lastBarUpdate = now;
    for (int i = 0; i < 16; i++) {
        float x = i * 2.0f / 15.0f;
        float target =
            x <= 1 ? level[0] * (1 - x) + level[1] * x : level[1] * (2 - x) + level[2] * (x - 1);
        float tau = target > barLevel[i] ? .045f : .20f;
        barLevel[i] += (1 - expf(-dt / tau)) * (target - barLevel[i]);
        if (barLevel[i] < .012f)
            barLevel[i] = 0;
        if (barLevel[i] >= barPeak[i]) {
            barPeak[i] = barLevel[i];
            barHold[i] = now;
        } else if (now - barHold[i] >= 350)
            barPeak[i] = fmaxf(barLevel[i], barPeak[i] - .65f * dt);
    }
}

uint16_t rainbowColor(int i, int segment) {
    // HSV hue spans violet to red; vertical brightness gradient.
    float h = i * 5.0f / 15.0f;
    int sector = (int)h;
    float f = h - sector;
    float v = 140 + 115 * segment / 14.0f, q = v * (1 - f), t = v * f;
    switch (sector) {
    case 0:
        return rgb(v, t, 0);
    case 1:
        return rgb(q, v, 0);
    case 2:
        return rgb(0, v, t);
    case 3:
        return rgb(0, q, v);
    case 4:
        return rgb(t, 0, v);
    default:
        return rgb(v, 0, q);
    }
}

void professionalSpectrum() {
    matrix->clearScreen();
    for (int i = 0; i < 16; i++) {
        int n = roundf(unit(barLevel[i]) * 15);
        for (int j = 0; j < n; j++) {
            uint16_t c = rainbowPalette ? rainbowColor(i, j)
                         : j < 9        ? rgb(10, 230, 65)
                         : j < 12       ? rgb(255, 210, 0)
                                        : rgb(255, 35, 25);
            matrix->fillRect(i * 4, 31 - j * 2, 3, 1, c);
        }
        if (barPeak[i] > .015f) {
            int y = 30 - roundf(unit(barPeak[i]) * 30);
            matrix->drawFastHLine(i * 4, y, 3, rgb(230, 230, 230));
        }
    }
}

// Mode 8: Bhangra steps plus beat-triggered hip accent (thumka).
float dancePhase = 0;
uint32_t danceClock = 0, danceBeatSeen = 0;
int thumkaSide = 1;
constexpr int MOVE_COUNT = 10;
const char* danceNames[MOVE_COUNT] = {"Original Bhangra Thumka",
                                      "Double Arm Pump",
                                      "Shoulder Bounce",
                                      "Alternating Knee Lift",
                                      "Side Thumka",
                                      "Dhol Step",
                                      "Overhead Clap",
                                      "Heel Kick",
                                      "Luddi Sway",
                                      "Victory Jump"};
int danceMove = 0;
bool danceAuto = true;
uint32_t danceElapsed = 0;
void nextDance() {
    danceMove = (danceMove + 1) % MOVE_COUNT;
    danceElapsed = 0;
    Serial.printf("Dance %d: %s\n", danceMove + 1, danceNames[danceMove]);
}

void enterDance() {
    danceClock = millis();
    danceElapsed = 0;
}

void bhangraThumka() {
    matrix->clearScreen();
    uint32_t now = millis();
    float dt = constrain((now - danceClock) * .001f, .001f, .12f);
    danceClock = now;
    float e = energy();
    if (e > .025f && danceAuto) {
        danceElapsed += (uint32_t)(dt * 1000);
        if (danceElapsed >= 2400)
            nextDance();
    }
    dancePhase = fmodf(dancePhase + dt * (e > .025f ? 3.5f + 8 * level[1] : 0), TAU);
    if (lastBeat != danceBeatSeen) {
        danceBeatSeen = lastBeat;
        thumkaSide = -thumkaSide;
    }
    float accent = unit(1 - (now - lastBeat) / 320.0f) * beatFlash;
    float swing = sinf(dancePhase), step = cosf(dancePhase);
    int cx = 32 + roundf(5 * level[1] * swing);
    int jump = roundf(4 * beatFlash + 2 * level[0] * fabsf(step));
    int headY = 8 - jump, shoulderY = headY + 5, hipY = headY + 13;
    int hipX = cx + roundf(3 * level[1] * swing + 5 * accent * thumkaSide);
    int shoulderX = cx - roundf(2 * accent * thumkaSide);
    // Additional poses use music-scaled offsets, in pixel coordinates.
    float active = unit(e * 3.0f);
    int pulse = (int)roundf(3 * active * swing);
    int lean = (int)roundf(4 * active * swing);
    if (danceMove != 0) {
        hipX = cx;
        shoulderX = cx;
        switch (danceMove) {
        case 2:
            shoulderX += lean;
            shoulderY += pulse / 2;
            break;
        case 4:
            hipX += lean + (int)roundf(4 * accent * thumkaSide);
            shoulderX -= lean / 2;
            break;
        case 5:
            cx += lean;
            hipX += lean;
            shoulderX += lean;
            break;
        case 8:
            shoulderX += lean;
            hipX -= lean;
            cx += lean;
            break;
        case 9: {
            int lift = (int)roundf(3 * active * fabsf(swing));
            headY -= lift;
            shoulderY -= lift;
            hipY -= lift;
            break;
        }
        }
    }
    headY = max(3, headY);
    shoulderY = max(headY + 4, shoulderY);
    hipY = max(shoulderY + 7, hipY);
    uint16_t body = rgb(245, 210, 100), hands = rgb(255, 225, 165), legs = rgb(55, 210, 255);
    matrix->drawCircle(cx, headY, 3, hands);
    matrix->drawLine(cx, headY + 3, shoulderX, shoulderY, body);
    matrix->drawLine(shoulderX, shoulderY, hipX, hipY, body);
    matrix->drawLine(shoulderX + 1, shoulderY, hipX + 1, hipY, body);
    matrix->drawFastHLine(hipX - 2, hipY, 5, rgb(255, 65, 150));
    for (int side = -1; side <= 1; side += 2) {
        int sx = shoulderX + side * 2, ex = sx + side * 5;
        int ey = shoulderY - 2 + roundf(side * swing * 2 * level[1]);
        int hx = ex + side * 3, hy = max(0, ey - 4 - (int)roundf(2 * level[2]));
        // On a strong beat, one hand rests on the hip while the other remains raised.
        if (danceMove == 0 && accent > .26f && side == thumkaSide) {
            ey = shoulderY + 4;
            hx = hipX + side * 2;
            hy = hipY;
        }
        int kx = hipX + side * (4 + roundf(3 * level[0]));
        int ky = hipY + 5 - roundf(fmaxf(0, side * step) * 4 * level[1]);
        int fx = kx + side * 2,
            fy = min(30, hipY + 10 - (int)roundf(fmaxf(0.0f, side * step) * 5 * level[1]));
        if (danceMove != 0) {
            switch (danceMove) {
            case 1: // Double arm pump
                ey = shoulderY - 2 + pulse;
                hy = ey - 5;
                hx = ex + side * 2;
                break;
            case 2: // Shoulder bounce: elbows outward, hands near shoulders
                ey = shoulderY + side * pulse;
                hx = sx + side * 2;
                hy = shoulderY - 3;
                break;
            case 3: // Alternating knee lift
                if (side * swing > 0) {
                    ky = hipY + 1;
                    fy = hipY + 4 - (int)roundf(4 * active * fabsf(swing));
                    fx = kx + side * 3;
                }
                hx = ex + side * 2;
                hy = ey - 3;
                break;
            case 4: // Side thumka: one hand on waist
                if (side == (swing >= 0 ? 1 : -1)) {
                    ey = shoulderY + 4;
                    hx = hipX + side * 2;
                    hy = hipY;
                } else {
                    hy = shoulderY - 7;
                    hx = ex + side * 2;
                }
                break;
            case 5: // Dhol step: alternating low hand strikes
                ey = shoulderY + 3;
                hx = cx + side * 4;
                hy = hipY - 2 + (int)roundf(side * 3 * active * swing);
                fx += lean;
                break;
            case 6: // Overhead clap: hands converge above head
                ey = shoulderY - 4;
                hx = cx + side * (int)roundf(4 * (1 - active * fabsf(swing)));
                hy = headY - 4;
                break;
            case 7: // Heel kick
                if (side * swing > 0) {
                    kx += side * 3;
                    fx = kx + side * (2 + (int)roundf(5 * active));
                    fy = hipY + 5;
                }
                ey = shoulderY + 1;
                hy = ey - 4;
                break;
            case 8: // Luddi-inspired alternating arm sweep
                if (side * swing > 0) {
                    hx = cx + side * 2;
                    hy = headY - 2;
                } else {
                    ey = shoulderY + 3;
                    hx = ex + side * 3;
                    hy = ey + 2;
                }
                break;
            case 9: // Victory jump: raised V arms and tucked knees
                ey = shoulderY - 5;
                hx = ex + side * 4;
                hy = ey - 4;
                ky = hipY + 3;
                fy = hipY + 7 - (int)roundf(3 * active * fabsf(swing));
                break;
            }
        }
        hy = constrain(hy, 0, 31);
        fy = constrain(fy, 0, 30);
        matrix->drawLine(sx, shoulderY, ex, ey, body);
        matrix->drawLine(ex, ey, hx, hy, hands);
        matrix->fillCircle(hx, hy, 1, hands);
        matrix->drawLine(hipX, hipY, kx, ky, legs);
        matrix->drawLine(kx, ky, fx, fy, legs);
        matrix->drawFastHLine(fx - 1, fy, 3, legs);
    }
    matrix->drawFastHLine(0, 31, 64, rgb(22, 22, 22));
    if (level[2] > .12f) {
        for (int j = 0; j < 6; j++) {
            int x = (j * 11 + frame * 3) % 64, y = (j * 7 + frame) % 26;
            if (abs(x - cx) > 14)
                matrix->drawPixel(x, y, rgb(180 * level[2], 60 * level[2], 220 * level[2]));
        }
    }
}

// Mode 9: Musical Sand Dunes. One sine pair per column/layer,
// precomputed colours and nonoverlapping vertical spans.
void musicalSandDunes() {
    static float phase = 0.0f;
    static uint32_t previous = 0;
    uint32_t now = millis();
    float dt = previous ? constrain((now - previous) * 0.001f, 0.0f, 0.10f) : 0.04f;
    previous = now;
    phase = fmodf(phase + dt * (0.35f + 2.0f * level[1]), TAU);
    const float b = level[0], m = level[1], t = level[2];
    const float light = 0.50f + 0.50f * energy();
    uint16_t sky[32];
    for (int y = 0; y < 32; y++) {
        float q = y / 31.0f;
        sky[y] = rgb(12 + 45 * q, 8 + 16 * q, 32 + 35 * q);
    }
    for (int y = 0; y < 32; y++)
        matrix->drawFastHLine(0, y, 64, sky[y]);
    matrix->fillCircle(47, 8, 4 + (int)roundf(2 * b), rgb(210 * light, 105 * light, 55 * light));
    uint16_t farColor = rgb(105 * light, 65 * light, 115 * light);
    uint16_t midColor = rgb(185 * light, 105 * light, 65 * light);
    uint16_t nearColor = rgb(245 * light, 165 * light, 85 * light);
    uint16_t ridge = rgb(230 * t, 190 * t, 120 * t);
    for (int x = 0; x < 64; x++) {
        int farY = 13 + (int)roundf((2 + 3 * m) * sinf(x * .13f + phase * .7f));
        int midY = 20 + (int)roundf((2 + 4 * b) * sinf(x * .17f - phase + 1.2f));
        int nearY = 26 + (int)roundf((1 + 3 * b) * sinf(x * .20f + phase * 1.3f + 2.3f));
        farY = constrain(farY, 7, 21);
        midY = constrain(max(farY + 1, midY), 8, 27);
        nearY = constrain(max(midY + 1, nearY), 9, 31);
        matrix->fillRect(x, farY, 1, midY - farY, farColor);
        matrix->fillRect(x, midY, 1, nearY - midY, midColor);
        matrix->fillRect(x, nearY, 1, 32 - nearY, nearColor);
        if (t > .12f && (x + frame / 3) % 4 == 0)
            matrix->drawPixel(x, nearY, ridge);
    }
}

// Mode 10: actual three parallel filter paths, animated signal markers.
// The moving markers represent measured relative levels, not waveforms.
void animatedCircuitFlow() {
    matrix->clearScreen();
    matrix->setTextSize(1);
    const int ys[3] = {5, 16, 27};
    const char* labels[3] = {"LPF", "BPF", "HPF"};
    uint16_t wire = rgb(45, 45, 45);
    matrix->drawFastHLine(0, 16, 7, wire);
    matrix->drawLine(6, 5, 6, 27, wire);
    matrix->drawRect(43, 0, 21, 32, rgb(90, 90, 90));
    matrix->setTextColor(rgb(150, 150, 150));
    matrix->setCursor(46, 12);
    matrix->print("ADC");
    for (int i = 0; i < 3; i++) {
        int y = ys[i];
        float e = level[i];
        uint16_t dim = bandColor(i, .20f), bright = bandColor(i, .30f + .70f * e);
        matrix->drawFastHLine(6, y, 8, dim);
        matrix->drawRect(14, y - 5, 21, 11, bright);
        matrix->setTextColor(bright);
        matrix->setCursor(16, y - 3);
        matrix->print(labels[i]);
        matrix->drawFastHLine(35, y, 9, dim);
        // Separate paths terminate at the three distinct ADC inputs.
        if (e > .025f) {
            int n = 1 + (int)roundf(e * 2);
            uint32_t tick = millis() / (uint32_t)(95 - 60 * e);
            for (int j = 0; j < n; j++) {
                int offset = (int)((tick + j * 3) % 8);
                matrix->drawPixel(6 + offset, y, bright);
                matrix->drawPixel(35 + offset, y, bright);
            }
        }
        // Three tiny level indicators inside the ADC block.
        int h = (int)roundf(e * 7);
        if (h > 0)
            matrix->fillRect(49 + i * 5, 31 - h, 3, h, bandColor(i, 1.0f));
    }
    if (energy() > .025f)
        matrix->drawPixel((int)((millis() / 80) % 6), 16, rgb(160, 160, 160));
}

void render() {
    switch (mode) {
    case 1:
        spectrum();
        break;
    case 2:
        waves();
        break;
    case 3:
        dna();
        break;
    case 4:
        kaleidoscope();
        break;
    case 5:
        signalHistory();
        break;
    case 6:
        stainedGlass();
        break;
    case 7:
        professionalSpectrum();
        break;
    case 8:
        bhangraThumka();
        break;
    case 9:
        musicalSandDunes();
        break;
    case 10:
        animatedCircuitFlow();
        break;
    default:
        mode = 1;
        spectrum();
        break;
    }
    frame++;
}

void menu() {
    for (int i = 0; i < MODE_COUNT; i++)
        Serial.printf("%d = %s\n", i + 1, modes[i]);
    Serial.println(
        "Use Newline in Serial Monitor. History: clean RMS 0-100 counts.\nP classic/rainbow | A auto (5.5 s) | J next dance (manual) | K dance auto | L1-L10 select dance | C calibrate | G AGC | +/- master | B/D brightness | Q/W bass | E/T mid | Y/U treble | N/M gate | S telemetry | R reset | ? menu");
}

void command(char c) {
    c = toupper((unsigned char)c);
    switch (c) {
    case 'J':
        mode = 8;
        autoMode = false;
        danceAuto = false;
        nextDance();
        enterDance();
        break;
    case 'K':
        danceAuto = !danceAuto;
        danceElapsed = 0;
        Serial.println(danceAuto ? "Dance auto ON" : "Dance auto OFF");
        break;
    case 'P':
        rainbowPalette = !rainbowPalette;
        Serial.println(rainbowPalette ? "Palette: Rainbow" : "Palette: Classic");
        break;
    case 'A':
        autoMode = !autoMode;
        lastMode = millis();
        Serial.println(autoMode ? "Auto mode ON" : "Auto mode OFF");
        break;
    case 'C':
        calibrate();
        resetBars();
        break;
    case 'G':
        autoGain = !autoGain;
        break;
    case '+':
        masterGain = fminf(5, masterGain + .15f);
        break;
    case '-':
        masterGain = fmaxf(.15f, masterGain - .15f);
        break;
    case 'B':
        brightness = min(100, (int)brightness + 5);
        matrix->setBrightness8(brightness);
        break;
    case 'D':
        brightness = max(5, (int)brightness - 5);
        matrix->setBrightness8(brightness);
        break;
    case 'Q':
        sensitivity[0] += .15f;
        break;
    case 'W':
        sensitivity[0] -= .15f;
        break;
    case 'E':
        sensitivity[1] += .15f;
        break;
    case 'T':
        sensitivity[1] -= .15f;
        break;
    case 'Y':
        sensitivity[2] += .15f;
        break;
    case 'U':
        sensitivity[2] -= .15f;
        break;
    case 'N':
        noiseMargin = fminf(1.5f, noiseMargin + .02f);
        break;
    case 'M':
        noiseMargin = fmaxf(1, noiseMargin - .02f);
        break;
    case 'S':
        telemetry = !telemetry;
        break;
    case 'R':
        rainbowPalette = false;
        resetBars();
        mode = 1;
        autoMode = true;
        danceAuto = true;
        danceMove = 0;
        danceElapsed = 0;
        lastMode = millis();
        autoGain = true;
        masterGain = 1;
        sensitivity[0] = 1.0f;
        sensitivity[1] = 1.25f;
        sensitivity[2] = 1.0f;
        brightness = 100;
        noiseMargin = 1.50f;
        referenceLevel = 65;
        matrix->setBrightness8(brightness);
        break;
    case '?':
        menu();
        break;
    }
    for (int i = 0; i < 3; i++)
        sensitivity[i] = constrain(sensitivity[i], .15f, 5.0f);
}
// Parse complete mode numbers, not individual digits. Set Serial Monitor to Newline.
char serialBuffer[16] = {};
uint8_t serialLength = 0;
bool serialOverflow = false;
void serialControl() {
    while (Serial.available()) {
        char c = Serial.read();
        if (c == '\r' || c == '\n') {
            if (!serialOverflow && serialLength) {
                serialBuffer[serialLength] = 0;
                char* p = serialBuffer;
                while (*p == ' ')
                    p++;
                char* end = p + strlen(p);
                while (end > p && end[-1] == ' ')
                    *--end = 0;
                if (*p >= '0' && *p <= '9') {
                    char* tail;
                    long n = strtol(p, &tail, 10);
                    if (*tail == 0 && n >= 1 && n <= MODE_COUNT) {
                        mode = n;
                        autoMode = false;
                        if (mode == 8)
                            enterDance();
                        matrix->clearScreen();
                        Serial.printf("MODE %u: %s\n", mode, modes[mode - 1]);
                    } else
                        Serial.println("Enter mode 1-10");
                } else if ((p[0] == 'L' || p[0] == 'l') && strlen(p) > 1) {
                    char* tail;
                    long n = strtol(p + 1, &tail, 10);
                    if (*tail == 0 && n >= 1 && n <= MOVE_COUNT) {
                        mode = 8;
                        autoMode = false;
                        danceAuto = false;
                        danceMove = (int)n - 1;
                        enterDance();
                        Serial.printf("Dance %ld: %s\n", n, danceNames[danceMove]);
                    } else
                        Serial.println("Use L1-L10");
                } else if (strlen(p) == 1)
                    command(*p);
                else
                    Serial.println("Enter one command per line");
            }
            if (serialOverflow)
                Serial.println("Command too long");
            serialLength = 0;
            serialOverflow = false;
        } else if (!serialOverflow) {
            if (serialLength < sizeof(serialBuffer) - 1)
                serialBuffer[serialLength++] = c;
            else
                serialOverflow = true;
        }
    }
}

void report() {
    if (!telemetry || millis() - lastPrint < 600)
        return;
    lastPrint = millis();
    Serial.printf("\nMODE %u %s | Fs %.0f Hz/ch | Gain %.2f | Gate %.2f | Bright %u\n", mode,
                  modes[mode - 1], fs, masterGain, noiseMargin, brightness);
    for (int i = 0; i < 3; i++)
        Serial.printf(
            "%s | DC %.0f | Raw %.2f | Noise %.2f | Clean %.2f | Level %.1f%% | Sens %.2f\n",
            bands[i], dcMean[i], raw[i], noiseFloor[i], clean[i], level[i] * 100, sensitivity[i]);
}

void setup() {
    Serial.begin(115200);
    pinMode(14, OUTPUT);
    digitalWrite(14, HIGH);
    analogReadResolution(12);
    for (int i = 0; i < 3; i++) {
        pinMode(adcPins[i], INPUT);
        analogSetPinAttenuation(adcPins[i], ADC_11db);
    }
    HUB75_I2S_CFG::i2s_pins pins = {15, 16, 17, 18, 6, 7, 8, 9, 10, 11, -1, 13, 14, 12};
    HUB75_I2S_CFG config(WIDTH, HEIGHT, 1, pins);
    matrix = new MatrixPanel_I2S_DMA(config);
    if (!matrix->begin()) {
        Serial.println("MATRIX INIT FAILED");
        pinMode(14, OUTPUT);
        digitalWrite(14, HIGH);
        while (true)
            delay(1000);
    }
    matrix->setBrightness8(brightness);
    matrix->clearScreen();
    matrix->setTextSize(1);
    matrix->setTextWrap(false);
    matrix->setTextColor(rgb(255, 255, 255));
    matrix->setCursor(2, 3);
    matrix->print("EE211");
    matrix->setCursor(2, 13);
    matrix->print("VISUAL V7");
    delay(1500);
    calibrate();
    resetBars();
    menu();
    lastMode = millis();
}

void loop() {
    serialControl();
    acquire();
    processAudio();
    updateHistory();
    updateBars();
    if (autoMode && millis() - lastMode >= AUTO_INTERVAL) {
        mode = mode % MODE_COUNT + 1;
        lastMode = millis();
        if (mode == 8)
            enterDance();
    }
    render();
    report();
    delay(1);
}
