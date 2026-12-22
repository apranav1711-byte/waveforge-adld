#include "MainComponent.h"
#include "Render.h"
#include "dsp/Benchmark.h"
#include <cmath>
void MainComponent::savePreset()
{
    chooser = std::make_unique<juce::FileChooser>(
        "Save preset", sourceFile.getParentDirectory().getChildFile("waveforge-preset.json"), "*.json");
    chooser->launchAsync(
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<MainComponent>(this)](const juce::FileChooser &fc) {
            if (!safe || fc.getResult() == juce::File{})
                return;
            auto file = fc.getResult().withFileExtension("json").getNonexistentSibling();
            auto *object = new juce::DynamicObject;
            juce::var json(object);
            object->setProperty("version", 1);
            for (int i = 0; i < NumControls; ++i)
                object->setProperty("control" + juce::String(i), safe->values[i].load());
            for (int i = 0; i < 6; ++i)
                object->setProperty("enabled" + juce::String(i), safe->enabled[i].load());
            object->setProperty("backend", safe->selectedBackend.load());
            bool ok = file.replaceWithText(juce::JSON::toString(json));
            safe->notice.setText(ok ? "Saved preset: " + file.getFileName() : "Could not save preset",
                                 juce::dontSendNotification);
        });
}
void MainComponent::loadPreset()
{
    chooser = std::make_unique<juce::FileChooser>("Load preset", sourceFile.getParentDirectory(), "*.json");
    chooser->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<MainComponent>(this)](const juce::FileChooser &fc) {
            if (!safe || !fc.getResult().existsAsFile())
                return;
            auto json = juce::JSON::parse(fc.getResult());
            if (!json.isObject() || int(json["version"]) != 1)
            {
                safe->notice.setText("Invalid preset", juce::dontSendNotification);
                return;
            }
            for (int i = 0; i < NumControls; ++i)
            {
                auto key = "control" + juce::String(i);
                if (json.hasProperty(key) &&
                    std::isfinite(double(json.getProperty(juce::Identifier(key), juce::var{}))))
                    safe->controls[i].setValue(double(json.getProperty(juce::Identifier(key), juce::var{})),
                                               juce::sendNotificationSync);
            }
            int i = 0;
            for (auto *t :
                 {&safe->filters, &safe->gate, &safe->compressor, &safe->echo, &safe->bypass, &safe->noise})
            {
                bool v = bool(json.getProperty(juce::Identifier("enabled" + juce::String(i)), juce::var{}));
                t->setToggleState(v, juce::dontSendNotification);
                safe->enabled[i++] = v;
            }
            safe->backend.setSelectedId(juce::jlimit(1, 3, int(json["backend"]) + 1));
            safe->resetRequested = true;
            safe->notice.setText("Preset loaded", juce::dontSendNotification);
        });
}
void MainComponent::exportFile()
{
    if (!reader || jobBusy)
        return;
    chooser = std::make_unique<juce::FileChooser>(
        "Export processed WAV (new file)",
        sourceFile.getSiblingFile(sourceFile.getFileNameWithoutExtension() + "-processed.wav"), "*.wav");
    chooser->launchAsync(
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<MainComponent>(this)](const juce::FileChooser &fc) {
            if (!safe || fc.getResult() == juce::File{} || safe->jobBusy)
                return;
            const auto output = fc.getResult().withFileExtension("wav").getNonexistentSibling(),
                       input = safe->sourceFile;
            const auto p = safe->parameters();
            if (safe->worker.joinable())
                safe->worker.join();
            safe->jobBusy = true;
            safe->notice.setText("Rendering WAV in the background...", juce::dontSendNotification);
            safe->worker = std::thread([safe, input, output, p] {
                const auto error = renderWav(input, output, p, &safe->cancelJob);
                juce::MessageManager::callAsync([safe, output, error] {
                    if (safe)
                    {
                        safe->jobBusy = false;
                        safe->notice.setText(error.isEmpty()
                                                 ? "Exported: " + output.getFullPathName()
                                                 : "Export failed: " + error + " (partial file may remain)",
                                             juce::dontSendNotification);
                    }
                });
            });
        });
}
void MainComponent::runBenchmark()
{
    if (jobBusy)
        return;
    transport.stop();
    if (worker.joinable())
        worker.join();
    jobBusy = true;
    notice.setText("Benchmarking fixed 48 kHz input; playback paused...", juce::dontSendNotification);
    auto directory = sourceFile.existsAsFile() ? sourceFile.getParentDirectory()
                                               : juce::File::getCurrentWorkingDirectory();
    auto output = directory.getChildFile("waveforge-benchmark.csv").getNonexistentSibling();
    worker = std::thread([safe = juce::Component::SafePointer<MainComponent>(this), output] {
        auto csv = wf::benchmark();
        bool ok = output.replaceWithText(csv);
        juce::MessageManager::callAsync([safe, output, ok] {
            if (safe)
            {
                safe->jobBusy = false;
                safe->notice.setText(ok ? "Benchmark saved: " + output.getFullPathName()
                                        : "Benchmark could not be saved",
                                     juce::dontSendNotification);
            }
        });
    });
}
