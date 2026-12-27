#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Render.h"

class ReversaProcessor : public juce::AudioProcessor, private juce::Thread,
                         private juce::AudioProcessorValueTreeState::Listener
{
public:
    ReversaProcessor();
    ~ReversaProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "AzA-REVERSA FX PRO"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // control desde el editor
    void toggleCapture();
    bool isCapturing() const { return capturing.load(); }
    void play (int mode);              // 0 = Vocal Ref, 1 = Dry, 2 = Wet
    void stop();
    void vinylStop();
    bool isPlaying() const { return playing.load(); }
    float getProgress() const { return progress.load(); }
    std::shared_ptr<const aza::Result> getResult() const;
    int getResultVersion() const { return version.load(); }
    bool isRendering() const { return dirty.load(); }
    juce::File exportWav();            // archivo para arrastrar al DAW
    void renderNow();                  // (pruebas) procesa sin esperar al hilo

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> vuL { 0 }, vuR { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    void parameterChanged (const juce::String&, float) override { dirty = true; notify(); }
    void run() override;
    float value (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    aza::Settings settings() const;
    void finishCapture();

    juce::AudioBuffer<float> captureBuffer;
    std::atomic<int> capturePos { 0 };
    std::atomic<bool> capturing { false }, dirty { false }, playing { false }, vinyl { false }, restart { false };
    std::atomic<int> playMode { 0 }, version { 0 }, program { 0 };
    std::atomic<float> progress { 0 };
    std::atomic<double> bpm { 120 };

    juce::CriticalSection dataLock;      // voz capturada (hilos no críticos)
    juce::AudioBuffer<float> voice;
    double voiceRate = 44100;

    mutable juce::SpinLock resultLock;   // el hilo de audio solo usa tryLock
    std::shared_ptr<const aza::Result> result, retired;
    double playPos = 0, vinylRate = 1, sampleRate = 44100;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReversaProcessor)
};
