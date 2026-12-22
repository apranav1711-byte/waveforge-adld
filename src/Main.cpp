#include "MainComponent.h"
#include "Render.h"
class WaveForgeApplication final : public juce::JUCEApplication
{
  public:
    const juce::String getApplicationName() override
    {
        return "WaveForge";
    }
    const juce::String getApplicationVersion() override
    {
        return "1.0.0";
    }
    void initialise(const juce::String &commandLine) override
    {
        auto args = juce::StringArray::fromTokens(commandLine, true);
        if (args.size() >= 3 && args[0] == "--render")
        {
            wf::Parameters p;
            if (args.size() > 3 && args[3] == "effects")
                p.filters = p.gate = p.compressor = p.echo = true;
            if (args.size() > 4)
                p.backend = wf::Backend(juce::jlimit(0, 2, args[4].getIntValue()));
            auto result = renderWav(juce::File(args[1].unquoted()), juce::File(args[2].unquoted()), p);
            setApplicationReturnValue(result.isEmpty() ? 0 : 1);
            quit();
            return;
        }
        window = std::make_unique<Window>();
        if (!args.isEmpty())
            window->component->openRecording(juce::File(args[0].unquoted()));
    }
    void shutdown() override
    {
        window.reset();
    }
    class Window final : public juce::DocumentWindow
    {
      public:
        Window() : DocumentWindow("WaveForge", juce::Colour(0xff101723), allButtons)
        {
            setUsingNativeTitleBar(true);
            component = new MainComponent;
            setContentOwned(component, true);
            setResizable(true, false);
            setResizeLimits(1040, 740, 1800, 1200);
            centreWithSize(1120, 760);
            setVisible(true);
        }
        void closeButtonPressed() override
        {
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
        }
        MainComponent *component = nullptr;
    };
    std::unique_ptr<Window> window;
};
START_JUCE_APPLICATION(WaveForgeApplication)
