#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// Swell Vocal Doubler : une prise de voix, jusqu'à douze doubles, sans latence.
//
// Ce qui évite le son robotique :
//  - aucun pitch-shifter : chaque double est lu dans une ligne à retard dont le retard
//    glisse lentement ; la hauteur dérive de quelques cents sans artefact ni timbre abîmé ;
//  - aucune modulation périodique : la dérive de chaque double est un hasard lissé, propre
//    à cette voix, comme un chanteur qui ne refait jamais exactement la même prise ;
//  - chaque double a son caractère : son retard, son niveau, sa couleur, et un timbre
//    légèrement différent (une bosse d'égalisation à un endroit qui lui est propre) ;
//  - à chaque syllabe, chaque double se replace un peu plus tôt ou plus tard et attaque
//    la note légèrement à côté avant de se poser, comme une vraie seconde prise.

/** Points de départ. Le désaccord (cents) et sa vitesse (Hz) n'ont pas de potard : chaque preset les dose. */
struct DoublerPreset { const char* name; /* UTF-8 */ int voices; float spread, timing, mix, pitch, rate; };
inline constexpr std::array<DoublerPreset, 14> doublerPresets{{
    {"Double naturel", 2, 60, 22, 60, 9, .5f},    // la deuxième prise qu'on n'a pas enregistrée
    {"Boost rap", 2, 100, 12, 55, 5, .35f},       // serré, large, la voix reste devant
    {"Couplet rap", 4, 90, 16, 60, 7, .4f},         // couplet épais, toujours net
    {"Lead épais", 3, 25, 14, 50, 6, .4f},        // du corps au centre, sans élargir
    {"Ad-libs larges", 4, 100, 28, 70, 12, .7f},
    {"Refrain large", 6, 100, 26, 68, 11, .6f},
    {"Chœur 6", 6, 100, 34, 78, 15, .7f},
    {"Chœur 12", 12, 100, 44, 92, 18, .8f},
    {"Chuchotements", 8, 100, 38, 45, 8, 1.2f},   // un halo discret autour de la voix
    {"Foule", 10, 85, 55, 100, 24, 1.1f},         // gang vocals, volontairement lâche
    // Pour un bus de doublures déjà enregistrées : Mix sous 50 %, les vraies prises restent devant.
    {"Bus doublures collées", 2, 70, 10, 28, 4, .35f},   // soude les prises entre elles, sans élargir plus
    {"Bus doublures larges", 4, 100, 18, 38, 6, .45f},  // double le nombre de prises, ouvre les côtés
    {"Bus ad-libs", 4, 100, 22, 36, 7, .6f},
    {"Bus chœur dense", 6, 100, 26, 45, 9, .6f},    // quatre prises deviennent un groupe
}};

class DoublerDSP
{
public:
    static constexpr int maxVoices = 12;

    void prepare(double sampleRate)
    {
        sr = sampleRate;
        int size = 1;
        while (size < (int)(sr * .16)) size <<= 1; // 160 ms : timing max + dérive, avec marge
        lineL.assign((size_t)size, 0.f);
        lineR.assign((size_t)size, 0.f);
        mask = size - 1;
        maxDelay = (double)size - 8.;
        smooth = coefficient(.030);
        fade = coefficient(.008);
        leak = coefficient(1.5);
        lowCoef = 1.f - std::exp(-2.f * pi * 110.f / (float)sr);
        fastCoef = coefficient(.005);
        slowCoef = coefficient(.060);
        minGap = (int)(sr * .09);
        crossStep = (float)(1. / (.006 * sr));
        for (int i = 0; i < maxVoices; ++i)
        {
            auto& v = voices[(size_t)i];
            v.seed = 0x9E3779B9u * (uint32_t)(i + 1) + 12345u;
            // le caractère fixe de ce double
            v.late = .32f + .68f * v.random();          // part du Timing qu'il prend
            v.offsetMs = 8.f + 6.f * v.random();        // retard minimal : jamais collé à la voix
            v.pitchScale = .7f + .5f * v.random();      // certains chantent plus juste que d'autres
            v.rateScale = .7f + .7f * v.random();
            v.level = .78f + .22f * v.random();
            v.toneCoef = 1.f - std::exp(-2.f * pi * (7000.f + 8000.f * v.random()) / (float)sr);
            // Timbre : une bosse ou un creux de 2,5 dB au plus, quelque part entre 700 et 3200 Hz.
            v.setTimbre(700.f * std::pow(4.57f, v.random()), (v.random() * 2.f - 1.f) * 2.5f, sr);
        }
        reset();
    }

