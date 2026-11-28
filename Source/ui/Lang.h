#pragma once

#include <juce_core/juce_core.h>

namespace loom
{
namespace zh
{

// Chinese display name for each module id (lles back to the English name).
inline juce::String moduleName (const juce::String& id, const juce::String& english)
{
    if (id == "atten") return juce::String::fromUTF8 ("\xe8\xa1\xb0\xe5\x87\x8f");
    if (id == "bits") return juce::String::fromUTF8 ("\xe9\x99\x8d\xe4\xbd\x8d\xe9\x87\x87\xe6\xa0\xb7");
    if (id == "clock") return juce::String::fromUTF8 ("\xe6\x97\xb6\xe9\x92\x9f");
    if (id == "comp") return juce::String::fromUTF8 ("\xe6\xaf\x94\xe8\xbe\x83\xe5\x99\xa8");
    if (id == "delay") return juce::String::fromUTF8 ("\xe5\xbb\xb6\xe8\xbf\x9f");
    if (id == "drive") return juce::String::fromUTF8 ("\xe9\xa5\xb1\xe5\x92\x8c");
    if (id == "env") return juce::String::fromUTF8 ("\xe5\x8c\x85\xe7\xbb\x9c");
    if (id == "fmop") return juce::String::fromUTF8 ("FM \xe7\xae\x97\xe5\xad\x90");
    if (id == "fold") return juce::String::fromUTF8 ("\xe6\xb3\xa2\xe5\xbd\xa2\xe6\x8a\x98\xe5\x8f\xa0");
    if (id == "ladder") return juce::String::fromUTF8 ("\xe6\xa2\xaf\xe5\xbd\xa2\xe6\xbb\xa4\xe6\xb3\xa2");
    if (id == "lfo") return juce::String::fromUTF8 ("\xe4\xbd\x8e\xe9\xa2\x91\xe6\x8c\xaf\xe8\x8d\xa1");
    if (id == "logic") return juce::String::fromUTF8 ("\xe9\x80\xbb\xe8\xbe\x91");
    if (id == "midi") return juce::String::fromUTF8 ("MIDI \xe8\xbe\x93\xe5\x85\xa5");
    if (id == "mixer") return juce::String::fromUTF8 ("\xe6\xb7\xb7\xe9\x9f\xb3");
    if (id == "mult") return juce::String::fromUTF8 ("\xe5\xa4\x8d\xe5\x88\xb6");
    if (id == "noise") return juce::String::fromUTF8 ("\xe5\x99\xaa\xe5\xa3\xb0");
    if (id == "offset") return juce::String::fromUTF8 ("\xe5\x81\x8f\xe7\xa7\xbb");
    if (id == "out") return juce::String::fromUTF8 ("\xe8\xbe\x93\xe5\x87\xba");
    if (id == "quant") return juce::String::fromUTF8 ("\xe9\x87\x8f\xe5\x8c\x96\xe5\x99\xa8");
    if (id == "random") return juce::String::fromUTF8 ("\xe9\x9a\x8f\xe6\x9c\xba");
    if (id == "reverb") return juce::String::fromUTF8 ("\xe6\xb7\xb7\xe5\x93\x8d");
    if (id == "ring") return juce::String::fromUTF8 ("\xe7\x8e\xaf\xe5\xbd\xa2\xe8\xb0\x83\xe5\x88\xb6");
    if (id == "scope") return juce::String::fromUTF8 ("\xe7\xa4\xba\xe6\xb3\xa2\xe5\x99\xa8");
    if (id == "seq8") return juce::String::fromUTF8 ("\xe6\xad\xa5\xe8\xbf\x9b\xe9\x9f\xb3\xe5\xba\x8f");
    if (id == "sh") return juce::String::fromUTF8 ("\xe9\x87\x87\xe6\xa0\xb7\xe4\xbf\x9d\xe6\x8c\x81");
    if (id == "slew") return juce::String::fromUTF8 ("\xe6\x96\x9c\xe7\x8e\x87");
    if (id == "svf") return juce::String::fromUTF8 ("\xe7\x8a\xb6\xe6\x80\x81\xe5\x8f\x98\xe9\x87\x8f\xe6\xbb\xa4\xe6\xb3\xa2");
    if (id == "trigseq") return juce::String::fromUTF8 ("\xe9\x97\xa8\xe9\x9f\xb3\xe5\xba\x8f");
    if (id == "vca") return juce::String::fromUTF8 ("\xe5\x8e\x8b\xe6\x8e\xa7\xe6\x94\xbe\xe5\xa4\xa7");
    if (id == "vco") return juce::String::fromUTF8 ("\xe6\x8c\xaf\xe8\x8d\xa1\xe5\x99\xa8");
    if (id == "wt") return juce::String::fromUTF8 ("\xe6\xb3\xa2\xe8\xa1\xa8\xe6\x8c\xaf\xe8\x8d\xa1");
    if (id == "xfade") return juce::String::fromUTF8 ("\xe4\xba\xa4\xe5\x8f\x89\xe6\xb7\xa1\xe5\x8c\x96");
    return english;
}

inline juce::String category (const juce::String& english)
{
    if (english == "Filters") return juce::String::fromUTF8 ("\xe6\xbb\xa4\xe6\xb3\xa2");
    if (english == "Modulation") return juce::String::fromUTF8 ("\xe8\xb0\x83\xe5\x88\xb6");
    if (english == "Oscillators") return juce::String::fromUTF8 ("\xe6\x8c\xaf\xe8\x8d\xa1\xe5\x99\xa8");
    if (english == "Output") return juce::String::fromUTF8 ("\xe8\xbe\x93\xe5\x87\xba");
    if (english == "Sequencing") return juce::String::fromUTF8 ("\xe9\x9f\xb3\xe5\xba\x8f");
    if (english == "Sources") return juce::String::fromUTF8 ("\xe9\x9f\xb3\xe6\xba\x90");
    if (english == "Utilities") return juce::String::fromUTF8 ("\xe5\xb7\xa5\xe5\x85\xb7");
    return english;
}

inline juce::String cardTitle (const juce::String& id, const juce::String& english)
{
    return moduleName (id, english);
}

inline juce::String menuEntry (const juce::String& id, const juce::String& english)
{
    const auto cn = moduleName (id, english);
    return cn == english ? english : cn + juce::String::fromUTF8 ("  (") + english + juce::String::fromUTF8 (")");
}

} // namespace zh
} // namespace loom
