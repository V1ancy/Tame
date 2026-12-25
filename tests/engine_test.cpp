// Offline checks of the Tame engine (no JUCE): c++ -O2 -std=c++17 -ISource tests/engine_test.cpp
// Optional: pass a raw interleaved stereo float32 file at 44.1 kHz to print the mean reduction on it.
#include "Engine.h"
#include <cstdio>
#include <cstdint>
#include <memory>

static int failures = 0;
static void check (bool ok, const char* what, double v = 0)
{
    std::printf ("%s  %-62s %10.4f\n", ok ? "OK  " : "FAIL", what, v);
    if (! ok) ++failures;
}

struct Sig { std::vector<float> l, r; };

static Sig run (tame::Engine& e, const Sig& in, std::vector<double>* gr = nullptr, int block = 480)
{
    Sig out = in;
    for (size_t i = 0; i < in.l.size(); i += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, in.l.size() - i);
        if (gr == nullptr) e.process (out.l.data() + i, out.r.data() + i, n);
        else
            for (int k = 0; k < n; ++k) { e.process (out.l.data() + i + k, out.r.data() + i + k, 1); gr->push_back (e.lastGrDb); }
    }
    return out;
}

static double rms (const std::vector<float>& v, size_t from, size_t to)
{
    double s = 0; for (size_t i = from; i < to; ++i) s += (double) v[i] * v[i]; return std::sqrt (s / (double) (to - from));
}

static uint32_t seed = 1u;
static double noise() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0 - 0.5; }

static std::unique_ptr<tame::Engine> make (double sr, tame::Engine::Params p)
{
    auto e = std::make_unique<tame::Engine>(); e->prepare (sr); e->setParams (p); return e;
}