    void reset()
    {
        std::fill(lineL.begin(), lineL.end(), 0.f);
        std::fill(lineR.begin(), lineR.end(), 0.f);
        pos = 0;
        envFast = envSlow = 0; sinceOnset = 0;
        snap();
        for (int i = 0; i < maxVoices; ++i)
        {
            auto& v = voices[(size_t)i];
            v.lateNow = .85f;
            v.delay = v.delayOld = targetDelay(v);
            v.cross = 1; v.z1 = v.z2 = 0;
            v.target = v.lp1 = v.lp2 = v.levelTarget = v.levelLp = v.low = v.tone = v.cents = 0;
            v.hold = 0;
            v.active = i < voiceCount ? 1.f : 0.f;
            place(v, i);
            v.gl = v.tl; v.gr = v.tr;
        }
    }

    void setVoices(int n) { voiceCount = std::clamp(n, 1, maxVoices); }
    void setSpread(float percent) { spreadTarget = std::clamp(percent, 0.f, 100.f) * .01f; }
    void setPitch(float cents) { pitchTarget = std::clamp(cents, 0.f, 50.f); }
    void setRate(float hz) { rate = std::clamp(hz, .1f, 3.f); }
    void setTiming(float ms) { timingTarget = std::clamp(ms, 0.f, 60.f); }
    /** Mix 0-100 % : dose les doubles ; au-delà de 50 %, la voix principale s'efface un peu (jusqu'à -6 dB). */
    void setMix(float percent)
    {
        const float m = std::clamp(percent, 0.f, 100.f) * .01f;
        doublesTarget = 1.4f * m * std::sqrt(m); // 50 % : les doubles à -6 dB sous la voix ; 100 % : +3 dB
        leadTarget = 1.f - .5f * std::max(0.f, m - .5f) * 2.f;
    }
    void setBypass(bool on) { wetTarget = on ? 0.f : 1.f; }
    void snap() { spread = spreadTarget; pitch = pitchTarget; timing = timingTarget; lead = leadTarget; doubles = doublesTarget; wet = wetTarget; }

    // Pour l'écran : l'état réel de chaque double.
    float voiceCents(int i) const { return voices[(size_t)i].cents; }
    float voiceDelayMs(int i) const { return (float)(voices[(size_t)i].delay * 1000. / sr); }
    float voicePan(int i) const { return voices[(size_t)i].pan; }
    float voiceActive(int i) const { return voices[(size_t)i].active; }

