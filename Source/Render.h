// Motor offline: convierte la voz capturada en el efecto de reverb en reversa.
// Todo se calcula fuera del hilo de audio; lo que oyes es lo mismo que arrastras al DAW.
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

namespace aza
{
struct Settings
{
    float revTime = 2.5f, preDelayMs = 50, size = 0.68f, diffusion = 0.36f, decay = 0.68f, damping = 0.15f;
    float threshold = -60, releaseMs = 120, holdMs = 30;
    float rateIndex = 2, rateHz = 8, slices = 2, jitter = 0;
    float lowCut = 40, highCut = 16000, revLen = 2.0f, speed = 1.0f, pitch = 0, mix = 1.0f;
    bool gateOn = false, stutterOn = false, sync = true, filtersOn = true, steep = true, engineOn = true, spaceOn = true;
    double bpm = 120;
};

struct Result { juce::AudioBuffer<float> ref, dry, wet; double sampleRate = 44100; };

inline float readLinear (const float* d, int n, double pos)
{
    if (pos < 0 || pos >= n - 1) return 0.0f;
    const int i = (int) pos; const float f = (float) (pos - i);
    return d[i] + f * (d[i + 1] - d[i]);
}

// Cambio de tono sin cambiar la duración (dos granos solapados con ventana Hann).
inline void pitchShift (juce::AudioBuffer<float>& b, double sr, float semitones)
{
    if (std::abs (semitones) < 0.01f) return;
    const double ratio = std::pow (2.0, semitones / 12.0);
    const int n = b.getNumSamples(), grain = juce::jmax (64, (int) (sr * 0.05)), hop = grain / 2;
    juce::AudioBuffer<float> out (b.getNumChannels(), n); out.clear();
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int start = -hop; start < n; start += hop)
            for (int i = 0; i < grain; ++i)
            {
                const int o = start + i; if (o < 0 || o >= n) continue;
                const float w = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) grain);
                out.addSample (c, o, w * readLinear (b.getReadPointer (c), n, start + i * ratio));
            }
    b = std::move (out);
}

inline void changeSpeed (juce::AudioBuffer<float>& b, float speed)
{
    if (std::abs (speed - 1.0f) < 0.001f) return;
    const int n = b.getNumSamples(), m = juce::jmax (1, (int) (n / speed));
    juce::AudioBuffer<float> out (b.getNumChannels(), m);
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < m; ++i) out.setSample (c, i, readLinear (b.getReadPointer (c), n, i * (double) speed));
    b = std::move (out);
}

inline void stutter (juce::AudioBuffer<float>& b, const Settings& s, double sr)
{
    static const double beats[] = { 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 0.0625 };
    const double seconds = s.sync ? beats[juce::jlimit (0, 7, (int) s.rateIndex)] * 60.0 / juce::jmax (20.0, s.bpm) : 1.0 / s.rateHz;
    const int block = juce::jmax (32, (int) (seconds * sr)), slices = juce::jlimit (1, 16, (int) s.slices);
    if (slices < 2) return;
    const int slice = juce::jmax (16, block / slices), fade = juce::jmin (slice / 4, (int) (sr * 0.003));
    juce::Random rnd (1234);
    juce::AudioBuffer<float> src; src.makeCopyOf (b);
    for (int start = 0; start < b.getNumSamples(); start += block)
    {
        const int shift = (int) (s.jitter * slice * (rnd.nextFloat() - 0.5f));
        const int from = juce::jlimit (0, juce::jmax (0, b.getNumSamples() - slice), start + shift);
        for (int i = 0; i < block && start + i < b.getNumSamples(); ++i)
        {
            const int k = i % slice;
            const float g = fade > 0 ? juce::jmin (1.0f, (float) k / fade, (float) (slice - k) / fade) : 1.0f;
            for (int c = 0; c < b.getNumChannels(); ++c)
                b.setSample (c, start + i, from + k < src.getNumSamples() ? g * src.getSample (c, from + k) : 0.0f);
        }
    }
}

inline void gate (juce::AudioBuffer<float>& b, const Settings& s, double sr)
{
    const float th = juce::Decibels::decibelsToGain (s.threshold, -100.0f);
    const float rel = std::exp (-1.0f / (float) (sr * juce::jmax (1.0f, s.releaseMs) * 0.001));
    const float att = 1.0f - std::exp (-1.0f / (float) (sr * 0.001));
    const int hold = (int) (sr * s.holdMs * 0.001);
    float g = 0; int held = 0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        float level = 0;
        for (int c = 0; c < b.getNumChannels(); ++c) level = juce::jmax (level, std::abs (b.getSample (c, i)));
        if (level >= th)      { held = hold; g += att * (1.0f - g); }
        else if (held > 0)    --held;
        else                  g *= rel;
        for (int c = 0; c < b.getNumChannels(); ++c) b.setSample (c, i, b.getSample (c, i) * g);
    }
}

