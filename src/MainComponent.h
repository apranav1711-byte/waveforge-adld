#pragma once
#include "dsp/Engine.h"
#include <atomic>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <thread>
class MainComponent final : public juce::AudioAppComponent, private juce::Timer
{
  public:
    MainComponent();
    ~MainComponent() override;
    void openRecording(const juce::File &file)
    {
        loadFile(file);
    }
    void prepareToPlay(int, double) override;
    void getNextAudioBlock(const juce::AudioSourceChannelInfo &) override;
    void releaseResources() override;
    void paint(juce::Graphics &) override;
    void resized() override;

  private:
    enum Control
    {
        Gain,
        HP,
        LP,
        Gate,
        Threshold,
        Ratio,
        Attack,
        Release,
        Delay,
        Feedback,
        Wet,
        Noise,
        NumControls
    };
    void loadFile(const juce::File &);
    void timerCallback() override;
    wf::Parameters parameters() const;
    void exportFile();
    void runBenchmark();
    void applyPreset(int);
    void savePreset();
    void loadPreset();
    juce::AudioFormatManager formats;
    juce::TimeSliceThread readAhead{"WAV read ahead"};
    std::unique_ptr<juce::AudioFormatReaderSource> reader;
    juce::AudioTransportSource transport;
    juce::AudioThumbnailCache thumbnailCache{4};
    juce::AudioThumbnail thumbnail{512, formats, thumbnailCache};
    std::unique_ptr<juce::FileChooser> chooser;
    juce::File sourceFile;
    juce::TextButton open{"Open WAV"}, play{"Play"}, stop{"Stop"}, settings{"Audio output"},
        exportButton{"Export WAV"}, benchmarkButton{"Benchmark"}, saveButton{"Save preset"},
        loadButton{"Load preset"};
    juce::ToggleButton filters{"Filters"}, gate{"Noise gate"}, compressor{"Compressor"}, echo{"Echo"},
        bypass{"A/B: bypass effects"}, loop{"Loop"}, noise{"Add test noise"};
    std::array<juce::Slider, NumControls> controls;
    std::array<juce::Label, NumControls> labels;
    std::array<std::atomic<float>, NumControls> values;
    std::array<std::atomic<bool>, 6> enabled;
    juce::Slider position;
    juce::ComboBox backend, presets;
    juce::Label fileLabel, statusLabel, engineLabel, metricsLabel, notice;
    std::atomic<int> selectedBackend{2};
    std::atomic<bool> resetRequested{false}, jobBusy{false}, cancelJob{false};
    std::atomic<float> outputPeak{0}, reduction{0}, callbackUs{0}, budgetUs{0};
    std::atomic<unsigned> overruns{0};
    std::atomic<bool> clipped{false};
    std::atomic<double> sampleRate{48000};
    wf::Engine engine;
    std::thread worker;
    juce::AbstractFifo analysisFifo{8192};
    std::array<float, 8192> analysisIn{}, analysisOut{};
    std::array<float, 2048> fftInput{}, fftOutput{};
    std::array<float, 1024> liveInput{}, liveOutput{};
    juce::dsp::FFT fft{10};
    juce::Rectangle<int> waveform, spectrum, scope;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainComponent)
};
