#include "BundledTypefaces.h"

#include <juce_core/juce_core.h>

#include <MsFonts.h>

namespace ms::app {

namespace {

juce::Typeface::Ptr face(const char* data, int size) {
    return juce::Typeface::createSystemTypefaceFor(data, static_cast<std::size_t>(size));
}

}  // namespace

ui_juce::Typefaces bundledTypefaces() {
    return {
        face(MsFonts::BarlowSemiCondensedMedium_ttf, MsFonts::BarlowSemiCondensedMedium_ttfSize),
        face(MsFonts::BarlowSemiCondensedSemiBold_ttf,
             MsFonts::BarlowSemiCondensedSemiBold_ttfSize),
        face(MsFonts::JetBrainsMonoMedium_ttf, MsFonts::JetBrainsMonoMedium_ttfSize),
        face(MsFonts::JetBrainsMonoBold_ttf, MsFonts::JetBrainsMonoBold_ttfSize)};
}

}  // namespace ms::app
