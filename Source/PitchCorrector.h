#pragma once
// =============================================================================
//  Afina - motor de correção de afinação (DSP)
//  Código original, sem dependência de JUCE. Funciona com qualquer sample rate.
//
//  Como funciona:
//   1. Detector de altura (algoritmo YIN) lê o áudio e estima a frequência.
//   2. A nota detectada é "puxada" para a nota mais próxima da escala/acorde.
//   3. Um deslocador de altura (duas linhas de atraso com crossfade) aplica a
//      correção. O tamanho da janela acompanha o período da voz para evitar
//      cancelamentos de fase.
// =============================================================================

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace afina
{

//==============================================================================
//  Escalas e acordes (graus em semitons a partir da tônica)
//==============================================================================
struct ScaleDef
{
    const char* name;
    std::vector<int> degrees;
};

inline const std::vector<ScaleDef>& getScaleTable()
{
    static const std::vector<ScaleDef> table = {
        { "Chromatic",          { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },
        { "Major Scale",        { 0, 2, 4, 5, 7, 9, 11 } },
        { "Natural Min Scale",  { 0, 2, 3, 5, 7, 8, 10 } },
        { "Harmonic Min Scale", { 0, 2, 3, 5, 7, 8, 11 } },
        { "Melodic Min Scale",  { 0, 2, 3, 5, 7, 9, 11 } },
        { "Major Penta Scale",  { 0, 2, 4, 7, 9 } },
        { "Minor Penta Scale",  { 0, 3, 5, 7, 10 } },
        { "Dim Scale",          { 0, 2, 3, 5, 6, 8, 9, 11 } },
        { "Chord: Major",       { 0, 4, 7 } },
        { "Chord: 6",           { 0, 4, 7, 9 } },
        { "Chord: 7",           { 0, 4, 7, 10 } },
        { "Chord: M7",          { 0, 4, 7, 11 } },
        { "Chord: 9",           { 0, 2, 4, 7, 10 } },
        { "Chord: m",           { 0, 3, 7 } },
        { "Chord: m6",          { 0, 3, 7, 9 } },
        { "Chord: m7",          { 0, 3, 7, 10 } },
        { "Chord: mM7",         { 0, 3, 7, 11 } },
        { "Chord: m9",          { 0, 2, 3, 7, 10 } },
        { "Chord: sus4",        { 0, 5, 7 } },
        { "Chord: aug",         { 0, 4, 8 } },
        { "Chord: dim",         { 0, 3, 6 } },
    };
    return table;
}

// Máscara de 12 bits (bit 0 = Dó, bit 1 = Dó#, ...) com as notas permitidas.
inline uint16_t makeMask (int root, const std::vector<int>& degrees)
{
    uint16_t m = 0;
    for (int d : degrees)
        m = (uint16_t) (m | (1u << (((root + d) % 12 + 12) % 12)));
    return m;
}

//==============================================================================
//  Detector de altura (YIN) - trabalha numa versão com metade da taxa de amostragem
//==============================================================================
class PitchDetector
{
public:
    bool voiced = false;
    double f0 = 0.0;

    void prepare (double sampleRate)
    {
        factor = std::max (1, (int) std::lround (sampleRate / 22050.0));
        srD = sampleRate / factor;
        tauMin = (int) std::floor (srD / 1000.0); // até ~1000 Hz
        tauMax = (int) std::ceil (srD / 65.0);    // a partir de ~65 Hz
        need = win + tauMax + 2;

        int size = 1;
        while (size < need + 16) size <<= 1;
        ring.assign ((size_t) size, 0.0f);
        ringMask = size - 1;
        lin.assign ((size_t) need, 0.0f);
        d.assign ((size_t) tauMax + 2, 0.0f);
        cmnd.assign ((size_t) tauMax + 2, 1.0f);
        reset();
    }

    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.0f);
        wp = 0; acc = 0.0f; accN = 0; sinceHop = 0;
        voiced = false; f0 = 0.0;
    }

    // Recebe uma amostra. Devolve true quando há uma nova estimativa.
    bool push (float x)
    {
        acc += x;
        if (++accN < factor) return false;
        const float v = acc / (float) factor;
        acc = 0.0f; accN = 0;

        ring[(size_t) wp] = v;
        wp = (wp + 1) & ringMask;

        if (++sinceHop < hop) return false;
        sinceHop = 0;
        analyse();
        return true;
    }

private:
    static constexpr int win = 512;
    static constexpr int hop = 128;
    static constexpr float threshold = 0.15f;

    int factor = 2, tauMin = 20, tauMax = 340, need = 860, ringMask = 2047;
    double srD = 22050.0;
    std::vector<float> ring, lin, d, cmnd;
    int wp = 0, accN = 0, sinceHop = 0;
    float acc = 0.0f;

    void analyse()
    {
        double mean = 0.0;
        for (int i = 0; i < need; ++i)
        {
            const float s = ring[(size_t) ((wp - need + i) & ringMask)];
            lin[(size_t) i] = s;
            mean += s;
        }
        mean /= need;

        double energy = 0.0;
        for (int i = 0; i < need; ++i)
        {
            lin[(size_t) i] -= (float) mean;
            energy += (double) lin[(size_t) i] * lin[(size_t) i];
        }
        const double rms = std::sqrt (energy / need);
        if (rms < 0.003) { voiced = false; return; } // silêncio (~ -50 dBFS)

        // diferença quadrática
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double sum = 0.0;
            for (int j = 0; j < win; ++j)
            {
                const float diff = lin[(size_t) j] - lin[(size_t) (j + tau)];
                sum += (double) diff * diff;
            }
            d[(size_t) tau] = (float) sum;
        }

        // diferença normalizada pela média cumulativa
        cmnd[0] = 1.0f;
        double running = 0.0;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            running += d[(size_t) tau];
            cmnd[(size_t) tau] = running > 0.0 ? (float) (d[(size_t) tau] * tau / running) : 1.0f;
        }

        int tau = -1;
        for (int t = tauMin; t < tauMax; ++t)
        {
            if (cmnd[(size_t) t] < threshold)
            {
                while (t + 1 < tauMax && cmnd[(size_t) t + 1] < cmnd[(size_t) t]) ++t;
                tau = t;
                break;
            }
        }

        if (tau < 2) { voiced = false; return; }

        // interpolação parabólica
        const float s0 = cmnd[(size_t) tau - 1], s1 = cmnd[(size_t) tau], s2 = cmnd[(size_t) tau + 1];
        const float den = s0 - 2.0f * s1 + s2;
        double tauI = tau;
        if (std::abs (den) > 1.0e-12f)
            tauI += std::clamp ((double) (s0 - s2) / (2.0 * (double) den), -1.0, 1.0);

        f0 = srD / tauI;
        voiced = true;
    }
};

