// Rejected: literal arguments behind a cast.
void draw()
{
    auto a = juce::Colour(static_cast<juce::uint8>(255), static_cast<juce::uint8>(0), 0, 255);
}
