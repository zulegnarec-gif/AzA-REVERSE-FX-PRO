#include "PluginProcessor.h"
#include "PluginEditor.h"

using APVTS = juce::AudioProcessorValueTreeState;
static constexpr int maxCaptureSeconds = 10;

APVTS::ParameterLayout ReversaProcessor::layout()
{
    APVTS::ParameterLayout l;
    auto f = [&l] (const char* id, const char* name, float lo, float hi, float def, const char* unit, float skewCentre = 0)
    {
        juce::NormalisableRange<float> r (lo, hi);
        if (skewCentre > 0) r.setSkewForCentre (skewCentre);
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def,
               juce::AudioParameterFloatAttributes().withLabel (unit)));
    };
    auto b = [&l] (const char* id, const char* name, bool def)
    { l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def)); };

    f ("revTime", "Rev Time", 0.3f, 6.0f, 2.5f, "s");      f ("preDelay", "Pre-Delay", 0, 250, 50, "ms");
    f ("size", "Size", 0, 1, 0.68f, "");                   f ("diffusion", "Diffusion", 0, 1, 0.36f, "");
    f ("decay", "Decay", 0, 1, 0.68f, "");                 f ("damping", "Damping", 0, 1, 0.15f, "");
    f ("threshold", "Gate Threshold", -60, 0, -45, "dB");  f ("release", "Gate Release", 5, 800, 120, "ms");
    f ("hold", "Gate Hold", 0, 500, 30, "ms");
    f ("rate", "Stutter Rate", 0, 7, 2, "");               f ("slices", "Stutter Slices", 1, 16, 2, "");
    f ("jitter", "Stutter Jitter", 0, 1, 0, "");           f ("stopSpeed", "Vinyl Stop Time", 0.1f, 3, 1.2f, "s");
    f ("lowCut", "Low Cut", 20, 2000, 40, "Hz", 200);      f ("highCut", "High Cut", 1000, 20000, 16000, "Hz", 5000);
    f ("revLen", "Reverse Length", 0.25f, 4, 2, "s");      f ("speed", "Speed", 0.25f, 2, 1, "x", 1);
    f ("pitch", "Pitch Shift", -12, 12, 0, "st");
    f ("input", "Input", -24, 24, 0, "dB");                f ("output", "Output", -24, 24, 0, "dB");
    f ("mix", "Dry/Wet", 0, 1, 1, "");                     f ("level", "Preview Level", 0, 1, 0.7f, "");
    b ("gateOn", "Gate", false);        b ("stutterOn", "Stutter", false);  b ("sync", "Stutter Sync", true);
    b ("vinylOn", "Vinyl Stop", true);  b ("filtersOn", "Filters", true);   b ("steep", "Filter 24 dB", true);
    b ("engineOn", "Reverse Engine", true); b ("spaceOn", "Space", true);
    b ("monitor", "Monitor", true);     b ("mask", "Mask Stale", false);
    return l;
}

ReversaProcessor::ReversaProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("AzA render"), apvts (*this, nullptr, "AzAReversa", layout())
{
    for (auto* p : getParameters())
        if (auto* w = dynamic_cast<juce::AudioProcessorParameterWithID*> (p))
            apvts.addParameterListener (w->paramID, this);
    captureBuffer.setSize (2, 44100 * maxCaptureSeconds);
    startThread();
}

ReversaProcessor::~ReversaProcessor() { signalThreadShouldExit(); notify(); stopThread (4000); }

void ReversaProcessor::prepareToPlay (double sr, int)
{
    const juce::ScopedLock dl (dataLock);
    const juce::ScopedLock sl (getCallbackLock());
    capturing = false; playing = false; sampleRate = sr;
    captureBuffer.setSize (2, (int) sr * maxCaptureSeconds, false, true, false);
    capturePos = 0;
}

bool ReversaProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo()) && out == l.getMainInputChannelSet();
}

void ReversaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), chans = juce::jmin (2, buffer.getNumChannels());
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
            if (auto t = pos->getBpm()) if (std::abs (*t - bpm.load()) > 0.01) { bpm = *t; dirty = true; }

    buffer.applyGain (juce::Decibels::decibelsToGain (value ("input")));

    if (capturing.load())
    {
        const int at = capturePos.load(), count = juce::jmin (n, captureBuffer.getNumSamples() - at);
        for (int c = 0; c < 2; ++c) captureBuffer.copyFrom (c, at, buffer, juce::jmin (c, chans - 1), 0, count);
        capturePos = at + count;
        if (at + count >= captureBuffer.getNumSamples()) capturing = false;  // el hilo la recoge
    }

    if (restart.exchange (false)) { playPos = 0; vinylRate = 1; }

    if (playing.load())
    {
        if (value ("monitor") < 0.5f) buffer.clear();
        const juce::SpinLock::ScopedTryLockType lock (resultLock);
        if (lock.isLocked() && result != nullptr)
        {
            const int mode = playMode.load();
            const auto& src = mode == 1 ? result->dry : mode == 2 ? result->wet : result->ref;
            const int len = src.getNumSamples();
            const double step = result->sampleRate / sampleRate;
            const double slow = 1.0 / (juce::jmax (0.1f, value ("stopSpeed")) * sampleRate);
            const float gain = value ("level");
            for (int i = 0; i < n; ++i)
            {
                if (playPos >= len - 1 || vinylRate <= 0.01) { playing = false; vinyl = false; break; }
                for (int c = 0; c < chans; ++c)
                    buffer.addSample (c, i, gain * (float) juce::jmin (1.0, vinylRate * 3.0)
                                            * aza::readLinear (src.getReadPointer (c), len, playPos));
                playPos += step * vinylRate;
                if (vinyl.load()) vinylRate -= slow;
            }
            progress = len > 0 ? (float) (playPos / len) : 0.0f;
        }
    }

    buffer.applyGain (juce::Decibels::decibelsToGain (value ("output")));
    vuL = buffer.getMagnitude (0, 0, n);
    vuR = buffer.getMagnitude (chans - 1, 0, n);
}

void ReversaProcessor::toggleCapture()
{
    if (capturing.load()) { capturing = false; notify(); }
    else { stop(); const juce::ScopedLock sl (getCallbackLock()); capturePos = 0; capturing = true; }
}

void ReversaProcessor::finishCapture()
{
    if (capturing.load()) return;
    const int len = capturePos.exchange (0);
    if (len < 256) return;
    const juce::ScopedLock sl (dataLock);
    voice.setSize (2, len);
    for (int c = 0; c < 2; ++c) voice.copyFrom (c, 0, captureBuffer, c, 0, len);
    voiceRate = sampleRate;
    dirty = true;
}

aza::Settings ReversaProcessor::settings() const
{
    aza::Settings s;
    s.revTime = value ("revTime");   s.preDelayMs = value ("preDelay"); s.size = value ("size");
    s.diffusion = value ("diffusion"); s.decay = value ("decay");       s.damping = value ("damping");
    s.threshold = value ("threshold"); s.releaseMs = value ("release"); s.holdMs = value ("hold");
    s.rateIndex = std::round (value ("rate")); s.rateHz = 1.0f + value ("rate") / 7.0f * 31.0f;
    s.slices = std::round (value ("slices")); s.jitter = value ("jitter");
    s.lowCut = value ("lowCut"); s.highCut = value ("highCut"); s.revLen = value ("revLen");
    s.speed = value ("speed"); s.pitch = std::round (value ("pitch")); s.mix = value ("mix");
    s.gateOn = value ("gateOn") > 0.5f; s.stutterOn = value ("stutterOn") > 0.5f; s.sync = value ("sync") > 0.5f;
    s.filtersOn = value ("filtersOn") > 0.5f; s.steep = value ("steep") > 0.5f;
    s.engineOn = value ("engineOn") > 0.5f; s.spaceOn = value ("spaceOn") > 0.5f;
    s.bpm = bpm.load();
    return s;
}

void ReversaProcessor::renderNow()
{
    finishCapture();
    if (! dirty.exchange (false)) return;
    std::shared_ptr<const aza::Result> next;
    {
        const juce::ScopedLock sl (dataLock);
        if (voice.getNumSamples() == 0) return;
        next = std::make_shared<const aza::Result> (aza::render (voice, voiceRate, settings()));
    }
    std::shared_ptr<const aza::Result> old;
    {
        const juce::SpinLock::ScopedLockType lock (resultLock);
        old = std::move (retired);
        retired = std::move (result);
        result = std::move (next);
    }
    ++version;   // 'old' se libera aquí, fuera del hilo de audio
}

void ReversaProcessor::run()
{
    while (! threadShouldExit())
    {
        wait (100);
        if (! threadShouldExit()) renderNow();
    }
}