int main (int argc, char** argv)
{
    const double sr = 48000;
    tame::Engine::Params p; p.threshold = -20; p.maxGrDb = 15;

    // 1. below threshold: output is the input, bit for bit
    {
        Sig s { std::vector<float> (48000), std::vector<float> (48000) };
        for (size_t i = 0; i < s.l.size(); ++i) { s.l[i] = (float) (0.02 * noise()); s.r[i] = (float) (0.3 * std::sin (2 * tame::pi * 100 * i / sr)); }
        auto ep = make (sr, p); auto& e = *ep;
        auto o = run (e, s);
        double diff = 0; for (size_t i = 0; i < s.l.size(); ++i) diff = std::max (diff, (double) std::abs (o.l[i] - s.l[i]) + std::abs (o.r[i] - s.r[i]));
        check (diff == 0.0, "sous le seuil : sortie identique a l'entree", diff);
    }

    // 2. loud low sine: the detector ignores it
    {
        Sig s { std::vector<float> (48000), std::vector<float> (48000) };
        for (size_t i = 0; i < s.l.size(); ++i) s.l[i] = s.r[i] = (float) (0.9 * std::sin (2 * tame::pi * 80 * i / sr));
        auto ep = make (sr, p); auto& e = *ep; std::vector<double> gr; run (e, s, &gr);
        double mx = 0; for (double v : gr) mx = std::max (mx, v);
        check (mx < 0.01, "sinus 80 Hz a -1 dBFS : aucune reduction", mx);
    }

    // 3. hiss burst: attack preserved, sustain reduced
    Sig burst { std::vector<float> (48000), std::vector<float> (48000) };
    double hp = 0;
    const size_t on = 12000, off = 12000 + 9600;   // 200 ms burst
    for (size_t i = 0; i < burst.l.size(); ++i)
    {
        const double nz = noise(); const double y = 0.5 * (nz - hp); hp = nz;
        burst.l[i] = burst.r[i] = (float) ((i >= on && i < off) ? 1.6 * y : 0.0);
    }
    {
        auto ep = make (sr, p); auto& e = *ep; auto o = run (e, burst);
        const size_t a0 = on, a1 = on + (size_t) (0.003 * sr), s0 = on + (size_t) (0.05 * sr), s1 = off;
        const double att = 20 * std::log10 (rms (burst.l, a0, a1) / rms (o.l, a0, a1));
        const double sus = 20 * std::log10 (rms (burst.l, s0, s1) / rms (o.l, s0, s1));
        check (att < 1.0, "souffle : attaque (3 premieres ms) quasi intacte (dB)", att);
        check (sus > 3.0, "souffle : sustain reduit (dB)", sus);
    }

    // 4. lookahead: the reduction lands before the sound; latency reported, dry aligned
    {
        tame::Engine::Params q = p; q.attackMs = -3;
        auto ep = make (sr, q); auto& e = *ep;
        check (e.latency() == (int) (0.003 * sr), "anticipation -3 ms : latence 144 echantillons", e.latency());
        auto o = run (e, burst);
        const size_t L = (size_t) e.latency(), a0 = on + L, a1 = on + L + (size_t) (0.003 * sr);
        const double att = 20 * std::log10 (rms (burst.l, on, on + (size_t) (0.003 * sr)) / rms (o.l, a0, a1));
        check (att > 1.0, "anticipation : l'attaque est deja reduite (dB)", att);
        tame::Engine::Params qb = q; qb.bypass = true;
        auto ebp = make (sr, qb); auto& eb = *ebp; auto ob = run (eb, burst);
        double diff = 0; for (size_t i = L; i < burst.l.size(); ++i) diff = std::max (diff, (double) std::abs (ob.l[i] - burst.l[i - L]));
        check (diff < 1e-6, "bypass avec anticipation : signal d'origine retarde", diff);
    }

    // 5. delta + normal = input
    {
        auto e1p = make (sr, p); auto& e1 = *e1p; auto o1 = run (e1, burst);
        tame::Engine::Params d = p; d.delta = true;
        auto e2p = make (sr, d); auto& e2 = *e2p; auto o2 = run (e2, burst);
        double diff = 0; for (size_t i = 0; i < burst.l.size(); ++i) diff = std::max (diff, (double) std::abs (o1.l[i] + o2.l[i] - burst.l[i]));
        check (diff < 1e-5, "delta + sortie normale = entree", diff);
    }

    // 6. side only: mono content untouched
    {
        tame::Engine::Params s2 = p; s2.stereo = 2;
        auto ep = make (sr, s2); auto& e = *ep; auto o = run (e, burst);
        double diff = 0; for (size_t i = 0; i < burst.l.size(); ++i) diff = std::max (diff, (double) std::abs (o.l[i] - burst.l[i]));
        check (diff < 1e-6, "side seul : contenu mono intact", diff);
    }

    // 7. bell: content far below the band is not touched (correction form, filtered part only)
    {
        tame::Engine::Params b = p; b.shape = 1; b.freq = 8000;
        Sig s = burst;
        for (size_t i = 0; i < s.l.size(); ++i) { const double lo = 0.3 * std::sin (2 * tame::pi * 200 * i / sr); s.l[i] += (float) lo; s.r[i] += (float) lo; }
        auto ep = make (sr, b); auto& e = *ep; std::vector<double> gr; auto o = run (e, s, &gr);
        double mx = 0; for (double v : gr) mx = std::max (mx, v);
        check (mx > 2.0, "cloche 8 kHz : le souffle declenche la reduction (dB max)", mx);
    }

    // 7b. the maximum is respected, on the gain and on the sound; the meter tells what the sound really loses
    for (double mx : { 1.0, 3.0, 6.0 }) for (int shape : { 0, 1 })
    {
        tame::Engine::Params q; q.threshold = -48; q.maxGrDb = mx; q.shape = shape;
        auto ep = make (sr, q); auto& e = *ep;
        Sig s { std::vector<float> (48000), std::vector<float> (48000) };
        for (size_t i = 0; i < s.l.size(); ++i) s.l[i] = s.r[i] = (float) (0.3 * std::sin (2 * tame::pi * (shape ? 6000.0 : 14000.0) * i / sr));
        std::vector<double> gr; auto o = run (e, s, &gr);
        double top = 0; for (double v : gr) top = std::max (top, v);
        const double lost = 20 * std::log10 (rms (s.l, 24000, 48000) / rms (o.l, 24000, 48000));
        check (top <= mx + 1e-6 && lost <= mx + 0.01 && lost > 0.75 * mx, "reduction max respectee sur le son (dB perdus)", lost);
        check (std::abs (e.lastRealDb - lost) < 0.05, "le compteur affiche ce que le son perd (ecart dB)", e.lastRealDb - lost);
    }

    // 8. stability: silence, denormals, NaN input
    {
        Sig s { std::vector<float> (4800, 0.0f), std::vector<float> (4800, 0.0f) };
        s.l[100] = NAN; s.r[200] = INFINITY;
        auto ep = make (sr, p); auto& e = *ep; auto o = run (e, s);
        bool finite = true; for (size_t i = 0; i < s.l.size(); ++i) finite = finite && std::isfinite (o.l[i]) && std::isfinite (o.r[i]);
        check (finite, "NaN / Inf en entree : sortie finie", 0);
    }

    // optional: a real master (raw interleaved float32 stereo, 44.1 kHz)
    if (argc > 1)
        if (FILE* f = std::fopen (argv[1], "rb"))
        {
            std::vector<float> raw; float buf[4096]; size_t k;
            while ((k = std::fread (buf, sizeof (float), 4096, f)) > 0) raw.insert (raw.end(), buf, buf + k);
            std::fclose (f);
            Sig s; for (size_t i = 0; i + 1 < raw.size(); i += 2) { s.l.push_back (raw[i]); s.r.push_back (raw[i + 1]); }
            tame::Engine::Params q = p; q.threshold = -24;
            auto ep = make (44100, q); auto& e = *ep; std::vector<double> gr; run (e, s, &gr);
            double m = 0; for (double v : gr) m += v; m /= (double) gr.size();
            std::printf ("      fichier : reduction moyenne a -24 dB = %.2f dB\n", m);
        }

    std::printf (failures ? "\n%d echec(s)\n" : "\nTout est bon\n", failures);
    return failures ? 1 : 0;
}
