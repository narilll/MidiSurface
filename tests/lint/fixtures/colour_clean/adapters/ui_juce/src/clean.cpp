// Accepted: every colour comes from the resolved theme.
void draw(const Theme& theme, juce::Graphics& g, int index)
{
    juce::Colour fill(theme.fill(index));
    g.setColour(juce::Colour(theme.track[0]));
    g.setColour(juce::Colour::fromRGBA(r, g2, b, a));
    const juce::Colour& ref = fill;
    constexpr unsigned mask = 0xff;
    constexpr unsigned flags = 0x10000;
}
// Accepted: indexing and expressions without literal arguments.
void more(const Theme& theme, juce::Graphics& g, int i)
{
    g.setColour(juce::Colour(theme.track[0]));
    juce::Colour c{theme.slot[i]};
    juce::Colour toColour(const Rgba& rgba);
}
