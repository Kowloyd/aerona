#include "ParameterManager.h"
#include <unordered_map>

namespace aerona
{
static std::vector<std::string> split (const std::string& s)
{
    std::vector<std::string> r; size_t a = 0;
    while (a <= s.size()) { auto b = s.find ('|', a); if (b == std::string::npos) b = s.size(); r.push_back (s.substr (a, b - a)); a = b + 1; }
    return r;
}

float ParamDef::clampValue (float v) const noexcept
{
    if (! std::isfinite (v)) return def;
    v = std::clamp (v, min, max);
    return discrete() ? std::round (v) : v;
}

static std::vector<ParamDef> build()
{
    std::vector<ParamDef> d; d.reserve ((size_t) P::kCount);
    auto F = [&] (std::string id, std::string n, float a, float b, float v, float mid, std::string u, Group g) { d.push_back ({ id, n, u, {}, Kind::Float, g, a, b, v, mid }); };
    auto B = [&] (std::string id, std::string n, bool v, Group g)                         { d.push_back ({ id, n, "", { "Off", "On" }, Kind::Bool, g, 0, 1, v ? 1.0f : 0.0f, 0 }); };
    auto C = [&] (std::string id, std::string n, const char* c, int v, Group g)           { auto ch = split (c); const auto m = (float) ch.size() - 1; d.push_back ({ id, n, "", ch, Kind::Choice, g, 0, m, (float) v, 0 }); };
    auto I = [&] (std::string id, std::string n, int a, int b, int v, Group g)            { d.push_back ({ id, n, "", {}, Kind::Int, g, (float) a, (float) b, (float) v, 0 }); };

   #define DF(id, n, a, b, v, m, u, g) F (#id, n, a, b, v, m, u, Group::g);
   #define DB(id, n, v, g)             B (#id, n, v, Group::g);
   #define DC(id, n, c, v, g)          C (#id, n, c, v, Group::g);
   #define DI(id, n, a, b, v, g)       I (#id, n, a, b, v, Group::g);
    AERONA_PARAMS (DF, DB, DC, DI)
   #undef DF
   #undef DB
   #undef DC
   #undef DI

    // Registers are true combinations of reed ranks: { foot, level, tuning in cents } per layer.
    struct Rank { int foot; float level, tune; };
    static constexpr Rank regs[P::kRegisters][kLayers] = {
        { {1,1,0},   {2,0,0},     {4,0,0},     {0,0,0} },        // Bassoon 16'
        { {2,1,0},   {2,0,3},     {4,0,0},     {1,0,0} },        // Clarinet 8'
        { {4,1,0},   {4,0,4},     {6,0,0},     {2,0,0} },        // Piccolo 4'
        { {2,1,0},   {2,.9f,13},  {4,0,0},     {1,0,0} },        // Musette 8' + 8'
        { {1,.8f,0}, {2,1,0},     {4,.6f,0},   {2,0,8} },        // Master 16' + 8' + 4'
        { {1,1,0},   {4,.85f,0},  {1,0,3},     {6,0,0} },        // Double octave
        { {2,1,0},   {2,.85f,20}, {2,.85f,-20},{4,0,0} },        // Tremolo
        { {2,1,0},   {8,.6f,0},   {3,.5f,4},   {9,.4f,-7} }      // Experimental
    };
    for (int r = 0; r < P::kRegisters; ++r)
        for (int l = 0; l < kLayers; ++l)
        {
            const auto pre = "reg" + std::to_string (r + 1) + "_l" + std::to_string (l + 1) + "_";
            const auto nm  = "Reg " + std::to_string (r + 1) + " Rank " + std::to_string (l + 1) + " ";
            C (pre + "foot", nm + "Foot", AERONA_FOOT, regs[r][l].foot, Group::Register);
            F (pre + "lvl",  nm + "Level", 0, 1, regs[r][l].level, 0, "", Group::Register);
            F (pre + "tune", nm + "Tune", -50, 50, regs[r][l].tune, 0, "ct", Group::Register);
        }
    for (int s = 0; s < P::kSteps; ++s)
    {
        const auto pre = "st" + std::to_string (s + 1) + "_", nm = "Step " + std::to_string (s + 1) + " ";
        B (pre + "on", nm + "On", true, Group::Seq);
        F (pre + "vel", nm + "Velocity", 0, 1, s % 4 == 0 ? 1.0f : 0.7f, 0, "", Group::Seq);
        F (pre + "gate", nm + "Gate", .05f, 1, .6f, 0, "", Group::Seq);
        I (pre + "pitch", nm + "Pitch", -24, 24, 0, Group::Seq);
        F (pre + "prob", nm + "Probability", 0, 1, 1, 0, "", Group::Seq);
        I (pre + "rat", nm + "Ratchet", 1, 4, 1, Group::Seq);
        F (pre + "mod", nm + "Mod Value", 0, 1, 0, 0, "", Group::Seq);
    }
    for (int s = 0; s < P::kSlots; ++s)
    {
        const auto pre = "mm" + std::to_string (s + 1) + "_", nm = "Mod " + std::to_string (s + 1) + " ";
        C (pre + "src", nm + "Source", AERONA_SRC, 0, Group::Mod);
        C (pre + "dst", nm + "Destination", AERONA_DST, 0, Group::Mod);
        F (pre + "amt", nm + "Amount", -1, 1, 0, 0, "", Group::Mod);
        B (pre + "bip", nm + "Bipolar", false, Group::Mod);
    }
    static constexpr const char* keys[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    for (int k = 0; k < 12; ++k) F ("tu_off" + std::to_string (k + 1), std::string ("Offset ") + keys[k], -100, 100, 0, 0, "ct", Group::Perf);
    return d;
}

const std::vector<ParamDef>& ParameterManager::defs() { static const auto d = build(); return d; }

int ParameterManager::find (const std::string& id)
{
    static const auto map = [] { std::unordered_map<std::string, int> m; int i = 0; for (auto& d : defs()) m[d.id] = i++; return m; }();
    const auto it = map.find (id);
    return it == map.end() ? -1 : it->second;
}

ParamArray ParameterManager::defaults()
{
    ParamArray a {}; int i = 0;
    for (auto& d : defs()) a[(size_t) i++] = d.def;
    return a;
}

void SmoothedParameters::prepare()
{
    int i = 0;
    for (auto& d : ParameterManager::defs()) snapMask[(size_t) i++] = d.discrete() ? 1.0f : 0.0f;
    now = ParameterManager::defaults();
}
} // namespace aerona
