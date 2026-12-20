// Rejected: named JUCE colours are literal colours too.
void draw(juce::Graphics& g)
{
    g.setColour(juce::Colours::red);
    g.setColour(juce::Colours::white.withAlpha(0.5f));
}