//==============================================================================
//  Deslocador de altura (um por canal)
//==============================================================================
class PitchShifter
{
public:
    void prepare (int sizePow2)
    {
        buf.assign ((size_t) sizePow2, 0.0f);
        mask = sizePow2 - 1;
        reset();
    }

    void reset()
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        wp = 0;
        phi = 0.5;
    }

    // ratio > 1 sobe a altura, < 1 desce. W = tamanho da janela em amostras.
    // relax = true: volta ao estado neutro (apenas um atraso limpo, sem alteração de altura).
    float process (float in, double ratio, double W, bool relax)
    {
        buf[(size_t) wp] = in;

        if (relax)
        {
            const double step = 0.02 / W;
            phi += std::clamp (0.5 - phi, -step, step);
        }
        else
        {
            phi += (1.0 - ratio) / W;
            if (phi >= 1.0) phi -= 1.0;
            else if (phi < 0.0) phi += 1.0;
        }

        double phi2 = phi + 0.5;
        if (phi2 >= 1.0) phi2 -= 1.0;

        const float a = read (kMinDelay + phi * W);
        const float b = read (kMinDelay + phi2 * W);

        const double s = std::sin (3.14159265358979323846 * phi);
        const float g1 = (float) (s * s);

        wp = (wp + 1) & mask;
        return g1 * a + (1.0f - g1) * b;
    }

    static constexpr double kMinDelay = 4.0;

private:
    std::vector<float> buf;
    int mask = 0, wp = 0;
    double phi = 0.5;

    // interpolação cúbica (Hermite)
    float read (double delay) const
    {
        const double pos = (double) wp - delay;
        const double fl = std::floor (pos);
        const float f = (float) (pos - fl);
        const int i = (int) fl;
        const float x0 = buf[(size_t) ((i - 1) & mask)];
        const float x1 = buf[(size_t) (i & mask)];
        const float x2 = buf[(size_t) ((i + 1) & mask)];
        const float x3 = buf[(size_t) ((i + 2) & mask)];
        const float c1 = 0.5f * (x2 - x0);
        const float c2 = x0 - 2.5f * x1 + 2.0f * x2 - 0.5f * x3;
        const float c3 = 0.5f * (x3 - x0) + 1.5f * (x1 - x2);
        return ((c3 * f + c2) * f + c1) * f + x1;
    }
};

//==============================================================================
//  Corretor completo (detecção + escolha da nota + deslocamento)
//==============================================================================
class PitchCorrector
{
public:
    static constexpr int kMaxChannels = 2;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        detector.prepare (sr);

        int size = 1;
        while (size < (int) (sr * 0.1)) size <<= 1;
        for (auto& s : shifters) s.prepare (size);

