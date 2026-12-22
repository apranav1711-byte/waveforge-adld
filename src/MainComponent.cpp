#include "MainComponent.h"
#include "dsp/Benchmark.h"
#include <chrono>
#include <cmath>
MainComponent::MainComponent()
{
    formats.registerBasicFormats();
    readAhead.startThread();
    for (auto &e : enabled)
        e = false;
    for (auto *c : std::initializer_list<juce::Component *>{
             &open,       &play,        &stop,        &settings,     &exportButton, &benchmarkButton,
             &saveButton, &loadButton,  &filters,     &gate,         &compressor,   &echo,
             &bypass,     &loop,        &noise,       &position,     &backend,      &presets,
             &fileLabel,  &statusLabel, &engineLabel, &metricsLabel, &notice})
        addAndMakeVisible(c);
    const char *names[] = {"Output dB",         "High-pass Hz",      "Low-pass Hz", "Gate threshold dB",
                           "Comp threshold dB", "Compression ratio", "Attack ms",   "Release ms",
                           "Delay ms",          "Feedback %",        "Wet mix %",   "Noise level dB"};
    const double low[] = {-60, 20, 500, -80, -50, 1, 0.5, 10, 10, 0, 0, -70},
                 high[] = {12, 1500, 20000, 0, 0, 12, 100, 1000, 1000, 85, 100, -10},
                 initial[] = {-6, 80, 12000, -40, -18, 4, 10, 120, 250, 30, 25, -40};
    for (int i = 0; i < NumControls; ++i)
    {
        auto &s = controls[i];
        auto &l = labels[i];
        addAndMakeVisible(s);
        addAndMakeVisible(l);
        l.setText(names[i], juce::dontSendNotification);
        l.setColour(juce::Label::textColourId, juce::Colour(0xffafbed1));
        s.setRange(low[i], high[i], i == HP || i == LP || i == Delay || i == Release ? 1 : 0.1);
        s.setValue(initial[i]);
        values[i] = float(initial[i]);
        s.setSliderStyle(juce::Slider::LinearHorizontal);
        s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 66, 24);
        if (i == HP || i == LP || i == Attack || i == Release)
            s.setSkewFactor(0.45);
        s.onValueChange = [this, i] { values[i] = float(controls[i].getValue()); };
    }
    int toggleIndex = 0;
    for (auto *t : {&filters, &gate, &compressor, &echo, &bypass, &noise})
    {
        int index = toggleIndex++;
        t->onClick = [this, t, index] { enabled[index] = t->getToggleState(); };
    }
    open.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser>("Open mono/stereo WAV", sourceFile, "*.wav");
        chooser->launchAsync(
            juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [safe = juce::Component::SafePointer<MainComponent>(this)](const juce::FileChooser &fc) {
                if (safe && fc.getResult().existsAsFile())
                    safe->loadFile(fc.getResult());
            });
    };
    play.onClick = [this] {
        if (!reader)
            return;
        if (transport.isPlaying())
            transport.stop();
        else
        {
            if (transport.hasStreamFinished())
            {
                transport.setPosition(0);
                resetRequested = true;
            }
            transport.start();
        }
    };
    stop.onClick = [this] {
        transport.stop();
        transport.setPosition(0);
        resetRequested = true;
    };
    position.setRange(0, 1, 0.001);
    position.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    position.onDragEnd = [this] {
        if (reader)
        {
            transport.setPosition(position.getValue());
            resetRequested = true;
        }
    };
    loop.onClick = [this] {
        if (reader)
        {
            transport.stop();
            reader->setLooping(loop.getToggleState());
            resetRequested = true;
        }
    };
    settings.onClick = [this] {
        juce::DialogWindow::LaunchOptions o;
        o.content.setOwned(
            new juce::AudioDeviceSelectorComponent(deviceManager, 0, 0, 2, 2, false, false, true, false));
        o.content->setSize(480, 360);
        o.dialogTitle = "Audio output";
        o.dialogBackgroundColour = juce::Colour(0xff182334);
        o.useNativeTitleBar = true;
        o.componentToCentreAround = this;
        o.launchAsync();
    };
    backend.addItem("C++ reference", 1);
    backend.addItem("Scalar x64 assembly", 2);
    backend.addItem("SIMD hybrid (SSE)", 3);
    backend.setSelectedId(3);
    backend.onChange = [this] { selectedBackend = backend.getSelectedId() - 1; };
    presets.addItem("Dry / reset", 1);
    presets.addItem("Voice cleanup", 2);
    presets.addItem("Podcast dynamics", 3);
    presets.addItem("Echo space", 4);
    presets.setText("Choose a preset");
    presets.onChange = [this] { applyPreset(presets.getSelectedId()); };
    exportButton.onClick = [this] { exportFile(); };
    benchmarkButton.onClick = [this] { runBenchmark(); };
    saveButton.onClick = [this] { savePreset(); };
    loadButton.onClick = [this] { loadPreset(); };
    for (auto *l : {&fileLabel, &statusLabel, &engineLabel, &metricsLabel, &notice})
        l->setColour(juce::Label::textColourId, juce::Colour(0xffafbed1));
    fileLabel.setText("Open a WAV recording to begin", juce::dontSendNotification);
    notice.setText("Source waveform above. Analysis: left channel, before / after (teal / amber).",
                   juce::dontSendNotification);
    getLookAndFeel().setColour(juce::Slider::thumbColourId, juce::Colour(0xff53dfc0));
    play.setEnabled(false);
    stop.setEnabled(false);
    exportButton.setEnabled(false);
    position.setEnabled(false);
    setSize(1160, 860);
    setAudioChannels(0, 2);
    startTimerHz(25);
}
MainComponent::~MainComponent()
{
    stopTimer();
    chooser.reset();
    cancelJob = true;
    if (worker.joinable())
        worker.join();
    shutdownAudio();
    transport.setSource(nullptr);
    reader.reset();
    readAhead.stopThread(2000);
}
wf::Parameters MainComponent::parameters() const
{
    wf::Parameters p;
    p.filters = enabled[0];
    p.gate = enabled[1];
    p.compressor = enabled[2];
    p.echo = enabled[3];
    p.bypass = enabled[4];
    p.noise = enabled[5];
    p.gainDb = values[Gain];
    p.highpass = values[HP];
    p.lowpass = values[LP];
    p.gateDb = values[Gate];
    p.thresholdDb = values[Threshold];
    p.ratio = values[Ratio];
    p.attackMs = values[Attack];
    p.releaseMs = values[Release];
    p.delayMs = values[Delay];
    p.feedback = values[Feedback] / 100;
    p.wet = values[Wet] / 100;
    p.noiseDb = values[Noise];
    p.backend = wf::Backend(selectedBackend.load());
    return p;
}
void MainComponent::loadFile(const juce::File &file)
{
    std::unique_ptr<juce::AudioFormatReader> decoded(formats.createReaderFor(file));
    if (!file.hasFileExtension("wav") || !decoded || decoded->lengthInSamples <= 0 ||
        decoded->numChannels < 1 || decoded->numChannels > 2)
    {
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Cannot open WAV",
                                               "Choose a valid, non-empty mono or stereo WAV.");
        return;
    }
    const auto rate = decoded->sampleRate;
    const auto channels = decoded->numChannels;
    auto next = std::make_unique<juce::AudioFormatReaderSource>(decoded.release(), true);
    transport.stop();
    transport.setSource(nullptr);
    reader = std::move(next);
    reader->setLooping(loop.getToggleState());
    transport.setSource(reader.get(), 32768, &readAhead, rate);
    transport.setPosition(0);
    resetRequested = true;
    sourceFile = file;
    thumbnail.setSource(new juce::FileInputSource(file));
    fileLabel.setText(file.getFileName() + "  /  " + juce::String(rate / 1000, 1) + " kHz  /  " +
                          juce::String(channels) + " channels",
                      juce::dontSendNotification);
    position.setRange(0, juce::jmax(0.001, transport.getLengthInSeconds()), 0.001);
    play.setEnabled(true);
    stop.setEnabled(true);
    position.setEnabled(true);
    exportButton.setEnabled(!jobBusy);
}
void MainComponent::prepareToPlay(int block, double rate)
{
    sampleRate = rate;
    engine.prepare(rate);
    transport.prepareToPlay(block, rate);
}
void MainComponent::releaseResources()
{
    transport.releaseResources();
}
void MainComponent::getNextAudioBlock(const juce::AudioSourceChannelInfo &info)
{
    juce::ScopedNoDenormals noDenormals;
    const auto start = std::chrono::steady_clock::now();
    transport.getNextAudioBlock(info);
    if (info.numSamples <= 0)
        return;
    if (resetRequested.exchange(false))
        engine.reset();
    int a, b, c, d;
    analysisFifo.prepareToWrite(info.numSamples, a, b, c, d);
    const auto *input = info.buffer->getReadPointer(0, info.startSample);
    for (int i = 0; i < b; ++i)
        analysisIn[a + i] = input[i];
    for (int i = 0; i < d; ++i)
        analysisIn[c + i] = input[b + i];
    float *pointers[2] = {};
    const int channels = juce::jmin(2, info.buffer->getNumChannels());
    for (int ch = 0; ch < channels; ++ch)
        pointers[ch] = info.buffer->getWritePointer(ch, info.startSample);
    auto p = parameters();
    if (!transport.isPlaying())
        p.noise = false;
    engine.process(pointers, channels, info.numSamples, p);
    for (int i = 0; i < b; ++i)
        analysisOut[a + i] = pointers[0][i];
    for (int i = 0; i < d; ++i)
        analysisOut[c + i] = pointers[0][b + i];
    analysisFifo.finishedWrite(b + d);
    outputPeak = engine.peak;
    reduction = engine.reductionDb;
    if (engine.clipped)
        clipped = true;
    float elapsed =
        float(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count());
    callbackUs = elapsed;
    float budget = float(info.numSamples / sampleRate.load() * 1e6);
    budgetUs = budget;
    if (elapsed > budget)
        ++overruns;
}
void MainComponent::timerCallback()
{
    play.setButtonText(transport.isPlaying() ? "Pause" : "Play");
    if (!position.isMouseButtonDown())
        position.setValue(transport.getCurrentPosition(), juce::dontSendNotification);
    statusLabel.setText(juce::String(transport.getCurrentPosition(), 1) + " / " +
                            juce::String(transport.getLengthInSeconds(), 1) + " s  |  Pre-clip peak " +
                            juce::String(juce::Decibels::gainToDecibels(outputPeak.load(), -100.0f), 1) +
                            " dBFS  |  Compression " + juce::String(reduction.load(), 1) + " dB" +
                            (clipped.exchange(false) ? "  |  CLIPPED" : ""),
                        juce::dontSendNotification);
    metricsLabel.setText("Callback " + juce::String(callbackUs.load(), 1) + " us / " +
                             juce::String(budgetUs.load(), 0) +
                             " us budget  |  Observed overruns: " + juce::String(overruns.load()) + "  |  " +
                             juce::String(sampleRate.load(), 0) + " Hz",
                         juce::dontSendNotification);
    engineLabel.setText(selectedBackend == 0
                            ? "All DSP: C++ reference"
                            : "Assembly: gain, filters, echo, clip  |  C++: gate & compressor envelopes",
                        juce::dontSendNotification);
    benchmarkButton.setEnabled(!jobBusy);
    exportButton.setEnabled(reader != nullptr && !jobBusy);
    while (analysisFifo.getNumReady() >= 1024)
    {
        int a, b, c, d;
        analysisFifo.prepareToRead(1024, a, b, c, d);
        for (int i = 0; i < b; ++i)
        {
            liveInput[i] = analysisIn[a + i];
            liveOutput[i] = analysisOut[a + i];
        }
        for (int i = 0; i < d; ++i)
        {
            liveInput[b + i] = analysisIn[c + i];
            liveOutput[b + i] = analysisOut[c + i];
        }
        analysisFifo.finishedRead(b + d);
        fftInput.fill(0);
        fftOutput.fill(0);
        for (int i = 0; i < 1024; ++i)
        {
            float w = 0.5f - 0.5f * std::cos(6.2831853f * i / 1023);
            fftInput[i] = liveInput[i] * w;
            fftOutput[i] = liveOutput[i] * w;
        }
        fft.performFrequencyOnlyForwardTransform(fftInput.data());
        fft.performFrequencyOnlyForwardTransform(fftOutput.data());
    }
    repaint();
}
void MainComponent::paint(juce::Graphics &g)
{
    g.fillAll(juce::Colour(0xff101723));
    g.setColour(juce::Colour(0xff53dfc0));
    g.setFont(13);
    g.drawText("ADLD / INTEL x64 AUDIO LAB", 24, 12, 600, 22, juce::Justification::left);
    g.setColour(juce::Colours::white);
    g.setFont(30);
    g.drawText("WaveForge", 24, 36, 320, 40, juce::Justification::left);
    for (auto box : {waveform, spectrum, scope})
    {
        g.setColour(juce::Colour(0xff182334));
        g.fillRoundedRectangle(box.toFloat(), 8);
    }
    g.setColour(juce::Colour(0xff53dfc0));
    if (thumbnail.getTotalLength() > 0)
    {
        thumbnail.drawChannels(g, waveform.reduced(10), 0, thumbnail.getTotalLength(), 0.9f);
        g.setColour(juce::Colours::white);
        int x = waveform.getX() + 10 +
                int((waveform.getWidth() - 20) * transport.getCurrentPosition() /
                    juce::jmax(0.001, transport.getLengthInSeconds()));
        g.drawVerticalLine(x, float(waveform.getY() + 8), float(waveform.getBottom() - 8));
    }
    else
    {
        g.setFont(16);
        g.drawText("Load a recording. Hear the signal. Inspect the instructions.", waveform,
                   juce::Justification::centred);
    }
    auto draw = [&](const auto &values, juce::Rectangle<int> bounds, bool frequency, juce::Colour colour) {
        juce::Path path;
        auto area = bounds.reduced(10, 22);
        int n = area.getWidth();
        for (int i = 0; i < n; ++i)
        {
            float v;
            if (frequency)
            {
                double hz = 30 * std::pow((sampleRate.load() / 2) / 30, double(i) / juce::jmax(1, n - 1));
                int bin = juce::jlimit(1, 511, int(hz * 1024 / sampleRate.load()));
                float db = juce::Decibels::gainToDecibels(values[bin] / 256.0f, -90.0f);
                v = 1 - juce::jlimit(0.0f, 1.0f, (db + 90) / 90);
            }
            else
                v = 0.5f - 0.45f * juce::jlimit(-1.0f, 1.0f, values[i * 1024 / juce::jmax(1, n)]);
            float x = float(area.getX() + i), y = area.getY() + v * area.getHeight();
            if (i == 0)
                path.startNewSubPath(x, y);
            else
                path.lineTo(x, y);
        }
        g.setColour(colour);
        g.strokePath(path, juce::PathStrokeType(1.2f));
    };
    draw(fftInput, spectrum, true, juce::Colour(0xff53dfc0));
    draw(fftOutput, spectrum, true, juce::Colour(0xffffc06b));
    draw(liveInput, scope, false, juce::Colour(0xff53dfc0));
    draw(liveOutput, scope, false, juce::Colour(0xffffc06b));
    g.setFont(12);
    g.setColour(juce::Colours::lightgrey);
    g.drawText("SPECTRUM / 30 Hz to Nyquist / -90 to 0 dBFS", spectrum.reduced(10).removeFromTop(16),
               juce::Justification::left);
    g.drawText("LIVE WAVEFORM / left channel / +/-1", scope.reduced(10).removeFromTop(16),
               juce::Justification::left);
}
void MainComponent::resized()
{
    int w = getWidth() - 48;
    fileLabel.setBounds(24, 80, w, 24);
    waveform = {24, 112, w, 100};
    position.setBounds(24, 214, w, 22);
    open.setBounds(24, 246, 110, 32);
    play.setBounds(144, 246, 90, 32);
    stop.setBounds(244, 246, 90, 32);
    loop.setBounds(344, 246, 70, 32);
    bypass.setBounds(424, 246, 175, 32);
    settings.setBounds(getWidth() - 160, 246, 136, 32);
    backend.setBounds(350, 40, 220, 32);
    presets.setBounds(580, 40, 190, 32);
    saveButton.setBounds(780, 40, 110, 32);
    loadButton.setBounds(900, 40, 110, 32);
    int col = w / 4;
    filters.setBounds(24, 292, col, 28);
    gate.setBounds(24 + col, 292, col, 28);
    compressor.setBounds(24 + col * 2, 292, col, 28);
    echo.setBounds(24 + col * 3, 292, col, 28);
    const int order[] = {HP, LP, Gain, Gate, Attack, Release, Threshold, Ratio, Noise, Delay, Feedback, Wet};
    for (int k = 0; k < 12; ++k)
    {
        int i = order[k], x = 24 + (k / 3) * col, y = 324 + (k % 3) * 52;
        labels[i].setBounds(x, y, col - 12, 20);
        controls[i].setBounds(x, y + 20, col - 14, 28);
    }
    noise.setBounds(24, 484, 170, 28);
    exportButton.setBounds(204, 484, 125, 30);
    benchmarkButton.setBounds(339, 484, 125, 30);
    notice.setBounds(24, 520, w, 24);
    int height = juce::jmax(52, getHeight() - 682);
    spectrum = {24, 550, w / 2 - 6, height};
    scope = {30 + w / 2, 550, w / 2 - 6, height};
    engineLabel.setBounds(24, getHeight() - 118, w, 24);
    statusLabel.setBounds(24, getHeight() - 88, w, 24);
    metricsLabel.setBounds(24, getHeight() - 58, w, 24);
}
void MainComponent::applyPreset(int id)
{
    if (id < 1)
        return;
    const bool flags[] = {id == 2 || id == 3, id == 2, id == 3, id == 4, false, false};
    int i = 0;
    for (auto *t : {&filters, &gate, &compressor, &echo, &bypass, &noise})
    {
        t->setToggleState(flags[i], juce::dontSendNotification);
        enabled[i] = flags[i];
        ++i;
    }
    const double initial[] = {-6, 80, 12000, -40, -18, 4, 10, 120, 250, 30, 25, -40};
    for (i = 0; i < NumControls; ++i)
        controls[i].setValue(initial[i], juce::sendNotificationSync);
    resetRequested = true;
}
