// Rejected: juce::Colour factories fed with literals.
void draw()
{
    auto a = juce::Colour::fromRGB(255, 0, 0);
    auto b = juce::Colour::fromHSV(0.1f, 0.5f, 0.5f, 1.0f);
    auto c = juce::Colour::fromString("ff8800");
}