        W0 = 0.028 * sr;
        W = Wtarget = W0;
        reset();
    }

    void reset()
    {
        detector.reset();
        for (auto& s : shifters) s.reset();
        cSm = cTarget = 0.0;
        voicedHold = false; unvoicedCount = 0; medCount = 0; haveTarget = false;
        detMidi = 0.0;
    }

    // amount e speed de 0 a 1. mask = notas permitidas (12 bits).
    void setParams (float amount01, float speed01, bool isEnabled, uint16_t allowedMask)
    {
        amount = std::clamp ((double) amount01, 0.0, 1.0);
        speed  = std::clamp ((double) speed01, 0.0, 1.0);
        enabled = isEnabled;
        mask = allowedMask;
    }

    int getLatencySamples() const
    {
        return (int) std::lround (PitchShifter::kMinDelay + 0.5 * W0);
    }

    // processa "in place"
    void process (float* const* ch, int numCh, int n)
    {
        numCh = std::min (numCh, kMaxChannels);
        if (numCh <= 0) return;

        const double tau = 0.002 + 0.6 * (1.0 - speed) * (1.0 - speed);
        const double alpha = 1.0 - std::exp (-1.0 / (tau * sr));
        const bool active = enabled && amount > 0.001;

        for (int i = 0; i < n; ++i)
        {
            float mono = 0.0f;
            for (int c = 0; c < numCh; ++c) mono += ch[c][i];
            mono /= (float) numCh;

            if (detector.push (mono))
                onEstimate (active);

            const bool relax = ! (active && voicedHold);
            if (relax) cSm = 0.0;
            else       cSm += alpha * (cTarget - cSm);

            const double ratio = relax ? 1.0 : std::exp2 (cSm / 1200.0);
            W += std::clamp (Wtarget - W, -0.002, 0.002);

            for (int c = 0; c < numCh; ++c)
                ch[c][i] = shifters[(size_t) c].process (ch[c][i], ratio, W, relax);
        }
    }

    // para a interface gráfica
    bool   isVoiced() const        { return voicedHold; }
    double getDetectedMidi() const { return detMidi; }
    double getAppliedMidi() const  { return detMidi + cSm / 100.0; }

private:
    double sr = 44100.0, amount = 1.0, speed = 1.0;
    bool enabled = true;
    uint16_t mask = 0xFFF;

    PitchDetector detector;
    std::array<PitchShifter, kMaxChannels> shifters;

    double W0 = 1235.0, W = 1235.0, Wtarget = 1235.0;
    double cTarget = 0.0, cSm = 0.0;
    double detMidi = 0.0, prevTarget = 0.0;
    bool voicedHold = false, haveTarget = false;
    int unvoicedCount = 0, medCount = 0;
    std::array<double, 3> med { 0.0, 0.0, 0.0 };

    bool isAllowed (double note) const
    {
        const int pc = (((int) std::lround (note)) % 12 + 12) % 12;
        return (mask >> pc) & 1u;
    }

    double chooseTarget (double m)
    {
        if (mask == 0) return m;

        if (haveTarget && isAllowed (prevTarget) && std::abs (m - prevTarget) <= 0.65)
            return prevTarget;

        const int base = (int) std::floor (m);
        double best = m, bestDist = 1.0e9;
        for (int n = base - 12; n <= base + 13; ++n)
        {
            if ((mask >> (((n % 12) + 12) % 12)) & 1u)
            {
                const double dist = std::abs (m - n);
                if (dist < bestDist) { bestDist = dist; best = n; }
            }
        }
        prevTarget = best;
        haveTarget = true;
        return best;
    }

    void onEstimate (bool active)
    {
        if (detector.voiced)
        {
            unvoicedCount = 0;
            voicedHold = true;

            const double m = 69.0 + 12.0 * std::log2 (detector.f0 / 440.0);
            med[2] = med[1]; med[1] = med[0]; med[0] = m;
            if (medCount < 3) ++medCount;
            detMidi = (medCount >= 3)
                        ? std::max (std::min (med[0], med[1]), std::min (std::max (med[0], med[1]), med[2]))
                        : m;

            const double T = sr / detector.f0;
            const int mm = std::max (1, (int) std::lround (0.5 * W0 / T));
            Wtarget = std::clamp (2.0 * mm * T, 0.015 * sr, 0.04 * sr);

            if (active)
            {
                const double target = chooseTarget (detMidi);
                cTarget = amount * (target - detMidi) * 100.0;
            }
            else
            {
                cTarget = 0.0;
            }
        }
        else if (++unvoicedCount >= 3)
        {
            voicedHold = false;
            medCount = 0;
            haveTarget = false;
            cTarget = 0.0;
        }
    }
};

} // namespace afina
