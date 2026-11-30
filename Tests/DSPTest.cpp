#include "../Source/DoublerDSP.h"
#include <iostream>
#include <stdexcept>

// Vérifie les promesses du moteur, sans JUCE.
namespace {
using Signal = std::vector<float>;
void require(bool condition, const char* message) { if (!condition) throw std::runtime_error(message); }

struct Settings { int voices = 2; float spread = 60, timing = 22, mix = 55, pitch = 9, rate = .5f; bool bypass = false; };
struct Run { Signal l, r; };

Run process(const Signal& in, double rate, const Settings& s)
{
    DoublerDSP dsp;
    dsp.setVoices(s.voices); dsp.setSpread(s.spread); dsp.setTiming(s.timing); dsp.setMix(s.mix);
    dsp.setPitch(s.pitch); dsp.setRate(s.rate); dsp.setBypass(s.bypass);
    dsp.prepare(rate);
    Run out{in, in};
    for (size_t i = 0; i < in.size(); ++i)
    {
        dsp.tick(out.l[i], out.r[i]);
        require(std::isfinite(out.l[i]) && std::isfinite(out.r[i]), "Sortie non finie");
    }
    return out;
}
double rms(const Signal& a, size_t from, size_t to)
{
    double sum = 0;
    for (size_t i = from; i < to; ++i) sum += (double)a[i] * a[i];
    return std::sqrt(sum / (double)(to - from));
}
// Une « voix » de test : une note tenue avec des harmoniques, découpée en syllabes.
Signal voice(double rate, size_t n)
{
    Signal s(n);
    for (size_t i = 0; i < n; ++i)
    {
        const double t = (double)i / rate, syllable = .5 + .5 * std::sin(2. * 3.14159265 * 3. * t);
        double x = 0;
        for (int h = 1; h <= 6; ++h) x += std::sin(2. * 3.14159265 * 220. * h * t) / h;
        s[i] = (float)(.25 * x * syllable);
    }
    return s;
}
Signal sine(double hz, double rate, size_t n)
{
    Signal s(n);
    for (size_t i = 0; i < n; ++i) s[i] = .5f * (float)std::sin(2. * 3.14159265358979 * hz * (double)i / rate);
    return s;
}
// Écart de hauteur maximal (en cents) d'un son pur, mesuré sur ses passages par zéro, par tranches de 40 ms.
double worstCents(const Signal& x, double rate, double hz, size_t from)
{
    double worst = 0, firstCross = -1, lastCross = -1;
    int crossings = 0;
    size_t windowStart = from;
    const size_t window = (size_t)(rate * .04);
    for (size_t i = from + 1; i < x.size(); ++i)
    {
        if (x[i - 1] < 0 && x[i] >= 0)
        {
            const double at = (double)(i - 1) + (double)(-x[i - 1]) / (double)(x[i] - x[i - 1]);
            if (firstCross < 0) firstCross = at;
            lastCross = at; ++crossings;
        }
        if (i - windowStart >= window)
        {
            if (crossings > 3)
            {
                const double measured = (double)(crossings - 1) * rate / (lastCross - firstCross);
                worst = std::max(worst, std::abs(1200. * std::log2(measured / hz)));
            }
            windowStart = i; crossings = 0; firstCross = -1;
        }
    }
    return worst;
}
}

