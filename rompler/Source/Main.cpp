#include <juce_gui_basics/juce_gui_basics.h>
#include "MainComponent.h"

class RomplerApp : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "ProgRompler"; }
    const juce::String getApplicationVersion() override { return "0.1.0"; }

    void initialise (const juce::String&) override
    {
        juce::SystemStats::setApplicationCrashHandler ([] (void*)
        {
            juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("rompler_crash.txt")
                .replaceWithText (juce::SystemStats::getStackBacktrace());
        });
        window = std::make_unique<MainWindow> (getApplicationName());
    }
    void shutdown() override                       { window.reset(); }
    void systemRequestedQuit() override            { quit(); }

private:
    class MainWindow : public juce::DocumentWindow
    {
    public:
        explicit MainWindow (juce::String name)
            : DocumentWindow (name, juce::Colours::black, DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent(), true);
           #if JUCE_LINUX
            setFullScreen (true);               // Pi touchscreen: 800x480 kiosk
            if (juce::SystemStats::getEnvironmentVariable ("ROMPLER_KIOSK", "").isNotEmpty())
            {
                setUsingNativeTitleBar (false);
                setTitleBarHeight (0);
                getContentComponent()->setMouseCursor (juce::MouseCursor::NoCursor);   // finger only
            }
           #else
            centreWithSize (800, 480);
           #endif
            setResizable (true, false);
            setVisible (true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    std::unique_ptr<MainWindow> window;
};

START_JUCE_APPLICATION (RomplerApp)
