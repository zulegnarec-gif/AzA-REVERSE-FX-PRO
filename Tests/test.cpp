// Pruebas sin DAW: captura, render, reproducción, exportación, estado y foto de la interfaz.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("%s %s\n", ok ? "OK  " : "FAIL", what); if (! ok) ++fails; }

static bool finite (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i))) return false;
    return true;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    ReversaProcessor p;
    p.setPlayConfigDetails (2, 2, 48000, 512);
    p.prepareToPlay (48000, 512);
    juce::MidiBuffer midi; juce::AudioBuffer<float> block (2, 512);
    auto feed = [&] (int blocks, bool voice)
    {
        float peak = 0; static double t = 0;
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < 512; ++i, t += 1.0 / 48000)
            {
                const float v = voice ? (float) (0.4 * std::sin (6.2831853 * 220 * t) * std::pow (std::abs (std::sin (8.0 * t)), 2.0)) : 0.0f;
                block.setSample (0, i, v); block.setSample (1, i, v);
            }
            p.processBlock (block, midi);
            peak = juce::jmax (peak, block.getMagnitude (0, 512));
        }
        return peak;
    };

    p.toggleCapture(); feed (100, true); p.toggleCapture(); p.renderNow();
    for (int i = 0; i < 100 && p.getResult() == nullptr; ++i) juce::Thread::sleep (20);
    auto r = p.getResult();
    check (r != nullptr, "captura genera resultado");
    if (r == nullptr) return 1;
    check (finite (r->wet) && r->wet.getMagnitude (0, r->wet.getNumSamples()) > 0.01f, "efecto con audio y sin NaN");
    check (r->wet.getNumSamples() > 51200, "la cola alarga el clip");

    for (int mode = 0; mode < 3; ++mode) { p.play (mode); check (feed (400, false) > 0.001f, "audición suena"); p.stop(); }
    p.play (0); feed (2, false); p.vinylStop(); feed (400, false);
    check (! p.isPlaying(), "vinyl stop detiene");

    auto wav = p.exportWav();
    check (wav.existsAsFile() && wav.getSize() > 1000, "exporta WAV");
    wav.deleteFile();

    for (auto* id : { "gateOn", "stutterOn" }) p.apvts.getParameter (id)->setValueNotifyingHost (1);
    for (const char* id : { "pitch", "speed", "jitter", "slices" }) p.apvts.getParameter (id)->setValueNotifyingHost (0.9f);
    juce::Thread::sleep (600); p.renderNow(); juce::Thread::sleep (200);
    r = p.getResult();
    check (finite (r->wet), "todos los efectos sin NaN");

    juce::MemoryBlock state; p.getStateInformation (state);
    ReversaProcessor q; q.setStateInformation (state.getData(), (int) state.getSize()); q.renderNow(); juce::Thread::sleep (500);
    check (q.getResult() != nullptr, "el estado recupera la captura");
    check (std::abs (q.apvts.getRawParameterValue ("jitter")->load() - p.apvts.getRawParameterValue ("jitter")->load()) < 1e-3f, "el estado recupera parámetros");

    if (argc > 1)
    {
        p.setCurrentProgram (0); juce::Thread::sleep (600);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds());
        const juce::File file { juce::String (argv[1]) }; file.deleteFile();
        juce::FileOutputStream out (file);
        check (juce::PNGImageFormat().writeImageToStream (img, out), "foto de la interfaz");
    }
    std::printf ("%d fallos\n", fails);
    return fails;
}
