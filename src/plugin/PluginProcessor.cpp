#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

PllGlitchProcessor::PllGlitchProcessor()
    : AudioProcessor (BusesProperties()
          .withInput ("Input", AudioChannelSet::stereo(), true)
          .withOutput ("Output", AudioChannelSet::stereo(), true)
          .withInput ("Clock", AudioChannelSet::mono(), false)),
      state (*this, nullptr, "PLLGLITCH", createParameterLayout()),
      curves (chain), presets (state, curves), midi (*this), history (*this, curves), reader (state)
{
    chain.prepare (48000.0);
}

bool PllGlitchProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (in != out || (in != AudioChannelSet::mono() && in != AudioChannelSet::stereo())) return false;
    const auto clock = l.getChannelSet (true, 1);
    return clock.isDisabled() || clock == AudioChannelSet::mono() || clock == AudioChannelSet::stereo();
}

void PllGlitchProcessor::prepareToPlay (double sampleRate, int)
{
    chain.prepare (sampleRate);
    setLatencySamples (chain.latencySamples());
    activeStep = static_cast<float> (1.0 / (0.01 * sampleRate));
    active = reader.bypassed() ? 0.0f : 1.0f;
    zeromem (delay, sizeof (delay));
    delayAt = 0;
}

void PllGlitchProcessor::reset()
{
    chain.reset();
    zeromem (delay, sizeof (delay));
}

void PllGlitchProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midiMessages)
{
    const ScopedNoDenormals noDenormals;
    midi.process (midiMessages, isNonRealtime());
    midiMessages.clear();
    auto params = reader.read();
    params.chop.custom = curves.customPattern();
    chain.setParams (params);

    auto main = getBusBuffer (buffer, true, 0);
    const int channels = jmin (2, main.getNumChannels()), total = buffer.getNumSamples();
    if (channels == 0 || total == 0) return;

    const float* clock = nullptr;
    if (auto* bus = getBus (true, 1); bus != nullptr && bus->isEnabled())
        if (auto side = getBusBuffer (buffer, true, 1); side.getNumChannels() > 0)
            clock = side.getReadPointer (0);

    pllglitch::Transport transport;
    if (auto* head = getPlayHead())
        if (const auto position = head->getPosition())
        {
            transport.bpm = position->getBpm().orFallback (120.0);
            // Without a song position there is nothing to lock to, so run freely at the tempo.
            transport.playing = position->getIsPlaying() && position->getPpqPosition().hasValue();
            transport.ppq = position->getPpqPosition().orFallback (0.0);
        }
    const double startPpq = transport.ppq, beatsPerSample = transport.bpm / (60.0 * getSampleRate());

    // Short slices let the untouched input be kept on the stack for the bypass crossfade, whatever the block size.
    constexpr int slice = 64;
    float dry[2][slice];
    const int latency = chain.latencySamples();
    const float target = reader.bypassed() ? 0.0f : 1.0f;
    float* out[2] { main.getWritePointer (0), channels > 1 ? main.getWritePointer (1) : nullptr };

    for (int at = 0; at < total; at += slice)
    {
        const int n = jmin (slice, total - at);
        for (int c = 0; c < channels; ++c) FloatVectorOperations::copy (dry[c], out[c] + at, n);
        transport.ppq = startPpq + at * beatsPerSample;
        chain.process (out[0] + at, channels > 1 ? out[1] + at : nullptr, n, clock != nullptr ? clock + at : nullptr, transport);

        for (int i = 0; i < n; ++i)
        {
            active = target > active ? jmin (target, active + activeStep) : jmax (target, active - activeStep);
            for (int c = 0; c < channels; ++c)
            {
                delay[c][delayAt] = dry[c][i];
                const float delayed = delay[c][(delayAt - latency) & (delaySize - 1)];
                float& y = out[c][at + i];
                y = active >= 1.0f ? y : active <= 0.0f ? delayed : delayed + active * (y - delayed);
            }
            delayAt = (delayAt + 1) & (delaySize - 1);
        }
    }

    const auto t = chain.telemetry();
    auto raise = [] (std::atomic<float>& a, double v) { a = jmax (a.load(), static_cast<float> (v)); };
    raise (display.inputPeak, t.inputPeak);
    raise (display.outputPeak, buffer.getMagnitude (0, total));
    display.trackedHz = static_cast<float> (t.trackedHz);
    display.outputHz = static_cast<float> (t.outputHz);
    display.error = static_cast<float> (t.errorActivity);
    display.gateOpen = t.gateOpen;
    display.held = t.held;
    const auto c = chain.chainTelemetry();
    for (size_t i = 0; i < display.curvePosition.size(); ++i) display.curvePosition[i] = static_cast<float> (c.curvePosition[i]);
    display.chopStep = c.chopStep;
}

double PllGlitchProcessor::getTailLengthSeconds() const
{
    // Lock-Up can ring for six seconds. The plate adds its pre-delay and the time to fall 60 dB.
    const auto p = reader.read();
    return 6.0 + (p.plateOn ? p.plate.decaySeconds + p.plate.preDelayMs * 0.001 : 0.0);
}

void PllGlitchProcessor::getStateInformation (MemoryBlock& dest)
{
    XmlElement xml ("PLLGLITCH_STATE");
    xml.setAttribute ("version", 1);
    xml.setAttribute ("preset", presets.currentName());
    xml.setAttribute ("editorWidth", editorWidth.load());
    xml.setAttribute ("editorPage", editorPage.load());
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<RangedAudioParameter*> (param))
        {
            auto* e = xml.createNewChildElement ("PARAM");
            e->setAttribute ("id", p->paramID);
            e->setAttribute ("value", static_cast<double> (p->convertFrom0to1 (p->getValue())));
        }
    curves.addToXml (xml);
    xml.addChildElement (midi.createXml());
    copyXmlToBinary (xml, dest);
}

void PllGlitchProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("PLLGLITCH_STATE")) return;
    std::map<String, float> values;
    for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
        values[e->getStringAttribute ("id")] = static_cast<float> (e->getDoubleAttribute ("value"));
    // A session from an older version does not mention newer controls. They go to their defaults, which are off, so
    // it opens sounding the way it was saved.
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<RangedAudioParameter*> (param))
        {
            const auto it = values.find (p->paramID);
            p->setValueNotifyingHost (it != values.end() && std::isfinite (it->second) ? jlimit (0.0f, 1.0f, p->convertTo0to1 (it->second)) : p->getDefaultValue());
        }
    curves.restoreFromXml (*xml);
    midi.restore (xml->getChildByName ("MIDI"));
    presets.setCurrentName (xml->getStringAttribute ("preset"));
    editorWidth = xml->getIntAttribute ("editorWidth");
    editorPage = xml->getIntAttribute ("editorPage");
    history.clear();
}

AudioProcessorEditor* PllGlitchProcessor::createEditor() { return new PllGlitchEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PllGlitchProcessor(); }