inline void filters (juce::AudioBuffer<float>& b, const Settings& s, double sr)
{
    const float lo = juce::jlimit (20.0f, (float) sr * 0.45f, s.lowCut), hi = juce::jlimit (20.0f, (float) sr * 0.45f, s.highCut);
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int stage = 0; stage < (s.steep ? 2 : 1); ++stage)
        {
            juce::IIRFilter hp, lp;
            hp.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, lo));
            lp.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, hi));
            hp.processSamples (b.getWritePointer (c), b.getNumSamples());
            lp.processSamples (b.getWritePointer (c), b.getNumSamples());
        }
}

inline Result render (const juce::AudioBuffer<float>& voice, double sr, const Settings& s)
{
    Result r; r.sampleRate = sr;
    const int vn = voice.getNumSamples();
    if (vn == 0 || voice.getNumChannels() == 0) return r;

    // 1) voz invertida + cola de silencio
    const int tail = (int) (sr * juce::jmin (s.revTime, s.revLen));
    juce::AudioBuffer<float> fx (2, vn + tail); fx.clear();
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < vn; ++i)
            fx.setSample (c, i, voice.getSample (juce::jmin (c, voice.getNumChannels() - 1), vn - 1 - i));

    if (s.engineOn)
    {
        // 2) difusión (all-pass) antes de la reverb
        if (s.spaceOn && s.diffusion > 0.0f)
            for (int c = 0; c < 2; ++c)
                for (double ms : { 5.3 + c * 0.4, 12.1 + c * 0.7 })
                {
                    std::vector<float> d ((size_t) juce::jmax (1, (int) (sr * ms * 0.001)), 0.0f);
                    const float k = s.diffusion * 0.7f; size_t p = 0; float* x = fx.getWritePointer (c);
                    for (int i = 0; i < fx.getNumSamples(); ++i)
                    {
                        const float z = d[p], v = x[i] + k * z;
                        d[p] = v; x[i] = z - k * v; p = (p + 1) % d.size();
                    }
                }
        // 3) reverb
        juce::Reverb verb; verb.setSampleRate (sr);
        juce::Reverb::Parameters p;
        p.roomSize = juce::jlimit (0.0f, 1.0f, 0.35f + 0.4f * s.decay + 0.25f * (s.spaceOn ? s.size : 0.5f));
        p.damping = s.damping; p.wetLevel = 0.45f; p.dryLevel = 0.0f; p.width = 1.0f;
        verb.setParameters (p);
        verb.processStereo (fx.getWritePointer (0), fx.getWritePointer (1), fx.getNumSamples());
        // envolvente según REV TIME (-60 dB al final del tiempo)
        for (int i = vn; i < fx.getNumSamples(); ++i)
        {
            const float g = std::pow (10.0f, -3.0f * (float) (i - vn) / (float) (sr * s.revTime));
            for (int c = 0; c < 2; ++c) fx.setSample (c, i, fx.getSample (c, i) * g);
        }
    }
    // 4) se vuelve a invertir: la cola ahora precede a la voz
    fx.reverse (0, fx.getNumSamples());
    const int edge = juce::jmin ((int) (sr * 0.01), fx.getNumSamples() / 2);
    fx.applyGainRamp (0, edge, 0.0f, 1.0f);
    fx.applyGainRamp (fx.getNumSamples() - edge, edge, 1.0f, 0.0f);

    pitchShift (fx, sr, s.pitch);
    if (s.filtersOn) filters (fx, s, sr);
    if (s.stutterOn) stutter (fx, s, sr);
    if (s.gateOn)    gate (fx, s, sr);

    // 5) alineación: la voz entra donde termina la cola, después del pre-delay
    const int gap = (int) (sr * s.preDelayMs * 0.001);
    const int len = juce::jmax (fx.getNumSamples() + gap, tail + gap + vn);
    r.wet.setSize (2, len); r.wet.clear();
    r.dry.setSize (2, len); r.dry.clear();
    for (int c = 0; c < 2; ++c)
    {
        r.wet.copyFrom (c, 0, fx, c, 0, fx.getNumSamples());
        r.dry.copyFrom (c, tail + gap, voice, juce::jmin (c, voice.getNumChannels() - 1), 0, vn);
    }
    changeSpeed (r.wet, s.speed);
    changeSpeed (r.dry, s.speed);

    // VOCAL REF: efecto y voz juntos según Dry/Wet
    r.ref.setSize (2, juce::jmax (r.wet.getNumSamples(), r.dry.getNumSamples())); r.ref.clear();
    for (int c = 0; c < 2; ++c)
    {
        r.ref.addFrom (c, 0, r.wet, c, 0, r.wet.getNumSamples(), s.mix);
        r.ref.addFrom (c, 0, r.dry, c, 0, r.dry.getNumSamples());
    }
    return r;
}
} // namespace aza
