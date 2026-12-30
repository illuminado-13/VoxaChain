#include "FactoryPresets.h"
#include "Parameters.h"

namespace voxachain::core
{

static std::map<juce::String, float> baseLead(int preModel, float drive, float body, float bright,
                                              float retune, float humanize, int compChar, float comp,
                                              float airAmt, int airFreq, float revMix, float revDecay,
                                              float delMix, int delSync, float duck,
                                              float loCut = 88.f, float b160 = -1.f, float b650 = -1.2f, float b2k5 = 2.f)
{
    return {
        { id::tuneOn, 1.f }, { id::tuneMode, 0.f }, { id::retune, retune }, { id::humanize, humanize },
        { id::flex, 0.25f }, { id::vibrato, 0.f }, { id::tuneMix, 1.f },
        { id::harmOn, 0.f },
        { id::preOn, 1.f }, { id::preModel, (float)preModel }, { id::preDrive, drive }, { id::preBody, body }, { id::preBright, bright },
        { id::airOn, 1.f }, { id::airFreq, (float)airFreq }, { id::airAmt, airAmt },
        { id::eqOn, 1.f }, { id::eqLowCut, loCut }, { id::eqHiCut, 18800.f }, { id::eqSub, -1.5f },
        { id::eq160, b160 }, { id::eq650, b650 }, { id::eq2k5, b2k5 },
        { id::dynOn, 1.f }, { id::dynChar, (float)compChar }, { id::dynComp, comp }, { id::dynMakeup, 2.2f + comp * 2.5f },
        { id::dynTape, 0.18f }, { id::dynColor, 0.14f }, { id::deEssAmt, 0.34f }, { id::deEssFreq, 5600.f },
        { id::spaceOn, 1.f }, { id::revType, 1.f }, { id::revMix, revMix }, { id::revDecay, revDecay },
        { id::revPreDelay, 24.f }, { id::delMix, delMix }, { id::delSync, (float)delSync }, { id::delFb, 0.34f },
        { id::delPingPong, 1.f }, { id::duckAmt, duck },
        { id::fxOn, 0.f }, { id::fxMulti, 0.f }
    };
}

const std::vector<VocalPreset>& getFactoryVocalPresets()
{
    static const std::vector<VocalPreset> presets = []()
    {
        std::vector<VocalPreset> list;
        list.reserve(88);

        // --- 40 LEAD PRESETS across 11 urban genres ---
        list.push_back({ "Voxa Pro Lead", "LEAD", "Reggaeton", true,
            baseLead(1, 0.30f, 0.14f, 0.24f, 0.78f, 0.18f, 0, 0.46f, 0.28f, 2, 0.22f, 0.46f, 0.16f, 2, 0.42f) });

        struct LeadSpec { const char* name; const char* genre; int pre; float drv, body, br, ret, hum; int ch; float cmp, air; int af; float rv, rdec, dm; int ds; float dk; };
        const LeadSpec leads[] = {
            // Reggaeton
            { "Perreo Cristal",     "Reggaeton", 3, 0.22f, 0.05f, 0.35f, 0.82f, 0.15f, 0, 0.48f, 0.34f, 3, 0.20f, 0.44f, 0.18f, 2, 0.45f },
            { "Medellin Velvet",    "Reggaeton", 0, 0.32f, 0.22f, 0.18f, 0.74f, 0.22f, 0, 0.44f, 0.22f, 2, 0.26f, 0.52f, 0.14f, 5, 0.40f },
            { "San Juan Punch",     "Reggaeton", 2, 0.35f, 0.10f, 0.28f, 0.85f, 0.12f, 1, 0.56f, 0.30f, 2, 0.18f, 0.40f, 0.17f, 3, 0.48f },
            { "Neo Reggaeton Air",  "Reggaeton", 3, 0.25f, 0.00f, 0.40f, 0.88f, 0.10f, 0, 0.50f, 0.40f, 4, 0.28f, 0.55f, 0.20f, 2, 0.50f },
            { "Caliente Lead",      "Reggaeton", 1, 0.38f, 0.20f, 0.20f, 0.70f, 0.25f, 1, 0.52f, 0.24f, 1, 0.16f, 0.36f, 0.12f, 0, 0.38f },
            // Trap
            { "Trap Robot Front",   "Trap",      4, 0.36f, 0.08f, 0.32f, 0.99f, 0.02f, 1, 0.58f, 0.32f, 2, 0.24f, 0.50f, 0.22f, 2, 0.52f },
            { "Dark Trap 808",      "Trap",      1, 0.40f, 0.25f, 0.14f, 0.92f, 0.08f, 1, 0.60f, 0.20f, 2, 0.30f, 0.62f, 0.20f, 5, 0.44f },
            { "Melodic Trap Silk",  "Trap",      5, 0.24f, 0.12f, 0.28f, 0.88f, 0.12f, 0, 0.45f, 0.36f, 3, 0.34f, 0.60f, 0.24f, 3, 0.48f },
            { "Atlanta Grit",       "Trap",      4, 0.45f, 0.04f, 0.30f, 0.94f, 0.05f, 1, 0.64f, 0.26f, 1, 0.18f, 0.42f, 0.16f, 0, 0.40f },
            // R&B
            { "Midnight R&B",       "R&B",       0, 0.20f, 0.26f, 0.22f, 0.48f, 0.45f, 2, 0.38f, 0.30f, 3, 0.32f, 0.64f, 0.18f, 5, 0.46f },
            { "Silky Falsetto",     "R&B",       5, 0.18f, 0.10f, 0.38f, 0.55f, 0.38f, 2, 0.34f, 0.42f, 4, 0.36f, 0.68f, 0.16f, 3, 0.42f },
            { "Late Night Soul",    "R&B",       0, 0.26f, 0.30f, 0.14f, 0.42f, 0.52f, 0, 0.40f, 0.22f, 2, 0.28f, 0.58f, 0.14f, 6, 0.36f },
            { "Modern R&B Crisp",   "R&B",       3, 0.22f, 0.12f, 0.34f, 0.66f, 0.28f, 0, 0.44f, 0.36f, 3, 0.26f, 0.52f, 0.18f, 2, 0.44f },
            // Pop
            { "Radio Pop Sheen",    "Pop",       3, 0.20f, 0.04f, 0.42f, 0.72f, 0.24f, 2, 0.48f, 0.44f, 3, 0.22f, 0.46f, 0.15f, 2, 0.45f },
            { "Pop Hook Shine",     "Pop",       2, 0.24f, 0.08f, 0.36f, 0.76f, 0.20f, 0, 0.52f, 0.38f, 2, 0.25f, 0.50f, 0.18f, 5, 0.48f },
            { "Clean Acoustic Pop", "Pop",       5, 0.15f, 0.16f, 0.24f, 0.45f, 0.48f, 2, 0.32f, 0.28f, 3, 0.24f, 0.48f, 0.10f, 2, 0.35f },
            { "Electro Pop Bright", "Pop",       3, 0.28f, -0.04f, 0.48f, 0.86f, 0.12f, 1, 0.54f, 0.46f, 4, 0.28f, 0.54f, 0.22f, 0, 0.52f },
            // Drill
            { "UK Drill Sharp",     "Drill",     4, 0.44f, 0.06f, 0.36f, 0.65f, 0.30f, 1, 0.66f, 0.30f, 2, 0.16f, 0.34f, 0.14f, 0, 0.42f },
            { "NY Drill Cold",      "Drill",     2, 0.42f, 0.14f, 0.28f, 0.80f, 0.16f, 1, 0.62f, 0.26f, 1, 0.22f, 0.46f, 0.18f, 1, 0.48f },
            { "Drill Sub Presence", "Drill",     1, 0.36f, 0.28f, 0.20f, 0.72f, 0.22f, 1, 0.58f, 0.24f, 2, 0.18f, 0.40f, 0.16f, 2, 0.40f },
            // Afro
            { "Afrobeats Gold",     "Afro",      5, 0.22f, 0.18f, 0.28f, 0.76f, 0.20f, 0, 0.42f, 0.34f, 3, 0.28f, 0.56f, 0.20f, 3, 0.46f },
            { "Amapiano Smooth",    "Afro",      0, 0.24f, 0.22f, 0.22f, 0.70f, 0.26f, 2, 0.38f, 0.28f, 2, 0.32f, 0.60f, 0.18f, 5, 0.44f },
            { "Afro Swing Warm",    "Afro",      1, 0.26f, 0.20f, 0.26f, 0.68f, 0.28f, 0, 0.44f, 0.30f, 2, 0.24f, 0.48f, 0.16f, 2, 0.40f },
            // Dembow
            { "Dembow Street Cut",  "Dembow",    2, 0.42f, 0.08f, 0.34f, 0.84f, 0.12f, 1, 0.64f, 0.32f, 1, 0.14f, 0.30f, 0.12f, 0, 0.42f },
            { "Santo Domingo Hit",  "Dembow",    4, 0.38f, 0.12f, 0.30f, 0.90f, 0.08f, 1, 0.60f, 0.28f, 2, 0.16f, 0.34f, 0.15f, 2, 0.46f },
            { "Dembow Club Raw",    "Dembow",    1, 0.46f, 0.18f, 0.24f, 0.76f, 0.18f, 1, 0.68f, 0.24f, 1, 0.12f, 0.28f, 0.10f, 0, 0.38f },
            // Dancehall
            { "Kingston Warm",      "Dancehall", 0, 0.30f, 0.24f, 0.20f, 0.74f, 0.22f, 0, 0.48f, 0.26f, 2, 0.24f, 0.50f, 0.22f, 3, 0.45f },
            { "Dancehall Bright",   "Dancehall", 3, 0.26f, 0.08f, 0.36f, 0.80f, 0.18f, 1, 0.52f, 0.34f, 3, 0.22f, 0.46f, 0.24f, 2, 0.48f },
            { "Island Bounce",      "Dancehall", 5, 0.22f, 0.18f, 0.26f, 0.68f, 0.26f, 0, 0.44f, 0.28f, 2, 0.26f, 0.52f, 0.18f, 1, 0.40f },
            // Rap
            { "Boom Bap Dry",       "Rap",       1, 0.34f, 0.22f, 0.24f, 0.18f, 0.75f, 1, 0.58f, 0.20f, 1, 0.09f, 0.24f, 0.08f, 2, 0.36f },
            { "Modern Rap Upfront", "Rap",       2, 0.38f, 0.10f, 0.34f, 0.32f, 0.60f, 1, 0.64f, 0.30f, 2, 0.12f, 0.30f, 0.10f, 0, 0.44f },
            { "Gritty Verse",       "Rap",       4, 0.48f, 0.14f, 0.28f, 0.12f, 0.80f, 1, 0.66f, 0.22f, 1, 0.10f, 0.26f, 0.08f, 2, 0.30f },
            { "Clear Flow Lead",    "Rap",       5, 0.26f, 0.16f, 0.26f, 0.28f, 0.65f, 0, 0.50f, 0.26f, 2, 0.14f, 0.34f, 0.12f, 5, 0.38f },
            // Corrido
            { "Corrido Tumbado",    "Corrido",   0, 0.28f, 0.26f, 0.22f, 0.58f, 0.34f, 0, 0.44f, 0.26f, 2, 0.26f, 0.54f, 0.14f, 5, 0.38f },
            { "Belico Present",     "Corrido",   1, 0.32f, 0.18f, 0.28f, 0.50f, 0.42f, 1, 0.50f, 0.28f, 2, 0.22f, 0.48f, 0.12f, 2, 0.36f },
            { "Sierreño Clear",     "Corrido",   5, 0.20f, 0.20f, 0.26f, 0.42f, 0.48f, 2, 0.38f, 0.30f, 3, 0.28f, 0.56f, 0.12f, 3, 0.34f },
            // Bachata
            { "Bachata Sensual",    "Bachata",   5, 0.18f, 0.22f, 0.28f, 0.62f, 0.32f, 2, 0.38f, 0.34f, 3, 0.34f, 0.64f, 0.18f, 5, 0.46f },
            { "Bachata Modern Air", "Bachata",   3, 0.22f, 0.12f, 0.36f, 0.72f, 0.24f, 0, 0.44f, 0.38f, 3, 0.30f, 0.58f, 0.20f, 3, 0.48f },
            { "Dominican Romance",  "Bachata",   0, 0.24f, 0.28f, 0.18f, 0.54f, 0.38f, 0, 0.40f, 0.26f, 2, 0.32f, 0.62f, 0.16f, 5, 0.42f }
        };
        for (const auto& s : leads)
            list.push_back({ juce::String(juce::CharPointer_UTF8(s.name)), "LEAD", juce::String(juce::CharPointer_UTF8(s.genre)), true,
                baseLead(s.pre, s.drv, s.body, s.br, s.ret, s.hum, s.ch, s.cmp, s.air, s.af, s.rv, s.rdec, s.dm, s.ds, s.dk) });

        // --- 20 DUBS / BACKS PRESETS ---
        const struct { const char* name; const char* genre; int harm; float hmix, hwidth, ret, rev, del; int fxType; float fxMix; } dubs[] = {
            { "Wide Reggaeton Dubs", "Reggaeton", 5, 0.00f, 0.85f, 0.80f, 0.30f, 0.20f, (int)dsp::FxType::Doubler, 0.65f },
            { "Chorus Stack 3+5",    "Pop",       5, 0.42f, 0.90f, 0.76f, 0.34f, 0.18f, (int)dsp::FxType::Chorus, 0.35f },
            { "Third Up Shimmer",    "R&B",       0, 0.48f, 0.80f, 0.64f, 0.38f, 0.18f, (int)dsp::FxType::Doubler, 0.45f },
            { "Third Down Warm",     "Trap",      1, 0.45f, 0.76f, 0.86f, 0.32f, 0.22f, (int)dsp::FxType::Doubler, 0.40f },
            { "Deep Octave Shadow",  "Trap",      3, 0.52f, 0.70f, 0.90f, 0.28f, 0.20f, (int)dsp::FxType::ShortVerb, 0.30f },
            { "High Octave Spark",   "Pop",       4, 0.36f, 0.88f, 0.82f, 0.36f, 0.22f, (int)dsp::FxType::Chorus, 0.42f },
            { "Fifth Power Hook",    "Reggaeton", 2, 0.40f, 0.84f, 0.84f, 0.30f, 0.20f, (int)dsp::FxType::Doubler, 0.50f },
            { "Afro Choir Bed",      "Afro",      5, 0.46f, 0.92f, 0.70f, 0.42f, 0.24f, (int)dsp::FxType::Chorus, 0.38f },
            { "Bachata Coro Suave",  "Bachata",   0, 0.38f, 0.84f, 0.62f, 0.40f, 0.18f, (int)dsp::FxType::Doubler, 0.42f },
            { "Drill Back Hype",     "Drill",     3, 0.38f, 0.78f, 0.74f, 0.22f, 0.16f, (int)dsp::FxType::Sat, 0.35f },
            { "Dembow Double Pump",  "Dembow",    5, 0.00f, 0.86f, 0.85f, 0.20f, 0.15f, (int)dsp::FxType::Doubler, 0.72f },
            { "Rap Left/Right Dub",  "Rap",       5, 0.00f, 0.95f, 0.25f, 0.14f, 0.12f, (int)dsp::FxType::Doubler, 0.75f },
            { "Dancehall Gang Vox",  "Dancehall", 5, 0.44f, 0.90f, 0.72f, 0.30f, 0.26f, (int)dsp::FxType::Doubler, 0.55f },
            { "Corrido Segunda Voz", "Corrido",   1, 0.50f, 0.62f, 0.52f, 0.28f, 0.14f, (int)dsp::FxType::ShortVerb, 0.25f },
            { "Velvet R&B Backs",    "R&B",       5, 0.46f, 0.94f, 0.58f, 0.46f, 0.20f, (int)dsp::FxType::Chorus, 0.48f },
            { "Lush Cloud Doubles",  "Trap",      5, 0.32f, 0.96f, 0.92f, 0.52f, 0.28f, (int)dsp::FxType::BigVerb, 0.45f },
            { "Airy Whisper Layer",  "Pop",       5, 0.00f, 0.92f, 0.66f, 0.38f, 0.20f, (int)dsp::FxType::AdLeads, 0.40f },
            { "Wide Hook Spread",    "Reggaeton", 5, 0.34f, 0.95f, 0.84f, 0.34f, 0.24f, (int)dsp::FxType::Doubler, 0.60f },
            { "Thick Octave Choir",  "R&B",       3, 0.48f, 0.82f, 0.74f, 0.40f, 0.18f, (int)dsp::FxType::Chorus, 0.40f },
            { "Filtered Backs Glue", "Afro",      2, 0.36f, 0.86f, 0.76f, 0.34f, 0.22f, (int)dsp::FxType::Filter, 0.42f }
        };
        for (const auto& d : dubs)
        {
            auto p = baseLead(5, 0.22f, -0.10f, 0.26f, d.ret, 0.22f, 0, 0.48f, 0.30f, 3, d.rev, 0.60f, d.del, 2, 0.48f, 180.f, -2.5f, -1.5f, 1.0f);
            p[id::tuneMode] = 1.f; // Dubs mode
            p[id::harmOn] = d.hmix > 0.01f ? 1.f : 0.f;
            p[id::harmInterval] = (float)d.harm;
            p[id::harmMix] = d.hmix;
            p[id::harmWidth] = d.hwidth;
            p[id::fxOn] = 1.f;
            p[id::fx1Type] = (float)d.fxType;
            p[id::fx1P1] = 0.52f; p[id::fx1P2] = 0.48f; p[id::fx1Mix] = d.fxMix;
            list.push_back({ juce::String(juce::CharPointer_UTF8(d.name)), "DUBS / BACKS", juce::String(juce::CharPointer_UTF8(d.genre)), true, std::move(p) });
        }

        // --- 28 VOCAL FX PRESETS ---
        const struct { const char* name; const char* genre; float ret; float fmt; int f1; float f1a, f1b, f1m; int f2; float f2a, f2b, f2m; } vfx[] = {
            { "Old Radio Talk",     "Reggaeton", 0.70f,  0.0f, (int)dsp::FxType::Phone,     0.58f, 0.55f, 0.95f, (int)dsp::FxType::Sat,       0.40f, 0.45f, 0.45f },
            { "Cellphone Call",     "Trap",      0.85f,  0.0f, (int)dsp::FxType::Phone,     0.72f, 0.35f, 0.98f, (int)dsp::FxType::Bitcrush,  0.22f, 0.35f, 0.25f },
            { "Megaphone Riot",     "Dembow",    0.60f,  0.0f, (int)dsp::FxType::Phone,     0.80f, 0.82f, 0.95f, (int)dsp::FxType::Sat,       0.78f, 0.55f, 0.75f },
            { "Robot Overdrive",    "Trap",      1.00f,  0.0f, (int)dsp::FxType::Flanger,   0.45f, 0.72f, 0.65f, (int)dsp::FxType::Chorus,    0.35f, 0.50f, 0.40f },
            { "Deep Demon",         "Drill",     0.88f, -6.5f, (int)dsp::FxType::Formant,   0.18f, 0.25f, 0.95f, (int)dsp::FxType::BigVerb,   0.70f, 0.60f, 0.48f },
            { "Chipmunk Intro",     "Pop",       0.92f, +6.0f, (int)dsp::FxType::Formant,   0.85f, 0.65f, 0.92f, (int)dsp::FxType::SlapDelay, 0.35f, 0.45f, 0.32f },
            { "Monster Whisper",    "Trap",      0.80f, -8.0f, (int)dsp::FxType::Formant,   0.12f, 0.20f, 0.95f, (int)dsp::FxType::Sat,       0.50f, 0.35f, 0.40f },
            { "Underwater Dream",   "R&B",       0.75f,  0.0f, (int)dsp::FxType::Filter,    0.18f, 0.52f, 0.95f, (int)dsp::FxType::BigVerb,   0.82f, 0.75f, 0.68f },
            { "Club Intro Sweep",   "Reggaeton", 0.82f,  0.0f, (int)dsp::FxType::Filter,    0.26f, 0.68f, 0.92f, (int)dsp::FxType::Autopan,   0.38f, 0.72f, 0.60f },
            { "Ghost Adlib",        "Trap",      0.92f,  0.0f, (int)dsp::FxType::BigVerb,   0.88f, 0.52f, 0.78f, (int)dsp::FxType::AdLeads,   0.62f, 0.68f, 0.72f },
            { "Lo-Fi Cassette",     "R&B",       0.58f,  0.0f, (int)dsp::FxType::Bitcrush,  0.28f, 0.38f, 0.45f, (int)dsp::FxType::Phone,     0.42f, 0.35f, 0.70f },
            { "8-Bit Retro Vox",    "Pop",       0.98f,  0.0f, (int)dsp::FxType::Bitcrush,  0.58f, 0.72f, 0.92f, (int)dsp::FxType::Chorus,    0.55f, 0.50f, 0.38f },
            { "Jet Flanger Sweep",  "Reggaeton", 0.84f,  0.0f, (int)dsp::FxType::Flanger,   0.32f, 0.86f, 0.82f, (int)dsp::FxType::SlapDelay, 0.40f, 0.45f, 0.30f },
            { "Wide Adlib Throw",   "Reggaeton", 0.88f,  0.0f, (int)dsp::FxType::AdLeads,   0.55f, 0.75f, 0.90f, (int)dsp::FxType::SlapDelay, 0.52f, 0.58f, 0.52f },
            { "Bounce Stereo Pan",  "Afro",      0.78f,  0.0f, (int)dsp::FxType::Autopan,   0.35f, 0.90f, 0.95f, (int)dsp::FxType::BigVerb,   0.62f, 0.48f, 0.42f },
            { "Cyborg Pitch",       "Trap",      1.00f, +2.5f, (int)dsp::FxType::Formant,   0.68f, 0.50f, 0.80f, (int)dsp::FxType::Flanger,   0.60f, 0.65f, 0.55f },
            { "Cathedral Outro",    "Bachata",   0.70f,  0.0f, (int)dsp::FxType::BigVerb,   0.95f, 0.38f, 0.88f, (int)dsp::FxType::Chorus,    0.28f, 0.55f, 0.40f },
            { "Heavy Fuzz Vox",     "Drill",     0.72f,  0.0f, (int)dsp::FxType::Sat,       0.86f, 0.42f, 0.82f, (int)dsp::FxType::ShortVerb, 0.35f, 0.50f, 0.35f },
            { "Walkie Talkie",      "Rap",       0.35f,  0.0f, (int)dsp::FxType::Phone,     0.78f, 0.75f, 0.98f, (int)dsp::FxType::Bitcrush,  0.34f, 0.46f, 0.40f },
            { "Alien Choir",        "Trap",      0.96f, -3.5f, (int)dsp::FxType::Formant,   0.30f, 0.48f, 0.85f, (int)dsp::FxType::Chorus,    0.65f, 0.78f, 0.72f },
            { "Slap Rockabilly",    "Corrido",   0.45f,  0.0f, (int)dsp::FxType::SlapDelay, 0.24f, 0.28f, 0.68f, (int)dsp::FxType::ShortVerb, 0.30f, 0.45f, 0.30f },
            { "Vinyl Memories",     "R&B",       0.60f,  0.0f, (int)dsp::FxType::Filter,    0.34f, 0.35f, 0.85f, (int)dsp::FxType::ShortVerb, 0.50f, 0.68f, 0.44f },
            { "Hyperspace Delay",   "Dancehall", 0.78f,  0.0f, (int)dsp::FxType::SlapDelay, 0.74f, 0.80f, 0.72f, (int)dsp::FxType::Autopan,   0.25f, 0.78f, 0.58f },
            { "Air Radio Adlib",    "Reggaeton", 0.86f,  0.0f, (int)dsp::FxType::AdLeads,   0.70f, 0.62f, 0.88f, (int)dsp::FxType::Phone,     0.50f, 0.42f, 0.65f },
            { "Deep Pitch Radio",   "Trap",      0.90f, -4.5f, (int)dsp::FxType::Phone,     0.52f, 0.60f, 0.88f, (int)dsp::FxType::Formant,   0.22f, 0.32f, 0.82f },
            { "Metallic Shimmer",   "Pop",       0.92f,  0.0f, (int)dsp::FxType::Flanger,   0.70f, 0.74f, 0.68f, (int)dsp::FxType::BigVerb,   0.72f, 0.28f, 0.52f },
            { "Wide Stereo Gate",   "Dembow",    0.85f,  0.0f, (int)dsp::FxType::Doubler,   0.65f, 0.72f, 0.82f, (int)dsp::FxType::Autopan,   0.52f, 0.85f, 0.62f },
            { "Hollow High-Pass",   "Drill",     0.80f,  0.0f, (int)dsp::FxType::Filter,    0.78f, 0.62f, 0.96f, (int)dsp::FxType::SlapDelay, 0.42f, 0.52f, 0.45f }
        };
        for (const auto& v : vfx)
        {
            auto p = baseLead(4, 0.32f, 0.0f, 0.28f, v.ret, 0.08f, 1, 0.54f, 0.26f, 2, 0.16f, 0.42f, 0.12f, 2, 0.40f);
            p[id::tuneFormant] = v.fmt;
            p[id::fxOn] = 1.f;
            p[id::fxMulti] = 1.f;
            p[id::fx1Type] = (float)v.f1; p[id::fx1P1] = v.f1a; p[id::fx1P2] = v.f1b; p[id::fx1Mix] = v.f1m;
            p[id::fx2Type] = (float)v.f2; p[id::fx2P1] = v.f2a; p[id::fx2P2] = v.f2b; p[id::fx2Mix] = v.f2m;
            p[id::fx3Type] = 0.f;
            list.push_back({ juce::String(juce::CharPointer_UTF8(v.name)), "VOCAL FX", juce::String(juce::CharPointer_UTF8(v.genre)), true, std::move(p) });
        }

        return list;
    }();
    return presets;
}

const std::vector<MultiFxRecipe>& getFactoryMultiFxRecipes()
{
    using F = dsp::FxType;
    static const std::vector<MultiFxRecipe> recipes = {
        { "Trap Hook Wide",       "Hook",   true, {{{ F::Doubler, 0.52f,0.48f,0.58f }, { F::Chorus, 0.36f,0.42f,0.32f }, { F::ShortVerb, 0.42f,0.38f,0.34f }}} },
        { "Perreo Radio",         "Radio",  true, {{{ F::Phone, 0.58f,0.52f,0.92f }, { F::Sat, 0.42f,0.48f,0.42f }, { F::SlapDelay, 0.38f,0.40f,0.30f }}} },
        { "Phantom Echo",         "Adlib",  true, {{{ F::BigVerb, 0.85f,0.48f,0.72f }, { F::Autopan, 0.32f,0.78f,0.65f }, { F::Filter, 0.32f,0.44f,0.60f }}} },
        { "Club Intro Swell",     "Intro",  true, {{{ F::Filter, 0.25f,0.62f,0.92f }, { F::BigVerb, 0.90f,0.42f,0.75f }, { F::Doubler, 0.60f,0.55f,0.50f }}} },
        { "Adlib Throw Stereo",   "Adlib",  true, {{{ F::AdLeads, 0.58f,0.72f,0.88f }, { F::SlapDelay, 0.48f,0.56f,0.54f }, { F::Autopan, 0.44f,0.66f,0.45f }}} },
        { "Midnight Tape",        "Backs",  true, {{{ F::Bitcrush, 0.24f,0.34f,0.38f }, { F::Phone, 0.40f,0.32f,0.65f }, { F::ShortVerb, 0.55f,0.68f,0.48f }}} },
        { "Demon Layer",          "FX",     true, {{{ F::Formant, 0.16f,0.28f,0.92f }, { F::Sat, 0.58f,0.40f,0.45f }, { F::BigVerb, 0.72f,0.55f,0.52f }}} },
        { "Angel Cloud",          "Outro",  true, {{{ F::Formant, 0.78f,0.58f,0.68f }, { F::Chorus, 0.42f,0.65f,0.52f }, { F::BigVerb, 0.92f,0.32f,0.78f }}} },
        { "Street Megaphone",     "Radio",  true, {{{ F::Phone, 0.80f,0.82f,0.96f }, { F::Sat, 0.75f,0.50f,0.70f }, { F::ShortVerb, 0.28f,0.45f,0.28f }}} },
        { "Liquid Flanger",       "FX",     true, {{{ F::Flanger, 0.34f,0.80f,0.72f }, { F::Doubler, 0.50f,0.52f,0.45f }, { F::BigVerb, 0.65f,0.42f,0.40f }}} },
        { "Crispy Adlib Cut",     "Adlib",  true, {{{ F::Filter, 0.68f,0.48f,0.88f }, { F::AdLeads, 0.64f,0.60f,0.75f }, { F::SlapDelay, 0.34f,0.44f,0.42f }}} },
        { "Lo-Fi Telephone",      "Radio",  true, {{{ F::Phone, 0.66f,0.48f,0.94f }, { F::Bitcrush, 0.36f,0.45f,0.40f }, { F::ShortVerb, 0.30f,0.62f,0.32f }}} },
        { "Space Bounce",         "Space",  true, {{{ F::Autopan, 0.28f,0.88f,0.90f }, { F::SlapDelay, 0.60f,0.66f,0.58f }, { F::BigVerb, 0.76f,0.44f,0.55f }}} },
        { "Velvet Double",        "Backs",  true, {{{ F::Doubler, 0.44f,0.38f,0.62f }, { F::Chorus, 0.26f,0.45f,0.35f }, { F::Filter, 0.42f,0.20f,0.45f }}} },
        { "Distorted Punch",      "Hook",   true, {{{ F::Sat, 0.68f,0.55f,0.55f }, { F::Doubler, 0.42f,0.40f,0.48f }, { F::ShortVerb, 0.26f,0.40f,0.28f }}} },
        { "Retro Game Vox",       "FX",     true, {{{ F::Bitcrush, 0.56f,0.68f,0.88f }, { F::Flanger, 0.52f,0.62f,0.48f }, { F::SlapDelay, 0.28f,0.40f,0.35f }}} },
        { "Submerged Bridge",     "Intro",  true, {{{ F::Filter, 0.16f,0.50f,0.95f }, { F::Chorus, 0.38f,0.60f,0.48f }, { F::BigVerb, 0.86f,0.72f,0.70f }}} },
        { "Drill Radio Stab",     "Radio",  true, {{{ F::Phone, 0.72f,0.70f,0.90f }, { F::Sat, 0.80f,0.38f,0.68f }, { F::SlapDelay, 0.22f,0.36f,0.38f }}} },
        { "Shimmering Outro",     "Outro",  true, {{{ F::Chorus, 0.48f,0.72f,0.60f }, { F::BigVerb, 0.94f,0.28f,0.84f }, { F::Autopan, 0.60f,0.52f,0.42f }}} },
        { "Gang Adlib Stack",     "Adlib",  true, {{{ F::Doubler, 0.68f,0.75f,0.72f }, { F::AdLeads, 0.48f,0.65f,0.68f }, { F::ShortVerb, 0.45f,0.40f,0.42f }}} },
        { "Warm Cassette Slap",   "Backs",  true, {{{ F::Sat, 0.38f,0.35f,0.52f }, { F::SlapDelay, 0.24f,0.32f,0.55f }, { F::Filter, 0.38f,0.22f,0.55f }}} },
        { "Cyborg Talk",          "FX",     true, {{{ F::Formant, 0.70f,0.50f,0.82f }, { F::Flanger, 0.62f,0.72f,0.58f }, { F::Bitcrush, 0.22f,0.32f,0.28f }}} },
        { "Wide Bachata Tail",    "Space",  true, {{{ F::Doubler, 0.46f,0.40f,0.44f }, { F::BigVerb, 0.80f,0.45f,0.58f }, { F::Filter, 0.62f,0.20f,0.40f }}} },
        { "Siren Wash",           "Intro",  true, {{{ F::Flanger, 0.20f,0.88f,0.78f }, { F::SlapDelay, 0.72f,0.76f,0.65f }, { F::BigVerb, 0.88f,0.48f,0.72f }}} },
        { "Afro Stereo Chop",     "Adlib",  true, {{{ F::Autopan, 0.18f,0.92f,0.85f }, { F::AdLeads, 0.54f,0.62f,0.64f }, { F::ShortVerb, 0.36f,0.42f,0.35f }}} },
        { "Dark Hall Choir",      "Backs",  true, {{{ F::Formant, 0.28f,0.42f,0.62f }, { F::Chorus, 0.32f,0.68f,0.55f }, { F::BigVerb, 0.88f,0.62f,0.72f }}} },
        { "Dembow Hype Grit",     "Adlib",  true, {{{ F::Sat, 0.62f,0.58f,0.64f }, { F::Phone, 0.64f,0.55f,0.58f }, { F::SlapDelay, 0.18f,0.42f,0.48f }}} },
        { "Airy Whisper Adlib",   "Adlib",  true, {{{ F::Filter, 0.76f,0.35f,0.85f }, { F::Doubler, 0.58f,0.62f,0.60f }, { F::BigVerb, 0.70f,0.30f,0.58f }}} },
        { "Dreamy Pre-Chorus",    "Intro",  true, {{{ F::Chorus, 0.52f,0.58f,0.55f }, { F::Filter, 0.30f,0.45f,0.62f }, { F::BigVerb, 0.84f,0.42f,0.66f }}} },
        { "Metal Telephone",      "Radio",  true, {{{ F::Phone, 0.74f,0.62f,0.94f }, { F::Flanger, 0.45f,0.68f,0.48f }, { F::Sat, 0.48f,0.40f,0.42f }}} },
        { "Hypnotic Pan Loop",    "Space",  true, {{{ F::Autopan, 0.40f,0.82f,0.82f }, { F::Chorus, 0.42f,0.54f,0.44f }, { F::SlapDelay, 0.58f,0.68f,0.52f }}} },
        { "Crisp Chorus Lead",    "Hook",   true, {{{ F::Chorus, 0.32f,0.40f,0.36f }, { F::Doubler, 0.42f,0.36f,0.42f }, { F::ShortVerb, 0.30f,0.35f,0.26f }}} },
        { "Walkie Ghost",         "Adlib",  true, {{{ F::Phone, 0.82f,0.72f,0.92f }, { F::BigVerb, 0.78f,0.52f,0.58f }, { F::Autopan, 0.34f,0.72f,0.54f }}} },
        { "Octave Grit Double",   "Backs",  true, {{{ F::Formant, 0.20f,0.18f,0.76f }, { F::Doubler, 0.62f,0.68f,0.65f }, { F::Sat, 0.42f,0.45f,0.38f }}} },
        { "Vinyl Outro Fade",     "Outro",  true, {{{ F::Filter, 0.22f,0.30f,0.92f }, { F::Bitcrush, 0.20f,0.32f,0.34f }, { F::BigVerb, 0.90f,0.68f,0.76f }}} },
        { "R&B Silk Halo",        "Space",  true, {{{ F::Chorus, 0.28f,0.52f,0.45f }, { F::BigVerb, 0.78f,0.36f,0.60f }, { F::Doubler, 0.48f,0.42f,0.38f }}} },
        { "Monster Drop FX",      "FX",     true, {{{ F::Formant, 0.10f,0.20f,0.95f }, { F::Bitcrush, 0.42f,0.55f,0.48f }, { F::Sat, 0.72f,0.38f,0.58f }}} },
        { "Island Echo Throw",    "Adlib",  true, {{{ F::SlapDelay, 0.66f,0.72f,0.68f }, { F::Filter, 0.62f,0.52f,0.62f }, { F::ShortVerb, 0.50f,0.42f,0.40f }}} },
        { "Laser Sweep",          "FX",     true, {{{ F::Flanger, 0.78f,0.86f,0.78f }, { F::Filter, 0.48f,0.82f,0.74f }, { F::SlapDelay, 0.32f,0.55f,0.45f }}} },
        { "Tight Slap Booth",     "Hook",   true, {{{ F::SlapDelay, 0.18f,0.22f,0.46f }, { F::ShortVerb, 0.24f,0.48f,0.32f }, { F::Doubler, 0.32f,0.30f,0.32f }}} },
        { "Wide Pop Glitter",     "Hook",   true, {{{ F::Doubler, 0.54f,0.52f,0.56f }, { F::Chorus, 0.44f,0.48f,0.42f }, { F::AdLeads, 0.46f,0.50f,0.36f }}} },
        { "Bit Radio Crunch",     "Radio",  true, {{{ F::Bitcrush, 0.48f,0.60f,0.72f }, { F::Phone, 0.62f,0.58f,0.86f }, { F::SlapDelay, 0.26f,0.34f,0.32f }}} },
        { "Corrido Hall Echo",    "Space",  true, {{{ F::SlapDelay, 0.36f,0.38f,0.48f }, { F::BigVerb, 0.72f,0.48f,0.52f }, { F::Filter, 0.44f,0.18f,0.36f }}} },
        { "Shattered Adlib",      "Adlib",  true, {{{ F::Bitcrush, 0.38f,0.52f,0.56f }, { F::AdLeads, 0.66f,0.74f,0.82f }, { F::Autopan, 0.24f,0.84f,0.68f }}} },
        { "Velvet Formant Lift",  "Backs",  true, {{{ F::Formant, 0.66f,0.54f,0.64f }, { F::Doubler, 0.50f,0.44f,0.52f }, { F::ShortVerb, 0.46f,0.44f,0.38f }}} },
        { "Night Drive Filter",   "Intro",  true, {{{ F::Filter, 0.28f,0.58f,0.90f }, { F::Autopan, 0.54f,0.64f,0.58f }, { F::SlapDelay, 0.52f,0.58f,0.48f }}} },
        { "Aggressive Double",    "Hook",   true, {{{ F::Sat, 0.52f,0.60f,0.48f }, { F::Doubler, 0.46f,0.56f,0.64f }, { F::Filter, 0.60f,0.28f,0.38f }}} },
        { "Infinite Canyon",      "Outro",  true, {{{ F::BigVerb, 0.98f,0.36f,0.90f }, { F::SlapDelay, 0.80f,0.78f,0.66f }, { F::Chorus, 0.32f,0.60f,0.45f }}} },
        { "Bounce Adlib Radio",   "Adlib",  true, {{{ F::Phone, 0.55f,0.48f,0.84f }, { F::Autopan, 0.22f,0.90f,0.82f }, { F::AdLeads, 0.56f,0.68f,0.66f }}} },
        { "Soft Halo Finish",     "Outro",  true, {{{ F::Doubler, 0.40f,0.42f,0.46f }, { F::Chorus, 0.24f,0.48f,0.42f }, { F::BigVerb, 0.86f,0.34f,0.72f }}} }
    };
    return recipes;
}

} // namespace voxachain::core
