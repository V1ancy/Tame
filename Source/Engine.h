// Tame - high-frequency sustain limiter for mastering (Dietcoke audio)
//
// Signal flow, per sample (stereo, or mid/side):
//   detector: 2nd-order high-pass (shelf mode) or band-pass Q 1 (bell mode) at the chosen frequency,
//             mean-square follower (3 ms). Stereo link = average of the two channels' power.
//   gain computer: threshold, 6 dB soft knee, ratio 8:1, never more than the user's maximum (up to 15 dB).
//   timing: the reduction is applied "attack" ms after the detector asks for it, so the attack of a
//           sound passes untouched and only its sustain is lowered. A negative attack delays the audio
//           instead (lookahead): the reduction then lands before the sound.
//           Programme-dependent attack (like the Maselec MPL-2): beyond 4 dB of requested reduction the
//           excess is applied at once, so big excesses are caught immediately.
//   release: max of a fast follower (1 ms / 40 ms) and a slow one (80 ms / 400 ms): fast on isolated
//           events, slower on dense passages (no pumping).
//   applied as a dynamic EQ in correction form: y = x + (g - 1) * H(x)
//           shelf: H = 1st-order high-pass, so that LP + HP = 1 exactly: no bump around the frequency;
//           bell:  H = band-pass Q 1 (constant 0 dB peak).
//           When nothing is reduced, g = 1 and the output is the input, bit for bit.
//   delta: (1 - g) * H(x), what is removed.
//   meter: what the sound really loses in the detected band, measured on the audio, not what the gain computer asks
//          for (a gentle shelf lowers the band around its corner by less than its full depth).
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

namespace tame
{
constexpr double pi = 3.14159265358979323846;

inline double dbToGain (double db) { return std::pow (10.0, db / 20.0); }
inline double onePoleCoef (double ms, double sr) { return std::exp (-1.0 / (ms * 0.001 * sr)); }

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    inline double process (double x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
    void setCoefs (const Biquad& o) { b0 = o.b0; b1 = o.b1; b2 = o.b2; a1 = o.a1; a2 = o.a2; }
    void set (double B0, double B1, double B2, double A0, double A1, double A2)
    {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
    static Biquad highpass (double f, double q, double sr)
    {
        Biquad b; const double w = 2 * pi * f / sr, c = std::cos (w), al = std::sin (w) / (2 * q);
        b.set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al); return b;
    }
    static Biquad bandpass (double f, double q, double sr)
    {
        Biquad b; const double w = 2 * pi * f / sr, c = std::cos (w), al = std::sin (w) / (2 * q);
        b.set (al, 0, -al, 1 + al, -2 * c, 1 - al); return b;
    }
};

// 1st-order high-pass (bilinear): its complementary low-pass sums with it to exactly 1
struct OnePoleHP
{
    double b0 = 1, a1 = 0, z = 0;
    void design (double f, double sr)
    {
        const double K = std::tan (pi * f / sr);
        b0 = 1.0 / (1.0 + K); a1 = (K - 1.0) / (K + 1.0);
    }
    inline double process (double x)
    {
        const double y = b0 * x + z;
        z = -b0 * x - a1 * y;
        return y;
    }
    void reset() { z = 0; }
};

struct Delay
{
    std::vector<double> buf; int pos = 0;
    void setup (int maxLen) { buf.assign ((size_t) std::max (maxLen, 1) + 1, 0.0); pos = 0; }
    inline double process (double x, int d)
    {
        buf[(size_t) pos] = x;
        int r = pos - d; if (r < 0) r += (int) buf.size();
        const double y = buf[(size_t) r];
        if (++pos >= (int) buf.size()) pos = 0;
        return y;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0); }
};

class Engine
{
public:
    struct Params
    {
        double freq = 6000.0;      // Hz, 2 - 16 kHz
        double threshold = -30.0;  // dB
        double maxGrDb = 6.0;      // dB, 0.5 - 15: most that can ever be removed
        double attackMs = 6.0;     // -5 (lookahead) .. 20 (attack preserved)
        int shape = 0;             // 0 shelf, 1 bell
        int stereo = 0;            // 0 linked, 1 M/S, 2 side only
        bool delta = false, bypass = false;
    };

    static constexpr double knee = 6.0, ratio = 8.0, maxGr = 15.0, fastExcess = 4.0;
    static constexpr double maxAttackMs = 20.0, maxLookaheadMs = 5.0;