std::shared_ptr<const aza::Result> ReversaProcessor::getResult() const
{
    const juce::SpinLock::ScopedLockType lock (resultLock);
    return result;
}

void ReversaProcessor::play (int mode)
{
    if (getResult() == nullptr || capturing.load()) return;
    playMode = mode; vinyl = false; restart = true; progress = 0; playing = true;
}

void ReversaProcessor::stop() { playing = false; vinyl = false; progress = 0; }

void ReversaProcessor::vinylStop()
{
    if (value ("vinylOn") < 0.5f) return;
    if (! playing.load()) play (0);
    vinyl = true;
}

juce::File ReversaProcessor::exportWav()
{
    auto r = getResult();
    if (r == nullptr || r->wet.getNumSamples() == 0) return {};
    auto dir = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("AzA-REVERSA");
    if (! dir.createDirectory()) return {};
    auto file = dir.getNonexistentChildFile ("AzA-Reverse", ".wav", false);
    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
    if (stream == nullptr) return {};
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), r->sampleRate, 2, 24, {}, 0));
    if (writer == nullptr) return {};
    stream.release();
    juce::AudioBuffer<float> out; out.makeCopyOf (r->wet);   // se exporta el efecto (100 % wet)
    const float peak = out.getMagnitude (0, out.getNumSamples());
    if (peak > 0.99f) out.applyGain (0.99f / peak);
    if (! writer->writeFromAudioSampleBuffer (out, 0, out.getNumSamples())) return {};
    return file;
}

//==============================================================================
struct Preset { const char* name; std::initializer_list<std::pair<const char*, float>> values; };
static const Preset presets[] = {
    { "Init", {} },
    { "Reverse Trap Vocal", { { "revTime", 3.6f }, { "size", 0.8f }, { "decay", 0.72f }, { "preDelay", 25 }, { "lowCut", 180 } } },
    { "Dembow Swell",       { { "revTime", 1.4f }, { "size", 0.45f }, { "revLen", 1.0f }, { "stutterOn", 1 }, { "rate", 4 }, { "slices", 2 } } },
    { "Ghost Intro",        { { "revTime", 5.4f }, { "size", 0.95f }, { "decay", 0.9f }, { "revLen", 4.0f }, { "damping", 0.55f }, { "highCut", 6000 } } },
    { "Vinyl Drop",         { { "stopSpeed", 2.0f }, { "lowCut", 300 }, { "pitch", -5 } } } };

int ReversaProcessor::getNumPrograms() { return (int) std::size (presets); }
const juce::String ReversaProcessor::getProgramName (int i) { return juce::isPositiveAndBelow (i, getNumPrograms()) ? presets[i].name : ""; }

void ReversaProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, getNumPrograms())) return;
    program = i;
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            float v = r->getDefaultValue();
            for (auto& kv : presets[i].values)
                if (r->paramID == kv.first) v = r->convertTo0to1 (kv.second);
            r->setValueNotifyingHost (v);
        }
}

// El estado guarda parámetros + voz capturada, para recuperar el proyecto tal cual.
void ReversaProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::MemoryOutputStream out (dest, false);
    auto xml = apvts.copyState().createXml();
    out.writeString (xml->toString());
    const juce::ScopedLock sl (dataLock);
    out.writeInt (voice.getNumSamples());
    out.writeDouble (voiceRate);
    for (int c = 0; c < 2 && voice.getNumSamples() > 0; ++c)
        out.write (voice.getReadPointer (c), sizeof (float) * (size_t) voice.getNumSamples());
}

void ReversaProcessor::setStateInformation (const void* data, int size)
{
    juce::MemoryInputStream in (data, (size_t) size, false);
    if (auto xml = juce::parseXML (in.readString()))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
    if (in.isExhausted()) return;
    const int len = in.readInt(); const double rate = in.readDouble();
    if (len <= 0 || rate <= 0 || (juce::int64) len * 2 * (juce::int64) sizeof (float) > in.getNumBytesRemaining()) return;
    const juce::ScopedLock sl (dataLock);
    voice.setSize (2, len); voiceRate = rate;
    for (int c = 0; c < 2; ++c) in.read (voice.getWritePointer (c), (int) sizeof (float) * len);
    dirty = true; notify();
}

juce::AudioProcessorEditor* ReversaProcessor::createEditor() { return new ReversaEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ReversaProcessor(); }
