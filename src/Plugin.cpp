// SPDX-License-Identifier: GPL-3.0-only
// NoUnderwaterReading: the player cannot read books or notes while swimming,
// in the air, in combat or in the dark.
#include "FindCalls.h"
 
#include <fstream>
#include <string>
 
namespace
{
    // Below this light level (0-150) it is too dark to read. 0 turns the check off.
    float g_darkness = 30.f;
 
    // Optional file with one line:  darkness = 30
    void LoadIni()
    {
        std::ifstream file("Data/SKSE/Plugins/NoUnderwaterReading.ini");
        for (std::string line; std::getline(file, line);) {
            const auto eq = line.find('=');
            if (eq == std::string::npos || !line.starts_with("darkness")) continue;
            try {
                g_darkness = std::stof(line.substr(eq + 1));
            } catch (const std::exception&) {
                SKSE::log::warn("Bad INI line: {}", line);
            }
        }
        SKSE::log::info("darkness threshold: {}", g_darkness);
    }
 
    // Asks the game the same question as the GetLightLevel condition.
    bool LightBelow(RE::PlayerCharacter* player, float limit)
    {
        RE::TESConditionItem test;
        test.data.functionData.function = RE::FUNCTION_DATA::FunctionID::kGetLightLevel;
        test.data.flags.opCode = RE::CONDITION_ITEM_DATA::OpCode::kLessThan;
        test.data.comparisonValue.f = limit;
        RE::ConditionCheckParams params(player, player);
        return test.IsTrue(params);
    }
 
    // The log gets the approximate light level, to help with choosing the threshold.
    bool TooDark(RE::PlayerCharacter* player)
    {
        if (g_darkness <= 0.f) return false;
        int level = 0;
        while (level < 150 && !LightBelow(player, static_cast<float>(level + 5))) level += 5;
        const bool dark = LightBelow(player, g_darkness);
        SKSE::log::info("light level about {}-{}, too dark: {}", level, level + 5, dark);
        return dark;
    }
 
    // Returns the message to show if the player cannot read now, otherwise nullptr.
    const char* WhyBlocked()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) return nullptr;
        const auto* state = player->AsActorState();
        if (state && state->IsSwimming()) return "You can't read while swimming";
        if (player->IsInMidair() || player->IsInJumpState()) return "You can't read while in the air";
        if (player->IsInCombat()) return "You can't read during combat";
        if (TooDark(player)) return "You can't read in the dark";
        return nullptr;
    }
 
    bool Block()
    {
        const auto* why = WhyBlocked();
        if (why) RE::SendHUDMessage::ShowHUDMessage(why);
        return why != nullptr;
    }
 
    // TESObjectBOOK::Read: teaches the skill or spell and marks the book as read.
    // Returns true if the book was used up (spell tomes).
    struct Read
    {
        static bool thunk(RE::TESObjectBOOK* book, RE::TESObjectREFR* reader)
        {
            if (reader == RE::PlayerCharacter::GetSingleton() && Block()) {
                return false;
            }
            return func(book, reader);
        }
        static inline REL::Relocation<decltype(thunk)> func{ RELOCATION_ID(17439, 17842) };
    };
 
    // The game function that opens the book menu.
    struct OpenBook
    {
        static void thunk(const RE::BSString& description, const RE::ExtraDataList* extra,
            RE::TESObjectREFR* ref, RE::TESObjectBOOK* book, const RE::NiPoint3& pos,
            const RE::NiMatrix3& rot, float scale, bool useDefaultPos)
        {
            if (Block()) {
                return;
            }
            func(description, extra, ref, book, pos, rot, scale, useDefaultPos);
        }
        static inline REL::Relocation<decltype(thunk)> func{ RELOCATION_ID(50122, 51053) };
    };
 
    template <class Hook>
    void Install(const char* name)
    {
        const auto text = REL::Module::get().segment(REL::Segment::textx);
        const auto sites = FindCalls(reinterpret_cast<const std::uint8_t*>(text.address()),
            text.size(), Hook::func.address());
 
        auto& trampoline = SKSE::GetTrampoline();
        for (const auto& site : sites) {
            if (site.isCall) {
                trampoline.write_call<5>(site.address, Hook::thunk);
            } else {
                trampoline.write_branch<5>(site.address, Hook::thunk);
            }
            SKSE::log::info("{}: hooked {} at {:X}", name, site.isCall ? "call" : "jump",
                site.address - REL::Module::get().base());
        }
        if (sites.empty()) {
            SKSE::log::error("{}: nothing to hook, this part will not work", name);
        }
    }
}
 
SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
    SKSE::Init(skse, { .trampoline = true, .trampolineSize = 512 });
 
    if (REL::Module::IsVR()) {
        SKSE::log::error("Skyrim VR is not supported");
        return false;
    }
 
    LoadIni();
    Install<Read>("Read");
    Install<OpenBook>("OpenBookMenu");
 
    SKSE::log::info("NoUnderwaterReading loaded");
    return true;
}
 