    void tick(float& left, float& right)
    {
        const float inL = left, inR = right;
        spread += smooth * (spreadTarget - spread);
        pitch += smooth * (pitchTarget - pitch);
        timing += smooth * (timingTarget - timing);
        lead += smooth * (leadTarget - lead);
        doubles += smooth * (doublesTarget - doubles);
        wet += fade * (wetTarget - wet);
        if (std::abs(wetTarget - wet) < 1e-4f) wet = wetTarget;

        lineL[(size_t)pos] = inL;
        lineR[(size_t)pos] = inR;
        // Début de syllabe : le niveau instantané dépasse nettement sa moyenne récente.
        const float level = .5f * (std::abs(inL) + std::abs(inR));
        envFast += fastCoef * (level - envFast);
        envSlow += slowCoef * (level - envSlow);
        const bool onset = ++sinceOnset > minGap && envFast > .003f && envFast > 2.2f * envSlow;
        if (onset) sinceOnset = 0;

        float sumL = 0, sumR = 0, power = 0;
        for (int i = 0; i < maxVoices; ++i)
        {
            auto& v = voices[(size_t)i];
            v.active += fade * ((i < voiceCount ? 1.f : 0.f) - v.active);
            if (v.active < 1e-4f && i >= voiceCount) { v.active = 0; continue; }

            // Dérive de hauteur : une nouvelle intention de temps en temps, puis deux lissages.
            if (--v.hold <= 0)
            {
                v.target = v.random() * 2.f - 1.f;
                v.levelTarget = v.random() * 2.f - 1.f;
                v.hold = (int)(sr / (double)(rate * v.rateScale * 2.f) * (.5 + v.random()));
            }
            const float c = 1.f - std::exp(-2.f * pi * rate * v.rateScale * 1.5f / (float)sr);
            v.lp1 += c * (v.target - v.lp1);
            v.lp2 += c * (v.lp1 - v.lp2);
            v.levelLp += c * .5f * (v.levelTarget - v.levelLp);
            const float wanted = std::clamp(pitch * v.pitchScale * v.lp2 * 1.7f, -pitch * 1.4f, pitch * 1.4f);

            // Un retard qui grandit baisse la note, un retard qui diminue la monte.
            // Le rappel lent ramène chaque double vers sa place dans le temps.
            const double before = v.delay;
            v.delay += -(double)wanted * centsToSlope + (double)leak * (targetDelay(v) - v.delay);
            v.delay = std::clamp(v.delay, 2., maxDelay);
            const double moved = v.delay - before;
            v.cents = (float)(-moved / centsToSlope);
            if (v.cross < 1.f) v.delayOld = std::clamp(v.delayOld + moved, 2., maxDelay);

            if (onset)
            {
                // Nouvelle syllabe : ce double se replace dans le temps. Le changement se fait en fondu
                // de 6 ms entre deux lectures, pendant que le double entend encore le silence d'avant :
                // aucun glissement de hauteur, contrairement à un retard qu'on ferait varier vite.
                const double oldTarget = targetDelay(v);
                v.lateNow = .7f + .3f * v.random();
                const double jump = targetDelay(v) - oldTarget;
                if (std::abs(jump) > 1.)
                {
                    v.delayOld = v.delay;
                    v.delay = std::clamp(v.delay + jump, 2., maxDelay);
                    v.cross = 0;
                }
                v.lp1 += (v.random() - .5f) * .8f; // l'attaque part un peu à côté, puis se pose
            }

            // Chaque double naît du côté où il sera placé : sur un bus stéréo, ce qui est à gauche
            // reste à gauche. Avec une voix mono, gauche et droite sont identiques : rien ne change.
            place(v, i);
            float x = tap(v, v.delay);
            if (v.cross < 1.f)
            {
                x = v.cross * x + (1.f - v.cross) * tap(v, v.delayOld);
                v.cross = std::min(1.f, v.cross + crossStep);
            }
            x = v.timbre(x);
            v.low += lowCoef * (x - v.low);      // les doubles n'ajoutent pas de grave
            x -= v.low;
            v.tone += v.toneCoef * (x - v.tone); // chaque double a sa couleur
            const float g = v.active * v.level * (1.f + .16f * v.levelLp);

            v.gl += smooth * (v.tl - v.gl); v.gr += smooth * (v.tr - v.gr);
            sumL += v.tone * g * v.gl; sumR += v.tone * g * v.gr;
            power += v.active * v.active;
        }
        pos = (pos + 1) & mask;

        // Douze doubles ne sont pas six fois plus forts que deux : le volume suit le potard, pas le nombre.
        const float norm = doubles / std::sqrt(std::max(1.f, power));
        const float l = inL * lead + sumL * norm, r = inR * lead + sumR * norm;
        left = inL + wet * (l - inL);
        right = inR + wet * (r - inR);
    }

private:
    static constexpr float pi = 3.14159265358979f;
    static constexpr double centsToSlope = 0.693147180559945 / 1200.; // variation de retard par échantillon, pour 1 cent

