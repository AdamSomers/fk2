#include "Session.h"

namespace fk2 {

juce::var Session::toJson() const
{
    // Stub - implemented in Task 2
    return {};
}

Session Session::fromJson(const juce::var& /*json*/)
{
    // Stub - implemented in Task 2
    return Session();
}

bool Session::saveToFile(const juce::File& /*file*/) const
{
    // Stub - implemented in Task 2
    return false;
}

Session Session::loadFromFile(const juce::File& /*file*/)
{
    // Stub - implemented in Task 2
    return Session();
}

bool Session::hasMissingFiles() const
{
    // Stub - implemented in Task 2
    return false;
}

juce::StringArray Session::getMissingFilePaths() const
{
    // Stub - implemented in Task 2
    return {};
}

void Session::clear()
{
    // Stub - implemented in Task 2
}

} // namespace fk2
