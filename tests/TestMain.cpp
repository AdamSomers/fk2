#include <JuceHeader.h>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);

    juce::Array<juce::UnitTest*> tests;
    for (auto* t : juce::UnitTest::getAllTests())
        if (argc < 2 || t->getName().containsIgnoreCase (argv[1]))
            tests.add (t);

    runner.runTests (tests);

    int failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
        failures += runner.getResult (i)->failures;

    return (failures == 0 && ! tests.isEmpty()) ? 0 : 1;
}