    struct Voice
    {
        uint32_t seed = 1;
        float late = 1, offsetMs = 8, pitchScale = 1, rateScale = 1, level = 1, toneCoef = 1;
        float target = 0, lp1 = 0, lp2 = 0, levelTarget = 0, levelLp = 0, low = 0, tone = 0, cents = 0;
        float active = 0, pan = 0, tl = .707f, tr = .707f, gl = .707f, gr = .707f;
        int hold = 0;
        double delay = 0;
        float lateNow = .85f, cross = 1;
        double delayOld = 0;
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void setTimbre(float hz, float db, double sampleRate)
        {
            const float a = std::pow(10.f, db / 40.f), w = 2.f * 3.14159265f * hz / (float)sampleRate;
            const float alpha = std::sin(w) / (2.f * 1.2f), c = std::cos(w), a0 = 1.f + alpha / a;
            b0 = (1.f + alpha * a) / a0; b1 = -2.f * c / a0; b2 = (1.f - alpha * a) / a0;
            a1 = -2.f * c / a0; a2 = (1.f - alpha / a) / a0;
        }
        float timbre(float x)
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        float random() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (float)(seed >> 8) / 16777216.f; }
    };

    double targetDelay(const Voice& v) const { return ((double)v.offsetMs + (double)timing * v.late * v.lateNow) * .001 * sr; }
    float tap(const Voice& v, double delay) const { return .5f * ((1.f - v.pan) * read(lineL, delay) + (1.f + v.pan) * read(lineR, delay)); }
    float coefficient(double seconds) const { return (float)(1. - std::exp(-1. / (seconds * sr))); }

    // Les doubles se rangent par paires, de plus en plus loin du centre ; un double seul reste au milieu.
    void place(Voice& v, int index) const
    {
        const int pairs = (voiceCount + 1) / 2;
        const float position = voiceCount == 1 ? 0.f : (float)(index / 2 + 1) / (float)std::max(1, pairs) * (index % 2 ? 1.f : -1.f);
        v.pan = std::clamp(position, -1.f, 1.f) * spread;
        const float angle = (v.pan + 1.f) * .25f * pi;
        v.tl = std::cos(angle); v.tr = std::sin(angle);
    }

    // Lecture entre deux échantillons (Hermite) : indispensable pour un glissement sans grain.
    float read(const std::vector<float>& line, double delay) const
    {
        const double at = (double)pos - delay;
        const double floor = std::floor(at);
        const float f = (float)(at - floor);
        const int i = (int)floor;
        const float a = line[(size_t)((i - 1) & mask)], b = line[(size_t)(i & mask)];
        const float c = line[(size_t)((i + 1) & mask)], d = line[(size_t)((i + 2) & mask)];
        const float c1 = .5f * (c - a), c2 = a - 2.5f * b + 2.f * c - .5f * d, c3 = .5f * (d - a) + 1.5f * (b - c);
        return ((c3 * f + c2) * f + c1) * f + b;
    }

    double sr = 48000, maxDelay = 1000;
    std::vector<float> lineL{0.f}, lineR{0.f};
    int pos = 0, mask = 0, voiceCount = 2;
    std::array<Voice, maxVoices> voices;
    float rate = .5f;
    float spreadTarget = .6f, pitchTarget = 9, timingTarget = 22, leadTarget = 1, doublesTarget = .41f, wetTarget = 1;
    float spread = .6f, pitch = 9, timing = 22, lead = 1, doubles = .41f, wet = 1;
    float smooth = 0, fade = 0, leak = 0, lowCoef = 0, fastCoef = 0, slowCoef = 0, crossStep = 0;
    float envFast = 0, envSlow = 0;
    int sinceOnset = 0, minGap = 4000;
};