int main()
{
    try
    {
        for (double rate : {44100., 48000., 96000., 192000.})
        {
            const size_t n = (size_t)(rate * 4.), settled = (size_t)(rate * 1.);
            const auto take = voice(rate, n);

            // 1. Bypass : la voix ressort intacte.
            Settings s; s.voices = 12; s.mix = 100; s.bypass = true;
            auto out = process(take, rate, s);
            for (size_t i = 0; i < n; ++i) require(out.l[i] == take[i] && out.r[i] == take[i], "Le bypass modifie le signal");

            // 2. Mix 0 % : aucun double, la voix principale intacte.
            s = {}; s.mix = 0;
            out = process(take, rate, s);
            for (size_t i = 0; i < n; ++i) require(std::abs(out.l[i] - take[i]) < 1e-6f && std::abs(out.r[i] - take[i]) < 1e-6f, "Mix 0 % modifie la voix");

            // 3. Tous les presets : sortie finie, sans emballement de niveau.
            for (const auto& p : doublerPresets)
            {
                out = process(take, rate, {p.voices, p.spread, p.timing, p.mix, p.pitch, p.rate, false});
                const double level = std::hypot(rms(out.l, settled, n), rms(out.r, settled, n)) / (rms(take, settled, n) * std::sqrt(2.));
                require(level > .5 && level < 2., "Un preset change trop le niveau");
            }

            // 4. Le nombre de doubles ne fait pas le volume : 2 ou 12, les doubles pèsent pareil (à 3 dB près).
            auto doublesOnly = [&](int count)
            {
                Settings d; d.voices = count; d.mix = 100; d.spread = 100;
                auto wet = process(take, rate, d);
                for (size_t i = 0; i < n; ++i) { wet.l[i] -= .5f * take[i]; wet.r[i] -= .5f * take[i]; } // à 100 %, la voix principale est à -6 dB
                return std::hypot(rms(wet.l, settled, n), rms(wet.r, settled, n));
            };
            const double ratio = doublesOnly(12) / doublesOnly(2);
            require(ratio > .7 && ratio < 1.42, "Le volume des doubles depend de leur nombre");

            // 5. Spread : à 0 % tout est au centre, à 100 % gauche et droite diffèrent.
            s = {}; s.voices = 6; s.mix = 100; s.spread = 0;
            out = process(take, rate, s);
            for (size_t i = 0; i < n; ++i) require(std::abs(out.l[i] - out.r[i]) < 1e-5f, "Spread 0 % n'est pas centre");
            s.spread = 100;
            out = process(take, rate, s);
            double difference = 0;
            for (size_t i = settled; i < n; ++i) difference += std::abs(out.l[i] - out.r[i]);
            require(difference / (double)(n - settled) > .01, "Spread 100 % n'ecarte pas les doubles");

            // 6. Désaccord : léger, borné, et réellement présent. Jamais plus qu'une fois et demie le réglage.
            const auto tone = sine(1000, rate, n);
            auto single = [&](float cents)
            {
                Settings d; d.voices = 1; d.mix = 100; d.pitch = cents; d.timing = 20;
                auto wet = process(tone, rate, d);
                for (size_t i = 0; i < n; ++i) wet.l[i] -= .5f * tone[i];
                return worstCents(wet.l, rate, 1000, settled);
            };
            const double drift = single(20);
            require(drift > 3. && drift < 32., "Le desaccord sort de sa plage");
            require(single(0) < 1., "Du desaccord sans qu'on l'ait demande");

            // 6 bis. Sur un bus stéréo, les doubles restent du côté de leur source.
            {
                DoublerDSP dsp;
                dsp.setVoices(6); dsp.setSpread(100); dsp.setTiming(20); dsp.setMix(100); dsp.setPitch(8);
                dsp.prepare(rate);
                double leftPower = 0, rightPower = 0;
                for (size_t i = 0; i < n; ++i)
                {
                    float l = take[i], r = 0; // tout le signal à gauche
                    dsp.tick(l, r);
                    if (i >= settled) { leftPower += (double)l * l; rightPower += (double)r * r; }
                }
                // (les doubles proches du centre puisent un peu des deux côtés : la droite n'est pas vide, mais reste loin derrière)
                require(rightPower < .35 * leftPower, "Les doubles ne respectent pas la stereo du bus");
            }

            // 7. Timing : un double arrive après la voix, jamais avant, et dans la plage annoncée.
            Signal click(n, 0.f); click[100] = 1.f;
            Settings d; d.voices = 1; d.mix = 100; d.pitch = 0; d.timing = 40;
            out = process(click, rate, d);
            size_t arrival = 0;
            for (size_t i = 101; i < n && arrival == 0; ++i) if (std::abs(out.l[i]) > .02f) arrival = i - 100;
            const double ms = (double)arrival * 1000. / rate;
            require(ms > 7. && ms < 56., "Le double n'arrive pas dans la plage de timing");
        }
        std::cout << "PASS: bypass exact, mix 0 % transparent, presets stables, volume independant du nombre de voix, spread, stereo du bus respectee, desaccord borne, timing, 44.1 a 192 kHz.\n";
    }
    catch (const std::exception& e) { std::cerr << "FAIL: " << e.what() << '\n'; return 1; }
    return 0;
}
