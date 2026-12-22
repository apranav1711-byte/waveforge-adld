#pragma once
#include "dsp/Engine.h"
#include <atomic>
#include <juce_audio_formats/juce_audio_formats.h>
juce::String renderWav(const juce::File &input, const juce::File &output, const wf::Parameters &,
                       const std::atomic<bool> *cancel = nullptr);