    // ---- for the editor (audio thread writes, GUI thread reads)
    std::atomic<float> grNowDb { 0 }, grMaxDb { 0 }, grA { 0 }, grB { 0 }, hfLevelDb { -100 }, curFreq { 6000 };
    std::atomic<bool> resetMax { false };
    double lastGrDb = 0;     // for the tests: gain asked for at the last sample (max of the two channels)
    double lastRealDb = 0;   // for the tests: what the meter shows

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        grDelay[0].setup ((int) std::ceil ((maxAttackMs + maxLookaheadMs) * 0.001 * sr) + 2);
        grDelay[1].setup ((int) std::ceil ((maxAttackMs + maxLookaheadMs) * 0.001 * sr) + 2);
        for (auto& d : sigDelay) d.setup ((int) std::ceil (maxLookaheadMs * 0.001 * sr) + 2);
        for (int c = 0; c < 2; ++c) { det[c].reset(); bell[c].reset(); shelf[c].reset(); mIn[c].reset(); mOut[c].reset(); pIn[c] = pOut[c] = 0; ms[c] = 0; gf[c] = gs[c] = 0; }
        cEnv = onePoleCoef (3.0, sr);
        caf = onePoleCoef (1.0, sr); crf = onePoleCoef (40.0, sr);
        cas = onePoleCoef (80.0, sr); crs = onePoleCoef (400.0, sr);
        cMix = onePoleCoef (8.0, sr); cThr = onePoleCoef (20.0, sr);
        meterFall = onePoleCoef (300.0, sr);
        fresh = true;
    }

    int latencyFor (double attackMs) const { return attackMs < 0 ? (int) std::floor (std::min (-attackMs, maxLookaheadMs) * 0.001 * sr) : 0; }
    int latency() const { return la; }

    void setParams (const Params& p)
    {
        cur = p;
        cur.freq = std::clamp (cur.freq, 1000.0, sr * 0.45);
        la = latencyFor (cur.attackMs);
        dly = std::max (0, la + (int) std::floor (cur.attackMs * 0.001 * sr));
        if (fresh)
        {
            fresh = false;
            freqNow = cur.freq; shapeNow = cur.shape; design();
            thr = cur.threshold; mxg = cur.maxGrDb; bypassMix = cur.bypass ? 1.0 : 0.0;
        }
    }

    void process (float* left, float* right, int n)
    {
        // frequency glides per block (no zipper), shape switches at block start
        if (cur.shape != shapeNow) { shapeNow = cur.shape; design(); }
        if (std::abs (freqNow - cur.freq) > 0.05)
        {
            freqNow = std::exp (std::log (freqNow) + 0.35 * (std::log (cur.freq) - std::log (freqNow)));
            if (std::abs (freqNow - cur.freq) < 1.0) freqNow = cur.freq;
            design();
        }
        curFreq = (float) freqNow;
        if (resetMax.exchange (false)) grMax = 0;

        float* io[2] = { left, right };
        const bool ms_ = cur.stereo != 0;
        for (int i = 0; i < n; ++i)
        {
            double in[2] = { io[0][i], io[1][i] };
            if (! std::isfinite (in[0])) in[0] = 0;
            if (! std::isfinite (in[1])) in[1] = 0;
            thr += (1 - cThr) * (cur.threshold - thr);
            mxg += (1 - cThr) * (std::clamp (cur.maxGrDb, 0.0, maxGr) - mxg);
            bypassMix += (1 - cMix) * ((cur.bypass ? 1.0 : 0.0) - bypassMix);

            double a = in[0], b = in[1];
            if (ms_) { a = 0.5 * (in[0] + in[1]); b = 0.5 * (in[0] - in[1]); }

            double x[2] = { a, b }, h[2], e[2];
            for (int c = 0; c < 2; ++c)
            {
                const double d = det[c].process (x[c]);
                ms[c] = ms[c] * cEnv + (1 - cEnv) * d * d;
                e[c] = ms[c];
                h[c] = shapeNow == 0 ? shelf[c].process (x[c]) : bell[c].process (x[c]);
            }

            double t[2];
            if (cur.stereo == 0) { t[0] = t[1] = gainComputer (10.0 * std::log10 (0.5 * (e[0] + e[1]) + 1e-30)); }
            else
            {
                t[0] = cur.stereo == 2 ? 0.0 : gainComputer (10.0 * std::log10 (e[0] + 1e-30));
                t[1] = gainComputer (10.0 * std::log10 (e[1] + 1e-30));
            }
            hfMeter = std::max (10.0 * std::log10 (std::max (e[0], e[1]) + 1e-30), hfMeter - 0.0005);

            // lookahead: delay the audio (and its HF part), never the detector
            double dry[2] = { in[0], in[1] };
            if (la > 0)
            {
                x[0] = sigDelay[0].process (x[0], la); x[1] = sigDelay[1].process (x[1], la);
                h[0] = sigDelay[2].process (h[0], la); h[1] = sigDelay[3].process (h[1], la);
                dry[0] = sigDelay[4].process (in[0], la); dry[1] = sigDelay[5].process (in[1], la);
            }

            double out[2], g[2], grdb[2], real[2];
            for (int c = 0; c < 2; ++c)
            {
                const double delayed = grDelay[c].process (t[c], dly);
                const double target = std::max (delayed, t[c] - fastExcess);   // programme-dependent attack
                gf[c] = target + (gf[c] - target) * (target > gf[c] ? caf : crf);
                gs[c] = target + (gs[c] - target) * (target > gs[c] ? cas : crs);
                grdb[c] = std::max (gf[c], gs[c]);
                g[c] = dbToGain (-grdb[c]);
                const double kept = x[c] + (g[c] - 1) * h[c];
                out[c] = cur.delta ? (1 - g[c]) * h[c] : kept;

                const double di = mIn[c].process (x[c]), dk = mOut[c].process (kept);
                pIn[c] = pIn[c] * cEnv + (1 - cEnv) * di * di;
                pOut[c] = pOut[c] * cEnv + (1 - cEnv) * dk * dk;
                real[c] = grdb[c] < 0.02 ? 0.0 : std::clamp (10.0 * std::log10 ((pIn[c] + 1e-15) / (pOut[c] + 1e-15)), 0.0, grdb[c]);
            }
            if (ms_) { const double m = out[0], s = out[1]; out[0] = m + s; out[1] = m - s; }

            for (int c = 0; c < 2; ++c)
                io[c][i] = (float) (out[c] + bypassMix * (dry[c] - out[c]));

            lastGrDb = std::max (grdb[0], grdb[1]);
            lastRealDb = std::max (real[0], real[1]);
            grMeter = std::max (lastRealDb, grMeter * meterFall);
            grMax = std::max (grMax, lastRealDb);
            grAcc[0] = std::max (grAcc[0], real[0]); grAcc[1] = std::max (grAcc[1], real[1]);
        }
        grNowDb = (float) grMeter; grMaxDb = (float) grMax;
        grA = (float) grAcc[0]; grB = (float) grAcc[1]; grAcc[0] = grAcc[1] = 0;
        hfLevelDb = (float) hfMeter;
    }

    double threshold() const { return thr; }

