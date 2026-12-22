#include "Render.h"
juce::String renderWav(const juce::File &input, const juce::File &output, const wf::Parameters &p,
                       const std::atomic<bool> *cancel)
{
    if (output.exists())
        return "Output already exists; choose a new filename";
    juce::AudioFormatManager manager;
    manager.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(manager.createReaderFor(input));
    if (!reader || reader->numChannels < 1 || reader->numChannels > 2 || reader->lengthInSamples <= 0)
        return "Invalid mono/stereo source WAV";
    std::unique_ptr<juce::OutputStream> stream(output.createOutputStream());
    if (!stream)
        return "Cannot create output";
    juce::WavAudioFormat wav;
    auto options = juce::AudioFormatWriterOptions{}
                       .withSampleRate(reader->sampleRate)
                       .withNumChannels(int(reader->numChannels))
                       .withBitsPerSample(24);
    auto writer = wav.createWriterFor(stream, options);
    if (!writer)
        return "Cannot create WAV writer";
    wf::Engine engine;
    engine.prepare(reader->sampleRate);
    juce::AudioBuffer<float> block(int(reader->numChannels), 512);
    const juce::int64 total =
        reader->lengthInSamples + ((p.echo && !p.bypass) ? juce::int64(reader->sampleRate * 2) : 0);
    for (juce::int64 pos = 0; pos < total; pos += 512)
    {
        if (cancel && cancel->load())
            return "Export cancelled (partial file may remain)";
        int n = int(juce::jmin<juce::int64>(512, total - pos));
        block.clear();
        if (pos < reader->lengthInSamples &&
            !reader->read(&block, 0, int(juce::jmin<juce::int64>(n, reader->lengthInSamples - pos)), pos,
                          true, true))
            return "Read failed";
        auto params = p;
        if (pos >= reader->lengthInSamples)
            params.noise = false;
        engine.process(block.getArrayOfWritePointers(), block.getNumChannels(), n, params);
        if (!writer->writeFromAudioSampleBuffer(block, 0, n))
            return "Write failed (partial file may remain)";
    }
    if (!writer->flush())
        return "Flush failed";
    return {};
}
