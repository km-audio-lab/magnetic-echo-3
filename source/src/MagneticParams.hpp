// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <utility>

namespace magnetic
{
enum Index : std::size_t
{
    Machine, Mode, Time, Mix, Repeats, Wow, Age, Spring, Crinkle, Bias, Contour, Boost,
    InputDb, OutputDb, Sync, Division, Bypass, Trails, Infinite, Fast, Record, Splice, Erase, Tap, Count
};
enum class Kind { continuous, choice, toggle, trigger };
struct Descriptor { const char* id; const char* name; Kind kind; float low, high, initial; };

inline constexpr std::array<Descriptor,Count> descriptors{{
    {"machine","Machine",Kind::choice,0,2,0},
    {"machine_mode","Mode",Kind::choice,0,2,2},
    {"time","Time",Kind::continuous,0,1,.45f},
    {"mix","Mix",Kind::continuous,0,1,.35f},
    {"repeats","Repeats",Kind::continuous,0,1,.35f},
    {"wow_flutter","Wow & Flutter",Kind::continuous,0,1,.20f},
    {"tape_age","Tape Age",Kind::continuous,0,1,.25f},
    {"spring","Spring",Kind::continuous,0,1,0},
    {"tape_crinkle","Tape Crinkle",Kind::continuous,0,1,.20f},
    {"tape_bias","Tape Bias",Kind::continuous,0,1,.5f},
    {"low_end_contour","Low End Contour",Kind::continuous,0,1,.5f},
    {"boost_cut","Boost / Cut",Kind::continuous,0,1,.5f},
    {"input_level_db","Input Level",Kind::continuous,-24,12,0},
    {"output_level_db","Output Level",Kind::continuous,-24,12,0},
    {"sync_enable","Host / MIDI Sync",Kind::toggle,0,1,0},
    {"sync_division","Clock Division",Kind::choice,0,6,2},
    {"bypass","Bypass",Kind::toggle,0,1,0},
    {"trails_enable","Trails",Kind::toggle,0,1,1},
    {"infinite_repeats","Infinite Repeats",Kind::toggle,0,1,0},
    {"sos_fast_speed","SoS Fast Speed",Kind::toggle,0,1,0},
    {"sos_record_enable","SoS Overdub",Kind::toggle,0,1,1},
    {"sos_tap_splice","SoS Splice",Kind::trigger,0,1,0},
    {"sos_erase","SoS Erase",Kind::trigger,0,1,0},
    {"tap_tempo","Tap Tempo",Kind::trigger,0,1,0}
}};
using Settings = std::array<float,Count>;

inline constexpr Settings defaults()
{
    Settings result{};
    for (std::size_t i=0;i<Count;++i) result[i]=descriptors[i].initial;
    return result;
}
inline Settings sanitise(Settings settings) noexcept
{
    for (std::size_t i=0;i<Count;++i)
    {
        const auto& d=descriptors[i];
        auto value=std::isfinite(settings[i]) ? std::clamp(settings[i],d.low,d.high) : d.initial;
        settings[i]=d.kind==Kind::continuous ? value : std::round(value);
    }
    return settings;
}
inline constexpr bool enabled(const Settings& p, Index key) { return p[key]>.5f; }
inline constexpr int selected(const Settings& p, Index key) { return static_cast<int>(p[key]); }
inline constexpr bool soundOnSound(const Settings& p) { return selected(p,Machine)==2&&selected(p,Mode)==2; }
inline constexpr std::array<const char*,7> divisions{"1/16","1/8","1/4","1/8 dotted","1/4 dotted","1/8 triplet","1/4 triplet"};
inline constexpr std::array<double,7> beatValues{.25,.5,1.,.75,1.5,1./3.,2./3.};
inline constexpr std::array<const char*,9> modeNames{
    "Short / 1/16 note", "Medium / dotted 1/8", "Long / quarter note",
    "Heads 1 + 2", "Heads 2 + 3", "Heads 1 + 3",
    "Moving head / double speed", "Moving head / normal speed", "Sound on Sound"
};
inline constexpr std::array<int,9> masks{1,2,4,3,6,5,1,1,1};

struct Preset { const char* name; Settings values; };
inline constexpr Settings with(std::initializer_list<std::pair<Index,float>> edits)
{
    auto values=defaults();
    for (const auto& edit:edits) values[edit.first]=edit.second;
    return values;
}
inline constexpr std::array<Preset,14> presets{{
    {"Clean Quarter Echo",defaults()},
    {"Dotted-Eighth Memory",with({{Mode,1},{Sync,1},{Repeats,.49f},{Mix,.46f},{Age,.29f},{Crinkle,.13f}})},
    {"Double-Head Pulse",with({{Machine,1},{Mode,0},{Time,.34f},{Mix,.53f},{Repeats,.44f},{Wow,.25f},{Age,.24f}})},
    {"Skipping Shadows",with({{Machine,1},{Mode,1},{Time,.37f},{Mix,.55f},{Repeats,.52f},{Crinkle,.68f},{Age,.65f},{Wow,.41f}})},
    {"Wide Two-Head",with({{Machine,1},{Mode,2},{Time,.48f},{Mix,.50f},{Repeats,.43f},{Spring,.36f},{Wow,.42f},{Bias,.32f}})},
    {"Short Moving Slap",with({{Machine,2},{Mode,0},{Time,.34f},{Repeats,.13f},{Wow,.08f},{Age,.08f},{Crinkle,.01f},{Bias,.2f},{Mix,.43f}})},
    {"Dusty Moving Reel",with({{Machine,2},{Mode,1},{Time,.64f},{Repeats,.55f},{Wow,.58f},{Age,.64f},{Crinkle,.36f},{Mix,.58f}})},
    {"Sound On Sound Studio",with({{Machine,2},{Mode,2},{Time,.66f},{Mix,.76f},{Repeats,.77f},{Wow,.12f},{Age,.17f},{Crinkle,.04f}})},
    {"Spring With No Echo",with({{Mix,0.f},{Spring,.68f},{Repeats,0.f},{Age,.10f}})},
    {"Bias Overload",with({{Mode,2},{Time,.25f},{Mix,.68f},{Repeats,.94f},{Bias,.93f},{Age,.27f},{InputDb,5.f},{OutputDb,-3.f}})},
    {"Worn Tape Piano",with({{Machine,2},{Mode,1},{Time,.49f},{Mix,.57f},{Age,.79f},{Crinkle,.41f},{Wow,.55f},{Contour,.71f},{Spring,.17f},{Repeats,.59f}})},
    {"Tape Swell Ambient",with({{Machine,1},{Mode,2},{Time,.77f},{Mix,.72f},{Repeats,.78f},{Spring,.66f},{Age,.54f},{Wow,.38f},{Contour,.64f},{OutputDb,-2.f}})},
    {"Sixteenth Snap",with({{Mode,0},{Sync,1.f},{Mix,.46f},{Repeats,.27f},{Age,.15f},{Bias,.18f},{Crinkle,0.f},{Spring,.04f}})},
    {"Ten-Second Splice",with({{Machine,2},{Mode,2},{Time,.34f},{Fast,1.f},{Mix,.86f},{Repeats,.89f},{Wow,.19f},{Age,.28f},{Crinkle,.07f}})}
}};
}