private:
    inline double gainComputer (double levelDb) const
    {
        const double o = levelDb - thr;
        double r;
        if (o < -knee / 2) r = 0;
        else if (o < knee / 2) r = (o + knee / 2) * (o + knee / 2) / (2 * knee);
        else r = o;
        return std::min (r * (1 - 1 / ratio), mxg);
    }

    void design()
    {
        const Biquad d = shapeNow == 0 ? Biquad::highpass (freqNow, 0.7071, sr) : Biquad::bandpass (freqNow, 1.0, sr);
        const Biquad bp = Biquad::bandpass (freqNow, 1.0, sr);
        for (int c = 0; c < 2; ++c) { det[c].setCoefs (d); mIn[c].setCoefs (d); mOut[c].setCoefs (d); bell[c].setCoefs (bp); shelf[c].design (freqNow, sr); }
    }

    double sr = 48000;
    Params cur;
    bool fresh = true;
    int la = 0, dly = 0, shapeNow = 0;
    double freqNow = 6000, thr = -30, mxg = 6, bypassMix = 0;
    double cEnv = 0, caf = 0, crf = 0, cas = 0, crs = 0, cMix = 0, cThr = 0, meterFall = 0;
    Biquad det[2], bell[2], mIn[2], mOut[2];
    double pIn[2] {}, pOut[2] {};
    OnePoleHP shelf[2];
    double ms[2] {}, gf[2] {}, gs[2] {};
    Delay grDelay[2], sigDelay[6];
    double grMeter = 0, grMax = 0, hfMeter = -100, grAcc[2] {};
};
} // namespace tame
