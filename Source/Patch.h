#pragma once

#include <juce_core/juce_core.h>
#include <memory>
#include <vector>
#include <array>

namespace loom
{

static constexpr int kMaxPorts      = 12;
static constexpr int kMaxParams     = 20;
static constexpr int kMaxInstances  = 96;

// ---------------------------------------------------------------------------
// Ports and parameters
// ---------------------------------------------------------------------------
enum class PortKind { audio, cv, gate, trigger };

struct PortSpec
{
    const char* name;
    PortKind kind;
    float defaultValue;   // value seen by the module when nothing is patched in
};

struct ParamSpec
{
    const char* name;
    float min, max, def;
    int steps = 0;        // 0 = continuous, >1 = stepped (2 = toggle)
    float skew = 0.0f;    // > 0 = exponential knob taper (min must be > 0)
    const char* unit = "";
};

class Module;

struct ModuleDesc
{
    const char* id;
    const char* name;
    const char* category;
    std::vector<PortSpec> ins;
    std::vector<PortSpec> outs;
    std::vector<ParamSpec> params;
    std::unique_ptr<Module> (*make)();
};

class Registry
{
public:
    static const std::vector<ModuleDesc>& modules();
    static const ModuleDesc* find (const juce::String& id);
    static int totalJackCount();
    static juce::StringArray categories();
};

// ---------------------------------------------------------------------------
// A patch: modules placed on the canvas plus every cable between them.
// ---------------------------------------------------------------------------
struct PatchModule
{
    int id = 0;
    juce::String type;
    float x = 0.0f, y = 0.0f;
    std::array<float, kMaxParams> params {};
};

struct PatchCable
{
    int srcId = 0, srcPort = 0, dstId = 0, dstPort = 0;
};

struct PatchSpec
{
    std::vector<PatchModule> modules;
    std::vector<PatchCable> cables;

    const PatchModule* findModule (int id) const;
    PatchModule* findModule (int id);
    int nextFreeId() const;
};

PatchSpec makeInitPatch();
PatchSpec makeAcidPatch();
PatchSpec makeDronePatch();
PatchSpec makeChaosPatch();

// Showcase patch: one instance of every registered module, laid out on a grid
// sized to the real card widths, with every input patched and every output used.
PatchSpec makeAllModulesPatch (float* outWidth = nullptr, float* outHeight = nullptr);

// Random but playable voice: osc → filter → vca → output, wide parameter spread
PatchSpec makeRandomPatch (int seed);
PatchSpec makePreset (int index);
juce::StringArray presetNames();

juce::String patchToXml (const PatchSpec&);
PatchSpec  patchFromXml (const juce::String&);

// User presets live in %APPDATA%/Loom Modular/Presets as .loompatch files
juce::File userPresetFolder();
juce::StringArray userPresetNames();
bool saveUserPreset (const juce::String& name, const PatchSpec&);
bool loadUserPreset (const juce::String& name, PatchSpec& out);

} // namespace loom
