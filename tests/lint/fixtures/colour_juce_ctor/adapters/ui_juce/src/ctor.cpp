// Rejected: juce::Colour built from literals (constructor, brace and named-variable forms).
void draw()
{
    juce::Colour a(255, 0, 0);
    juce::Colour b{0.5f, 0.5f, 0.5f};
    auto c = juce::Colour(
        12, 34, 56);
}
